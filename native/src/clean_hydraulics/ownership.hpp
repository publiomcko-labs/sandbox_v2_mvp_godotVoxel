#pragma once
#include "capacity.hpp"
#include <map>
#include <optional>
namespace sandbox::clean_hydraulics {
// Snapshot registry. Caller supplies certified FREE leaves of one revision.
// Half-open cells partition space; membership is not a live SDF query.
enum class ClaimState { Accepted, Conflict, Stale, ResourceLimit, Invalid };
class DomainOwnership {
    using Point=std::array<std::int64_t,3>;
    using Key=std::pair<Point,int>;
    using Id=std::uint64_t;
    std::map<Key,Id> cells_;
    std::uint64_t revision_;
    std::size_t limit_;
    bool stale_=false;
    static bool overlap(const Key& a,const Key& b){
        for(int i=0;i<3;++i)if(a.first[i]+a.second<=b.first[i]||b.first[i]+b.second<=a.first[i])return false;
        return true;
    }
public:
    explicit DomainOwnership(std::uint64_t revision,std::size_t limit=262144):revision_(revision),limit_(limit){
        if(!limit||limit>262144)throw std::invalid_argument("ownership limit");
    }
    bool valid(std::uint64_t current){if(current!=revision_)stale_=true;return !stale_;}
    ClaimState claim(Id owner,const std::vector<CellKey>& leaves,std::uint64_t current){
        if(!valid(current))return ClaimState::Stale;
        if(!owner||leaves.empty())return ClaimState::Invalid;
        if(leaves.size()>limit_-cells_.size())return ClaimState::ResourceLimit;
        std::map<Key,Id> staged;
        for(const auto& k:leaves){
            Key key;
            try{key={global_lo(k),edge(k)};}catch(const std::invalid_argument&){return ClaimState::Invalid;}
            const auto conflicts=[&](const auto& index){
                for(auto it=index.lower_bound({key.first,0});it!=index.end()&&it->first.first[0]<key.first[0]+key.second;++it)
                    if(overlap(key,it->first))return true;
                return false;
            };
            const auto exact_conflict=[&](const auto& index){
                for(int l=0;l<=k.level;++l){auto p=k;p.level=l;const int s=16>>l;for(auto& v:p.offset)v=(v/s)*s;
                    if(index.count({global_lo(p),s}))return true;}
                return conflicts(index);
            };
            if(exact_conflict(cells_)||exact_conflict(staged))return ClaimState::Conflict;
            staged.emplace(key,owner);
        }
        cells_.merge(staged);return ClaimState::Accepted;
    }
    std::optional<Id> owner_at(const Point& p,std::uint64_t current){
        if(!valid(current))return std::nullopt;
        for(int s=1;s<=16;s*=2){Point lo{};for(int i=0;i<3;++i){const auto rem=p[i]%s;const auto delta=rem<0?rem+s:rem;if(p[i]<std::numeric_limits<std::int64_t>::min()+delta)return std::nullopt;lo[i]=p[i]-delta;}
            const auto it=cells_.find({lo,s});if(it!=cells_.end())return it->second;}
        return std::nullopt;
    }
    std::size_t size()const{return cells_.size();}
};
}
