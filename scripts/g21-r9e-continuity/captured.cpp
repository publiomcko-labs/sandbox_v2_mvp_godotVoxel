#include "fluids/rpl2_basins.hpp"
#include <array>
#include <vector>
// Captured fixture constants must not pollute the Core template namespace.
namespace r9e_input {
#include "real_input.hpp"
}
#include <iostream>
#include <fstream>
#include <iomanip>
#include <map>
#include <tuple>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;
static Vec3 v(const std::array<double,3>& a){return {a[0],a[1],a[2]};}
namespace sandbox::rpl {
struct G21RuntimeFixture {
    static bool wet(const Basin& b,Vec3 p,double h){return bool(ReservoirSystem::g21_section_band(b,p,h));}
    static bool overlaps(const Basin& b,const Parcel& p,double h){return ReservoirSystem::g21_birth_overlaps_wet(b,p,h);}
    static bool inside(const Basin& b,Vec3 p){return ReservoirSystem::inside_connected(b,p,.8);}


    template<class Sampler>
    static bool scheduler_controls(const Basin& basin,const Reservoir& owner,Opening old,Sampler&& sdf){
        using namespace r9e_input;
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},512);
        w.core_.add_reservoir(owner);w.basins_.emplace(basin.id,basin);
        auto& b=w.basins_.at(basin.id);
        // Two equivalent sealed controls, not a physical double outlet:
        // exercise only the scheduler, without emitting any water.
        const Id first=old.id,second=old.id+":second";
        for(const auto& id:{first,second}){
            old.id=id;
            w.g21_set_published_particle_direction(old,route);
            w.core_.add_opening(old);b.outlets.push_back(id);
            w.spill_outlet_paths_[id]=route;w.core_.close_opening(id,"CORE_BIRTH_SOLID");
        }
        auto missing=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
        for(int k=0;k<8;++k){++w.tick_;w.g21_refresh_adaptive_emission(37,missing);}
        if(!w.g21_adaptive_retry_.contains(first)||!w.g21_adaptive_retry_.contains(second))return false;
        const auto cursor_a=w.g21_adaptive_retry_.at(first).upstream_cursor;
        const auto cursor_b=w.g21_adaptive_retry_.at(second).upstream_cursor;
        std::cout<<"R9E4_FAIRNESS first="<<cursor_a<<" second="<<cursor_b<<"\n";
        if(cursor_a==0||cursor_b==0||!w.g21_adaptive_retry_.at(first).upstream_pending||
           !w.g21_adaptive_retry_.at(second).upstream_pending)return false;
        ++w.tick_;w.g21_refresh_adaptive_emission(38,sdf);
        w.dirty_basins_.insert(b.id);
        ++w.tick_;w.g21_refresh_adaptive_emission(37,sdf);
        w.dirty_basins_.erase(b.id);
        if(w.g21_adaptive_retry_.at(first).upstream_cursor!=cursor_a||
           w.g21_adaptive_retry_.at(second).upstream_cursor!=cursor_b)return false;
        int turns=0;
        for(;turns<2200;++turns){
            ++w.tick_;w.g21_refresh_adaptive_emission(37,sdf);
            if(w.core_.opening(first).state==OutletState::Ready&&
               w.core_.opening(second).state==OutletState::Ready)break;
        }
        const bool ready=w.core_.opening(first).state==OutletState::Ready&&w.core_.opening(second).state==OutletState::Ready;
        std::cout<<"R9E4_UNKNOWN_RESUME both_ready="<<ready<<" turns="<<turns
                 <<" ledger="<<w.core_.audit("hydro:water").exact()<<"\n";
        return ready&&w.core_.parcels().empty()&&w.core_.reservoir(owner.id).litres==owner.litres&&
            w.core_.audit("hydro:water").exact();
    }

    template<class Sampler>
    static bool peer_veto(const Basin& basin,const Reservoir& owner,Opening old,Sampler&& sdf){
        using namespace r9e_input;
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},512);
        w.core_.add_reservoir(owner);w.basins_.emplace(basin.id,basin);
        auto& b=w.basins_.at(basin.id);
        w.g21_set_published_particle_direction(old,route);
        // A deliberately conflicting local reservation is an adversarial
        // guard fixture, not a valid coexisting pair or a formed reservoir.
        Basin peer;peer.id="peer";peer.anchor={121.2,0,48.75};peer.spacing_m=.375;
        peer.revision=37;peer.bottom_m=head-1.;peer.g20.initialized=true;
        peer.geometry.bottom_m=peer.bottom_m;peer.geometry.top_m=head+.2;
        peer.geometry.capacity={{peer.bottom_m,0},{head+.2,1000}};
        sandbox::fluids::DomainFootprint layer;layer.head=head+.2;
        for(int x=-2;x<=2;++x)for(int z=-2;z<=2;++z){
            layer.centers_xz.emplace_back(peer.anchor.x+x*peer.spacing_m,peer.anchor.z+z*peer.spacing_m);
        }
        peer.geometry.slices.push_back(layer);index_certified_basin(peer);
        Reservoir other;other.id=peer.id;other.material="hydro:water";other.terrain_revision=37;
        other.capacity=Capacity({{peer.bottom_m,0},{head+.2,1000}});other.litres=1000;
        w.core_.add_reservoir(other);w.basins_.emplace(peer.id,peer);
        w.g21_update_owner_index(peer.id);
        // Hold the exact previously witnessed chord constant; the actual
        // upstream predicate must reject all its variants with this peer.
        ReservoirSystem::G21AdaptiveRetry work;
        work.upstream_initialized=true;work.upstream_pending=true;
        work.upstream_pairs.emplace_back(352,368);
        Opening repaired=old;
        const auto proof=w.g21_try_upstream_pose(b,old,route,37,sdf,repaired,work);
        std::cout<<"R9E4_PEER_VETO proof="<<static_cast<int>(proof)<<" pending="<<work.upstream_pending
                 <<" cursor="<<work.upstream_cursor<<" ledger="<<w.core_.audit("hydro:water").exact()<<"\n";
        return proof!=GeometryState::Free&&!work.upstream_pending&&w.core_.parcels().empty()&&
               w.core_.reservoir(owner.id).litres==owner.litres&&w.core_.audit("hydro:water").exact();
    }

    template<class Sampler>
    static bool exercise(const Basin& basin,const Reservoir& owner,Opening old,Sampler&& sdf,int mode){
        using namespace r9e_input;
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},512);
        w.core_.add_reservoir(owner);
        w.basins_.emplace(basin.id,basin);
        auto& b=w.basins_.at(basin.id);
        // Captured lattice is complete in the local window only, not a
        // global certificate. No owner formation or survey is attempted.
        w.g21_set_published_particle_direction(old,route);
        if(!old.particle_route_certified)return false;
        w.core_.add_opening(old);b.outlets.push_back(old.id);w.spill_outlet_paths_[old.id]=route;
        w.core_.close_opening(old.id,"CORE_BIRTH_SOLID");
        const auto initial=owner.litres;
        auto terrain=[&](Vec3 at,std::uint64_t rev)->std::optional<double>{
            if(mode==1)return -1.;
            if(mode==2)return std::nullopt;
            return sdf(at,rev);
        };
        std::size_t turns=0,last_cursor=0;bool progressed=false,done=false;
        for(;turns<5000;++turns){
            ++w.tick_;w.g21_refresh_adaptive_emission(37,terrain);
            if(w.core_.reservoir(owner.id).litres!=initial||!w.core_.parcels().empty()||
               !w.core_.audit("hydro:water").exact())return false;
            const auto it=w.g21_adaptive_retry_.find(old.id);
            if(it==w.g21_adaptive_retry_.end())return false;
            const auto& stamp=it->second;
            if(stamp.upstream_cursor>last_cursor){progressed|=last_cursor>0;last_cursor=stamp.upstream_cursor;}
            if(!stamp.upstream_pending){done=true;break;}
        }
        const auto now=w.core_.opening(old.id);
        const auto& stamp=w.g21_adaptive_retry_.at(old.id);
        std::cout<<"R9E3_CURSOR mode="<<mode<<" turns="<<turns<<" cursor="<<last_cursor
                 <<" pairs="<<stamp.upstream_pairs.size()<<" progressed="<<progressed
                 <<" pending="<<stamp.upstream_pending<<" unknown="<<stamp.unknown<<"\n";
        if(!done||!progressed||turns>=5000)return false;
        if(mode){
            if(now.state!=OutletState::Sealed||now.geometry.emission_witness.version!=old.emission_witness.version||
               (mode==2)!=stamp.unknown||stamp.upstream_cursor!=stamp.upstream_pairs.size()*54)return false;
            if(mode==1){
                const auto before=stamp.upstream_cursor;
                for(int k=0;k<40;++k){++w.tick_;w.g21_refresh_adaptive_emission(37,terrain);}
                if(w.g21_adaptive_retry_.at(old.id).upstream_cursor!=before||
                   w.g21_adaptive_retry_.at(old.id).upstream_pending)return false;
            }
            return w.core_.audit("hydro:water").exact();
        }
        const auto& pose=now.geometry;
        if(now.state!=OutletState::Ready||!pose.emission_witness.adaptive||
           pose.emission_witness.version==old.emission_witness.version||
           pose.sill_m!=old.sill_m||pose.area_m2!=old.area_m2||pose.weir_width_m!=old.weir_width_m||
           pose.target_parcel_litres!=1||!pose.downstream_owner.empty()||
           !wet(b,pose.throat,head)||w.core_.probe_minimum_birth(pose,37,terrain)!=GeometryState::Free)return false;
        const auto birth=Core::preview_birth(pose,1,head,37);
        if(overlaps(b,birth,head)||inside(b,birth.position_m)||birth.energy_head_m>head+1e-9)return false;
        bool moved=false;double furthest=0;
        for(int k=0;k<100;++k){
            w.motion_.step(.05,37,terrain,[&](const Parcel& p){
                const double live_head=w.core_.reservoir(owner.id).head();
                return p.position_m.y<=live_head+1e-9&&!overlaps(b,p,live_head);
            });
            if(!w.core_.audit("hydro:water").exact())return false;
            for(const auto& p:w.core_.parcels())if(p.source_opening==old.id){
                if(p.energy_head_m>head+1e-9)return false;
                furthest=std::max(furthest,(p.position_m-birth.position_m).norm());
                if(furthest>.025&&!inside(b,p.position_m))moved=true;
            }
            if(moved&&w.core_.opening(old.id).emitted_litres>1)break;
        }
        const auto emitted=w.core_.opening(old.id).emitted_litres;
        const auto final=w.core_.reservoir(owner.id).litres;
        std::cout<<"R9E3_LIVE_DEBIT initial="<<initial<<" final="<<final<<" emitted="<<emitted
                 <<" local_motion="<<furthest<<" moved="<<moved<<" ledger="<<w.core_.audit("hydro:water").exact()
                 <<" throat="<<pose.throat.x<<","<<pose.throat.y<<","<<pose.throat.z
                 <<" exit="<<pose.exit.x<<","<<pose.exit.y<<","<<pose.exit.z<<"\n";
        return emitted>1&&final==initial-emitted&&moved&&w.core_.audit("hydro:water").exact();
    }
};
}
int main(int argc,char** argv){
    using namespace r9e_input;
    if(argc!=2)return 2;
    std::cout<<std::setprecision(12)<<std::unitbuf;
    std::map<std::tuple<int,int,int>,double> grid;
    std::ifstream in(argv[1]);int grid_x,grid_y,grid_z;double value;
    while(in>>grid_x>>grid_y>>grid_z>>value)grid[{grid_x,grid_y,grid_z}]=value;
    if(grid.empty())return 3;
    auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=37)return std::nullopt;
        const int a=static_cast<int>(std::floor(p.x)),b=static_cast<int>(std::floor(p.y)),c=static_cast<int>(std::floor(p.z));
        double d[2][2][2];
        for(int i=0;i<2;++i)for(int j=0;j<2;++j)for(int k=0;k<2;++k){
            const auto it=grid.find({a+i,b+j,c+k});if(it==grid.end())return std::nullopt;d[i][j][k]=it->second;
        }
        auto lerp=[](double u,double w,double t){return u+(w-u)*t;};
        const double fx=p.x-a,fy=p.y-b,fz=p.z-c;
        return lerp(lerp(lerp(d[0][0][0],d[1][0][0],fx),lerp(d[0][1][0],d[1][1][0],fx),fy),
                    lerp(lerp(d[0][0][1],d[1][0][1],fx),lerp(d[0][1][1],d[1][1][1],fx),fy),fz);
    };
    Core core;core.add_material({"hydro:water",1000,1});
    Reservoir owner;owner.id="B";owner.material="hydro:water";owner.terrain_revision=37;
    owner.capacity=Capacity({{bottom,0},{head,mass},{top,cap}});owner.litres=mass;core.add_reservoir(owner);
    // Only local installed cells are reconstructed; the synthetic capacity
    // anchors satisfy the read-only certified predicate and reproduce head.
    Basin basin;basin.id="B";basin.anchor=v(anchor);basin.spacing_m=spacing;
    basin.revision=37;basin.g20.initialized=true;basin.g21_full_storage_reserved=true;
    basin.geometry.bottom_m=bottom;basin.geometry.top_m=top;basin.geometry.physical_sill=true;
    basin.geometry.spill_head_m=sill;basin.geometry.capacity.resize(2);
    for(double hi:band_tops){sandbox::fluids::DomainFootprint layer;layer.head=hi;basin.geometry.slices.push_back(layer);}
    for(const auto& q:owner_cells)basin.connected_index.insert({q[0],q[1],q[2]});
    RevisionCache cache(37);cache.next_frame(100000);
    int matches=0;
    for(int j=372;j<=392;++j){
        const auto k=static_cast<std::size_t>(j);
        const auto f=g20_column_floor(v(route[k]),37,sdf,cache);
        if(f&&std::abs(*f-beds[k])<=.003)++matches;
    }
    std::cout<<"R9E_LIVE_FLOOR_MATCH "<<matches<<"/21\n";
    if(matches!=21)return 5;
    Opening old;old.id="diagnostic";old.source="B";old.kind=OpeningKind::Overflow;
    old.terrain_revision=37;old.sill_m=sill;old.throat=v(old_throat);old.exit=v(old_exit);
    old.outward=normalized_or(old.exit-old.throat);old.area_m2=area;old.weir_width_m=width;
    old.wet_connection_certified=true;old.target_parcel_litres=1;
    const bool old_wet=G21RuntimeFixture::wet(basin,old.throat,head);
    const auto old_body=core.probe_minimum_birth(old,37,sdf);
    std::cout<<"R9E_LIVE_OLD wet="<<old_wet<<" body="<<static_cast<int>(old_body)<<"\n";
    if(old_wet||old_body!=GeometryState::Solid)return 6;
    // Test the preselected local witness (not a live search or emission).
    Opening o=old;o.throat=v(route[352]);o.exit=v(route[368]);
    o.throat.y=o.exit.y=head-.005;o.outward=normalized_or(o.exit-o.throat);
    o.emission_witness.adaptive=true;
    const auto upstream=o.throat-o.outward*.025;
    const bool wet=G21RuntimeFixture::wet(basin,o.throat,head)&&G21RuntimeFixture::wet(basin,upstream,head);
    const bool inset=known_clear(upstream,.0225,37,sdf)==GeometryState::Free&&known_clear(o.throat,.0225,37,sdf)==GeometryState::Free;
    const auto geometry=core.probe_minimum_birth(o,37,sdf);
    const auto p=Core::preview_birth(o,1,head,37);
    const bool overlap=G21RuntimeFixture::overlaps(basin,p,head);
    const bool inside=G21RuntimeFixture::inside(basin,p.position_m);
    const bool energy=p.position_m.y<=head+1e-9&&p.energy_head_m<=head+1e-9;
    double deviation=0;
    const auto d=o.exit-o.throat;const double length=d.norm();
    for(std::size_t k=353;k<368;++k){auto q=v(route[k]);q.y=o.throat.y;deviation=std::max(deviation,(q-o.throat-o.outward*std::clamp(dot(q-o.throat,o.outward),0.,length)).norm());}
    std::cout<<"R9E_LIVE_CANDIDATE wet="<<wet<<" inset="<<inset<<" body="<<static_cast<int>(geometry)<<" overlap="<<overlap<<" inside="<<inside<<" energy="<<energy<<" length="<<length<<" deviation="<<deviation<<" throat="<<o.throat.x<<","<<o.throat.y<<","<<o.throat.z<<" exit="<<o.exit.x<<","<<o.exit.y<<","<<o.exit.z<<" birth="<<p.position_m.x<<","<<p.position_m.y<<","<<p.position_m.z<<"\n";
    if(!wet||!inset||geometry!=GeometryState::Free||overlap||inside||!energy||length>.401||deviation>.0251)return 7;
    auto solid=[](Vec3,std::uint64_t)->std::optional<double>{return -1.;};
    auto missing=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
    const bool solid_ok=core.probe_minimum_birth(o,37,solid)==GeometryState::Solid;
    const bool unknown_ok=core.probe_minimum_birth(o,37,missing)==GeometryState::Unknown;
    const bool stale_ok=core.probe_minimum_birth(o,38,sdf)==GeometryState::Unknown;
    std::cout<<"R9E_LIVE_CONTROLS solid="<<solid_ok<<" unknown="<<unknown_ok<<" stale="<<stale_ok<<"\n";
    if(!solid_ok||!unknown_ok||!stale_ok)return 8;
    std::cout<<"R9E_LOCAL_WITNESS_PASS no_debit=1 no_traversal=1 no_full_domain=1 cave_identity=UNPROVEN\n";
    for(int mode=0;mode<3;++mode)if(!G21RuntimeFixture::exercise(basin,owner,old,sdf,mode))return 9+mode;
    if(!G21RuntimeFixture::scheduler_controls(basin,owner,old,sdf))return 12;
    if(!G21RuntimeFixture::peer_veto(basin,owner,old,sdf))return 13;
    std::cout<<"R9E4_LOCAL_CONTROLS_PASS\n";
    std::cout<<"R9E3_CAPTURED_PATH_RECOVERY_PASS local_debit=1 local_motion=1 full_traversal=UNPROVEN cave_identity=UNPROVEN\n";
    return 0;
}
