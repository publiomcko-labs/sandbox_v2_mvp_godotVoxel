#include "clean_hydraulics/scout_retry.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutRequest r;r.source=1;r.mouth=1;r.revision=7;r.generation=1;
    r.start={8,328,8};r.outward={1,0,0};r.speed=4;
    ScoutScheduler q(7,1,1);ScoutRetry retry(7);
    CHECK(retry.park(r,11)&&!retry.park(r,11));
    CHECK(!retry.wake(q,1,1,7,1,11)&&q.size()==0);
    auto other=r;other.mouth=2;
    CHECK(q.submit(other)==ScoutSubmit::Accepted);
    CHECK(!retry.wake(q,1,1,7,1,12)&&retry.size()==1);
    CHECK(q.finish(other));
    CHECK(retry.wake(q,1,1,7,1,12)&&retry.size()==0);
    CHECK(!retry.wake(q,1,1,7,1,12));
    CHECK(q.activate().has_value()&&q.finish(r));
    CHECK(retry.park(r,12));
    CHECK(!retry.wake(q,1,1,7,2,13)&&retry.size()==0);
    CHECK(retry.park(r,13));retry.observe(8);
    CHECK(retry.size()==0&&!retry.wake(q,1,1,7,1,14));
    ScoutBudget budget(1024,1,1);
    {
        ScoutRetry shared(7,budget);
        CHECK(shared.park(r,11,100)&&budget.metrics().pending==1&&budget.metrics().bytes==512);
        CHECK(!shared.park(other,11,101));
        CHECK(shared.wake(q,1,1,7,1,12)&&budget.metrics().pending==0);
        CHECK(q.finish(r));
        CHECK(shared.park(r,12,100));
        shared.observe(8);CHECK(budget.metrics().bytes==0);
    }
    {ScoutRetry shared(7,budget);CHECK(shared.park(r,11,100));}
    CHECK(budget.metrics().bytes==0&&budget.metrics().pending==0);
    {
        ScoutRetry shared(7,budget);
        CHECK(shared.park(r,11,100));
        std::uint64_t adopted=0;
        auto adopt=[&](std::uint64_t id){adopted=id;return true;};
        CHECK(!shared.wake_transfer(q,r,11,adopt));
        CHECK(q.submit(other)==ScoutSubmit::Accepted);
        CHECK(!shared.wake_transfer(q,r,12,adopt)&&shared.size()==1);
        CHECK(q.finish(other));
        CHECK(!shared.wake_transfer(q,r,12,[](std::uint64_t){return false;}));
        CHECK(q.size()==0&&shared.size()==1);
        auto fresh=r;fresh.speed=5;
        CHECK(shared.wake_transfer(q,fresh,12,adopt));
        CHECK(adopted==100&&shared.size()==0&&budget.metrics().pending==1);
        const auto activated=q.activate();
        CHECK(activated&&activated->speed==5);
        CHECK(q.finish(fresh)&&budget.release(adopted));
        CHECK(budget.metrics().bytes==0);
    }
    std::cout<<"SCOUT_RETRY PASS"<<std::endl;
}
