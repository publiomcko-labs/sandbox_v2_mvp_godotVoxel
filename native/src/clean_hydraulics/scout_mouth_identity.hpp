#pragma once
#include "mouth.hpp"
#include <map>
#include <optional>
namespace sandbox::clean_hydraulics {
// Session-owned registry. IDs are never recycled; scan order is irrelevant.
// Identity is scoped to a certified source generation, not a topology match
// across edits. The canonical anchor identifies a connected coplanar mouth.
class ScoutMouthIdentity {
    using Key=std::tuple<std::uint64_t,std::uint64_t,std::uint64_t,int,int,BoundaryPoint>;
    std::map<Key,std::uint64_t> ids_;
    std::map<std::uint64_t,Key> reverse_;
    std::uint64_t next_=0;
    std::optional<Key> cursor_;
    std::size_t limit_;
public:
    explicit ScoutMouthIdentity(std::size_t limit=32768):limit_(limit){
        if(!limit||limit>32768)throw std::invalid_argument("mouth identity limit");
    }
    ScoutMouthIdentity(const ScoutMouthIdentity&)=delete;
    ScoutMouthIdentity& operator=(const ScoutMouthIdentity&)=delete;
    std::optional<std::uint64_t> identify(std::uint64_t source,std::uint64_t revision,
        std::uint64_t generation,const Mouth& mouth){
        if(!source||!generation||mouth.axis<0||mouth.axis>2||
           (mouth.direction!=1&&mouth.direction!=-1)||!mouth.area_tiles)return {};
        const Key key{source,revision,generation,mouth.axis,mouth.direction,mouth.anchor};
        const auto it=ids_.find(key);
        if(it!=ids_.end())return it->second;
        if(ids_.size()>=limit_||next_==std::numeric_limits<std::uint64_t>::max())return {};
        const auto id=next_+1;
        ids_.emplace(key,id);
        try{reverse_.emplace(id,key);}catch(...){ids_.erase(key);throw;}
        next_=id;return id;
    }
    // Explicit retirement only: caller must retire all references first.
    // Preserve the monotonic ID counter even when reclaiming storage.
    void retire_all(){ids_.clear();reverse_.clear();cursor_.reset();}
    template<class Current> std::size_t retire_stale(Current&& current,std::size_t limit){
        std::size_t removed=0,visited=0;
        auto it=cursor_?ids_.upper_bound(*cursor_):ids_.begin();
        for(;it!=ids_.end()&&visited<limit;){
            cursor_=it->first;
            ++visited;
            if(!current(std::get<0>(it->first),std::get<1>(it->first),std::get<2>(it->first))){
                reverse_.erase(it->second);it=ids_.erase(it);++removed;
            }else ++it;
        }
        if(it==ids_.end())cursor_.reset();
        return removed;
    }
    struct Anchor {int axis;int direction;BoundaryPoint point;};
    std::optional<Anchor> anchor(std::uint64_t source,std::uint64_t revision,std::uint64_t generation,std::uint64_t id)const{
        const auto it=reverse_.find(id);
        if(it==reverse_.end())return {};
        const auto& key=it->second;
        if(std::get<0>(key)!=source||std::get<1>(key)!=revision||std::get<2>(key)!=generation)return {};
        return Anchor{std::get<3>(key),std::get<4>(key),std::get<5>(key)};
    }
    std::size_t size()const{return ids_.size();}
};
}
