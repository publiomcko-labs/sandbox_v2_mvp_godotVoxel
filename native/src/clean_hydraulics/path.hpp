#pragma once
#include "adaptive.hpp"
namespace sandbox::clean_hydraulics {
using TickPoint=std::array<std::int64_t,3>;
enum class PathState { Pending, Free, Blocked, Inconclusive, Unknown, Stale };
// Closed-box intersection, exact rational slab comparisons. Endpoints must
// be within the supported root range; spans are limited by SegmentProof.
inline bool intersects(const TickPoint& a,const TickPoint& b,const CellKey& k) {
    const auto p=global_lo(k); const int s=edge(k);
    std::int64_t ln=0,ld=1,hn=1,hd=1;
    for(int i=0;i<3;++i){
        auto d=b[i]-a[i]; auto l=p[i]-a[i],h=l+s;
        if(!d){if(l>0||h<0)return false;continue;}
        if(d<0){d=-d;const auto old=l;l=-h;h=-old;}
        if(h<0||l>d)return false;
        l=std::max<std::int64_t>(0,l);h=std::min(d,h);
        if(l*ld>ln*d){ln=l;ld=d;}
        if(h*hd<hn*d){hn=h;hd=d;}
        if(ln*hd>hn*ld)return false;
    }
    return true;
}
inline std::int64_t floor_root(std::int64_t x){return x/16-(x%16<0?1:0);}
class SegmentProof {
    TickPoint a_,b_,lo_{},hi_{},cursor_{};
    std::uint64_t revision_;
    std::vector<CellKey> stack_;
    bool roots_done_=false, mixed_=false;
    PathState state_=PathState::Pending;
    void next_root(){for(int i=0;i<3;++i){if(cursor_[i]<hi_[i]){++cursor_[i];return;}cursor_[i]=lo_[i];}roots_done_=true;}
public:
    SegmentProof(TickPoint a,TickPoint b,std::uint64_t rev):a_(a),b_(b),revision_(rev){
        constexpr auto min=std::int64_t(std::numeric_limits<std::int32_t>::min())*16+1;
        constexpr auto max=std::int64_t(std::numeric_limits<std::int32_t>::max())*16+15;
        for(int i=0;i<3;++i){if(a[i]<min||a[i]>max||b[i]<min||b[i]>max||std::abs(b[i]-a[i])>100000000)throw std::invalid_argument("segment range");
            lo_[i]=floor_root(std::min(a[i],b[i])-1);hi_[i]=floor_root(std::max(a[i],b[i]));}
        cursor_=lo_;
    }
    // Provider returns FieldCell by value for the requested root. Every
    // candidate root/child consumes budget, including rejected intersections.
    template<class Provider> PathState advance(Provider&& get,std::uint64_t current,std::size_t budget){
        if(current!=revision_||state_==PathState::Stale)return state_=PathState::Stale;
        if(state_==PathState::Free||state_==PathState::Blocked||state_==PathState::Inconclusive)return state_;
        while(budget){
            if(stack_.empty()){
                if(roots_done_)return state_=mixed_?PathState::Inconclusive:PathState::Free;
                CellKey k;for(int i=0;i<3;++i)k.root[i]=static_cast<std::int32_t>(cursor_[i]);
                stack_.push_back(k);next_root();
            }
            --budget;const auto k=stack_.back();
            if(!intersects(a_,b_,k)){stack_.pop_back();continue;}
            const auto c=classify(get(k.root),box_of(k),revision_);
            if(c.state==Geometry::Unknown)return state_=PathState::Unknown;
            if(c.state==Geometry::Solid)return state_=PathState::Blocked;
            if(c.state==Geometry::Mixed&&k.level<4){const auto kids=children(k);stack_.reserve(stack_.size()+7);stack_.pop_back();for(auto it=kids.rbegin();it!=kids.rend();++it)stack_.push_back(*it);}
            else{if(c.state==Geometry::Mixed)mixed_=true;stack_.pop_back();}
        }
        return state_=PathState::Pending;
    }
};
// A positive-area shared face is a connection only if both complete cells
// are FREE. Edge/vertex contacts and overlapping interiors are not portals.
inline PathState face_connection(const CellKey& a,const FieldCell& fa,const CellKey& b,const FieldCell& fb,std::uint64_t rev){
    const auto p=global_lo(a),q=global_lo(b);const int sa=edge(a),sb=edge(b);int touches=0;
    for(int i=0;i<3;++i){const auto l=std::max(p[i],q[i]),h=std::min(p[i]+sa,q[i]+sb);if(h<l)return PathState::Inconclusive;if(h==l)++touches;}
    if(touches!=1)return PathState::Inconclusive;
    const auto x=classify(fa,box_of(a),rev).state,y=classify(fb,box_of(b),rev).state;
    if(x==Geometry::Unknown||y==Geometry::Unknown)return PathState::Unknown;
    if(x==Geometry::Solid||y==Geometry::Solid)return PathState::Blocked;
    return x==Geometry::Free&&y==Geometry::Free?PathState::Free:PathState::Inconclusive;
}
}
