#include "clean_hydraulics/scout_arbitration.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    for(std::size_t budget:{1u,7u,4096u}){
        ScoutArbitration a(1,7,1);bool available=false;int reads=0;
        auto probe=[&](double lo,double hi)->ScoutEncounterResult{
            ++reads;
            if(lo<0.5&&hi>0.5)return {ScoutEncounter::Ambiguous,0};
            if(hi<=0.5)return available?ScoutEncounterResult{ScoutEncounter::Receiver,2}:ScoutEncounterResult{ScoutEncounter::Unknown,0};
            return {ScoutEncounter::Sink,3};
        };
        while(a.advance(probe,7,1,budget)==ScoutArbitrationState::Pending){}
        CHECK(a.result().id==0);const int before=reads;
        CHECK(a.advance(probe,7,1,budget)==ScoutArbitrationState::Waiting&&reads==before);
        available=true;a.availability_event();
        CHECK(a.advance(probe,7,1,budget)==ScoutArbitrationState::Candidate&&a.result().id==2);
        CHECK(a.advance(probe,8,1,budget)==ScoutArbitrationState::Stale&&a.result().id==0);
    }
    ScoutArbitration a(1,7,1);
    CHECK(a.advance([](double,double){return ScoutEncounterResult{ScoutEncounter::Ambiguous,0};},7,1,4096)==ScoutArbitrationState::Unresolved);
    std::cout<<"SCOUT_ARBITRATION PASS"<<std::endl;
}
