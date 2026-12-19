#include "clean_hydraulics/scout_rest.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2E2 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    int reads=0;bool available=true;
    auto get=[&](const std::array<std::int32_t,3>& k){
        ++reads;FieldCell f;f.available=available;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-0.5);
        return f;
    };
    ScoutMotion m{{0.5,0.625,0.5},{0,0,0}};
    ScoutRest rest(7,1);
    CHECK(rest.advance(get,m,0.25,9.81,0.01,0.01,7,1)==ScoutRestState::DormantCandidate);
    const int before=reads;
    for(int i=0;i<10000;++i)
        CHECK(rest.advance(get,m,0.25,9.81,0.01,0.01,7,1)==ScoutRestState::DormantCandidate);
    CHECK(reads==before);
    CHECK(rest.observe(7,1,false)==ScoutRestState::PendingUnknown);
    CHECK(rest.observe(7,1,true)==ScoutRestState::PendingUnknown);
    CHECK(rest.observe(8,1,true)==ScoutRestState::Stale);
    CHECK(rest.observe(7,1,true)==ScoutRestState::Stale);
    ScoutRest moving(7,1);m.velocity={1,0,0};
    CHECK(moving.advance(get,m,0.25,9.81,0.01,0.01,7,1)==ScoutRestState::Exploring);
    CHECK(moving.observe(7,2,true)==ScoutRestState::Stale);
    ScoutRest unknown(7,1);available=false;
    CHECK(unknown.advance(get,m,0.25,9.81,0.01,0.01,7,1)==ScoutRestState::PendingUnknown);
    std::cout<<"SCOUT2E2 PASS"<<std::endl;
}
