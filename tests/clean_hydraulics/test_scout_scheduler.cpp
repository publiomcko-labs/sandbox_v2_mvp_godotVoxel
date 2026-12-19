#include "clean_hydraulics/scout_scheduler.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT4A FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutScheduler q(7,1,2);
    ScoutRequest a;a.source=1;a.mouth=9;a.revision=7;a.generation=1;a.outward={1,0,0};
    auto b=a;b.mouth=2;auto c=a;c.mouth=3;
    CHECK(q.submit(a)==ScoutSubmit::Accepted);
    CHECK(q.submit(a)==ScoutSubmit::Duplicate);
    CHECK(q.submit(b)==ScoutSubmit::Accepted);
    CHECK(q.submit(c)==ScoutSubmit::Limit);
    CHECK(q.activate()->mouth==9);
    CHECK(!q.activate());
    CHECK(q.suspend(a));
    CHECK(q.activate()->mouth==2);
    CHECK(!q.resume(a,false));
    CHECK(q.resume(a,true));
    CHECK(q.finish(b));
    CHECK(q.activate()->mouth==9);
    CHECK(q.finish(a));
    for(int i=0;i<10000;++i)CHECK(!q.activate());
    CHECK(q.submit(c)==ScoutSubmit::Accepted);
    q.observe(8);
    CHECK(q.size()==0&&!q.activate());
    CHECK(q.submit(c)==ScoutSubmit::Invalid);
    std::cout<<"SCOUT4A PASS"<<std::endl;
}
