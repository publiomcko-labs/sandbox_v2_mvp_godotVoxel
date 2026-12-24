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
    // Fixed-lab only: canonical maximal leaves, min activation height first.
    // Face patches are dyadic; expand only when a neighbor is finer.
    using LabEntry=std::tuple<std::int64_t,int,Point>;
    struct LabOffer { CellKey cell; std::int64_t cost; std::optional<Point> parent; };
    using LabOffers=std::map<Point,LabOffer,std::less<Point>,MeteredAllocator<std::pair<const Point,LabOffer>>>;
    bool lab_frontier_=false,lab_seed_pending_=false;
    std::set<LabEntry,std::less<LabEntry>,MeteredAllocator<LabEntry>> lab_queue_;
    LabOffers lab_offers_;
    struct Patch { Point p; int edge, depth, axis; };
    bool compact_lab_=false;
    using MacroKey=std::pair<Point,int>;
    std::map<MacroKey,bool,std::less<MacroKey>,MeteredAllocator<std::pair<const MacroKey,bool>>> macro_cache_;
    std::array<Patch,32> lab_patches_{};
    std::size_t lab_patch_count_=0;
    std::int64_t lab_expansion_cost_=0,lab_last_activation_=std::numeric_limits<std::int64_t>::min();
    std::size_t lab_activation_rewinds_=0;
    static std::int64_t align(std::int64_t v,int n){return v/n*n-(v%n<0?n:0);}
    static bool covers(const CellKey& k,const Point& p){
        const auto lo=global_lo(k);
        for(int i=0;i<3;++i)if(p[i]<lo[i]||p[i]>=lo[i]+extent(k,i))return false;
        return true;
    }
    template<class Map,class Get> const typename Map::mapped_type* lookup(const Map& map,const Point& p,Get get)const{
        for(int n=compact_lab_?128:16;n>=1;n/=2){
            Point lo{};for(int a=0;a<3;++a)lo[a]=align(p[a],n);
            auto it=map.find(lo);
            if(it!=map.end()&&edge(get(it->second))==n&&covers(get(it->second),p))return &it->second;
            if(n>16){
                lo[1]=align(p[1],16);it=map.find(lo);
                if(it!=map.end()&&edge(get(it->second))==n&&covers(get(it->second),p))return &it->second;
            }
        }
        return nullptr;
    }
    const LabOffer* lab_offer_at(const Point& p)const{
        return lookup(lab_offers_,p,[](const LabOffer& o)->const CellKey&{return o.cell;});
    }
    // Canonical horizontal dyadic partition at each native root layer.
    // Never infer FREE from corners across roots: check each constituent
    // trilinear root, including the exact clipped upper face.
    template<class Provider> bool macro_free(Provider& provider,Point lo,int n){
        const MacroKey key{lo,n};
        if(const auto it=macro_cache_.find(key);it!=macro_cache_.end())return it->second;
        Point hi{lo[0]+n-1,lo[1],lo[2]+n-1};
        bool free=lo[1]<ceiling_&&inside(lo)&&inside(hi);
        for(int x=0;free&&x<n;x+=16)for(int z=0;free&&z<n;z+=16){
            Root r{int32_t(root_coord(lo[0]+x)),int32_t(root_coord(lo[1])),int32_t(root_coord(lo[2]+z))};
            ++counters_.root_requests;++counters_.classifications;
            Box box;box.hi[1]=int(std::min<std::int64_t>(16,ceiling_-lo[1]));
            free=classify(provider(r),box,revision_).state==Geometry::Free;
        }
        if(macro_cache_.size()<limit_)macro_cache_.emplace(key,free);
        return free;
    }
    template<class Provider> int macro_width(Provider& provider,const Point& p){
        for(int n=128;n>=32;n/=2)
            if(macro_free(provider,{align(p[0],n),align(p[1],16),align(p[2],n)},n))return n;
        return 16;
    }
    template<class Provider> std::optional<CellKey> macro_cell(Provider& provider,const Point& p){
        const int n=macro_width(provider,p);if(n==16)return {};
        const Point slab{align(p[0],n),align(p[1],16),align(p[2],n)};
        auto lo=slab;
        const auto bottom=align(p[1],n);
        const auto top=std::min(bottom+n,ceiling_);
        // Merge vertically only when EVERY layer has the same maximal
        // horizontal partition. This guarantees identical answers from
        // every point and no overlap with adjacent smaller/larger blocks.
        bool stack=bottom>=std::int64_t(envelope_.lo[1])*16&&top<= (std::int64_t(envelope_.hi[1])+1)*16;
        for(auto y=bottom;stack&&y<top;y+=16)stack=macro_width(provider,{slab[0],y,slab[2]})==n;
        if(stack)lo[1]=bottom;
        int level=0;for(int width=16;width<n;width*=2)--level;
        return CellKey{{int32_t(root_coord(lo[0])),int32_t(root_coord(lo[1])),int32_t(root_coord(lo[2]))},{0,0,0},level,
            int(std::min<std::int64_t>(stack?n:16,ceiling_-lo[1]))};
    }
    template<class Provider> DemandState lab_resolve(Provider& provider,const Point& p,std::int64_t cost,const std::optional<Point>& parent,CellKey& found){
        ++counters_.queue_tree_checks;
        if(const auto* k=resolved_cell(p)){found=*k;return DemandState::Pending;}
        if(const auto* offer=lab_offer_at(p)){
            found=offer->cell;
            // A reopened envelope can introduce a cheaper entry. Reparent
            // only to an already-admitted face neighbor.
            const auto next=std::max(cost,global_lo(found)[1]+extent(found,1));
            if(next<offer->cost){
                auto& item=lab_offers_.at(global_lo(found));
                lab_queue_.erase({item.cost,-edge(found),global_lo(found)});
                item.cost=next;item.parent=parent;
                lab_queue_.emplace(next,-edge(found),global_lo(found));
            }else ++counters_.queue_cache_hits;
            return DemandState::Pending;
        }
        if(compact_lab_)if(const auto macro=macro_cell(provider,p)){
            if(seen_count()>=limit_)return DemandState::ResourceLimit;
            const auto lo=global_lo(*macro);const int s=edge(*macro);
            const auto activation=std::max(cost,lo[1]+extent(*macro,1));
            lab_offers_.emplace(lo,LabOffer{*macro,activation,parent});
            lab_queue_.emplace(activation,-s,lo);found=*macro;
            return DemandState::Pending;
        }
        Root r{};for(int i=0;i<3;++i)r[i]=static_cast<std::int32_t>(root_coord(p[i]));
        ++counters_.root_requests;const auto field=provider(r);CellKey k{r,{0,0,0},0};
        bool parent_free=false;
        for(;;){
            // Once a parent is proved FREE, every dyadic child is also
            // FREE. Subdivision solely clips it against the fixed level.
            Geometry geometry=Geometry::Free;
            if(compact_lab_){const auto lo=global_lo(k);k.height_ticks=int(std::min<std::int64_t>(edge(k),ceiling_-lo[1]));}
            if(!parent_free){++counters_.classifications;geometry=classify(field,box_of(k),revision_).state;}
            if(geometry==Geometry::Unknown)return DemandState::Unknown;
            const auto lo=global_lo(k);const int s=edge(k);
            if(geometry==Geometry::Solid||(geometry==Geometry::Mixed&&k.level==4)){
                if(seen_count()>=limit_)return DemandState::ResourceLimit;
                resolved_.emplace(lo,k);mixed_=mixed_||geometry==Geometry::Mixed;found=k;
                return DemandState::Pending;
            }
            if(geometry==Geometry::Free&&lo[1]+extent(k,1)<=ceiling_){
                if(seen_count()>=limit_)return DemandState::ResourceLimit;
                const auto activation=std::max(cost,lo[1]+extent(k,1));
                lab_offers_.emplace(lo,LabOffer{k,activation,parent});
                lab_queue_.emplace(activation,-s,lo);found=k;
                return DemandState::Pending;
            }
            // Caller excludes above-H points; a unit FREE cell therefore fits.
            if(k.level==4)return DemandState::Unknown;
            parent_free=geometry==Geometry::Free;
            k.height_ticks=0;++k.level;for(int i=0;i<3;++i)if(p[i]>=lo[i]+s/2)k.offset[i]+=s/2;
        }
    }
    void lab_split(Patch patch){
        const int u=(patch.axis+1)%3,v=(patch.axis+2)%3;
        if(!compact_lab_){
            const int h=patch.edge/2;
            for(int a=1;a>=0;--a)for(int b=1;b>=0;--b){
                auto p=patch.p;p[u]+=a*h;p[v]+=b*h;lab_patches_[lab_patch_count_++]={p,h,h,patch.axis};
            }
            return;
        }
        // Split to globally aligned dyadic intervals even for odd clipped heights.
        const bool along_u=patch.edge>=patch.depth;
        const int len=along_u?patch.edge:patch.depth,axis=along_u?u:v;
        if(len<=1)throw std::logic_error("unit patch split");
        int h=1;while(h*2<len)h*=2;
        auto other=patch;other.p[axis]+=h;
        if(along_u){other.edge=len-h;patch.edge=h;}else{other.depth=len-h;patch.depth=h;}
        lab_patches_[lab_patch_count_++]=other;lab_patches_[lab_patch_count_++]=patch;
    }
    template<class Provider> DemandState lab_advance(Provider& provider,std::size_t budget){
        while(budget--){
            if(reopening_){
                if(reopen_==outside_.end()){reopening_=false;continue;}
                const auto p=reopen_->first;const auto cost=reopen_->second;
                if(inside(p)){
                    std::optional<Point> parent;
                    const auto it=entry_parent_.find(p);
                    if(it!=entry_parent_.end()){parent=it->second;entry_parent_.erase(it);}
                    reopen_=outside_.erase(reopen_);CellKey found{};
                    const auto status=lab_resolve(provider,p,cost,parent,found);
                    if(status!=DemandState::Pending)return state_=status;
                }else{mark_frontier(p,cost);boundary_=true;if(!outside_cost_||cost<*outside_cost_)outside_cost_=cost;++reopen_;}
                continue;
            }
            if(lab_seed_pending_){
                lab_seed_pending_=false;CellKey found{};
                if(seed_[1]>=ceiling_)return state_=DemandState::LevelReached;
                const auto status=lab_resolve(provider,seed_,seed_[1]+1,{},found);
                if(status!=DemandState::Pending)return state_=status;
                continue;
            }
            if(expanding_){
                const auto lo=global_lo(*expanding_);
                if(!lab_patch_count_){
                    if(face_==6){face_=0;expanding_.reset();continue;}
                    const auto face=face_++;const int axis=static_cast<int>(face/2);
                    auto p=lo;p[axis]+=face%2?extent(*expanding_,axis):-1;
                    lab_patches_[lab_patch_count_++]={p,extent(*expanding_,(axis+1)%3),extent(*expanding_,(axis+2)%3),axis};
                }
                const auto patch=lab_patches_[--lab_patch_count_];
                const auto& p=patch.p;const int u=(patch.axis+1)%3,v=(patch.axis+2)%3;
                ++counters_.face_tiles;
                if(p[1]>=ceiling_)continue;
                if(!inside(p)){
                    // Preserve exact reopenable outside points and parent
                    // provenance. Nonexpandable probes need only the bound.
                    if(expandable_&&!compact_lab_&&patch.edge>1){lab_split(patch);continue;}
                    if(!record_outside(p,lab_expansion_cost_))return state_=DemandState::ResourceLimit;
                    if(witness_&&expandable_)entry_parent_.try_emplace(p,lo);
                    continue;
                }
                CellKey neighbor{};
                const auto status=lab_resolve(provider,p,lab_expansion_cost_,lo,neighbor);
                if(status!=DemandState::Pending)return state_=status;
                const auto nlo=global_lo(neighbor);
                if(p[u]+patch.edge>nlo[u]+extent(neighbor,u)||p[v]+patch.depth>nlo[v]+extent(neighbor,v))lab_split(patch);
                continue;
            }
            if(lab_queue_.empty())return state_=DemandState::LevelReached;
            const auto [cost,negative_edge,lo]=*lab_queue_.begin();
            (void)negative_edge;
            const auto offer=lab_offers_.at(lo);
            lab_queue_.erase(lab_queue_.begin());lab_offers_.erase(lo);
            ++counters_.queue_pops;
            if(cost<lab_last_activation_)++lab_activation_rewinds_;
            lab_last_activation_=cost;
            if(witness_){
                if(offer.parent)cell_parent_.emplace(lo,*offer.parent);
                else if(!admitted_.empty())return state_=DemandState::Unknown;
            }
            resolved_.emplace(lo,offer.cell);admitted_.emplace(lo,offer.cell);
            expanding_=offer.cell;lab_expansion_cost_=cost;
        }
        return state_=DemandState::Pending;
    }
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
        return lookup(resolved_,p,[](const CellKey& k)->const CellKey&{return k;});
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
    DemandDiscovery(Point seed,Envelope e,std::uint64_t revision,std::size_t limit=65536,AllocationStats* stats=nullptr,bool adaptive_faces=true,bool queue_cache=true,bool batch_queue=true,bool expandable=false,bool witness=false,bool clip_free_at_ceiling=false,bool lab_frontier=false,bool compact_lab=false):envelope_(e),revision_(revision),limit_(limit),pending_(std::less<Entry>{},MeteredAllocator<Entry>(stats)),seen_(std::less<Point>{},MeteredAllocator<Point>(stats)),admitted_(std::less<Point>{},MeteredAllocator<std::pair<const Point,CellKey>>(stats)),entry_parent_(std::less<Point>{},MeteredAllocator<std::pair<const Point,Point>>(stats)),cell_parent_(std::less<Point>{},MeteredAllocator<std::pair<const Point,Point>>(stats)),seed_(seed),witness_(witness),resolved_(std::less<Point>{},MeteredAllocator<std::pair<const Point,CellKey>>(stats)),adaptive_faces_(adaptive_faces),queue_cache_(queue_cache),batch_queue_(batch_queue),clip_free_at_ceiling_(clip_free_at_ceiling),lab_frontier_(lab_frontier),lab_seed_pending_(lab_frontier),lab_queue_(std::less<LabEntry>{},MeteredAllocator<LabEntry>(stats)),lab_offers_(std::less<Point>{},MeteredAllocator<std::pair<const Point,LabOffer>>(stats)),compact_lab_(compact_lab),macro_cache_(std::less<MacroKey>{},MeteredAllocator<std::pair<const MacroKey,bool>>(stats)),expandable_(expandable),outside_(std::less<Point>{},MeteredAllocator<std::pair<const Point,std::int64_t>>(stats)){
        if(!limit||limit>max_records||!inside(seed))throw std::invalid_argument("demand limits");
        if(compact_lab_&&!lab_frontier_)throw std::invalid_argument("compact lab requires frontier");
        if(lab_frontier_&&!clip_free_at_ceiling_)throw std::invalid_argument("lab frontier requires fixed clip");
        if(!lab_frontier_)enqueue(seed,seed[1]+1);
    }
    // Constant-size summary maintained during frontier insertion/reopening.
    // Only frontier at the current level drives growth; higher faces wait.
    std::optional<Envelope> expansion_target(Envelope allowed)const{
        if(compact_lab_||!expandable_||state_!=DemandState::LevelReached||!touches_envelope_at_level())return {};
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
        if(compact_lab_||!expandable_||state_!=DemandState::LevelReached||current!=revision_||reopening_)return false;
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
        if(lab_frontier_)return lab_advance(provider,budget);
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
                        if(!record_outside(p,lo[1]+s))return state_=DemandState::ResourceLimit;
                        skip=true;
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
                            k.height_ticks=0;++k.level;for(int i=0;i<3;++i)if(p[i]>=lo[i]+s/2)k.offset[i]+=s/2;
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
                k.height_ticks=0;++k.level;for(int i=0;i<3;++i)if(p[i]>=lo[i]+s/2)k.offset[i]+=s/2;
            }
        }
        return state_=DemandState::Pending;
    }
    const DiscoveryCounters& counters() const{return counters_;}
    std::size_t seen_count() const{return seen_.size()+lab_offers_.size()+resolved_.size()+outside_.size();}
    std::size_t seen_limit() const{return limit_;}
    std::size_t resolved_count()const{return resolved_.size();}
    std::size_t outside_count()const{return outside_.size();}
    bool drain_one(){
        state_=DemandState::Stale;
        if(!entry_parent_.empty()){entry_parent_.erase(entry_parent_.begin());return false;}
        if(!cell_parent_.empty()){cell_parent_.erase(cell_parent_.begin());return false;}
        lab_seed_pending_=false;lab_patch_count_=0;expanding_.reset();
        if(!lab_queue_.empty()){lab_queue_.erase(lab_queue_.begin());return false;}
        if(!lab_offers_.empty()){lab_offers_.erase(lab_offers_.begin());return false;}
        if(!macro_cache_.empty()){macro_cache_.erase(macro_cache_.begin());return false;}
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
        return observed_leaf(p,revision)!=nullptr;
    }
    const CellKey* observed_leaf(const TickPoint& p,std::uint64_t revision)const{
        if(revision!=revision_||state_!=DemandState::LevelReached||!inside(p))return nullptr;
        return lookup(admitted_,p,[](const CellKey& k)->const CellKey&{return k;});
    }
    bool compact_lab()const{return compact_lab_;}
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
    std::size_t pending()const{return pending_.size()+lab_queue_.size()+(lab_seed_pending_?1:0);}
    std::size_t activation_rewinds()const{return lab_activation_rewinds_;}
};
}
