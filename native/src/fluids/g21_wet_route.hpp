#pragma once
// G21.1-R E1/E2: local positive wet-path witnesses. This is geometry work,
// not a second hydraulic solver. Exhausted samples are not a solid barrier.
#include "g20_cut_geometry.hpp"

namespace sandbox::rpl::r14 {

inline constexpr double g21_equalization_epsilon_m=.01;
inline bool g21_near_equal_heads(double a,double b,double epsilon=g21_equalization_epsilon_m){
    return std::isfinite(a)&&std::isfinite(b)&&std::isfinite(epsilon)&&
        epsilon>=0&&std::abs(a-b)<=epsilon;
}

enum class G21WetState { Pending, Unknown, Stale, Frontier, Connected };
enum class G21WetEdgeState { Pending, Unknown, Blocked, Free };

struct G21WetSegment {
    double travelled=0,clearance=std::numeric_limits<double>::infinity();
    void reset(){*this=G21WetSegment{};}
    template<class Sampler>
    G21WetEdgeState advance(Vec3 a,Vec3 b,double ceiling,std::uint64_t rev,
            Sampler&& sdf,RevisionCache& cache,std::size_t& work){
        if(!a.finite()||!b.finite()||!std::isfinite(ceiling)||
           std::max(a.y,b.y)>=ceiling-g20_cut_margin)return G21WetEdgeState::Blocked;
        const double length=(b-a).norm();
        if(!std::isfinite(length))return G21WetEdgeState::Blocked;
        while(work){
            const auto p=length>1e-12?a+(b-a)*(travelled/length):a;
            --work;
            const auto d=cache.at(p,rev,sdf);
            if(!d)return cache.pending_unknown()?G21WetEdgeState::Unknown:G21WetEdgeState::Pending;
            if(!std::isfinite(*d)||*d<=g20_cut_margin)return G21WetEdgeState::Blocked;
            // Positive clearance and strictly submerged section; the
            // tolerance of head equalization never changes this ceiling.
            const double safe=std::min(*d-g20_cut_margin,ceiling-p.y-g20_cut_margin);
            if(safe<=1e-9)return G21WetEdgeState::Blocked;
            clearance=std::min(clearance,safe*.2);
            if(travelled>=length-1e-9)return G21WetEdgeState::Free;
            // The entire linear segment is below the plane because
            // both endpoints are. Water depth limits the section radius,
            // not the terrain tracing step. The SDF clearance alone
            // bounds the step, retaining the same 20% rock margin.
            travelled=std::min(length,travelled+std::min(.025,(*d-g20_cut_margin)*.8));
        }
        return G21WetEdgeState::Pending;
    }
};

// Prove an explicit radius around a straight, submerged centreline.
// The SDF is sampled with the proposed tube radius subtracted BEFORE
// advancing. The remaining clearance bounds each step, so all intermediate
// cross sections, not just the sampled centres, stay outside rock. This is
// independent of the legacy wet-route witness's deliberately small radius.
template<class Sampler>
G21WetEdgeState g21_prove_wet_tube(Vec3 a,Vec3 b,double ceiling,double radius,
        std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,std::size_t work=512){
    if(!a.finite()||!b.finite()||!std::isfinite(ceiling)||
       !std::isfinite(radius)||radius<=0||
       std::max(a.y,b.y)+radius>=ceiling-g20_cut_margin)
        return G21WetEdgeState::Blocked;
    const double length=(b-a).norm();
    if(!std::isfinite(length)||length<.01)return G21WetEdgeState::Blocked;
    double travelled=0;
    while(work--){
        const auto p=a+(b-a)*(travelled/length);
        const auto d=cache.at(p,rev,sdf);
        if(!d)return cache.pending_unknown()?G21WetEdgeState::Unknown:G21WetEdgeState::Pending;
        const double safe=*d-g20_cut_margin-radius;
        if(!std::isfinite(safe)||safe<=1e-9)return G21WetEdgeState::Blocked;
        if(travelled>=length-1e-9)return G21WetEdgeState::Free;
        travelled=std::min(length,travelled+std::min(.025,safe*.8));
    }
    return G21WetEdgeState::Pending;
}

// Endpoints must be selected from the installed, actually wet owner domains
// by the caller. A route is only positive evidence of communication, not
// evidence of minimum crest, surveyed capacity or a valid merge transaction.
struct G21WetRoute {
    using Key=std::array<int,3>;
    Vec3 from{},to{};
    double ceiling=0,section_radius=0,passage_upper=0;
    std::uint64_t revision=0;
    G21WetState state=G21WetState::Pending;
    std::vector<Vec3> witness,preferred;
    std::size_t probes=0;
    static constexpr std::array<double,3> spacings={.125,.0625,.03125};
    static constexpr std::size_t max_nodes=8192;
    int refinement=0;
    bool initialized=false,direct=true,simple_done=false;
    std::size_t preferred_edge=0;
    double preferred_clearance=std::numeric_limits<double>::infinity();
    G21WetSegment segment;
    std::map<Key,Key> parents;
    std::map<Key,double> radii;
    std::deque<Key> queue;
    int neighbor=0;
    bool try_goal=true;

