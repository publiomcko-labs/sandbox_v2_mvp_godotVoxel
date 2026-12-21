#include "clean_hydraulics/scout_contact_approach.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_APPROACH FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    FieldCell f;f.available=true;f.revision=7;
    for(int i=0;i<8;++i)f.corners[i]=static_cast<float>(i%2)-0.5f;
    const ScoutMotion m{{0.25,0.875,0.5},{0.5,-1,0}};
    const auto c=scout_contact_approach(f,m,10,0.5,0.05,0.25,7);
    CHECK(c);
    CHECK(c->time>0.05&&c->time<c->crossing.free_time);
    CHECK(c->incoming.position==c->tangent.position);
    const auto expected=scout_ballistic(m,10,c->time);
    CHECK(expected.position==c->incoming.position&&expected.velocity==c->incoming.velocity);
    CHECK(c->clearance>=0.002&&c->clearance<0.002001);
    CHECK(c->tangent.velocity[0]==0.25&&c->tangent.velocity[1]==0);
    CHECK(!scout_contact_approach(f,m,10,0.5,0.05,0.25,8));
    CHECK(!scout_contact_approach(f,m,10,0.5,0.05,0.1,7));
    CHECK(!scout_contact_approach(f,m,10,1.1,0.05,0.25,7));
    auto curved=f;curved.corners[7]+=0.125f;
    CHECK(!scout_contact_approach(curved,m,10,0.5,0.05,0.25,7));
    auto missing=f;missing.available=false;
    CHECK(!scout_contact_approach(missing,m,10,0.5,0.05,0.25,7));
    auto edge=m;edge.position[0]=0.95;
    CHECK(!scout_contact_approach(f,edge,10,0.5,0.05,0.25,7));
    std::cout<<"C5_APPROACH PASS continuity time tangent clearance stale unknown curved edge"<<std::endl;
}
