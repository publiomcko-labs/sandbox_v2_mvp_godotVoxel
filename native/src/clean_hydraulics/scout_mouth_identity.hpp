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
    std::uint64_t next_=0;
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
        ids_.emplace(key,id);next_=id;return id;
    }
    std::size_t size()const{return ids_.size();}
};
}
