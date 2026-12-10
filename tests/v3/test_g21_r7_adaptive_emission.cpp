#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
namespace sandbox::rpl {
struct G21RuntimeFixture {
    static void admission_control(){
        Basin b;b.g21_full_storage_reserved=true;b.geometry.physical_sill=true;
        b.geometry.spill_head_m=.4;b.geometry.top_m=1.2;
        Reservoir owner;owner.id="B";owner.material="hydro:water";owner.terrain_revision=7;
        owner.capacity=Capacity({{0,0},{.4,1000},{1.2,3000}});owner.litres=2000;
        r14::SillProof p;p.accepted=true;p.sill_m=.4;p.flow_y=.54;
        p.flow_area_m2=.04;p.flow_width_m=.5;
        b.r14_outlets={p};
        const auto bound=g21_admission_limit(b,owner);
        assert(bound==owner.capacity.volume_at(.565)&&bound<owner.litres);
        assert(g21_storage_limit(b,owner)==3000&&owner.litres==2000);
        b.geometry.physical_sill=false;
        b.r14_outlets.clear();b.g21_pending_external_sill_m=.4;
        assert(g21_admission_limit(b,owner)==1000);
        assert(g21_storage_limit(b,owner)==3000);
        b.g21_pending_external_sill_m=std::numeric_limits<double>::infinity();
        p.receiving_owner="C";b.r14_outlets={p};
        assert(g21_admission_limit(b,owner)==3000);
        b.r14_outlets.clear();assert(g21_admission_limit(b,owner)==3000);
        std::cout<<"G21_R9_C1_ADMISSION_BOUND_PASS limit="<<bound<<" mass="<<owner.litres<<"\n";
    }

