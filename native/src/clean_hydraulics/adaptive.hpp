#pragma once
#include "geometry.hpp"
#include <vector>
#include <stdexcept>
#include <utility>
namespace sandbox::clean_hydraulics {
struct CellKey {
    std::array<std::int32_t,3> root{};
    std::array<int,3> offset{};
    int level=0;
    int height_ticks=0; // lab only: clipped cube or aligned multi-root prism
    bool operator==(const CellKey&) const = default;
};
inline int edge(const CellKey& k) {
    if(k.level<0){
        if(k.level< -3)throw std::invalid_argument("macro level");
        const int s=16<<(-k.level),r=s/16;
        if(k.offset!=std::array<int,3>{}||k.root[0]%r||k.root[2]%r||
           k.height_ticks<1||k.height_ticks>s||(k.height_ticks>16&&k.root[1]%r))
            throw std::invalid_argument("macro alignment");
        return s;
    }
    if(k.level>4) throw std::invalid_argument("level");
    const int s=16>>k.level;
    for(int v:k.offset) if(v<0 || v>16-s || v%s!=0) throw std::invalid_argument("offset");
    if(k.height_ticks<0||k.height_ticks>s)throw std::invalid_argument("height");
    return s;
}
inline int extent(const CellKey& k,int axis){const int s=edge(k);return axis==1&&k.height_ticks?k.height_ticks:s;}
inline Box box_of(const CellKey& k) {
    if(k.level<0)throw std::invalid_argument("macro box");
    Box b; b.lo=k.offset;
    for(int i=0;i<3;++i) b.hi[i]=b.lo[i]+extent(k,i);
    return b;
}
inline std::array<std::int64_t,3> global_lo(const CellKey& k) {
    (void)edge(k); std::array<std::int64_t,3> p{};
    for(int i=0;i<3;++i) p[i]=std::int64_t(k.root[i])*16+k.offset[i];
    return p;
}
inline std::array<CellKey,8> children(const CellKey& k) {
    if(k.level<0||k.height_ticks)throw std::invalid_argument("lab children");
    const int s=edge(k)/2; if(!s) throw std::invalid_argument("minimum cell");
    std::array<CellKey,8> out{};
    for(int n=0;n<8;++n) { auto c=k; ++c.level;
        for(int i=0;i<3;++i) c.offset[i]+=((n>>i)&1)*s;
        out[n]=c;
    } return out;
}
struct Leaf { CellKey key; Bounds bounds; };
enum class RefineState { Pending, Unknown, Stale, Complete, ResourceLimit };
class Refinement {
    std::uint64_t revision_;
    std::size_t limit_;
    std::vector<CellKey> pending_;
    std::vector<Leaf> leaves_;
    RefineState state_=RefineState::Pending;
public:
    Refinement(std::array<std::int32_t,3> root,std::uint64_t revision,std::size_t limit=4096):revision_(revision),limit_(limit),pending_{CellKey{root,{0,0,0},0}} {
        if(!limit || limit>4096) throw std::invalid_argument("leaf limit");
    }
    RefineState advance(const FieldCell& field,std::uint64_t current,std::size_t budget) {
        if(state_==RefineState::Stale || current!=revision_) { state_=RefineState::Stale; return state_; }
        if(!field.available || field.revision!=revision_) { state_=RefineState::Unknown; return state_; }
        while(budget && !pending_.empty()) {
            const auto k=pending_.back(); const auto b=classify(field,box_of(k),revision_); --budget;
            if(b.state==Geometry::Unknown) return state_=RefineState::Unknown;
            if(b.state==Geometry::Mixed && k.level<4) {
                if(leaves_.size()+pending_.size()+7>limit_) return state_=RefineState::ResourceLimit;
                const auto kids=children(k); pending_.reserve(pending_.size()+7); pending_.pop_back();
                for(auto it=kids.rbegin();it!=kids.rend();++it) pending_.push_back(*it);
            } else { leaves_.push_back({k,b}); pending_.pop_back(); }
        }
        return state_=pending_.empty()?RefineState::Complete:RefineState::Pending;
    }
    const std::vector<Leaf>* result() const { return state_==RefineState::Complete?&leaves_:nullptr; }
    std::size_t pending_count() const {return pending_.size();}
};
}
