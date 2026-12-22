#include "clean_hydraulics/demand.hpp"
#include "clean_hydraulics/containment.hpp"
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
    // Same envelope: upper surface is allowed, lateral/bottom uncertainty is not.
    Envelope shell{{0,0,0},{2,2,2}};
    auto solid=[](Root){FieldCell f;f.available=true;f.revision=9;f.corners.fill(-1);return f;};
    auto prove=[&](auto provider){SolidShellProof p(shell,9,40);
        assert(p.interior_seed({24,24,24}));assert(!p.interior_seed({0,24,24}));
        ContainmentState s;int n=0;do{s=p.advance(provider,9,1);assert(++n<=27);}while(s==ContainmentState::Pending);return s;};
    assert(prove(solid)==ContainmentState::Contained);
    for(int mode=0;mode<3;++mode){
        auto defect=[&](Root r){auto f=solid(r);if(r==Root{0,1,1}){
            if(mode==0)f.corners.fill(1);
            if(mode==1)f.corners[0]=1;
            if(mode==2)f.available=false;
        }return f;};
        assert(prove(defect)==ContainmentState::Unproven);
    }
    SolidShellProof stale(shell,9,40);assert(stale.advance(solid,10,1)==ContainmentState::Stale);
    auto free=[](Root){FieldCell f;f.available=true;f.revision=9;f.corners.fill(1);return f;};
    DemandDiscovery open({8,8,8},Envelope{{0,0,0},{0,0,0}},9);
    while(open.advance(free,9,16,64)==DemandState::Pending){}
    assert(open.touches_envelope_at_level());
    std::cout<<"DOM2C PASS\\n";
}
