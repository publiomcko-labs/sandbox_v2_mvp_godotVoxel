#include "fluids/g21_wet_route.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;

template<class Sampler>
static G21WetState run(G21WetRoute& route,RevisionCache& cache,Sampler&& sdf,int turns=20000){
    for(int i=0;i<turns;++i){
        cache.next_frame(1800);
        const auto s=route.advance(7,sdf,cache);
        if(s!=G21WetState::Pending)return s;
    }
    return G21WetState::Pending;
}

int main(){
    const double a=-1.946237371,b=-1.937366803;
    assert(g21_near_equal_heads(a,b));
    assert(!g21_near_equal_heads(0,.015));
    assert(g21_near_equal_heads(0,.015,.02));
    assert(!g21_near_equal_heads(0,.025,.02));
    auto air=[](Vec3,std::uint64_t)->std::optional<double>{return 1.;};
    G21WetRoute route;RevisionCache cache(7);
    route.start({0,.1,0},{.5,.1,0},.2,7);
    assert(run(route,cache,air)==G21WetState::Connected);
    assert(route.section_radius>0&&route.passage_upper<.2);
    // A shallow horizontal segment is wholly below the ceiling; depth
    // still bounds section, but cannot force millimetre terrain steps.
    cache=RevisionCache(7);
    route.start({0,.198,0},{.5,.198,0},.2,7);
    assert(run(route,cache,air)==G21WetState::Connected);
    assert(route.probes<=22&&route.section_radius>0&&route.section_radius<=.0002+1e-10);
    std::cout<<"G21_WET_SHALLOW_LINEAR_PASS probes="<<route.probes<<" section="<<route.section_radius<<"\n";
    // A vertical obstacle blocks the direct line; there is a submerged
    // route beneath it. A real 3D path must not require equal Y or XZ.
    auto under=[](Vec3 p,std::uint64_t)->std::optional<double>{
        const double box=std::min({p.x+.15,.65-p.x,p.y+.25,.4-p.y,.18-std::abs(p.z)});
        const double around=std::max(std::abs(p.x-.25)-.045,-p.y-.01);
        return std::min(box,around);
    };
    cache=RevisionCache(7);
    route.start({0,.125,0},{.5,.125,0},.21,7);
    assert(run(route,cache,under)==G21WetState::Connected);
    assert(route.witness.size()>2&&route.section_radius>0);
    assert(std::any_of(route.witness.begin(),route.witness.end(),[](Vec3 p){return p.y<-.01;}));
    std::cout<<"G21_WET_CURVED_3D_PASS probes="<<route.probes<<"\n";
    // A known parent-chain witness can be reused rather than flooding.
    cache=RevisionCache(7);
    route.start({0,.125,0},{.5,.125,0},.21,7,{{0,-.125,0},{.5,-.125,0}});
    assert(run(route,cache,under)==G21WetState::Connected&&route.witness.size()==4);
    // Equal heads cannot make a dry crest wet, even with epsilon=2cm.
    auto crest=[](Vec3 p,std::uint64_t)->std::optional<double>{
        return std::min({p.x+.15,.65-p.x,p.y+.08,.4-p.y,.15-std::abs(p.z),
            std::max(std::abs(p.x-.25)-.02,p.y-.215)});
    };
    cache=RevisionCache(7);
    route.start({0,.1,0},{.5,.1,0},.20,7);
    assert(run(route,cache,crest)==G21WetState::Frontier);
    assert(route.witness.empty());
    // Thin wall with positive SDF on either side; adaptive probes cannot
    // leap across it. Finite exploration is not a separation certificate.
    auto wall=[](Vec3 p,std::uint64_t)->std::optional<double>{
        return std::min({p.x+.15,.65-p.x,p.y+.08,.4-p.y,.15-std::abs(p.z),
            std::abs(p.x-.251)-.002});
    };
    cache=RevisionCache(7);
    route.start({0,.1,0},{.5,.1,0},.2,7);
    assert(run(route,cache,wall)==G21WetState::Frontier&&route.witness.empty());
    // UNKNOWN and tiny budgets retain the edge cursor, not a fake wall.
    bool available=false;
    auto unknown=[&](Vec3 p,std::uint64_t)->std::optional<double>{
        if(!available&&p.x>.2)return std::nullopt;
        return 1.;
    };
    cache=RevisionCache(7);
    route.start({0,.1,0},{.5,.1,0},.2,7);
    assert(run(route,cache,unknown)==G21WetState::Unknown);
    const double cursor=route.segment.travelled;
    assert(cursor>.2&&route.witness.empty());
    available=true;
    cache.next_frame(1);
    assert(route.advance(7,unknown,cache)==G21WetState::Pending);
    assert(route.segment.travelled>=cursor);
    assert(run(route,cache,unknown)==G21WetState::Connected);
    cache.next_frame();
    assert(route.advance(8,unknown,cache)==G21WetState::Stale);
    std::cout<<"G21_WET_ROUTE_DISCRIMINANTS_PASS\n";
}
