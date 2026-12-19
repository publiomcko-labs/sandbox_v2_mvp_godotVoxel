#include "clean_hydraulics/scout_budget.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT4C FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutBudget b(100,1,2,4);
    CHECK(b.reserve(40,true)&&!b.reserve(1,true));
    CHECK(b.reserve(30,false)&&b.reserve(30,false));
    CHECK(!b.reserve(1,false)&&b.metrics().peak_bytes==100);
    CHECK(b.release(30,false)&&b.metrics().bytes==70);
    CHECK(b.release(40,true)&&b.metrics().active==0);
    const auto t=ScoutBudget::Clock::time_point{};
    CHECK(!b.consume(1,t));
    b.begin_frame(t);
    CHECK(b.consume(3,t)&&!b.consume(2,t)&&b.consume(1,t));
    CHECK(!b.consume(1,t)&&b.metrics().operations==4);
    b.begin_frame(t);
    CHECK(!b.consume(1,t+std::chrono::milliseconds(2)));
    CHECK(b.consume(1,t+std::chrono::microseconds(1999)));
    CHECK(b.metrics().peak_bytes==100);
    std::cout<<"SCOUT4C PASS"<<std::endl;
}
