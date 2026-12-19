#pragma once
#include "adaptive.hpp"
#include "lifecycle.hpp"
#include <map>
namespace sandbox::clean_hydraulics {
using DependencyRoot=std::array<std::int32_t,3>;
enum class DependencyState { Pending, Ready, Unknown, Changed, Stale, Limit };
// Record every field read, including negative proofs and interpolation corners.
// Caller must seal only after the entire producer has completed.
class Dependencies {
    std::uint64_t revision_;
    std::size_t limit_;
    std::map<DependencyRoot,std::array<float,8>> fields_;
    decltype(fields_)::const_iterator cursor_;
    bool sealed_=false;
    DependencyState state_=DependencyState::Pending;
public:
    explicit Dependencies(std::uint64_t revision,std::size_t limit=32768):revision_(revision),limit_(limit){if(!limit||limit>262144)throw std::invalid_argument("dependency limit");}
    Dependencies(const Dependencies&)=delete;
    Dependencies& operator=(const Dependencies&)=delete;
    DependencyState state()const{return state_;}
    std::size_t size()const{return fields_.size();}
    bool record(const DependencyRoot& root,const FieldCell& field){
        if(sealed_||state_==DependencyState::Changed||state_==DependencyState::Stale||state_==DependencyState::Limit)return false;
        if(classify(field,Box{},revision_).state==Geometry::Unknown)return false;
        const auto it=fields_.find(root);
        if(it!=fields_.end()){if(it->second!=field.corners){state_=DependencyState::Changed;return false;}return true;}
        if(fields_.size()==limit_){state_=DependencyState::Limit;return false;}
        fields_.emplace(root,field.corners);return true;
    }
    bool seal(){if(sealed_||fields_.empty()||state_!=DependencyState::Pending)return false;sealed_=true;cursor_=fields_.cbegin();return true;}
    void invalidate(DomainLifecycle& life,std::uint64_t current){
        life.observe(current,false);
        if(current!=revision_){state_=DependencyState::Stale;return;}
        if(sealed_&&state_!=DependencyState::Changed&&state_!=DependencyState::Stale&&state_!=DependencyState::Limit){cursor_=fields_.cbegin();state_=DependencyState::Pending;}
    }
    template<class Provider> DependencyState advance(Provider&& get,DomainLifecycle& life,std::uint64_t current,std::size_t budget){
        if(current!=revision_){invalidate(life,current);return state_;}
        if(!sealed_||state_==DependencyState::Changed||state_==DependencyState::Stale||state_==DependencyState::Limit||state_==DependencyState::Ready)return state_;
        life.observe(current,false);
        while(budget&&cursor_!=fields_.cend()){
            --budget;const auto f=get(cursor_->first);
            if(classify(f,Box{},revision_).state==Geometry::Unknown){cursor_=fields_.cbegin();return state_=DependencyState::Unknown;}
            if(f.corners!=cursor_->second)return state_=DependencyState::Changed;
            ++cursor_;
        }
        if(cursor_!=fields_.cend())return state_=DependencyState::Pending;
        life.observe(current,true);
        // Certification/publication remains the producer's responsibility.
        return state_=DependencyState::Ready;
    }
};
}
