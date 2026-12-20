#include "clean_hydraulics/scout_geo.hpp"
#include <array>
#include <cassert>
using namespace sandbox::clean_hydraulics;
int main(){
    std::array<std::uint8_t,16> bytes{};
    DependencyRoot root{1,2,3};
    std::uint64_t g=7;
    int reads=0, registrations=0;
    bool allow=true, change=false;
    auto generation=[&]{return g;};
    auto retain=[&](std::uint64_t owner,const DependencyRoot& p,std::uint64_t expected){
        ++registrations;return allow&&owner==1&&p==root&&expected==g;
    };
    auto capture=[&](const DependencyRoot& p){
        ++reads;
        assert(registrations>=reads);
        auto snapshot=ScoutGeoCapture{p,3,true,bytes,g};
        if(change)++g;
        return snapshot;
    };
    auto read=[&]{return scout_geo7_owned_read(capture,generation,retain,root,3,7,1);};
    assert(classify(read(),Box{},3).state!=Geometry::Unknown);
    allow=false;
    assert(classify(read(),Box{},3).state==Geometry::Unknown);
    assert(reads==1);
    allow=true;change=true;
    assert(classify(read(),Box{},3).state==Geometry::Unknown);
    assert(reads==2);
    assert(classify(read(),Box{},3).state==Geometry::Unknown);
    assert(reads==2);
}
