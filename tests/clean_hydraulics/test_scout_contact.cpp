#include "clean_hydraulics/scout_contact.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2C2 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    bool wall=true,available=true;
    auto get=[&](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=available;f.revision=7;f.corners.fill(wall&&k[0]>=1?-1.0f:1.0f);return f;
    };
    ScoutMotion start{{0.25,5.5,0.5},{2,0,0}};
    std::array<double,2> reference{};
    for(std::size_t b:{1u,7u,4096u}){
        ScoutContactBracket p(start,9.81,0.5,7);
        PathState s=PathState::Pending;
        for(int i=0;i<200000&&s==PathState::Pending;++i)s=p.advance(get,7,b);
        CHECK(s==PathState::Inconclusive&&p.bracket());
        const auto x=*p.bracket();
        CHECK(x[0]>0&&x[0]<0.375&&x[1]-x[0]<=0.5/4096);
        if(b==1)reference=x;else CHECK(x==reference);
        CHECK(p.advance(get,8,b)==PathState::Stale&&!p.bracket());
    }
    wall=false;
    ScoutContactBracket f(start,9.81,0.5,7);
    CHECK(f.advance(get,7,4096)==PathState::Free);
    CHECK(f.bracket()&&(*f.bracket())[0]==0.5);
    available=false;
    ScoutContactBracket u(start,9.81,0.5,7);
    CHECK(u.advance(get,7,4096)==PathState::Unknown&&!u.bracket());
    std::cout<<"SCOUT2C2 PASS"<<std::endl;
}
