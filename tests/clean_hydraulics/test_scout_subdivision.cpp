#include "clean_hydraulics/scout_subdivision.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT1D FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    bool wall=false,unknown=false;
    auto get=[&](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=!(unknown&&k[0]==2);f.revision=7;
        f.corners.fill(wall&&k[0]==2?-1.0f:1.0f);return f;
    };
    auto run=[&](ScoutArcProof& p,std::size_t budget){
        for(int i=0;i<200000;++i){
            const auto s=p.advance(get,7,budget);
            if(s!=PathState::Pending)return s;
        }
        return PathState::Pending;
    };
    for(std::size_t b:{1u,7u,4096u}){
        ScoutArcProof p({8,8,8},{10,0,0},{0,0,0},1,7);
        CHECK(run(p,b)==PathState::Free);
        CHECK(p.advance(get,8,b)==PathState::Stale);
    }
    unknown=true;
    ScoutArcProof p({8,8,8},{10,0,0},{0,0,0},1,7);
    CHECK(run(p,7)==PathState::Unknown);
    unknown=false;
    CHECK(run(p,7)==PathState::Free);
    wall=true;
    ScoutArcProof blocked({8,8,8},{10,0,0},{0,0,0},1,7);
    CHECK(run(blocked,7)==PathState::Inconclusive);
    std::cout<<"SCOUT1D PASS"<<std::endl;
}
