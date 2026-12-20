#pragma once
#include "scout_geo.hpp"
#include <set>
namespace sandbox::clean_hydraulics {
// Session owner supplies retain/release callbacks and a unique owner ID.
// No new reads once retirement starts; failed release remains outstanding.
class ScoutGeoLease {
    std::uint64_t owner_,revision_,generation_;
    std::size_t limit_;
    std::set<DependencyRoot> roots_;
    bool retiring_=false;
public:
    ScoutGeoLease(std::uint64_t owner,std::uint64_t revision,std::uint64_t generation,
        std::size_t limit=32768):owner_(owner),revision_(revision),generation_(generation),limit_(limit){
        if(!owner||!generation||!limit||limit>32768)throw std::invalid_argument("scout geo lease");
    }
    ScoutGeoLease(const ScoutGeoLease&)=delete;
    ScoutGeoLease& operator=(const ScoutGeoLease&)=delete;
    template<class Capture,class Current,class Retain>
    FieldCell read(Capture&& capture,Current&& current,Retain&& retain,const DependencyRoot& root){
        FieldCell unknown;unknown.revision=revision_;
        if(retiring_||current()!=generation_)return unknown;
        auto register_root=[&](std::uint64_t owner,const DependencyRoot& r,std::uint64_t gen){
            if(roots_.count(r))return true;
            if(roots_.size()>=limit_)return false;
            const auto inserted=roots_.insert(r);
            if(!retain(owner,r,gen)){roots_.erase(inserted.first);return false;}
            return true;
        };
        return scout_geo7_owned_read(capture,current,register_root,root,revision_,generation_,owner_);
    }
    void retire(){retiring_=true;}
    template<class Release> std::size_t drain(Release&& release,std::size_t budget){
        if(!retiring_)return 0;
        std::size_t count=0;
        while(!roots_.empty()&&count<budget){
            const auto it=roots_.begin();
            if(!release(owner_,*it))break;
            roots_.erase(it);++count;
        }
        return count;
    }
    bool drained()const{return retiring_&&roots_.empty();}
    std::size_t size()const{return roots_.size();}
};
}
