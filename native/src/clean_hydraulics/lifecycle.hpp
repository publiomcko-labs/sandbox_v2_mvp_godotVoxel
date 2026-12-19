#pragma once
#include <cstdint>
#include <limits>
#include <stdexcept>
namespace sandbox::clean_hydraulics {
enum class DomainState { Discovering, Certified, Suspended, Stale, Exhausted };
// Single-threaded authority. Availability events must precede use; no SDF polling.
class DomainLifecycle {
public:
    struct Token { const DomainLifecycle* authority; std::uint64_t revision, generation; };
private:
    std::uint64_t revision_, generation_=1;
    DomainState state_=DomainState::Discovering;
    bool available_=false;
    bool bump(){if(generation_==std::numeric_limits<std::uint64_t>::max()){state_=DomainState::Exhausted;return false;}++generation_;return true;}
public:
    explicit DomainLifecycle(std::uint64_t revision):revision_(revision){}
    DomainLifecycle(const DomainLifecycle&)=delete;
    DomainLifecycle& operator=(const DomainLifecycle&)=delete;
    DomainState state()const{return state_;}
    Token token()const{return {this,revision_,generation_};}
    bool matches(Token t)const{return t.authority==this&&t.revision==revision_&&t.generation==generation_;}
    bool usable(Token t)const{return matches(t)&&available_&&state_==DomainState::Certified;}
    void observe(std::uint64_t revision,bool available){
        if(state_==DomainState::Exhausted||state_==DomainState::Stale)return;
        if(revision!=revision_){available_=false;if(bump())state_=DomainState::Stale;return;}
        if(available_!=available){available_=available;if(!bump())return;}
        if(!available_)state_=DomainState::Suspended;
        else if(state_==DomainState::Suspended)state_=DomainState::Discovering;
    }
    bool certify(Token t){if(!matches(t)||!available_||state_!=DomainState::Discovering)return false;if(!bump())return false;state_=DomainState::Certified;return true;}
    bool restart(std::uint64_t revision){if(state_!=DomainState::Stale||revision<=revision_)return false;if(!bump())return false;revision_=revision;available_=false;state_=DomainState::Discovering;return true;}
};
}
