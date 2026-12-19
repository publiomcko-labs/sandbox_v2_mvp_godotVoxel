#pragma once
#include "scout.hpp"
#include <stdexcept>
namespace sandbox::clean_hydraulics {
// Proves the entire closed axis-aligned envelope, not just its centerline.
// Bounds are integer sixteenths, rounded outward by the trajectory producer.
class ScoutEnvelopeProof {
    TickPoint lo_,hi_,first_{},last_{},cursor_{};
    std::uint64_t revision_;
    std::vector<CellKey> stack_;
    bool done_=false,mixed_=false;
    PathState state_=PathState::Pending;
    bool overlaps(const CellKey& k)const{
        const auto p=global_lo(k);
        for(std::size_t i=0;i<3;++i)if(p[i]>hi_[i]||p[i]+edge(k)<lo_[i])return false;
        return true;
    }
    void next(){
        for(std::size_t i=0;i<3;++i){
            if(cursor_[i]<last_[i]){++cursor_[i];return;}
            cursor_[i]=first_[i];
        }
        done_=true;
    }
public:
    ScoutEnvelopeProof(TickPoint lo,TickPoint hi,std::uint64_t rev):lo_(lo),hi_(hi),revision_(rev){
        constexpr auto min=std::int64_t(std::numeric_limits<std::int32_t>::min())*16+1;
        constexpr auto max=std::int64_t(std::numeric_limits<std::int32_t>::max())*16+15;
        for(std::size_t i=0;i<3;++i){
            if(lo[i]<min||hi[i]>max||lo[i]>hi[i]||hi[i]-lo[i]>64)throw std::invalid_argument("scout envelope");
            first_[i]=floor_root(lo[i]-1);last_[i]=floor_root(hi[i]);
        }
        cursor_=first_;
    }
    template<class Provider> PathState advance(Provider&& get,std::uint64_t revision,std::size_t budget){
        if(revision!=revision_||state_==PathState::Stale)return state_=PathState::Stale;
        if(state_==PathState::Free||state_==PathState::Blocked||state_==PathState::Inconclusive)return state_;
        while(budget){
            if(stack_.empty()){
                if(done_)return state_=mixed_?PathState::Inconclusive:PathState::Free;
                CellKey k;for(std::size_t i=0;i<3;++i)k.root[i]=static_cast<std::int32_t>(cursor_[i]);
                stack_.push_back(k);next();
            }
            --budget;
            const auto k=stack_.back();
            if(!overlaps(k)){stack_.pop_back();continue;}
            const auto state=classify(get(k.root),box_of(k),revision_).state;
            if(state==Geometry::Unknown)return state_=PathState::Unknown;
            if(state==Geometry::Solid)return state_=PathState::Blocked;
            if(state==Geometry::Mixed&&k.level<4){
                const auto kids=children(k);stack_.reserve(stack_.size()+7);stack_.pop_back();
                for(auto it=kids.rbegin();it!=kids.rend();++it)stack_.push_back(*it);
            }else{
                if(state==Geometry::Mixed)mixed_=true;
                stack_.pop_back();
            }
        }
        return state_=PathState::Pending;
    }
};
}
