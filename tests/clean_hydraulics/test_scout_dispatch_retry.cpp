#include "clean_hydraulics/scout_dispatch.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutRequest r;r.source=1;r.mouth=1;r.revision=7;r.generation=1;
    r.start={8,328,8};r.outward={1,0,0};r.speed=4;
    ScoutScheduler q(7);ScoutBudget b;ScoutRetry retry(7,b);
    ScoutDispatch dispatch(q,b,1,4096);dispatch.configure_retry(retry,11,2);
    const auto t=ScoutBudget::Clock::now();b.begin_frame(t);
    auto now=[&](){return t;};int calls=0;
    auto work=[&](const ScoutRequest&){++calls;return ScoutWork::Retry;};
    CHECK(q.submit(r)==ScoutSubmit::Accepted);
    CHECK(dispatch.advance(work,now,10)==1&&calls==1);
    CHECK(q.size()==0&&retry.size()==1&&b.metrics().active==0&&b.metrics().pending==1);
    CHECK(dispatch.advance(work,now,100)==0&&calls==1);
    CHECK(retry.wake(q,1,1,7,1,12));
    dispatch.configure_retry(retry,12,3);
    CHECK(dispatch.advance(work,now,10)==1&&calls==2&&retry.size()==1);
    dispatch.observe(8);
    CHECK(retry.size()==0&&b.metrics().bytes==0&&dispatch.retry_rejected()==0);
    std::cout<<"SCOUT_DISPATCH_RETRY PASS"<<std::endl;
}
