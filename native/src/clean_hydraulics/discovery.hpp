#pragma once
#include "adaptive.hpp"
#include <map>
#include <set>
#include <tuple>
namespace sandbox::clean_hydraulics {
// Uniform native-cell pilot. Mixed cells are unresolved, never traversed.
using Root=std::array<std::int32_t,3>;
struct Envelope { Root lo,hi; bool contains(const Root& p) const {for(int i=0;i<3;++i) if(p[i]<lo[i]||p[i]>hi[i]) return false; return true;} };
enum class DiscoveryState { Pending, Complete, Unknown, Stale, ResourceLimit };
class Discovery {
    using Entry=std::pair<std::int32_t,Root>;
    Envelope envelope_; std::uint64_t revision_; std::size_t limit_;
    std::set<Entry> queue_; std::map<Root,std::int32_t> best_, settled_;
    std::set<Root> blocked_,mixed_; bool boundary_=false;
    DiscoveryState state_=DiscoveryState::Pending;
public:
    Discovery(Root seed,Envelope envelope,std::uint64_t revision,std::size_t limit=4096):envelope_(envelope),revision_(revision),limit_(limit) {
        if(!limit||limit>65536||!envelope.contains(seed)) throw std::invalid_argument("discovery limits");
        best_.emplace(seed,seed[1]); queue_.emplace(seed[1],seed);
    }
    template<class Provider> DiscoveryState advance(Provider&& provider,std::uint64_t current,std::size_t budget) {
        if(current!=revision_||state_==DiscoveryState::Stale) return state_=DiscoveryState::Stale;
        if(state_==DiscoveryState::ResourceLimit) return state_;
        while(budget&&!queue_.empty()) {
            const auto [cost,p]=*queue_.begin(); --budget;
            const auto b=classify(provider(p),Box{},revision_);
            if(b.state==Geometry::Unknown) return state_=DiscoveryState::Unknown;
            if(b.state==Geometry::Free) {
                std::array<Root,6> neighbors{}; std::size_t count=0,added=0;
                for(int axis=0;axis<3;++axis) for(int d:{-1,1}) {
                    const auto v=std::int64_t(p[axis])+d;
                    if(v<envelope_.lo[axis]||v>envelope_.hi[axis]) {boundary_=true;continue;}
                    auto q=p;q[axis]=static_cast<std::int32_t>(v);
                    if(settled_.count(q)||blocked_.count(q)||mixed_.count(q)) continue;
                    neighbors[count++]=q; if(!best_.count(q)) ++added;
                }
                if(added>limit_-best_.size()) return state_=DiscoveryState::ResourceLimit;
                queue_.erase(queue_.begin()); settled_.emplace(p,cost);
                for(std::size_t i=0;i<count;++i) {
                    const auto& q=neighbors[i]; const auto next=std::max(cost,q[1]);
                    auto it=best_.find(q);
                    if(it==best_.end()) {best_.emplace(q,next);queue_.emplace(next,q);}
                    else if(next<it->second) {queue_.erase({it->second,q});it->second=next;queue_.emplace(next,q);}
                }
            } else {queue_.erase(queue_.begin()); if(b.state==Geometry::Solid) blocked_.insert(p);else mixed_.insert(p);}
        }
        return state_=queue_.empty()?DiscoveryState::Complete:DiscoveryState::Pending;
    }
    // Diagnostic snapshot only; not a reservoir or live terrain certificate.
    const auto& settled() const {return settled_;}
    DiscoveryState state() const {return state_;}
    const Envelope& envelope() const {return envelope_;}
    std::uint64_t revision() const {return revision_;}
    const auto& blocked() const {return blocked_;}
    const auto& mixed() const {return mixed_;}
    bool touches_envelope() const {return boundary_;}
    std::size_t pending() const {return queue_.size();}
};
}
