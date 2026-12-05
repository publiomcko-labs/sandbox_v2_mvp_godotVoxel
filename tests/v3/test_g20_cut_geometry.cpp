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
        <<" nodes="<<g.trial.node_count()<<" frontier="<<g.trial.frontier.size()
        <<" radius="<<g.trial.radius<<" queries="<<cache.queries()<<"\n";
    assert(false);return CutVerdict::CpuDebt;
}
static void stale_frontier_after_closed_growth(){
    G20Geometry g;RevisionCache cache(7);g.initialize({0,0,0},0,7);
    // Reduced replay of the inconsistent bracket: an earlier 11cm
    // trial had a proof at radius12, while the 10cm cut must survey
    // a larger rectangle. No invented new outlet or retained mass.
    g.search.open_cm=11;g.search.target_cm=10;
    g.open_trial=g.closed;
    G20PhysicalPath old;
    old.proof.accepted=true;old.proof.sill_m=.095;
    old.path={{{0.,.11,0.}},{{4.5,.11,0.}},{{4.875,.11,0.}}};
    g.opening=old;g.open_paths.push_back(old);
    auto wider=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return std::min(p.y,5.25-std::max(std::abs(p.x),std::abs(p.z)));
    };
    assert(completed(g,wider,cache)==CutVerdict::Closed);
    assert(g.closed.radius>12&&g.search.closed_cm==10);
    assert(!g.search.bracketed()&&!g.search.refined()&&g.search.target_cm==11);
    assert(!g.opening&&g.open_paths.empty()&&g.exterior_radius_rechecks==1);
    const auto saved=g.retained.capacity;
    assert(completed(g,wider,cache)==CutVerdict::Closed);
    assert(g.search.closed_cm==11&&!g.search.bracketed());
    assert(g.retained.capacity.size()>=saved.size());
    for(std::size_t i=0;i<saved.size();++i)
        assert(g.retained.capacity[i].litres==saved[i].litres);
    std::cout<<"G21_STALE_FRONTIER_RECHECK_PASS radius="<<g.closed.radius<<"\n";
}
int main(){
    stale_frontier_after_closed_growth();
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
    for(const auto& c:cave.closed.all_cells())assert(cave.closed.world(c).y>0);
    std::cout<<"G20_2_UNKNOWN_CAVE_PASS\n";
    // A 45cm off-centre channel is real free space. It cannot become a
    // reservoir simply because the local flood reaches a work horizon.
    G20Geometry channel;RevisionCache channel_cache(7);
    channel.initialize({0,0,0},0,7);
    auto narrow=[](Vec3 p,std::uint64_t)->std::optional<double>{
        const double bowl_air=1.0-std::hypot(p.x,p.z);
        const double channel_air=std::min(p.x+0.5,0.225-std::abs(p.z-0.16));
        return std::min(p.y,std::max(bowl_air,channel_air));
    };
    for(int i=0;i<180;++i){
        channel_cache.next_frame(1800);
        auto verdict=channel.advance(7,narrow,channel_cache);
        assert(verdict!=CutVerdict::Closed && verdict!=CutVerdict::PhysicalOpen);
        assert(channel.retained.capacity.size()==1);
    }
    assert(channel.search.closed_cm==0 && channel.search.open_cm==-1);
    assert(channel.frontier_expansions>0);
    // A real missing upper slab freezes the same active trial, and
    // restored residency resumes it without redoing the closed prefix.
    G20Geometry resumed;RevisionCache resume_cache(7);
    resumed.initialize({0,0,0},0,7);
    auto closed=[](Vec3 p,std::uint64_t)->std::optional<double>{
        return std::min(p.y,1.0-std::hypot(p.x,p.z));
    };
    assert(completed(resumed,closed,resume_cache)==CutVerdict::Closed);
    const auto retained=resumed.retained;
    auto missing_upper=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(p.y>0.11)return std::nullopt;
        return closed(p,rev);
    };
    for(int i=0;i<10;++i){
        resume_cache.next_frame(1800);
        assert(resumed.advance(7,missing_upper,resume_cache)==CutVerdict::Unknown);
        assert(resumed.retained.capacity.back().litres==retained.capacity.back().litres);
    }
    const auto trials=resumed.trial_starts;
    assert(completed(resumed,closed,resume_cache)==CutVerdict::Closed);
    assert(resumed.trial_starts==trials);
    assert(resumed.retained.capacity.back().litres>retained.capacity.back().litres);
    assert(resumed.retained.capacity[1].litres==retained.capacity[1].litres);
    std::cout<<"G20_2_NARROW_CHANNEL_AND_UNKNOWN_RESUME_PASS\n";

    // A broad, near-level known valley may retain a LOCAL tile before the
    // global contour closes. The exact same narrow-channel gate above
    // remains non-owning. Tile faces are not physical outlets.
    auto broad=[](Vec3 p,std::uint64_t)->std::optional<double>{
        return std::min(p.y,4.5-std::abs(p.z));
    };
    G20Geometry local;RevisionCache local_cache(7);
    local.initialize({0.1,0,0.1},0,7);local.allow_local_partition=true;
    bool formed=false;
    for(int i=0;i<1600;++i){
        local_cache.next_frame(1800);
        const auto v=local.advance(7,broad,local_cache);
        if(v==CutVerdict::LocalPartition){formed=true;break;}
    }
    assert(formed && local.retained.virtual_partition && local.retained.open_boundary);
    assert(!local.retained.physical_sill && local.search.closed_cm==0);
    assert(local.search.local_cm==10 && local.retained.capacity.back().litres>0);
    assert(!local.retained.virtual_faces.empty());
    assert(local.retained.certified());
    const auto initial_local=local.retained.capacity;
    for(int i=0;i<1600;++i){
        local_cache.next_frame(1800);
        const auto v=local.advance(7,broad,local_cache);
        if(v==CutVerdict::LocalPartition)break;
    }
    assert(local.search.local_cm==30);
    for(std::size_t i=0;i<initial_local.size();++i)
        assert(initial_local[i].litres==local.retained.capacity[i].litres);
    std::cout<<"G20_3_LOCAL_PARTITION_PASS litres="<<local.retained.capacity.back().litres
        <<" virtual_faces="<<local.retained.virtual_faces.size()<<" local_cm="<<local.search.local_cm<<"\n";
}
