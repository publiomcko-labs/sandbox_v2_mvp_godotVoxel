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
    std::map<Id,std::map<Key,Id>> published_;
    std::size_t published_count_=0;
    std::uint64_t revision_;
    std::size_t limit_;
    bool stale_=false;
    std::map<Key,Id> staged_;
    Id staging_owner_=0;
    static bool overlap(const Key& a,const Key& b){
        for(int i=0;i<3;++i)if(a.first[i]+a.second<=b.first[i]||b.first[i]+b.second<=a.first[i])return false;
        return true;
    }
public:
    explicit DomainOwnership(std::uint64_t revision,std::size_t limit=262144):revision_(revision),limit_(limit){
        if(!limit||limit>262144)throw std::invalid_argument("ownership limit");
    }
    bool valid(std::uint64_t current){if(current!=revision_)stale_=true;return !stale_;}
    void cancel_claim(){staged_.clear();staging_owner_=0;}
    bool begin_claim(Id owner,std::size_t count,std::uint64_t current){
        if(!valid(current)||staging_owner_||!owner||!count||count>limit_-size())return false;
        staging_owner_=owner;return true;
    }
    ClaimState stage_cell(const CellKey& k,std::uint64_t current){
        if(!valid(current))return ClaimState::Stale;
        if(!staging_owner_)return ClaimState::Invalid;
        if(staged_.size()>=limit_-size())return ClaimState::ResourceLimit;
        Key key;
        try{key={global_lo(k),edge(k)};}catch(const std::invalid_argument&){return ClaimState::Invalid;}
        const auto conflict=[&](const auto& index){
            for(int l=0;l<=k.level;++l){
                auto p=k;p.level=l;const int n=16>>l;
                for(auto& v:p.offset)v=(v/n)*n;
                if(index.count({global_lo(p),n}))return true;
            }
            for(auto it=index.lower_bound({key.first,0});it!=index.end()&&it->first.first[0]<key.first[0]+key.second;++it)
                if(overlap(key,it->first))return true;
            return false;
        };
        if(conflict(cells_)||conflict(staged_))return ClaimState::Conflict;
        for(const auto& entry:published_)if(conflict(entry.second))return ClaimState::Conflict;
        staged_.emplace(key,staging_owner_);return ClaimState::Accepted;
    }
    bool commit_claim(std::uint64_t current){
        if(!valid(current)||!staging_owner_||staged_.empty())return false;
        if(published_.count(staging_owner_)||published_.size()>=16)return false;
        const auto count=staged_.size();
        published_.try_emplace(staging_owner_).first->second.swap(staged_);
        published_count_+=count;staging_owner_=0;return true;
    }
    ClaimState claim(Id owner,const std::vector<CellKey>& leaves,std::uint64_t current){
        if(!valid(current))return ClaimState::Stale;
        if(staging_owner_||!owner||leaves.empty())return ClaimState::Invalid;
        if(leaves.size()>limit_-size())return ClaimState::ResourceLimit;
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
            for(const auto& entry:published_)if(exact_conflict(entry.second))return ClaimState::Conflict;
            staged.emplace(key,owner);
        }
        cells_.merge(staged);return ClaimState::Accepted;
    }
    std::optional<Id> owner_at(const Point& p,std::uint64_t current){
        if(!valid(current))return std::nullopt;
        for(int s=1;s<=16;s*=2){Point lo{};for(int i=0;i<3;++i){const auto rem=p[i]%s;const auto delta=rem<0?rem+s:rem;if(p[i]<std::numeric_limits<std::int64_t>::min()+delta)return std::nullopt;lo[i]=p[i]-delta;}
            const auto it=cells_.find({lo,s});if(it!=cells_.end())return it->second;
            for(const auto& entry:published_){const auto found=entry.second.find({lo,s});if(found!=entry.second.end())return found->second;}}
        return std::nullopt;
    }
    std::size_t size()const{return cells_.size()+published_count_;}
};
}
