#pragma once
#include "discovery.hpp"
#include <optional>
namespace sandbox::clean_hydraulics {
// Sufficient (not necessary) containment proof: a continuous solid shell
// on the four sides and bottom of a rectangular envelope below the level.
// Mixed interior cells need not be impermeable. Mixed shell cells fail closed.
// The upper face is deliberately open. This does not certify mesh freshness,
// exact capacity, or the absence of internal partitions.
enum class ContainmentState { Pending, Contained, Unproven, Stale };
class SolidShellProof {
    Envelope envelope_;
    std::uint64_t revision_;
    std::int64_t ceiling_;
    Root cursor_;
    ContainmentState state_=ContainmentState::Pending;
public:
    SolidShellProof(Envelope e,std::uint64_t rev,std::int64_t ceiling):
        envelope_(e),revision_(rev),ceiling_(ceiling),cursor_(e.lo){
        for(int a=0;a<3;++a)
            if(std::int64_t(e.hi[a])-e.lo[a]<2||std::int64_t(e.hi[a])-e.lo[a]>30)
                state_=ContainmentState::Unproven;
        if(ceiling<=16*(std::int64_t(e.lo[1])+1)||
           ceiling>16*(std::int64_t(e.hi[1])+1))
            state_=ContainmentState::Unproven;
    }
    template<class Provider> ContainmentState advance(Provider&& get,std::uint64_t rev,std::size_t budget){
        if(rev!=revision_)return state_=ContainmentState::Stale;
        while(state_==ContainmentState::Pending&&budget--){
            const auto r=cursor_;
            const auto bottom=16*std::int64_t(r[1]);
            const bool shell=r[0]==envelope_.lo[0]||r[0]==envelope_.hi[0]||
                r[2]==envelope_.lo[2]||r[2]==envelope_.hi[2]||r[1]==envelope_.lo[1];
            if(shell&&bottom<ceiling_){
                Box b;
                b.hi[1]=static_cast<int>(std::min<std::int64_t>(16,ceiling_-bottom));
                if(classify(get(r),b,rev).state!=Geometry::Solid)
                    return state_=ContainmentState::Unproven;
            }
            if(cursor_[0]<envelope_.hi[0])++cursor_[0];
            else{
                cursor_[0]=envelope_.lo[0];
                if(cursor_[2]<envelope_.hi[2])++cursor_[2];
                else{
                    cursor_[2]=envelope_.lo[2];
                    if(cursor_[1]<envelope_.hi[1]&&bottom+16<ceiling_)++cursor_[1];
                    else return state_=ContainmentState::Contained;
                }
            }
        }
        return state_;
    }
    bool interior_seed(const std::array<std::int64_t,3>& p)const{
        for(int a:{0,2})if(p[a]<16*(std::int64_t(envelope_.lo[a])+1)||
            p[a]>=16*std::int64_t(envelope_.hi[a]))return false;
        return p[1]>=16*(std::int64_t(envelope_.lo[1])+1)&&p[1]<ceiling_;
    }
};
}
