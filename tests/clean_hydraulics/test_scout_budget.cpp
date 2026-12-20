#include "clean_hydraulics/scout_budget.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT4C FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutBudget b(100,1,2,4);
    CHECK(b.reserve(1,40,true)&&!b.reserve(2,1,true));
    CHECK(b.reserve(2,30,false)&&b.reserve(3,30,false));
    CHECK(!b.reserve(4,1,false)&&b.metrics().peak_bytes==100);
    CHECK(b.release(2)&&b.metrics().bytes==70);
    CHECK(b.release(1)&&b.metrics().active==0);
    CHECK(!b.release(2)&&!b.reserve(3,1,false));
    const auto t=ScoutBudget::Clock::time_point{};
    CHECK(!b.consume(1,t));
    b.begin_frame(t);
    CHECK(b.consume(3,t)&&!b.consume(2,t)&&b.consume(1,t));
    CHECK(!b.consume(1,t)&&b.metrics().operations==4);
    b.begin_frame(t);
    CHECK(!b.consume(1,t+std::chrono::milliseconds(2)));
    CHECK(b.consume(1,t+std::chrono::microseconds(1999)));
    CHECK(b.metrics().peak_bytes==100);
    CHECK(b.reserve_storage(4,70));
    CHECK(b.metrics().bytes==100&&b.metrics().pending==1&&b.metrics().active==0);
    CHECK(!b.reserve_storage(3,1)&&!b.reserve(4,1,true));
    CHECK(!b.reserve_storage(5,1)&&!b.release(4));
    CHECK(b.release_storage(4)&&!b.release_storage(4));
    CHECK(b.metrics().bytes==30);
    std::cout<<"SCOUT4C PASS"<<std::endl;
}
