#include "fluids/g20_cut_geometry.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;
static auto bowl(double rim){
    return [rim](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        const double r=std::hypot(p.x,p.z);
        const double floor=r<0.9?0.0:r<1.8?rim:-0.35;
        return p.y-floor;
    };
}
template<class S>
static CutVerdict completed(G20Geometry& g,S sdf,RevisionCache& cache){
    for(int i=0;i<1800;++i){
        cache.next_frame(1800);
        auto v=g.advance(7,sdf,cache);
        if(v==CutVerdict::Closed||v==CutVerdict::PhysicalOpen)return v;
    }
    std::cerr<<"G20 pending cut="<<g.search.target_cm
        <<" nodes="<<g.trial.visited.size()<<" frontier="<<g.trial.frontier.size()
        <<" radius="<<g.trial.radius<<" queries="<<cache.queries()<<"\n";
    assert(false);return CutVerdict::CpuDebt;
}
int main(){
    G20Geometry shallow;RevisionCache cache(7);
    shallow.initialize({0,0,0},0,7);
    auto sdf=bowl(0.065);
    assert(completed(shallow,sdf,cache)==CutVerdict::PhysicalOpen);
    assert(shallow.search.target_cm==5 && shallow.retained.capacity.size()==1);
    assert(completed(shallow,sdf,cache)==CutVerdict::Closed);
    assert(shallow.retained.capacity.back().litres>0);
    const auto prefix=shallow.retained.capacity;
    while(!shallow.search.refined())completed(shallow,sdf,cache);
    assert(shallow.search.closed_cm==6 && shallow.search.open_cm==7);
    assert(shallow.opening && shallow.opening->proof.accepted);
    for(std::size_t i=0;i<prefix.size();++i){
        assert(prefix[i].head_m==shallow.retained.capacity[i].head_m);
        assert(prefix[i].litres==shallow.retained.capacity[i].litres);
    }
    std::cout<<"G20_2_SHALLOW_SDF_PASS bracket="<<shallow.search.closed_cm<<":"
        <<shallow.search.open_cm<<" litres="<<shallow.retained.capacity.back().litres
        <<" queries="<<cache.queries()<<"\n";
    G20Geometry tall;RevisionCache second(7);
    tall.initialize({0,0,0},0,7);
    auto high=bowl(1.35);
    for(int cm:{10,30,70}){
        assert(tall.search.target_cm==cm);
        assert(completed(tall,high,second)==CutVerdict::Closed);
    }
    assert(tall.expansions==2);
    const auto saved=tall.retained.capacity;
    second.next_frame(1);
    const auto paused=tall.advance(7,high,second);
    assert(paused!=CutVerdict::Closed && paused!=CutVerdict::PhysicalOpen);
    assert(tall.retained.capacity.back().litres==saved.back().litres);
    assert(completed(tall,high,second)==CutVerdict::PhysicalOpen);
    while(!tall.search.refined())completed(tall,high,second);
    assert(tall.search.open_cm-tall.search.closed_cm<=1);
    std::cout<<"G20_2_ASCENDING_SDF_PASS bracket="<<tall.search.closed_cm<<":"
        <<tall.search.open_cm<<" expansions="<<tall.expansions
        <<" queries="<<second.queries()<<" cache_hits="<<second.cache_hits()<<"\n";
    G20Geometry unknown;RevisionCache third(7);
    unknown.initialize({0,0,0},0,7);
    auto missing=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
    third.next_frame();assert(unknown.advance(7,missing,third)==CutVerdict::Unknown);
    assert(unknown.search.closed_cm==0 && unknown.search.open_cm==-1);
    assert(unknown.retained.capacity.size()==1);
    assert(completed(unknown,high,third)==CutVerdict::Closed);
    // Solid separator prevents a deeper disconnected cavern from owning
    // any water at the same XZ. Known floor/roof samples stay authoritative.
    G20Geometry cave;RevisionCache fourth(7);cave.initialize({0,0,0},0,7);
    auto cave_sdf=[](Vec3 p,std::uint64_t)->std::optional<double>{
        if(p.y<-0.2)return std::min(-p.y-0.2,p.y+3.0);
        if(std::hypot(p.x,p.z)>1.0)return -1.0;
        return p.y;
    };
    assert(completed(cave,cave_sdf,fourth)==CutVerdict::Closed);
    assert(cave.retained.capacity.back().litres>0);
    for(const auto& c:cave.closed.visited)assert(cave.closed.world(c).y>0);
    std::cout<<"G20_2_UNKNOWN_CAVE_PASS\n";
}