    static void inclined_low_head(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},512);
        Basin b;b.id="B";b.anchor={0,0,0};b.bottom_m=0;b.revision=7;b.spacing_m=.375;
        b.g20.initialized=true;b.g20.refined=true;b.geometry.state="r14_spill_bounded";
        auto& g=b.geometry;g.bottom_m=0;g.top_m=.8;g.spill_head_m=.4;
        g.physical_sill=true;g.capacity={{0,0},{.4,1000},{.8,2000}};
        for(double y:{.4,.55,.8}){
            sandbox::fluids::DomainFootprint slice;slice.head=y;
            slice.centers_xz={{0,0},{.375,0}};g.slices.push_back(slice);
        }
        r14::SillProof proof;proof.accepted=true;proof.sill_m=.4;proof.flow_y=.60;
        proof.flow_area_m2=.04;proof.flow_width_m=.5;b.r14_outlets={proof};
        index_certified_basin(b);b.g21_full_storage_reserved=true;
        Reservoir owner;owner.id=b.id;owner.material="hydro:water";owner.terrain_revision=7;
        owner.capacity=Capacity({{0,0},{.4,1000},{.8,2000}});owner.litres=1325;
        w.core_.add_reservoir(owner);w.basins_.emplace(b.id,b);
        auto& live=w.basins_.at("B");
        Opening o;o.id="B:inclined";o.source="B";o.kind=OpeningKind::Overflow;
        o.terrain_revision=7;o.sill_m=.4;o.throat={.44,.60,0};o.exit={.54,.60,0};
        o.outward={1,0,0};o.area_m2=.04;o.weir_width_m=.5;o.wet_connection_certified=true;
        std::vector<std::array<double,3>> path;
        for(int i=0;i<=5;++i)path.push_back({.54+.05*i,.58-.06*i,0});
        w.g21_set_published_particle_direction(o,path);
        w.core_.add_opening(o);live.outlets.push_back(o.id);w.spill_outlet_paths_[o.id]=path;
        const auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            const double ridge=.4-1.8*std::abs(p.x-.44);
            const double roof=.72-1.2*std::max(0.,p.x-.44);
            return std::min({p.y,(p.y-ridge)/std::sqrt(4.24),
                (roof-p.y)/std::sqrt(2.44),.55-std::abs(p.z),p.x+1.,1.25-p.x});
        };
        const double head=w.core_.reservoir("B").head();
        w.motion_.step(.05,7,sdf);
        assert(w.core_.opening(o.id).state==OutletState::NoHead);
        assert(w.core_.parcels().empty());
        w.g21_refresh_adaptive_emission(7,sdf);
        const auto pose=w.core_.opening(o.id).geometry;
        std::cout<<"G21_R9_C2_LOW_POSE old_y="<<o.exit.y<<" head="<<head
            <<" throat="<<pose.throat.x<<","<<pose.throat.y<<" exit="<<pose.exit.x<<","<<pose.exit.y
            <<" outward_y="<<pose.outward.y<<" adaptive="<<pose.emission_witness.adaptive<<"\n";
        for(const auto& [key,count]:w.survey_reasons())
            if(key.find("g21_r9_pose_guard_")==0)
                std::cout<<"G21_R9_C2_GUARD "<<key<<"="<<count<<"\n";
        assert(pose.emission_witness.adaptive&&pose.outward.y<-.1&&pose.target_parcel_litres==1);
        assert(pose.throat.y>pose.sill_m&&pose.throat.y<head&&pose.sill_m==o.sill_m);
        assert(w.core_.probe_minimum_birth(pose,7,sdf)==GeometryState::Free);
        const auto birth=Core::preview_birth(pose,1,head,7);
        assert(birth.energy_head_m<=head+1e-9&&!w.g21_birth_overlaps_wet(live,birth,head));
        // Real fixed-head inlet, not a direct mutation of finite mass.
        Reservoir feed;feed.id="feed";feed.material="hydro:water";feed.kind=ReservoirKind::FixedHead;
        feed.boundary_head_m=1.;feed.terrain_revision=7;w.core_.add_reservoir(feed);
        Opening in;in.id="feed:in";in.source=feed.id;in.terrain_revision=7;
        in.throat={-.35,.46,0};in.exit={-.23,.46,0};in.outward={1,0,0};
        in.sill_m=.4;in.area_m2=.04;in.max_lps=8;in.target_parcel_litres=1;
        in.wet_connection_certified=true;w.core_.add_opening(in);
        const Litres initial=owner.litres;Litres received=0;
        double furthest=-1.;bool left=false;
        for(int k=0;k<180;++k){
            const auto report=w.step(.05,7,sdf);
            assert(report.ledger_exact&&w.basins_.contains("B"));
            const auto& current=w.basins_.at("B");
            const auto& stored=w.core_.reservoir("B");
            assert(stored.litres<=g21_admission_limit(current,stored));
            for(const auto& slice:current.geometry.slices)
                for(const auto& xz:slice.centers_xz)assert(xz.first<=.375);
            for(const auto& p:w.core_.parcels())if(p.source_opening==o.id){
                furthest=std::max(furthest,p.position_m.x);
                left|=p.position_m.x>.60;
                assert(p.energy_head_m<=.625+1e-9);
            }
        }
        const auto it=w.received_from_outlet().find("B");
        if(it!=w.received_from_outlet().end()&&it->second.contains(in.id))received=it->second.at(in.id);
        const auto emitted=w.core_.opening(o.id).emitted_litres;
        const auto injected=w.core_.opening(in.id).emitted_litres;
        std::cout<<"G21_R9_C2_FLOW initial="<<initial<<" received="<<received<<" emitted="<<emitted
            <<" injected="<<injected<<" final="<<w.core_.reservoir("B").litres<<" max_x="<<furthest
            <<" ledger="<<w.core_.audit("hydro:water").exact()<<"\n";
        assert(injected>0&&received>0&&emitted>1&&left&&w.core_.audit("hydro:water").exact());
        std::cout<<"G21_R9_C2_INCLINED_LIVE_FLOW_PASS\n";
    }

    static void birth_recovery(int mode){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        Basin b;b.id="B";b.anchor={0,0,0};b.bottom_m=0;b.revision=7;b.spacing_m=.375;
        b.g20.initialized=true;b.g20.refined=true;b.geometry.state="r14_spill_bounded";
        auto& g=b.geometry;g.bottom_m=0;g.top_m=1.2;g.spill_head_m=.4;
        g.physical_sill=true;g.capacity={{0,0},{.4,1000},{1.2,3000}};
        for(double y:{.4,.8,1.2}){
            sandbox::fluids::DomainFootprint slice;slice.head=y;
            slice.centers_xz={{0,0},{.375,0}};g.slices.push_back(slice);
        }
        index_certified_basin(b);b.g21_full_storage_reserved=true;
        Reservoir owner;owner.id="B";owner.material="hydro:water";owner.terrain_revision=7;
        owner.capacity=Capacity({{0,0},{.4,1000},{1.2,3000}});owner.litres=2500;
        w.core_.add_reservoir(owner);w.basins_.emplace(b.id,b);
        const bool drowned=mode>=4;
        if(drowned){
            Basin target=b;target.id="C";target.anchor.x=.75;
            for(auto& slice:target.geometry.slices)slice.centers_xz={{.75,0},{1.125,0}};
            index_certified_basin(target);target.g21_full_storage_reserved=true;
            Reservoir other=owner;other.id="C";other.litres=2000;
            w.core_.add_reservoir(other);w.basins_.emplace(target.id,target);
        }
        auto& live=w.basins_.at("B");
        Opening o;o.id="B:birth";o.source="B";o.kind=OpeningKind::Overflow;
        o.terrain_revision=7;o.sill_m=.4;o.throat={.44,mode==3?1.15:.70,0};
        o.exit={.54,o.throat.y,0};o.outward={1,0,0};o.area_m2=.04;o.weir_width_m=.5;
        o.wet_connection_certified=true;
        if(drowned)o.downstream_owner="C";
        std::vector<std::array<double,3>> path;
        for(int i=0;i<=10;++i)path.push_back({.54+.05*i,o.exit.y,0});
        w.g21_set_published_particle_direction(o,path);
        w.core_.add_opening(o);live.outlets.push_back(o.id);w.spill_outlet_paths_[o.id]=path;
        std::size_t probes=0;
        const auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            ++probes;
            if(rev!=7||((mode==2||mode==6)&&p.x>.58&&
               (mode==6||std::abs(p.y-.70)>.06)))return std::nullopt;
            double d=std::min({p.y+.1,2.-p.y,.6-std::abs(p.z)});
            if(drowned){
                // A known narrow water path can be too small for the
                // minimum one-litre ellipsoid; a solid cross-wall cannot.
                d=std::min(d,std::max(.56-p.x,.045-std::abs(p.z)));
                if(mode==5)d=std::min(d,std::abs(p.x-.67)-.02);
            }else if(mode!=3){
                d=std::min(d,mode==1?.58-p.x:std::max(.58-p.x,std::abs(p.y-.70)-.035));
            }
            return d;
        };
        if(mode==3){
            w.motion_.step(.05,7,sdf);
            assert(w.core_.opening(o.id).state==OutletState::NoHead);
        }else{
            const auto minimum=w.core_.probe_minimum_birth(o,7,sdf);
            assert(minimum!=GeometryState::Free);
            // Install the exact observed production seal on the fixture;
            // no mass has been moved, and the birth itself is SDF-tested.
            w.core_.close_opening(o.id,"CORE_BIRTH_SOLID");
        }
        const auto mass=w.core_.reservoir("B").litres;
        const auto old=Core::preview_birth(o,1,w.core_.reservoir("B").head(),7);
        w.g21_refresh_adaptive_emission(7,sdf);
        if(!drowned){
            assert(w.survey_reasons_.at("g21_r9_pose_attempt:"+o.id)==1);
        }
        const auto& now=w.core_.opening(o.id);
        const bool freefall=mode==0||mode==3,wet=mode==4;
        assert(w.core_.reservoir("B").litres==mass&&w.core_.parcels().empty()&&
               w.core_.audit("hydro:water").exact());
        assert(now.geometry.sill_m==o.sill_m&&now.geometry.downstream_owner==o.downstream_owner);
        if(freefall){
            assert(now.state==OutletState::Ready&&now.geometry.emission_witness.adaptive&&
                   now.geometry.emission_witness.version!=old.emission_witness.version);
            assert(std::abs(now.geometry.exit.y-o.exit.y)>=.025);
            assert(w.core_.probe_minimum_birth(now.geometry,7,sdf)==GeometryState::Free);
            const auto p=Core::preview_birth(now.geometry,1,w.core_.reservoir("B").head(),7);
            assert(!w.g21_birth_overlaps_wet(live,p,w.core_.reservoir("B").head())&&
                   p.energy_head_m<=w.core_.reservoir("B").head()+1e-9);
        }else if(wet){
            assert(now.state==OutletState::Ready&&!now.geometry.particle_route_certified);
            assert(w.g21_physical_links_.size()==1&&w.core_.downstream_drowns(now.geometry));
            assert(w.g21_prove_drowned_control(o.id,7,sdf));
            w.motion_.step(.05,7,sdf);
            assert(w.core_.parcels().empty()&&w.core_.reservoir("B").litres==mass);
        }else{
            assert(now.state==OutletState::Sealed&&now.geometry.emission_witness.version==o.emission_witness.version);
            const auto before=probes;
            for(int i=1;i<20;++i){++w.tick_;w.g21_refresh_adaptive_emission(7,sdf);}
            assert(probes==before);
        }
        std::cout<<"G21_R8_BIRTH_RECOVERY_PASS mode="<<mode<<" freefall="<<freefall
            <<" wet_only="<<wet<<" old_y="<<o.exit.y<<" new_y="<<now.geometry.exit.y
            <<" probes="<<probes<<" ledger=1\n";
    }
    static void run(bool blocked,bool unknown){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        Basin b;b.id="B";b.anchor={0,0,0};b.bottom_m=0;b.revision=7;b.spacing_m=.375;
        b.g20.initialized=true;b.g20.refined=true;b.geometry.state="r14_spill_bounded";
        auto& g=b.geometry;g.bottom_m=0;g.top_m=1.2;g.spill_head_m=.4;
        g.physical_sill=true;g.capacity={{0,0},{.4,1000},{1.2,3000}};
        for(double y:{.4,.8,1.2}){
            sandbox::fluids::DomainFootprint slice;slice.head=y;
            slice.centers_xz={{0,0},{.375,0}};g.slices.push_back(slice);
        }
        index_certified_basin(b);b.g21_full_storage_reserved=true;
        Reservoir owner;owner.id=b.id;owner.material="hydro:water";owner.terrain_revision=7;
        owner.capacity=Capacity({{0,0},{.4,1000},{1.2,3000}});owner.litres=2500;
        w.core_.add_reservoir(owner);w.basins_.emplace(b.id,b);
        auto& live=w.basins_.at("B");
        Opening o;o.id="B:mouth";o.source="B";o.kind=OpeningKind::Overflow;
        o.terrain_revision=7;o.sill_m=.4;o.throat={.20,.70,0};o.exit={.30,.70,0};
        o.outward={1,0,0};o.area_m2=.04;o.weir_width_m=.5;o.wet_connection_certified=true;
        std::vector<std::array<double,3>> path;
        for(int i=0;i<=14;++i)path.push_back({.30+.05*i,.70,0});
        w.g21_set_published_particle_direction(o,path);
        w.core_.add_opening(o);live.outlets.push_back(o.id);w.spill_outlet_paths_[o.id]=path;
        const auto old=Core::preview_birth(o,1,1.,7);
        assert(w.g21_birth_overlaps_wet(live,old,1.));
        w.r14_uncrossed_invalid_.insert(o.id);w.core_.close_opening(o.id,"INTERNAL_REABSORPTION");
        std::size_t probes=0;
        const auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            ++probes;
            if(rev!=7||(unknown&&p.x>.48))return std::nullopt;
            double d=std::min({p.y+.1,2.-p.y,.6-std::abs(p.z)});
            if(blocked)d=std::min(d,std::abs(p.x-.52)-.045);
            return d;
        };
        w.g21_refresh_adaptive_emission(7,sdf);
        const auto& now=w.core_.opening(o.id);
        if(blocked||unknown){
            assert(now.state==OutletState::Sealed&&w.r14_mouth_invalid(o.id));
            const auto before=probes;
            for(int i=1;i<20;++i){++w.tick_;w.g21_refresh_adaptive_emission(7,sdf);}
            assert(probes==before&&w.core_.parcels().empty());
        }else{
            assert(now.state==OutletState::Ready&&!w.r14_mouth_invalid(o.id));
            assert(now.geometry.sill_m==o.sill_m&&now.geometry.id==o.id&&
                now.geometry.emission_witness.adaptive&&
                now.geometry.emission_witness.version!=old.emission_witness.version);
            assert((now.geometry.exit-o.exit).norm()<=1.25);
            const auto p=Core::preview_birth(now.geometry,1,1.,7);
            assert(!w.g21_birth_overlaps_wet(live,p,1.)&&
                p.energy_head_m<=1.+1e-9&&old.emission_witness.throat.x==o.throat.x);
            Litres emitted=0;
            for(int i=0;i<30;++i){
                const auto r=w.motion_.step(.05,7,sdf,[&](const Parcel& q){
                    return !w.g21_birth_overlaps_wet(live,q,w.core_.reservoir("B").head());
                });
                emitted+=r.emission.emitted_litres;
                assert(w.core_.audit("hydro:water").exact());
            }
            assert(emitted>1);
            for(const auto& q:w.core_.parcels()){
                assert(q.emission_witness.version==now.geometry.emission_witness.version);
                assert(q.energy_head_m<=1.+1e-9);
            }
            std::cout<<"G21_R7_ADAPTIVE_EMISSION_PASS emitted="<<emitted
                <<" old_exit="<<o.exit.x<<" new_exit="<<now.geometry.exit.x
                <<" sill="<<now.geometry.sill_m<<" ledger=1\n";
        }
        assert(w.core_.audit("hydro:water").exact());
        std::cout<<"G21_R7_ADAPTIVE_CONTROL_PASS solid="<<blocked<<" unknown="<<unknown
            <<" probes="<<probes<<" ledger=1\n";
    }
};
}
int main(){std::cout<<std::unitbuf;G21RuntimeFixture::admission_control();G21RuntimeFixture::inclined_low_head();G21RuntimeFixture::run(false,false);G21RuntimeFixture::run(true,false);
    G21RuntimeFixture::run(false,true);
    for(int mode=0;mode<7;++mode)G21RuntimeFixture::birth_recovery(mode);
    return 0;}
