#pragma once
#include "dependencies.hpp"
namespace sandbox::clean_hydraulics {
// Route every producer read through this adapter. Unknown during discovery
// poisons the attempt; restart rather than sealing an incomplete read set.
class ScoutDependencies {
    std::uint64_t revision_;
    Dependencies deps_;
    DomainLifecycle life_;
    bool failed_=false,sealed_=false;
public:
    explicit ScoutDependencies(std::uint64_t rev,std::size_t limit=32768):
        revision_(rev),deps_(rev,limit),life_(rev){}
    template<class Provider> auto recording(Provider& get){
        return [this,&get](const DependencyRoot& root)->FieldCell{
            if(failed_||sealed_)return {};
            const auto f=get(root);
            if(!deps_.record(root,f)){failed_=true;return {};}
            return f;
        };
    }
    bool seal(){
        if(failed_||sealed_)return false;
        sealed_=deps_.seal();return sealed_;
    }
    void invalidate(std::uint64_t rev){
        if(!sealed_)failed_=true;
        deps_.invalidate(life_,rev);
    }
    template<class Provider> DependencyState revalidate(Provider&& get,std::uint64_t rev,std::size_t budget){
        if(rev!=revision_){invalidate(rev);return DependencyState::Stale;}
        if(failed_||!sealed_)return DependencyState::Changed;
        const auto s=deps_.advance(get,life_,rev,budget);
        if(s==DependencyState::Ready&&!life_.usable(life_.token())&&!life_.certify(life_.token()))
            return DependencyState::Changed;
        return s;
    }
    bool usable()const{return !failed_&&sealed_&&deps_.state()==DependencyState::Ready&&life_.usable(life_.token());}
    std::uint64_t revision()const{return revision_;}
    std::size_t size()const{return deps_.size();}
};
}
