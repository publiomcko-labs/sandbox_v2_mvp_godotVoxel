#pragma once
#include "discovery.hpp"
#include "telemetry.hpp"
#include "path.hpp"
#include <optional>
namespace sandbox::clean_hydraulics {
// Adaptive snapshot exploration at a requested ceiling. Only fully FREE
// leaves below the ceiling are admitted. No claim of hydraulic closure.
enum class DemandState { Pending, LevelReached, Unknown, Stale, ResourceLimit };
class DemandDiscovery {
    using Point=TickPoint;
    using Entry=std::pair<std::int64_t,Point>;
    Envelope envelope_; std::uint64_t revision_; std::size_t limit_;
    DiscoveryCounters counters_;
    std::set<Entry,std::less<Entry>,MeteredAllocator<Entry>> pending_; std::set<Point,std::less<Point>,MeteredAllocator<Point>> seen_;
    using CellMap=std::map<Point,CellKey,std::less<Point>,MeteredAllocator<std::pair<const Point,CellKey>>>;
    CellMap admitted_;
    using ParentMap=std::map<Point,Point,std::less<Point>,MeteredAllocator<std::pair<const Point,Point>>>;
    ParentMap entry_parent_,cell_parent_;
    Point seed_;
    bool witness_;
    // Resolved maximal dyadic leaves replace historical per-tick visits.
    CellMap resolved_;
    bool adaptive_faces_, queue_cache_, batch_queue_;
    // Fixed-level visual observation only: split FREE leaves straddling H.
    bool clip_free_at_ceiling_=false;
    // Positive-only cache: resolved leaves are immutable until draining.
    struct QueueCache { Point lo{}; int size=0; };
    QueueCache last_queue_cell_;
    bool queue_resolved(const Point& p){
        if(queue_cache_&&last_queue_cell_.size){
            bool hit=true;
            for(int i=0;i<3;++i)if(p[i]<last_queue_cell_.lo[i]||p[i]>=last_queue_cell_.lo[i]+last_queue_cell_.size)hit=false;
            if(hit){++counters_.queue_cache_hits;return true;}
        }
        ++counters_.queue_tree_checks;
        const auto* k=resolved_cell(p);
        if(k&&queue_cache_)last_queue_cell_={global_lo(*k),edge(*k)};
        return k!=nullptr;
    }
    const CellKey* resolved_cell(const Point& p) const {
        for(int n=16;n>=1;n/=2){
            Point lo{}; for(int i=0;i<3;++i)lo[i]=p[i]/n*n-(p[i]%n<0?n:0);
            const auto it=resolved_.find(lo);
            if(it!=resolved_.end()&&edge(it->second)==n)return &it->second;
        }
        return nullptr;
    }
    bool resolved(const Point& p) const {return resolved_cell(p)!=nullptr;}
    void pop_resolved(const Point& p,const CellKey& k){
        pending_.erase(pending_.begin());seen_.erase(p);entry_parent_.erase(p);
        resolved_.emplace(global_lo(k),k);
    }
    std::optional<CellKey> expanding_; std::size_t face_=0,tile_=0;
    std::int64_t ceiling_=std::numeric_limits<std::int64_t>::min();
    DemandState state_=DemandState::Pending;
    bool mixed_=false,boundary_=false;
    std::optional<std::int64_t> outside_cost_;
    bool expandable_=false, reopening_=false;
    std::array<bool,3> frontier_low_{},frontier_high_{};
    void mark_frontier(const Point& p,std::int64_t cost){
        if(cost>ceiling_)return;
        for(int i=0;i<3;++i){if(root_coord(p[i])<envelope_.lo[i])frontier_low_[i]=true;if(root_coord(p[i])>envelope_.hi[i])frontier_high_[i]=true;}
    }
    using OutsideMap=std::map<Point,std::int64_t,std::less<Point>,MeteredAllocator<std::pair<const Point,std::int64_t>>>;
    OutsideMap outside_;
    OutsideMap::iterator reopen_;
    bool record_outside(const Point& p,std::int64_t cost){
        boundary_=true;
        const auto level=std::max(cost,p[1]+1);
        if(!outside_cost_||level<*outside_cost_)outside_cost_=level;
        if(expandable_){
            mark_frontier(p,level);
            auto it=outside_.find(p);
            if(it!=outside_.end()){it->second=std::min(it->second,level);return true;}
            if(seen_count()>=limit_)return false;
            outside_.emplace(p,level);
        }
        return true;
    }
    static std::int64_t root_coord(std::int64_t v){return v/16-(v%16<0?1:0);}
    bool inside(const Point& p) const {
        for(int i=0;i<3;++i) if(root_coord(p[i])<envelope_.lo[i]||root_coord(p[i])>envelope_.hi[i])return false;
        return true;
    }
    bool enqueue(const Point& p,std::int64_t cost){
        // A clipped observation can NEVER raise its ceiling. Above-H entries
        // cannot contribute to connectivity at H or drive envelope growth.
        // Unlike a progressive probe, there is no reason to retain them.
        if(clip_free_at_ceiling_&&ceiling_!=std::numeric_limits<std::int64_t>::min()&&
           std::max(cost,p[1]+1)>ceiling_)return true;
        if(!inside(p)){
            if(!record_outside(p,cost))return false;
            if(witness_&&expandable_&&expanding_)entry_parent_.try_emplace(p,global_lo(*expanding_));
            return true;
        }
        if(seen_.count(p)||resolved(p))return true;
        if(seen_count()>=limit_)return false;
        if(witness_&&expanding_)entry_parent_.try_emplace(p,global_lo(*expanding_));
        seen_.insert(p);pending_.emplace(std::max(cost,p[1]+1),p);return true;
    }
public:
    static constexpr std::size_t max_records=262144;
    DemandDiscovery(Point seed,Envelope e,std::uint64_t revision,std::size_t limit=65536,AllocationStats* stats=nullptr,bool adaptive_faces=true,bool queue_cache=true,bool batch_queue=true,bool expandable=false,bool witness=false,bool clip_free_at_ceiling=false):envelope_(e),revision_(revision),limit_(limit),pending_(std::less<Entry>{},MeteredAllocator<Entry>(stats)),seen_(std::less<Point>{},MeteredAllocator<Point>(stats)),admitted_(std::less<Point>{},MeteredAllocator<std::pair<const Point,CellKey>>(stats)),resolved_(std::less<Point>{},MeteredAllocator<std::pair<const Point,CellKey>>(stats)),entry_parent_(std::less<Point>{},MeteredAllocator<std::pair<const Point,Point>>(stats)),cell_parent_(std::less<Point>{},MeteredAllocator<std::pair<const Point,Point>>(stats)),seed_(seed),witness_(witness),adaptive_faces_(adaptive_faces),queue_cache_(queue_cache),batch_queue_(batch_queue),clip_free_at_ceiling_(clip_free_at_ceiling),expandable_(expandable),outside_(std::less<Point>{},MeteredAllocator<std::pair<const Point,std::int64_t>>(stats)){
        if(!limit||limit>max_records||!inside(seed))throw std::invalid_argument("demand limits");
        enqueue(seed,seed[1]+1);
    }
    // Constant-size summary maintained during frontier insertion/reopening.
    // Only frontier at the current level drives growth; higher faces wait.
    std::optional<Envelope> expansion_target(Envelope allowed)const{
        if(!expandable_||state_!=DemandState::LevelReached||!touches_envelope_at_level())return {};
        Envelope next=envelope_;
        for(int i=0;i<3;++i){
            if(allowed.lo[i]>next.lo[i]||allowed.hi[i]<next.hi[i])return {};
            if(frontier_low_[i]&&next.lo[i]>allowed.lo[i])--next.lo[i];
            if(frontier_high_[i]&&next.hi[i]<allowed.hi[i])++next.hi[i];
        }
        if(next.lo==envelope_.lo&&next.hi==envelope_.hi)return {};
        return next;
    }
    bool expand_envelope(Envelope next,std::uint64_t current){
        if(!expandable_||state_!=DemandState::LevelReached||current!=revision_||reopening_)return false;
        bool changed=false;
        for(int i=0;i<3;++i){
            if(next.lo[i]>envelope_.lo[i]||next.hi[i]<envelope_.hi[i])return false;
            changed=changed||next.lo[i]!=envelope_.lo[i]||next.hi[i]!=envelope_.hi[i];
        }
        if(!changed)return false;
        envelope_=next;frontier_low_={};frontier_high_={};reopening_=true;reopen_=outside_.begin();boundary_=false;outside_cost_.reset();state_=DemandState::Pending;return true;
    }
    template<class Provider> DemandState advance(Provider&& provider,std::uint64_t current,std::int64_t ceiling,std::size_t budget){
        if(current!=revision_||state_==DemandState::Stale)return state_=DemandState::Stale;
        if(state_==DemandState::ResourceLimit)return state_;
        if(ceiling<ceiling_||(clip_free_at_ceiling_&&ceiling_!=std::numeric_limits<std::int64_t>::min()&&ceiling!=ceiling_))throw std::invalid_argument("ceiling change not supported");
        if(expandable_&&ceiling>ceiling_&&!reopening_){frontier_low_={};frontier_high_={};reopening_=true;reopen_=outside_.begin();boundary_=false;outside_cost_.reset();}
        ceiling_=ceiling;
        while(budget){
            if(reopening_){
                if(reopen_==outside_.end()){reopening_=false;continue;}
                --budget;const auto p=reopen_->first;const auto cost=reopen_->second;
                if(inside(p)){reopen_=outside_.erase(reopen_);if(!enqueue(p,cost))return state_=DemandState::ResourceLimit;}
                else{mark_frontier(p,cost);boundary_=true;if(!outside_cost_||cost<*outside_cost_)outside_cost_=cost;++reopen_;}
                continue;
            }
            if(expanding_){
                const auto k=*expanding_;const auto lo=global_lo(k);const int s=edge(k);
                const int axis=static_cast<int>(face_/2),u=(axis+1)%3,v=(axis+2)%3;
                Point p=lo;p[axis]+=face_%2?s:-1;
                p[u]+=static_cast<std::int64_t>(tile_/static_cast<std::size_t>(s));p[v]+=static_cast<std::int64_t>(tile_%static_cast<std::size_t>(s));
                --budget;++counters_.face_tiles;
                // A whole face can be skipped only when every adjacent tick
                // lies in one already resolved dyadic leaf, or outside the envelope.
                // Otherwise retain the original enumeration and queue order.
                bool skip=false;
                if(adaptive_faces_&&tile_==0&&s>1){
                    if(!inside(p)&&!expandable_){
                        // First tile is the lowest adjacent tick on a vertical face.
                        if(!record_outside(p,lo[1]+s))return state_=DemandState::ResourceLimit;skip=true;
                    }
                    else if(const auto* neighbor=resolved_cell(p)){
                        const auto nlo=global_lo(*neighbor);const int ns=edge(*neighbor);
                        skip=p[u]+s<=nlo[u]+ns&&p[v]+s<=nlo[v]+ns;
                    }
                }
                if(skip)tile_=static_cast<std::size_t>(s*s)-1;
                else if(!enqueue(p,lo[1]+s))return state_=DemandState::ResourceLimit;
                if(++tile_==static_cast<std::size_t>(s*s)){tile_=0;if(++face_==6){face_=0;expanding_.reset();}}
                continue;
            }
            if(pending_.empty()||pending_.begin()->first>ceiling_)return state_=DemandState::LevelReached;
            const auto [cost,p]=*pending_.begin();--budget;++counters_.queue_pops;
            if(queue_resolved(p)){
                pending_.erase(pending_.begin());seen_.erase(p);entry_parent_.erase(p);
                // Consume only the consecutive eligible prefix in the same
                // immutable resolved leaf. Bound work per budget unit.
                if(batch_queue_&&queue_cache_&&last_queue_cell_.size){
                    for(int i=1;i<16&&!pending_.empty()&&pending_.begin()->first<=ceiling_;++i){
                        const auto q=pending_.begin()->second;
                        bool hit=true;
                        for(int a=0;a<3;++a)if(q[a]<last_queue_cell_.lo[a]||q[a]>=last_queue_cell_.lo[a]+last_queue_cell_.size)hit=false;
                        if(!hit)break;
                        pending_.erase(pending_.begin());seen_.erase(q);entry_parent_.erase(q);
                        ++counters_.queue_batched_entries;
                    }
                }
                continue;
            }
            Root r{};for(int i=0;i<3;++i)r[i]=static_cast<std::int32_t>(root_coord(p[i]));
            ++counters_.root_requests;const auto field=provider(r);CellKey k{r,{0,0,0},0};
            for(;;){
                ++counters_.classifications;const auto b=classify(field,box_of(k),revision_);
                if(b.state==Geometry::Unknown)return state_=DemandState::Unknown;
                const auto lo=global_lo(k);const int s=edge(k);
                if(b.state==Geometry::Solid){pop_resolved(p,k);break;}
                if(b.state==Geometry::Free){
                    if(lo[1]+s>ceiling_){
                        if(clip_free_at_ceiling_&&k.level<4&&p[1]+1<=ceiling_){
                            ++k.level;for(int i=0;i<3;++i)if(p[i]>=lo[i]+s/2)k.offset[i]+=s/2;
                            continue;
                        }
                        pending_.erase(pending_.begin());pending_.emplace(std::max(cost,lo[1]+s),p);break;
                    }
                    if(witness_){
                        const auto parent=entry_parent_.find(p);
                        if(parent!=entry_parent_.end())cell_parent_.emplace(lo,parent->second);
                        else if(p!=seed_)return state_=DemandState::Unknown;
                    }
                    pop_resolved(p,k);
                    if(admitted_.emplace(lo,k).second)expanding_=k;
                    break;
                }
                if(k.level==4){pop_resolved(p,k);mixed_=true;break;}
                ++k.level;for(int i=0;i<3;++i)if(p[i]>=lo[i]+s/2)k.offset[i]+=s/2;
            }
        }
        return state_=DemandState::Pending;
    }
    const DiscoveryCounters& counters() const{return counters_;}
    std::size_t seen_count() const{return seen_.size()+resolved_.size()+outside_.size();}
    std::size_t seen_limit() const{return limit_;}
    std::size_t resolved_count()const{return resolved_.size();}
    std::size_t outside_count()const{return outside_.size();}
    bool drain_one(){
        state_=DemandState::Stale;
        if(!entry_parent_.empty()){entry_parent_.erase(entry_parent_.begin());return false;}
        if(!cell_parent_.empty()){cell_parent_.erase(cell_parent_.begin());return false;}
        last_queue_cell_={};
        reopening_=false;if(!outside_.empty()){outside_.erase(outside_.begin());return false;}
        if(!pending_.empty()){pending_.erase(pending_.begin());return false;}
        if(!seen_.empty()){seen_.erase(seen_.begin());return false;}
        if(!resolved_.empty()){resolved_.erase(resolved_.begin());return false;}
        if(!admitted_.empty()){admitted_.erase(admitted_.begin());return false;}
        return true;
    }
    // Positive connectivity witness only, at a completed fixed level.
    // Missing membership does not prove disconnection.
    std::optional<std::int64_t> observed_ceiling(std::uint64_t revision)const{
        if(revision!=revision_||state_!=DemandState::LevelReached)return {};
        return ceiling_;
    }
    bool observed_member(const TickPoint& p,std::uint64_t revision)const{
        if(revision!=revision_||state_!=DemandState::LevelReached||!inside(p))return false;
        for(int n=16;n>=1;n/=2){
            Point lo{};for(int i=0;i<3;++i)lo[i]=p[i]/n*n-(p[i]%n<0?n:0);
            const auto it=admitted_.find(lo);
            if(it!=admitted_.end()&&edge(it->second)==n)return true;
        }
        return false;
    }
    // Bounded chain of admitted face-connected leaves, not a physical trace.
    std::vector<CellKey> observed_chain(const Point& target,std::uint64_t revision,std::size_t limit=4096)const{
        if(!witness_||!limit||limit>4096||!observed_member(target,revision))return {};
        const auto* leaf=resolved_cell(target);
        if(!leaf)return {};
        Point lo=global_lo(*leaf);
        std::vector<CellKey> chain;
        while(chain.size()<limit){
            const auto it=admitted_.find(lo);
            if(it==admitted_.end())return {};
            chain.push_back(it->second);
            const auto parent=cell_parent_.find(lo);
            if(parent==cell_parent_.end()){
                const auto* start=resolved_cell(seed_);
                if(!start||global_lo(*start)!=lo)return {};
                std::reverse(chain.begin(),chain.end());return chain;
            }
            lo=parent->second;
        }
        return {};
    }
    const auto& admitted() const{return admitted_;}
    bool touches_envelope()const{return boundary_;}
    // Conservative: an unexamined exterior neighbor at or below the
    // requested level prevents an envelope-closure claim. Not a leak proof.
    bool touches_envelope_at_level()const{return outside_cost_&&*outside_cost_<=ceiling_;}
    bool unresolved_mixed()const{return mixed_;}
    std::size_t pending()const{return pending_.size();}
};
}
