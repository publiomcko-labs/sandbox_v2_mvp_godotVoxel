#include "clean_hydraulics/scout_retry.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutRequest a;a.source=1;a.mouth=2;a.revision=7;a.generation=3;a.outward={1,0,0};a.material=5;
    auto b=a;b.material=6;
    ScoutScheduler q(7);ScoutRetry retry(7);
    CHECK(q.submit(a)==ScoutSubmit::Accepted);
    CHECK(q.submit(b)==ScoutSubmit::Accepted);
    CHECK(q.submit(a)==ScoutSubmit::Duplicate);
    CHECK(q.activate()->material==5);
    CHECK(q.finish(a));
    CHECK(q.activate()->material==6);
    CHECK(q.finish(b));
    CHECK(retry.park(a,1)&&retry.park(b,1));
    CHECK(!retry.wake(q,1,2,7,3,2));
    CHECK(retry.wake(q,1,2,7,3,2,6));
    CHECK(retry.size()==1&&q.activate()->material==6);
    CHECK(retry.wake(q,1,2,7,3,2,5));
    CHECK(q.activate()->material==5);
    std::cout<<"SCOUT_MATERIAL_IDENTITY PASS"<<std::endl;
}
