#include "fluids/rpl2_basins.hpp"
#include "real_input.hpp"
#include <iostream>
#include <fstream>
#include <iomanip>
#include <deque>
#include <map>
#include <tuple>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;
static Vec3 v(const std::array<double,3>& a){return {a[0],a[1],a[2]};}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    std::cout<<std::setprecision(12)<<std::unitbuf;
    std::map<std::tuple<int,int,int>,double> grid;
    std::ifstream in(argv[1]);int x,y,z;double value;
    while(in>>x>>y>>z>>value)grid[{x,y,z}]=value;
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
    // Capacity anchors are only a scaffold for the isolated birth predicate.
    // No historical owner geometry/indices, emission, or debits are supplied.
    Core core;core.add_material({"hydro:water",1000,1});
    Reservoir owner;owner.id="B";owner.material="hydro:water";owner.terrain_revision=37;
    owner.capacity=Capacity({{B_bottom,0},{B_head,B_mass},{B_top,B_cap}});owner.litres=B_mass;
    core.add_reservoir(owner);
    std::size_t good_suffix=0;
    for(std::size_t i=0;i<routes.size();++i){
        const auto& r=routes[i];RevisionCache cache(37);cache.next_frame(100000);
        std::size_t checked=0,match=0,suffix=0;double maxerr=0;
        for(std::size_t j=0;j<r.path.size();++j){
            const auto p=v(r.path[j]);const auto f=g20_column_floor(p,37,sdf,cache);
            const auto d=sdf(p,37);
            if(!f||!d||*d<=g20_cut_margin){std::cout<<"R9_FLOOR_UNPROVED route="<<i<<" point="<<j<<"\n";continue;}
            ++checked;const auto error=std::abs(*f-r.beds[j]);maxerr=std::max(maxerr,error);
            if(error<=.003){++match;if(j+10>=r.path.size())++suffix;}
            std::cout<<"R9_FLOOR route="<<i<<" point="<<j<<" xyz="<<p.x<<","<<p.y<<","<<p.z<<" floor="<<*f<<" historical="<<r.beds[j]<<" error="<<error<<"\n";
        }
        if(suffix==10)++good_suffix;
        std::cout<<"R9_WITNESS route="<<i<<" checked="<<checked<<" matched="<<match<<" suffix="<<suffix<<" max_error="<<maxerr<<"\n";
        Opening o;o.id="diagnostic";o.source="B";o.kind=OpeningKind::Overflow;
        o.terrain_revision=37;o.sill_m=r.sill;o.throat=v(r.throat);o.exit=v(r.exit);
        o.outward=normalized_or(o.exit-o.throat);o.area_m2=r.area;o.weir_width_m=r.width;o.wet_connection_certified=true;
        for(double height:{r.exit[1],B_head-.015,B_head-.05,B_head-.10}){
            if(height<=r.sill+.025)continue;
            o.throat.y=o.exit.y=height;
            const auto result=core.probe_minimum_birth(o,37,sdf);
            std::cout<<"R9_ISOLATED_BODY route="<<i<<" y="<<height<<" state="<<static_cast<int>(result)<<" head="<<B_head<<" sill="<<r.sill<<"\n";
        }
    }
    // Diagnostic sublevel graph on B lattice; no logical owners. All
    // edge samples must be known free. Never claim production C(h).
    constexpr double dx=.375,dy=.05;
    const double x0=B_anchor[0]-9.,z0=B_anchor[2]-10.5,y0=B_anchor[1]-1.;
    constexpr int nx=83,nz=65,ny=91;
    const std::size_t n=static_cast<std::size_t>(nx)*ny*nz;
    auto index=[](int a,int b,int c){return (static_cast<std::size_t>(a)*ny+static_cast<std::size_t>(b))*nz+static_cast<std::size_t>(c);};
    auto position=[&](int a,int b,int c){return Vec3{x0+a*dx,y0+b*dy,z0+c*dx};};
    std::vector<unsigned char> states(n,0);std::size_t missing=0;
    for(int a=0;a<nx;++a)for(int b=0;b<ny;++b)for(int c=0;c<nz;++c){
        const auto d=sdf(position(a,b,c),37);states[index(a,b,c)]=static_cast<unsigned char>(!d?2:(*d>g20_cut_margin?1:0));
        missing+=!d?1U:0U;
    }
    std::cout<<"R9_GRID nodes="<<n<<" unknown="<<missing<<"\n";
    constexpr int ax=24,az=28;
    int ay=20;while(ay<ny&&states[index(ax,ay,az)]!=1)++ay;
    if(ay==ny){std::cout<<"R9_ROOT_UNPROVED\n";return 4;}
    std::vector<unsigned char> previous(n,0);
    const std::array<std::array<int,3>,6> dirs={{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}};
    for(double head:{B_sill-.05,B_sill+.025,B_head,B_top}){
        std::vector<unsigned char> seen(n,0);std::deque<std::array<int,3>> q;
        if(position(ax,ay,az).y<=head){seen[index(ax,ay,az)]=1;q.push_back({ax,ay,az});}
        std::size_t count=0,boundary=0,unknown_edges=0,added=0,lower=0;
        std::vector<std::size_t> bands(ny,0),new_bands(ny,0);
        std::array<std::size_t,2> near{},new_near{};
        for(;!q.empty();){
            const auto p=q.front();q.pop_front();const auto a=p[0],b=p[1],c=p[2];const auto at=position(a,b,c);const auto idx=index(a,b,c);
            ++count;++bands[static_cast<std::size_t>(b)];
            if(!previous[idx]){++added;++new_bands[static_cast<std::size_t>(b)];if(at.y<B_sill-.05)++lower;}
            if(a==0||a==nx-1||b==0||b==ny-1||c==0||c==nz-1)++boundary;
            for(std::size_t i=0;i<routes.size();++i){
                const auto target=v(routes[i].path.back());
                if(std::hypot(at.x-target.x,at.z-target.z)<=1.5&&at.y<=routes[i].sill-.05){++near[i];if(!previous[idx])++new_near[i];}
            }
            for(const auto& d:dirs){
                const int u=a+d[0],w=b+d[1],t=c+d[2];
                if(u<0||u>=nx||w<0||w>=ny||t<0||t>=nz)continue;
                const auto end=position(u,w,t);if(end.y>head)continue;
                const auto j=index(u,w,t);if(seen[j])continue;
                if(states[j]==2){++unknown_edges;continue;}if(states[j]!=1)continue;
                bool free=true;
                for(double f:{.25,.5,.75}){
                    const auto s=sdf(at+(end-at)*f,37);
                    if(!s){++unknown_edges;free=false;break;}
                    if(*s<=g20_cut_margin){free=false;break;}
                }
                if(free){seen[j]=1;q.push_back({u,w,t});}
            }
        }
        std::cout<<"R9_SUBLEVEL head="<<head<<" nodes="<<count<<" added="<<added<<" added_below_old_crest="<<lower<<" boundary="<<boundary<<" unknown_edges="<<unknown_edges<<" terminal0="<<near[0]<<" terminal1="<<near[1]<<" new_terminal0="<<new_near[0]<<" new_terminal1="<<new_near[1]<<"\n";
        for(int i=0;i<ny;++i)if(bands[static_cast<std::size_t>(i)])std::cout<<"R9_BAND head="<<head<<" y="<<position(0,i,0).y<<" nodes="<<bands[static_cast<std::size_t>(i)]<<" added="<<new_bands[static_cast<std::size_t>(i)]<<"\n";
        previous.swap(seen);
    }
    std::cout<<"R9_SPATIAL_FOCAL_DONE matched_suffixes="<<good_suffix<<" historical_ownership=NOT_AVAILABLE\n";
    return good_suffix==routes.size()?0:5;
}
