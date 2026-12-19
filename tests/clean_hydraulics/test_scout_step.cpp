#include "clean_hydraulics/scout_step.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2B FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutMotion start{{0.5,2.5,0.5},{1,0,0}};
    bool available=true,solid=false;
    auto get=[&](const std::array<std::int32_t,3>&){
        FieldCell f;f.available=available;f.revision=7;f.corners.fill(solid?-1.0f:1.0f);return f;
    };
    for(std::size_t b:{1u,7u,4096u}){
        ScoutStep s(start,9.81,0.25,7);
        CHECK(!s.result());
        PathState state=PathState::Pending;
        for(int i=0;i<10000&&state==PathState::Pending;++i){
            CHECK(!s.result());state=s.advance(get,7,b);
        }
        CHECK(state==PathState::Free&&s.result());
        CHECK(s.result()->position==scout_ballistic(start,9.81,s.duration()).position);
        CHECK(s.advance(get,8,b)==PathState::Stale&&!s.result());
    }
    available=false;
    ScoutStep u(start,9.81,0.25,7);
    CHECK(u.advance(get,7,4096)==PathState::Unknown&&!u.result());
    available=true;
    CHECK(u.advance(get,7,4096)==PathState::Unknown&&!u.result());
    solid=true;
    ScoutStep w(start,9.81,0.25,7);
    CHECK(w.advance(get,7,4096)==PathState::Inconclusive&&!w.result());
    CHECK(w.initial().position==start.position);
    std::cout<<"SCOUT2B PASS"<<std::endl;
}
