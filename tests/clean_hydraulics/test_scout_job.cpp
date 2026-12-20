#include "clean_hydraulics/scout_job.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT5A_JOB FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutRequest r;r.source=1;r.mouth=1;r.revision=7;r.generation=1;r.outward={1,0,0};
    r.start={8,320,8};r.speed=2;r.params.max_steps=2;
    ScoutMotion baseline{};std::size_t roots=0;
    for(std::size_t limit:{1u,7u,4096u}){
        ScoutJob job(r);ScoutScheduler q(7);ScoutBudget b;ScoutDispatch d(q,b);
        CHECK(q.submit(r)==ScoutSubmit::Accepted);
        auto get=[](const DependencyRoot&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
        const auto t=ScoutBudget::Clock::time_point{};
        for(int i=0;i<10000&&q.size();++i){
            b.begin_frame(t);
            d.advance([&](const ScoutRequest& a){return job.advance(get,a.revision,a.generation);},[&]{return t;},limit);
        }
        CHECK(q.size()==0&&job.steps()==2&&job.sealed()&&job.roots()>0);
        CHECK(job.state()==ScoutControllerState::ResourceLimit&&b.metrics().bytes==0);
        if(!roots){roots=job.roots();baseline=job.motion();}
        else CHECK(roots==job.roots()&&baseline.position==job.motion().position&&baseline.velocity==job.motion().velocity);
    }
    ScoutJob unknown(r);auto missing=[](const DependencyRoot&){return FieldCell{};};
    for(int i=0;i<1000&&unknown.state()==ScoutControllerState::Running;++i)unknown.advance(missing,7,1);
    CHECK(unknown.state()==ScoutControllerState::PendingUnknown&&!unknown.sealed()&&unknown.steps()==0);
    ScoutJob retired(r);
    std::size_t reads=0;
    auto tracked=[&](const DependencyRoot&){++reads;FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
    CHECK(retired.advance(tracked,7,2)==ScoutWork::Complete);
    CHECK(retired.state()==ScoutControllerState::Stale&&!retired.sealed());
    CHECK(retired.advance(tracked,7,1)==ScoutWork::Complete);
    CHECK(retired.state()==ScoutControllerState::Stale&&!retired.sealed()&&reads==0);
    std::cout<<"SCOUT5A_JOB PASS"<<std::endl;
}
