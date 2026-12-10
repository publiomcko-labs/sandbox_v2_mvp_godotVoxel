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
static bool in_surface(Vec3 p,const std::vector<std::array<double,2>>& cells,double s){
    for(const auto& c:cells)
        if(std::abs(p.x-c[0])<=s*.5+.0001&&std::abs(p.z-c[1])<=s*.5+.0001)return true;
    return false;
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
    Opening old;old.id="diagnostic";old.source="B";old.kind=OpeningKind::Overflow;
    old.terrain_revision=37;old.sill_m=sill;old.throat=v(old_throat);old.exit=v(old_exit);
    old.outward=normalized_or(old.exit-old.throat);old.area_m2=area;old.weir_width_m=width;old.wet_connection_certified=true;
    old.target_parcel_litres=1;
    auto wet_proxy=[&](Vec3 p){return p.y<=head&&p.y>sill&&in_surface(p,surface,spacing)&&!in_surface(p,peer_surface,peer_spacing);};
    const auto initial=core.probe_minimum_birth(old,37,sdf);
    std::cout<<"R9E_OLD_BODY state="<<static_cast<int>(initial)<<" throat_surface="<<wet_proxy(old.throat)<<" head="<<head<<" sill="<<sill<<"\n";
    RevisionCache cache(37);cache.next_frame(100000);
    int floor_matches=0,checked=0;double maxerr=0;
    for(int j=corner-10;j<=corner+10;++j){
        const auto p=v(route[static_cast<std::size_t>(j)]);
        const auto f=g20_column_floor(p,37,sdf,cache);
        if(!f){std::cout<<"R9E_FLOOR_UNKNOWN index="<<j<<"\n";continue;}
        ++checked;const double err=std::abs(*f-beds[static_cast<std::size_t>(j)]);
        maxerr=std::max(maxerr,err);if(err<=.003)++floor_matches;
        std::cout<<"R9E_FLOOR index="<<j<<" measured="<<*f<<" expected="<<beds[static_cast<std::size_t>(j)]<<" error="<<err<<"\n";
    }
    std::cout<<"R9E_FLOOR_MATCH "<<floor_matches<<"/21 checked="<<checked<<" max_error="<<maxerr<<"\n";
    // Search bounded path-local chords, never an unproved shortcut. A positive
    // Core body witness is isolated geometry, not proof of historical ownership.
    std::size_t tried=0,free=0,unknown=0,wet_free=0,outside_proxy=0,straight_free=0,turn_free=0;
    std::optional<Opening> control;
    auto probe=[&](Opening o,int a,int b,double chord_error){
        ++tried;
        const auto state=core.probe_minimum_birth(o,37,sdf);
        if(state==GeometryState::Unknown){++unknown;return;}
        if(state!=GeometryState::Free)return;
        ++free;
        const auto p=Core::preview_birth(o,1,head,37);
        if(p.position_m.y>head+1e-9||p.energy_head_m>head+1e-9)return;
        const Vec3 dir=normalized_or(Vec3{o.outward.x,0,o.outward.z});
        const Vec3 upstream=o.throat-dir*.025;
        const double inset=(o.throat-upstream).norm();
        const bool wet=wet_proxy(o.throat)&&wet_proxy(upstream)&&
            known_clear(upstream,.01+inset*.5,37,sdf)==GeometryState::Free&&
            known_clear(o.throat,.01+inset*.5,37,sdf)==GeometryState::Free;
        if(wet)++wet_free;
        const bool exterior=!in_surface(p.position_m,surface,spacing)&&
            !in_surface(p.position_m,peer_surface,peer_spacing);
        if(wet&&exterior){
            ++outside_proxy;
            if(std::abs(dir.z)<.1)++straight_free;else ++turn_free;
            if(!control)control=o;
        }
        if(free<=200||(wet&&exterior)){
            std::cout<<"R9E_BODY_FREE i="<<a<<" j="<<b<<" chord_error="<<chord_error
                     <<" throat="<<o.throat.x<<","<<o.throat.y<<","<<o.throat.z
                     <<" exit="<<o.exit.x<<","<<o.exit.y<<","<<o.exit.z
                     <<" birth="<<p.position_m.x<<","<<p.position_m.y<<","<<p.position_m.z
                     <<" wet_surface_proxy="<<wet<<" outside_surface_proxy="<<exterior<<"\n";
        }
    };
    for(int i=corner-40;i<=corner+15;++i){
        Vec3 a=v(route[static_cast<std::size_t>(i)]);a.y=0;
        for(int j=i+3;j<=std::min(i+16,static_cast<int>(route.size())-1);++j){
            Vec3 z=v(route[static_cast<std::size_t>(j)]);z.y=0;
            const Vec3 delta=z-a;const double reach=delta.norm();
            if(reach<.074||reach>.401)continue;
            const Vec3 dir=delta*(1./reach);
            double error=0;
            for(int k=i+1;k<j;++k){
                Vec3 q=v(route[static_cast<std::size_t>(k)]);q.y=0;
                const double along=std::clamp(dot(q-a,dir),0.,reach);
                error=std::max(error,(q-a-dir*along).norm());
            }
            if(error>.0251)continue;
            for(double y:{head-.005,head-.015,head-.035,head-.06,head-.10,sill+.035}){
                if(y<=sill+.025||y>=head)continue;
                for(double drop:{0.,.025,.05,.075,.10,.15,.20,.25,.30}){
                    if(y-drop<sill-.30)continue;
                    Opening o=old;o.throat={a.x,y,a.z};o.exit={z.x,y-drop,z.z};
                    if((o.exit-o.throat).norm()>.50)continue;
                    o.outward=normalized_or(o.exit-o.throat);
                    probe(o,i,j,error);
                }
            }
        }
    }
    std::cout<<"R9E_SEARCH tried="<<tried<<" free="<<free<<" unknown="<<unknown
             <<" wet_proxy_free="<<wet_free<<" exterior_proxy_free="<<outside_proxy
             <<" straight="<<straight_free<<" turn="<<turn_free<<"\n";
    if(control){
        auto solid=[](Vec3,std::uint64_t)->std::optional<double>{return -1.;};
        auto missing=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
        const bool solid_ok=core.probe_minimum_birth(*control,37,solid)==GeometryState::Solid;
        const bool unknown_ok=core.probe_minimum_birth(*control,37,missing)==GeometryState::Unknown;
        const bool stale_ok=core.probe_minimum_birth(*control,38,sdf)==GeometryState::Unknown;
        std::cout<<"R9E_CONTROLS solid="<<solid_ok<<" unknown="<<unknown_ok<<" stale="<<stale_ok<<"\n";
        if(!solid_ok||!unknown_ok||!stale_ok)return 6;
    }
    std::cout<<"R9E_DIAGNOSTIC_COMPLETE geometry_only=1 historical_3d_ownership=UNPROVEN visible_cave_identity=UNPROVEN\n";
    return floor_matches==21&&tried>0?0:5;
}
