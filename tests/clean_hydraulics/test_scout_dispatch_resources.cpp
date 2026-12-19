#include "clean_hydraulics/scout_dispatch.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT5A FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutScheduler q(7,1,1);ScoutBudget b(100,1,2,4);ScoutDispatch d(q,b,42,40);
    ScoutRequest r;r.source=1;r.mouth=1;r.revision=7;r.generation=1;r.outward={1,0,0};
    CHECK(q.submit(r)==ScoutSubmit::Accepted);
    const auto t=ScoutBudget::Clock::time_point{};auto now=[&]{return t;};
    auto work=[](const ScoutRequest&){return ScoutWork::Continue;};
    b.begin_frame(t);
    CHECK(b.reserve(99,70,true));
    CHECK(d.advance(work,now,1)==0&&q.active()==0);
    CHECK(b.release(99));
    CHECK(d.advance(work,now,1)==1&&b.metrics().bytes==40);
    r.mouth=2;CHECK(q.submit(r)==ScoutSubmit::Accepted);
    CHECK(d.advance([](const ScoutRequest&){return ScoutWork::Suspend;},now,1)==1);
    CHECK(q.size()==1&&q.active()==0&&b.metrics().bytes==0);
    CHECK(d.advance(work,now,1)==1&&b.metrics().bytes==40);
    d.observe(8);CHECK(q.size()==0&&b.metrics().bytes==0);
    std::cout<<"SCOUT5A PASS"<<std::endl;
}
