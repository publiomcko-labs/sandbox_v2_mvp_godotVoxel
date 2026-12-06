#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
namespace sandbox::rpl {
struct G21RuntimeFixture {
    static Basin retained(Id id,double x,double floor,double top,Litres litres){
        Basin b;b.id=std::move(id);b.anchor={x,floor,0};b.bottom_m=floor;
        b.spill_m=top;b.revision=7;b.spacing_m=r14::g20_horizontal_spacing;
        b.r14_status="PENDING_G20_DEMAND";b.g20.initialized=true;
        b.g20.state=b.r14_status;b.g20.certified_top_m=top;b.g20.capacity_litres=litres;
        auto& g=b.geometry;g.state="r14_retained_pending";g.bottom_m=floor;
        g.top_m=top;g.spill_head_m=top;g.capacity={{floor,0},{top,litres}};
        sandbox::fluids::DomainFootprint s;s.head=top;s.connected_volume=litres;
        s.centers_xz={{x,0}};g.slices.push_back(s);
        index_certified_basin(b);return b;
    }
    static void insert(ReservoirSystem& w,Basin b,Litres litres){
        Reservoir r;r.id=b.id;r.material="hydro:water";r.terrain_revision=7;
        r.litres=litres;std::vector<CapacityPoint> knots;
        for(const auto& p:b.geometry.capacity)knots.push_back({p.head_m,p.litres});
        r.capacity=Capacity(std::move(knots));w.core_.add_reservoir(r);
        const Id id=b.id;assert(w.basins_.emplace(id,std::move(b)).second);
    }
    static bool joint_horizontal_frontier(){
        // A long narrow connected reservoir reaches the original 24m
        // horizon before the real crest. Two certified beds are upstream.
        // No drop at that horizon, so an exhausted profile is NOT open.
        r14::G20Geometry geom;geom.initialize({0,0,0},0,7);
        auto seeds=std::make_shared<r14::G21JointSeeds>();
        seeds->beds={{0,0,0},{3,0,0}};
        seeds->bands.push_back({0,.15,.149,{{0,0},{3,0}}});
        seeds->sill_reference_cm={15,34};
        geom.closed.joint_seeds=seeds;geom.closed.radius=64;
        geom.closed.fine_horizontal_edges=true;geom.search.target_cm=40;
        bool unknown=true,saw_unknown=false,saw_direct=false,saw_paging=false;
        auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7||(unknown&&p.x>24.5))return std::nullopt;
            const double bed=std::max({p.x<26?0.:-.2,.35-std::abs(p.x-26)*.45,.50-std::abs(p.x+2)*.45});
            return std::min({p.y-bed,.55-std::abs(p.z),2.-p.y});
        };
        r14::RevisionCache cache(7);
        for(int n=0;n<16000&&!geom.search.refined();++n){
            cache.next_frame(1800);
            const auto verdict=geom.advance(7,sdf,cache);
            if(verdict==r14::CutVerdict::Unknown){
                saw_unknown=true;assert(!geom.search.bracketed());unknown=false;
            }
            if(geom.search.directed_frontier_cuts)saw_direct=true;
            if(geom.closed.horizontal_edges||geom.trial.horizontal_edges||geom.open_trial.horizontal_edges)saw_paging=true;
        }
        const bool proved=geom.search.refined()&&geom.opening&&std::abs(geom.opening->proof.sill_m-.35)<.005;
        r14::G20SpillWork spill;
        bool terminal=false;
        for(int n=0;n<8000&&proved&&!terminal;++n){cache.next_frame(1800);terminal=spill.advance(geom,7,sdf,cache);}
        const bool physical=terminal&&geom.retained.physical_sill&&
            std::abs(geom.retained.spill_head_m-.35)<.005&&!geom.certified_mouths.empty();
        std::cout<<"G21_JOINT_HORIZONTAL_FRONTIER proved="<<proved<<" directed="<<saw_direct
            <<" paging="<<saw_paging<<" unknown="<<saw_unknown<<" closed="<<geom.search.closed_cm
            <<" open="<<geom.search.open_cm<<" crest="<<(geom.opening?geom.opening->proof.sill_m:0)
            <<" queries="<<cache.queries()<<" spill_certified="<<physical<<std::endl;
        return proved&&physical&&saw_direct&&saw_paging&&saw_unknown&&geom.closed.radius==64&&geom.retained.capacity.back().litres>0;
    }
    static bool joint_horizontal_edit(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        insert(w,retained("left",0,0,.20,4),4);
        auto& p=w.g20_owner_progress_["left"];
        p.selected=true;p.revision=7;p.geometry.initialize({0,0,0},0,7);
        p.geometry.closed.radius=64;p.geometry.closed.joint_horizontal_work=true;
        p.geometry.closed.horizontal_pages.insert({5,0}); // physical work beyond original radius
        p.geometry.closed.extend(20);
        p.geometry.closed.insert_cell({0,0,0});
        auto sdf=[](Vec3 at,std::uint64_t rev)->std::optional<double>{
            if(rev!=8)return std::nullopt;
            return std::min({at.y,.6-std::abs(at.x),.24-std::abs(at.z),.5-at.y});
        };
        w.on_edit({46,0,0},.25,true,8,sdf);
        const bool invalidated=w.dirty_basins_.contains("left")&&!w.g20_owner_progress_.contains("left");
        assert(w.core_.reservoir("left").litres==4&&w.core_.audit("hydro:water").exact());
        std::cout<<"G21_JOINT_PAGE_EDIT invalidated="<<invalidated<<" ledger=1\n";
        return invalidated;
    }
    static bool joint_horizontal_transaction(){
        // Real SDF exterior search and real owner scheduler. The installed
        // historical internal mouth receipt is synthetic; the new external
        // crest is NOT injected.
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            const double bed=std::max({p.x<26?0.:-.2,.35-std::abs(p.x-26)*.45,.50-std::abs(p.x+2)*.45});
            return std::min({p.y-bed,.55-std::abs(p.z),2.-p.y});
        };
        auto a=retained("left",0,0,.20,1);
        auto b=retained("right",59*.375,0,.21,1);
        auto measure=[&](Basin& owner,int cm,int columns){
            r14::G20Flood f;f.anchor=owner.anchor;f.bottom=owner.bottom_m;f.extend(cm);
            for(std::size_t j=0;j<f.levels.size();++j)
                for(int x=0;x<columns;++x)for(int z=-1;z<=1;++z){
                    const sandbox::fluids::DomainCell cell{x,static_cast<int>(j),z};
                    const auto d=sdf(f.world(cell),7);
                    if(d&&*d>r14::g20_cut_margin)f.insert_cell(cell);
                }
            r14::G20VolumeCursor volume;r14::RevisionCache cache(7);bool done=false;
            for(int n=0;n<1000&&!done;++n){cache.next_frame(1800);done=volume.advance(f,0,7,sdf,cache);}
            assert(done);
            sandbox::fluids::DomainCertificate cert;cert.bottom_m=f.bottom;
            cert.capacity.push_back({f.bottom,0});volume.commit(f,cert);
            owner.geometry=std::move(cert);owner.spill_m=owner.geometry.top_m;
        };
        measure(a,20,59);measure(b,21,3);
        const Litres left_mass=a.geometry.capacity.back().litres;
        std::vector<CapacityPoint> knots;
        for(const auto& k:b.geometry.capacity)knots.push_back({k.head_m,k.litres});
        const Litres right_mass=Capacity(std::move(knots)).volume_at(.202);
        assert(left_mass>right_mass&&right_mass>0);
        b.geometry.physical_sill=true;b.geometry.spill_head_m=.202;b.g20.refined=true;
        const double x=b.anchor.x;
        b.geometry.spill_edges.push_back({x,.30,0,x-.375,.30,0});
        b.geometry.spill_exits.push_back({x-.375,.30,0,x-.75,.30,0});
        b.geometry.spill_paths.push_back({{{x,.30,0}},{{x-.375,.30,0}},{{x-.75,.30,0}}});
        r14::SillProof proof;proof.accepted=true;proof.candidate=0;proof.sill_m=.202;
        proof.flow_y=.30;proof.flow_width_m=.5;proof.flow_area_m2=.04;b.r14_outlets.push_back(proof);
        index_certified_basin(a);index_certified_basin(b);
        insert(w,std::move(a),left_mass);insert(w,std::move(b),right_mass);
        auto& left=w.basins_.at("left");auto& right=w.basins_.at("right");
        assert(w.install_g20_lips(right,7)==1);
        const Id prior_internal_mouth=right.outlets.front();
        w.g21_update_owner_index("left");w.g21_update_owner_index("right");
        r14::G20RuntimeCertificate progress;
        assert(g21_prepare_joint_geometry(progress,left,right,.20,7));
        progress.geometry.closed.radius=64;progress.owner_recovery=true;
        progress.owner_union_target=r14::G20OwnerBoundary{"right",7,right.surface_generation,{x-.1875,.19,0},
            0,.202,.202,0,.202,true,true};
        w.g20_owner_progress_.emplace("left",std::move(progress));
        for(int n=0;n<16000&&w.basins_.size()==2;++n){
            assert(w.step(.05,7,sdf).ledger_exact);
            if(w.basins_.at("left").publication_block)break;
        }
        const bool merged=w.basins_.size()==1;
        auto& out=w.basins_.at("left");const auto& stored=w.core_.reservoir("left");
        const auto initial_joint=out.g20.joint;
        const bool committed_provisionally=initial_joint&&initial_joint->provisional&&
            !out.geometry.physical_sill;
        for(int n=0;n<16000&&(!out.geometry.physical_sill||
            std::abs(out.geometry.spill_head_m-.35)>.005);++n)
            assert(w.step(.05,7,sdf).ledger_exact);
        const auto j=out.g20.joint;
        const auto& prior_internal=w.core_.opening(prior_internal_mouth);
        std::cout<<"G21_JOINT_HORIZONTAL_TRANSACTION merged="<<merged<<" state="<<(j?j->state:"none")
            <<" mass="<<stored.litres<<" cap="<<stored.capacity.maximum()<<" sill="<<out.geometry.spill_head_m
            <<" provisional_first="<<committed_provisionally<<" physical="<<out.geometry.physical_sill
            <<" internal="<<(j?j->internal_mouths:0)<<" old_mouth_sealed="<<
                (prior_internal.state==OutletState::Sealed)
            <<" coverage="<<(j?j->coverage_self:0)<<":"<<(j?j->coverage_other:0)
            <<" status="<<out.r14_status<<std::endl;
        if(!merged||!j||j->internal_mouths!=1||j->coverage_self==0||j->coverage_other==0||
           !out.geometry.physical_sill||std::abs(out.geometry.spill_head_m-.35)>.005||
           !committed_provisionally||prior_internal.state!=OutletState::Sealed||
           stored.litres!=add_exact(left_mass,right_mass)||out.outlets.empty()||
           !w.core_.audit("hydro:water").exact())return false;
        const auto before=w.survey_reasons().at("r14_retained_owner_resumes");
        for(int n=0;n<100;++n)assert(w.step(.05,7,sdf).ledger_exact);
        assert(w.survey_reasons().at("r14_retained_owner_resumes")==before);
        // Feed three independent litres through the real contact/absorb
        // primitive, as in the previous joint test.
        for(int n=0;n<3;++n){
            const double radius=equivalent_radius(1);
            Opening feed;feed.id="frontier_feed_"+std::to_string(n);feed.source=w.primary_id();
            feed.terrain_revision=7;feed.throat={-radius-.04,.15,0};feed.exit=feed.throat;
            feed.outward={1,0,0};feed.sill_m=.01;feed.area_m2=2;feed.max_lps=22;
            feed.target_parcel_litres=1;feed.wet_connection_certified=true;
            w.core_.add_opening(feed);assert(w.core_.step(.05,7,sdf).parcels_spawned==1);w.core_.close_opening(feed.id);
            assert(w.core_.parcels().size()==1);
            assert(g20_parcel_contact(out,w.core_.parcels().front(),stored.head(),7,sdf));
            assert(w.core_.absorb_at(0,"left",1)==1&&w.core_.audit("hydro:water").exact());
        }
        return true;
    }
};
}
int main(){
    if(!G21RuntimeFixture::joint_horizontal_frontier()||!G21RuntimeFixture::joint_horizontal_edit()||!G21RuntimeFixture::joint_horizontal_transaction())return 1;
    std::cout<<"G21_HORIZONTAL_FRONTIER_PASS\n";return 0;
}
