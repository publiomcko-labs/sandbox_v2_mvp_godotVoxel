#pragma once
#include "boundary.hpp"
#include <tuple>
namespace sandbox::clean_hydraulics {
struct Mouth {
    int axis, direction;
    std::int64_t plane, sill_lower, sill_upper;
    std::size_t area_tiles;
    BoundaryPoint anchor;
    bool operator==(const Mouth&) const = default;
};
// Coplanar, equally oriented, edge-connected certified exterior tiles.
// Sill interval describes the opening geometry, not a downstream route.
class MouthScan {
    using Key=std::tuple<int,int,BoundaryPoint>;
    std::set<Key> remaining_;
    std::vector<Key> queue_;
    std::vector<Mouth> mouths_;
    std::size_t cursor_=0;
    const std::vector<BoundaryTile>* staging_=nullptr;
    std::size_t staged_=0;
    std::uint64_t revision_;
    BoundaryState state_=BoundaryState::Pending;
public:
    explicit MouthScan(const BoundaryScan& boundary,bool cooperative=false):revision_(boundary.revision()) {
        const auto* tiles=boundary.result();if(!tiles)throw std::invalid_argument("incomplete boundary");
        if(cooperative){staging_=tiles;return;}
        for(const auto& t:*tiles)if(t.kind==BoundaryKind::FreeExterior)remaining_.emplace(t.axis,t.direction,t.inside);
    }
    BoundaryState advance(std::uint64_t current,std::size_t budget){
        if(current!=revision_||state_==BoundaryState::Stale)return state_=BoundaryState::Stale;
        while(budget&&staging_){
            if(staged_==staging_->size()){staging_=nullptr;break;}
            const auto& t=(*staging_)[staged_++];--budget;
            if(t.kind==BoundaryKind::FreeExterior)remaining_.emplace(t.axis,t.direction,t.inside);
        }
        while(budget){
            if(cursor_==queue_.size()){
                queue_.clear();cursor_=0;
                if(remaining_.empty())return state_=BoundaryState::Complete;
                const auto k=*remaining_.begin();remaining_.erase(remaining_.begin());queue_.push_back(k);
                const auto [a,d,p]=k;const auto plane=p[a]+(d>0?1:0);const auto y=a==1?plane:p[1];
                mouths_.push_back({a,d,plane,y,y+(a==1?0:1),0,p});
            }
            --budget;const auto [a,d,p]=queue_[cursor_++];auto& m=mouths_.back();++m.area_tiles;
            const auto y=a==1?m.plane:p[1];m.sill_lower=std::min(m.sill_lower,y);m.sill_upper=std::min(m.sill_upper,y+(a==1?0:1));
            for(int i=0;i<3;++i)if(i!=a)for(int step:{-1,1}){auto q=p;q[i]+=step;Key k{a,d,q};auto it=remaining_.find(k);if(it!=remaining_.end()){queue_.push_back(k);remaining_.erase(it);}}
        }
        return state_=BoundaryState::Pending;
    }
    std::uint64_t revision()const{return revision_;}
    const std::vector<Mouth>* result()const{return state_==BoundaryState::Complete?&mouths_:nullptr;}
};
}
