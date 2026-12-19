#pragma once
#include "discovery.hpp"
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
    std::set<Entry> pending_; std::set<Point> seen_;
    std::map<Point,CellKey> admitted_;
    std::optional<CellKey> expanding_; std::size_t face_=0,tile_=0;
    std::int64_t ceiling_=std::numeric_limits<std::int64_t>::min();
    DemandState state_=DemandState::Pending;
    bool mixed_=false,boundary_=false;
    static std::int64_t root_coord(std::int64_t v){return v/16-(v%16<0?1:0);}
    bool inside(const Point& p) const {
        for(int i=0;i<3;++i) if(root_coord(p[i])<envelope_.lo[i]||root_coord(p[i])>envelope_.hi[i])return false;
        return true;
    }
    bool enqueue(const Point& p,std::int64_t cost){
        if(!inside(p)){boundary_=true;return true;}
        if(seen_.count(p))return true;
        if(seen_.size()>=limit_)return false;
        seen_.insert(p);pending_.emplace(std::max(cost,p[1]+1),p);return true;
    }
public:
    DemandDiscovery(Point seed,Envelope e,std::uint64_t revision,std::size_t limit=65536):envelope_(e),revision_(revision),limit_(limit){
        if(!limit||limit>262144||!inside(seed))throw std::invalid_argument("demand limits");
        enqueue(seed,seed[1]+1);
    }
    template<class Provider> DemandState advance(Provider&& provider,std::uint64_t current,std::int64_t ceiling,std::size_t budget){
        if(current!=revision_||state_==DemandState::Stale)return state_=DemandState::Stale;
        if(state_==DemandState::ResourceLimit)return state_;
        if(ceiling<ceiling_)throw std::invalid_argument("ceiling must not decrease");
        ceiling_=ceiling;
        while(budget){
            if(expanding_){
                const auto k=*expanding_;const auto lo=global_lo(k);const int s=edge(k);
                const int axis=static_cast<int>(face_/2),u=(axis+1)%3,v=(axis+2)%3;
                Point p=lo;p[axis]+=face_%2?s:-1;
                p[u]+=static_cast<std::int64_t>(tile_/static_cast<std::size_t>(s));p[v]+=static_cast<std::int64_t>(tile_%static_cast<std::size_t>(s));
                --budget;
                if(!enqueue(p,lo[1]+s))return state_=DemandState::ResourceLimit;
                if(++tile_==static_cast<std::size_t>(s*s)){tile_=0;if(++face_==6){face_=0;expanding_.reset();}}
                continue;
            }
            if(pending_.empty()||pending_.begin()->first>ceiling_)return state_=DemandState::LevelReached;
            const auto [cost,p]=*pending_.begin();--budget;
            Root r{};for(int i=0;i<3;++i)r[i]=static_cast<std::int32_t>(root_coord(p[i]));
            const auto field=provider(r);CellKey k{r,{0,0,0},0};
            for(;;){
                const auto b=classify(field,box_of(k),revision_);
                if(b.state==Geometry::Unknown)return state_=DemandState::Unknown;
                const auto lo=global_lo(k);const int s=edge(k);
                if(b.state==Geometry::Solid){pending_.erase(pending_.begin());break;}
                if(b.state==Geometry::Free){
                    if(lo[1]+s>ceiling_){pending_.erase(pending_.begin());pending_.emplace(std::max(cost,lo[1]+s),p);break;}
                    pending_.erase(pending_.begin());
                    if(admitted_.emplace(lo,k).second)expanding_=k;
                    break;
                }
                if(k.level==4){pending_.erase(pending_.begin());mixed_=true;break;}
                ++k.level;for(int i=0;i<3;++i)if(p[i]>=lo[i]+s/2)k.offset[i]+=s/2;
            }
        }
        return state_=DemandState::Pending;
    }
    const auto& admitted() const{return admitted_;}
    bool touches_envelope()const{return boundary_;}
    bool unresolved_mixed()const{return mixed_;}
    std::size_t pending()const{return pending_.size();}
};
}
