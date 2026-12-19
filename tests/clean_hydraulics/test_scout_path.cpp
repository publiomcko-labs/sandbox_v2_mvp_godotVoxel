#include "clean_hydraulics/scout_path.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    auto field=[](float v){FieldCell f;f.available=true;f.revision=7;f.corners.fill(v);return f;};
    bool unknown=false,wall=false;
    auto get=[&](const std::array<std::int32_t,3>& k){
        if(k[0]==1&&unknown)return FieldCell{};
        return field(k[0]==1&&wall?-1.0f:1.0f);
    };
    for(std::size_t budget:{1u,7u,4096u}){
        ScoutEnvelopeProof p({8,8,8},{40,12,12},7);
        PathState s=PathState::Pending;
        for(int i=0;i<1000&&s==PathState::Pending;++i)s=p.advance(get,7,budget);
        assert(s==PathState::Free);
        assert(p.advance(get,8,budget)==PathState::Stale);
    }
    wall=true;
    ScoutEnvelopeProof blocked({8,8,8},{40,12,12},7);
    assert(blocked.advance(get,7,4096)==PathState::Blocked);
    wall=false;unknown=true;
    ScoutEnvelopeProof suspended({8,8,8},{40,12,12},7);
    assert(suspended.advance(get,7,4096)==PathState::Unknown);
    unknown=false;
    assert(suspended.advance(get,7,4096)==PathState::Free);
    auto mixed=[&](const std::array<std::int32_t,3>&){return field(0.0001f);};
    ScoutEnvelopeProof uncertain({8,8,8},{8,8,8},7);
    assert(uncertain.advance(mixed,7,4096)==PathState::Inconclusive);
    bool rejected=false;
    try{ScoutEnvelopeProof invalid({0,0,0},{65,0,0},7);(void)invalid;}catch(const std::invalid_argument&){rejected=true;}
    assert(rejected);
    std::cout<<"SCOUT1B PASS\n";
}
