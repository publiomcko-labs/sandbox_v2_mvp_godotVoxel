#include "clean_hydraulics/publication.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);
    FieldCell f;f.available=true;f.revision=7;f.corners.fill(10);
    const DependencyRoot root{0,0,0};const CellKey cell{root,{0,0,0},0};
    auto get=[&](const DependencyRoot&){return f;};
    CHECK(dom.version()==1);
    CHECK(dom.publish(1,{cell},{{root,f}},get,7)==ClaimState::Accepted);
    const auto published=dom.version();CHECK(published==2);
    CHECK(dom.publish(1,{cell},{{root,f}},get,7)==ClaimState::Invalid&&dom.version()==published);
    dom.suspend(1,7);const auto suspended=dom.version();CHECK(suspended>published&&!dom.token(1));
    dom.suspend(1,7);CHECK(dom.version()==suspended);
    CHECK(dom.resume(1,get,7,1)==DependencyState::Ready);
    const auto resumed=dom.version();CHECK(resumed>suspended&&dom.token(1));
    CHECK(!dom.observe(8)&&dom.version()>resumed);
    const auto stale=dom.version();CHECK(!dom.observe(8)&&dom.version()==stale);
    std::cout<<"SCOUT_DOM_VERSION PASS"<<std::endl;
}
