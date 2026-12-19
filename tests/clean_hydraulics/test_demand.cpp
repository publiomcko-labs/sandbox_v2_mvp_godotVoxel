#include "clean_hydraulics/demand.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    Envelope e{{0,0,0},{1,1,0}};bool available=true;
    auto field=[&](Root r){FieldCell f;f.available=available;f.revision=9;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)f.corners[z*4+x*2+y]=float(r[1]+y)-0.25f;
        return f;};
    DemandDiscovery a({0,8,0},e,9),b({0,8,0},e,9);
    auto run=[&](DemandDiscovery& d,int h,std::size_t budget){DemandState s;int n=0;do{s=d.advance(field,9,h,budget);assert(++n<1000000);}while(s==DemandState::Pending);return s;};
    assert(run(a,16,4096)==DemandState::LevelReached);assert(!a.admitted().empty());
    assert(run(b,16,1)==DemandState::LevelReached);assert(a.admitted()==b.admitted());
    const auto old=a.admitted();assert(run(a,32,4096)==DemandState::LevelReached);assert(a.admitted().size()>old.size());
    assert(run(b,32,17)==DemandState::LevelReached);assert(a.admitted()==b.admitted());
    for(const auto& [p,k]:a.admitted()){assert(p==global_lo(k));assert(classify(field(k.root),box_of(k),9).state==Geometry::Free);}
    DemandDiscovery c({0,8,0},e,9);available=false;assert(c.advance(field,9,16,1)==DemandState::Unknown);available=true;assert(run(c,16,64)==DemandState::LevelReached);assert(c.admitted()==old);
    assert(c.advance(field,10,16,1)==DemandState::Stale);
    DemandDiscovery d({0,8,0},e,9,1);assert(run(d,16,64)==DemandState::ResourceLimit);
    std::cout<<"DOM2C PASS\n";
}
