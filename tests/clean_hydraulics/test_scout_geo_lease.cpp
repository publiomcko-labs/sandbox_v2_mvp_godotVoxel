#include "clean_hydraulics/scout_geo_lease.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutGeoLease lease(42,7,3,2);
    std::uint64_t generation=3;
    std::size_t reads=0,retains=0;
    auto current=[&](){return generation;};
    auto capture=[&](const DependencyRoot& root){
        ++reads;return ScoutGeoCapture{root,7,false,{},generation};
    };
    auto retain=[&](std::uint64_t owner,const DependencyRoot&,std::uint64_t gen){
        ++retains;return owner==42&&gen==3;
    };
    const DependencyRoot a{0,0,0},b{1,0,0},c{2,0,0};
    CHECK(!lease.read(capture,current,retain,a).available);
    CHECK(!lease.read(capture,current,retain,a).available);
    CHECK(reads==2&&retains==1&&lease.size()==1);
    CHECK(!lease.read(capture,current,retain,b).available);
    CHECK(!lease.read(capture,current,retain,c).available);
    CHECK(reads==3&&retains==2&&lease.size()==2);
    generation=4;
    CHECK(!lease.read(capture,current,retain,a).available&&reads==3);
    lease.retire();generation=3;
    CHECK(!lease.read(capture,current,retain,a).available&&reads==3);
    CHECK(lease.drain([](std::uint64_t,const DependencyRoot&){return false;},1)==0);
    auto release=[](std::uint64_t owner,const DependencyRoot&){return owner==42;};
    CHECK(lease.drain(release,1)==1&&!lease.drained());
    CHECK(lease.drain(release,1)==1&&lease.drained());
    CHECK(lease.drain(release,1)==0);
    std::cout<<"SCOUT_GEO_LEASE PASS"<<std::endl;
}
