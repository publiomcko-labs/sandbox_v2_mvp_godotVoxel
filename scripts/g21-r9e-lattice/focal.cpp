#include "fluids/rpl2_basins.hpp"
#include "real_input.hpp"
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
};
}
int main(int argc,char** argv){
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
    return 0;
}
