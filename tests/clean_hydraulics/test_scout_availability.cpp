#include "clean_hydraulics/scout_availability.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);Ledger ledger;ScoutScheduler queue(7);ScoutRetry retry(7);
    FieldCell f;f.available=true;f.revision=7;f.corners.fill(10);
    const DependencyRoot root{0,0,0};const CellKey cell{root,{0,0,0},0};
    auto get=[&](const DependencyRoot&){return f;};
    CHECK(dom.publish(1,{cell},{{root,f}},get,7)==ClaimState::Accepted);
    ScoutSnapshot snapshot(dom,ledger,7);
    ScoutRequest r;r.source=1;r.mouth=2;r.material=5;r.revision=7;r.generation=dom.token(1)->generation;r.outward={1,0,0};
    CHECK(retry.park(r,snapshot.sync(7)));
    for(int i=0;i<100;++i)CHECK(snapshot.sync(7)==1&&queue.size()==0&&retry.size()==1);
    CHECK(scout_availability_wake(snapshot,dom,retry,queue,1,2,5,7));
    CHECK(queue.size()==1&&retry.size()==0);
    CHECK(!scout_availability_wake(snapshot,dom,retry,queue,1,2,5,7));
    CHECK(queue.finish(r));
    CHECK(retry.park(r,snapshot.sync(7)));
    dom.suspend(1,7);
    CHECK(dom.resume(1,get,7,1)==DependencyState::Ready);
    CHECK(!scout_availability_wake(snapshot,dom,retry,queue,1,2,5,7));
    CHECK(retry.size()==0&&queue.size()==0);
    std::cout<<"SCOUT_AVAILABILITY PASS"<<std::endl;
}
