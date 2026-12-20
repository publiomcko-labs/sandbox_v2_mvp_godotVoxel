#include "clean_hydraulics/scout_dom.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);
    FieldCell f;f.available=true;f.revision=7;f.corners.fill(10);
    const DependencyRoot root{1,2,3};
    const CellKey cell{root,{0,0,0},0};
    auto get=[&](const DependencyRoot&){return f;};
    CHECK(dom.publish(1,{cell},{{root,f}},get,7)==ClaimState::Accepted);
    auto stock=[](std::uint64_t id,std::uint64_t mat)->std::optional<std::int64_t>{
        if(id==1&&mat==2)return 500001;
        return {};
    };
    CHECK(scout_dom_level(dom,1,2,7,stock)==40);
    CHECK(!scout_dom_level(dom,1,3,7,stock));
    CHECK(!scout_dom_level(dom,2,2,7,stock));
    auto excess=[](std::uint64_t,std::uint64_t){return std::optional<std::int64_t>{1000001};};
    CHECK(!scout_dom_level(dom,1,2,7,excess));
    // One finest leaf has exact volume 244.140625 mL.
    const DependencyRoot fine_root{4,2,3};
    const CellKey fine{fine_root,{0,0,0},4};
    CHECK(dom.publish(3,{fine},{{fine_root,f}},get,7)==ClaimState::Accepted);
    const auto token=dom.token(3);
    CHECK(token&&dom.capacity(3,*token,33)==244);
    CHECK(dom.required_capacity(3,*token,33)==245);
    auto floor_stock=[](std::uint64_t,std::uint64_t){return std::optional<std::int64_t>{244};};
    CHECK(scout_dom_level(dom,3,2,7,floor_stock)==32);
    dom.suspend(1,7);
    CHECK(!scout_dom_level(dom,1,2,7,stock));
    CHECK(dom.resume(1,get,7,1)==DependencyState::Ready);
    CHECK(scout_dom_level(dom,1,2,7,stock)==40);
    CHECK(!scout_dom_level(dom,1,2,8,stock));
    std::cout<<"SCOUT_DOM PASS"<<std::endl;
}
