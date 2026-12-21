#include "clean_hydraulics/scout_destination_slide.hpp"
#include <chrono>
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_SLIDE_BUDGET FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);
    auto level=[](std::uint64_t,DomainLifecycle::Token){return std::optional<std::int64_t>{336};};
    std::vector<ScoutSinkDeclaration> sinks;
    for(std::uint64_t i=1;i<=256;++i){
        ScoutSinkDeclaration d;d.id=i;d.material=9;d.revision=7;d.generation=1;
        d.cell={{100,20,0},{0,0,0},0};d.authorized=true;d.available=true;sinks.push_back(d);
    }
    const std::array<double,3> normal{0,1,0};
    std::vector<double> times;times.reserve(10000);
    for(int i=0;i<10000;++i){
        const double sign=i%2?1.0:-1.0;
        const ScoutMotion m{{sign*(1.0-0.000001),20.5,0.5},{sign*0.5,0,0}};
        const auto t=std::chrono::steady_clock::now();
        const auto hit=scout_destination_slide_interval(dom,m,normal,10,1,0,0.1,1,9,7,1,sinks,level);
        times.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-t).count());
        CHECK(hit.kind==ScoutEncounter::Clear);
    }
    std::sort(times.begin(),times.end());
    std::cout<<"C5_SLIDE_BUDGET samples="<<times.size()<<" p99_us="<<times[9899]<<" peak_us="<<times.back()<<std::endl;
    const ScoutMotion m{{0.875,20.5,0.5},{0.5,0,0}};
    CHECK(scout_destination_slide_interval(dom,m,normal,10,0,0,0.5,1,9,7,1,sinks,level).kind==ScoutEncounter::Ambiguous);
    sinks.push_back(sinks.front());
    CHECK(scout_destination_slide_interval(dom,m,normal,10,0,0,0.05,1,9,7,1,sinks,level).kind==ScoutEncounter::Unknown);
    std::cout<<"C5_SLIDE_BUDGET PASS signed boundaries declaration cap interval cap"<<std::endl;
}