    void start(Vec3 a,Vec3 b,double wet_ceiling,std::uint64_t rev,
               std::vector<Vec3> route={}){
        *this=G21WetRoute{};
        from=a;to=b;ceiling=wet_ceiling;revision=rev;initialized=true;
        if(route.size()>=2){
            preferred.push_back(a);
            preferred.insert(preferred.end(),route.begin(),route.end());
            preferred.push_back(b);
        }
    }
    Vec3 world(const Key& k)const{
        const double s=spacings[static_cast<std::size_t>(refinement)];
        return from+Vec3{k[0]*s,k[1]*s,k[2]*s};
    }
    bool inside(Vec3 p)const{
        // Local to the interface; reaching this window is FRONTIER, never
        // a claim of separation. The caller may supply another witness.
        constexpr double pad=.375;
        return p.y<ceiling-g20_cut_margin&&
            p.x>=std::min(from.x,to.x)-pad&&p.x<=std::max(from.x,to.x)+pad&&
            p.y>=std::min(from.y,to.y)-pad&&
            p.z>=std::min(from.z,to.z)-pad&&p.z<=std::max(from.z,to.z)+pad;
    }
    void begin_grid(){
        parents.clear();radii.clear();queue.clear();
        const Key origin{};
        parents.emplace(origin,origin);
        radii.emplace(origin,std::numeric_limits<double>::infinity());
        queue.push_back(origin);neighbor=0;try_goal=true;segment.reset();
    }
    void accept(std::vector<Vec3> path,double radius){
        witness=std::move(path);section_radius=radius;
        passage_upper=-std::numeric_limits<double>::infinity();
        for(const auto& p:witness)passage_upper=std::max(passage_upper,p.y);
        state=G21WetState::Connected;
        parents.clear();radii.clear();queue.clear();
    }
    template<class Sampler>
    G21WetState advance(std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,
                        std::size_t work=280,bool allow_grid=true){
        if(!initialized||rev!=revision)return state=G21WetState::Stale;
        if(state==G21WetState::Connected||state==G21WetState::Frontier||state==G21WetState::Stale)
            return state;
        if(!from.finite()||!to.finite()||!std::isfinite(ceiling)||
           !inside(from)||!inside(to)||(to-from).norm()>2.0)
            return state=G21WetState::Frontier;
        const auto initial=work;
        const auto finish=[&](G21WetState s){probes+=initial-work;state=s;return s;};
        auto edge=[&](Vec3 a,Vec3 b){return segment.advance(a,b,ceiling,rev,sdf,cache,work);};
        const auto pause=[&](G21WetEdgeState s){
            return finish(s==G21WetEdgeState::Unknown?G21WetState::Unknown:G21WetState::Pending);
        };
        if(direct){
            const auto result=edge(from,to);
            if(result==G21WetEdgeState::Free){
                accept({from,to},segment.clearance);return finish(state);
            }
            if(result!=G21WetEdgeState::Blocked)return pause(result);
            direct=false;segment.reset();
        }
        while(!preferred.empty()&&preferred_edge+1<preferred.size()&&work){
            const auto result=edge(preferred[preferred_edge],preferred[preferred_edge+1]);
            if(result==G21WetEdgeState::Free){
                preferred_clearance=std::min(preferred_clearance,segment.clearance);
                ++preferred_edge;segment.reset();
                if(preferred_edge+1==preferred.size()){
                    accept(std::move(preferred),preferred_clearance);return finish(state);
                }
            }else if(result==G21WetEdgeState::Blocked){
                preferred.clear();segment.reset();break;
            }else return pause(result);
        }
        if(!preferred.empty())return finish(G21WetState::Pending);
        simple_done=true;
        if(!allow_grid)return finish(G21WetState::Pending);
        if(parents.empty())begin_grid();
        constexpr std::array<Key,6> dirs={Key{1,0,0},Key{-1,0,0},Key{0,1,0},
            Key{0,-1,0},Key{0,0,1},Key{0,0,-1}};
        // Bound both probes and bookkeeping; cache hits count as work too.
        std::size_t turns=0;
        while(work&&turns++<280){
            if(queue.empty()){
                if(refinement+1>=static_cast<int>(spacings.size()))
                    return finish(G21WetState::Frontier);
                ++refinement;begin_grid();continue;
            }
            const Key at=queue.front();
            const auto p=world(at);
            if(try_goal){
                if((to-p).norm()<=spacings[static_cast<std::size_t>(refinement)]*1.8){
                    const auto result=edge(p,to);
                    if(result==G21WetEdgeState::Free){
                        std::vector<Vec3> path{to,p};
                        Key k=at;
                        while(k!=Key{}){k=parents.at(k);path.push_back(world(k));}
                        std::reverse(path.begin(),path.end());
                        accept(std::move(path),std::min(radii.at(at),segment.clearance));
                        return finish(state);
                    }
                    if(result!=G21WetEdgeState::Blocked)return pause(result);
                    segment.reset();
                }
                try_goal=false;
            }
            if(neighbor==6){queue.pop_front();neighbor=0;try_goal=true;continue;}
            const auto& d=dirs[static_cast<std::size_t>(neighbor)];
            const Key next{at[0]+d[0],at[1]+d[1],at[2]+d[2]};
            const auto q=world(next);
            if(!inside(q)||parents.contains(next)){++neighbor;continue;}
            const auto result=edge(p,q);
            if(result==G21WetEdgeState::Free){
                if(parents.size()>=max_nodes)return finish(G21WetState::Frontier);
                parents.emplace(next,at);
                radii.emplace(next,std::min(radii.at(at),segment.clearance));
                queue.push_back(next);
            }else if(result!=G21WetEdgeState::Blocked)return pause(result);
            segment.reset();++neighbor;
        }
        return finish(G21WetState::Pending);
    }
};

// Identity and geometry stamps belong to the owner-resolution work, not
// to the terrain cache. A connected route is reusable only under its
// original wet ceiling (or a higher actual ceiling).
struct G21WetAlternative {
    std::size_t focus=0;
    bool deep=false,adjacent=false,done=false,attempted=false;
    std::optional<Vec3> self,other;
    G21WetRoute route;
};
struct G21OwnerWetWork {
    G21WetRoute route;
    std::uint64_t self_generation=0,other_generation=0,revision=0;
    double ceiling=0;
    Vec3 focus{},active_focus{};
    bool endpoints_selected=false,focus_initialized=false;
    std::vector<Vec3> foci;
    std::size_t focus_cursor=0,endpoint_probes=0,missing_self=0,missing_other=0,prior_route_probes=0;
    std::optional<Vec3> self_point,other_point;
    std::vector<G21WetAlternative> alternatives;
    std::size_t alternative_cursor=0,fast_turns=0,fallback_turns=0,fast_probes=0,fallback_probes=0;
    std::string proof_kind="PENDING";
};

inline const char* g21_wet_state_name(G21WetState s){
    switch(s){
        case G21WetState::Pending:return "PENDING_BUDGET";
        case G21WetState::Unknown:return "UNKNOWN";
        case G21WetState::Stale:return "STALE";
        case G21WetState::Frontier:return "PENDING_FRONTIER";
        case G21WetState::Connected:return "WET_CONNECTED";
    }
    return "UNKNOWN";
}

} // namespace sandbox::rpl::r14
