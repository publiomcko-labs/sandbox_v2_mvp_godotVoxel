#include "clean_hydraulics/scout_job.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_JOB_SLIDE_DEST FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    auto get=[](const DependencyRoot& k){
        FieldCell f;f.available=true;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-5.4985);
        return f;
    };
    DomainPublication dom(7);
    // Offset the physical floor below the receiver's lower grid plane.
    CellKey k{{1,5,0},{0,8,8},4};
    // Use the published domain's actual geometry dependencies.
    std::map<DependencyRoot,FieldCell> reads{{k.root,get(k.root)}};
    const auto bounds=classify(get(k.root),box_of(k),7);
    std::cout<<"C5_DOMAIN lower="<<bounds.lower<<" upper="<<bounds.upper<<std::endl;
    CHECK(bounds.state==Geometry::Free);
    CHECK(dom.publish(2,{k},reads,get,7)==ClaimState::Accepted);
    CHECK(dom.owner_at({16,88,8},7)==std::optional<std::uint64_t>{2});
    ScoutRequest r;r.source=1;r.mouth=1;r.revision=7;r.generation=1;
    r.start={4,94,8};r.speed=std::sqrt(1.25);r.outward={0.5/r.speed,-1/r.speed,0};
    r.params.gravity=10;r.params.step_m=0.5;r.params.max_steps=100;r.params.max_length_m=20;
    r.params.impact_retention=1;r.params.friction=0;
    CHECK(r.valid());
    auto level=[](std::uint64_t,DomainLifecycle::Token){return std::optional<std::int64_t>{96};};
    std::vector<ScoutSinkDeclaration> sinks;
    ScoutJob job(r,false,true);ScoutWork work=ScoutWork::Continue;
    for(int i=0;i<200000&&work==ScoutWork::Continue;++i)
        work=job.advance_destination(get,dom,level,9,sinks,7,1,11);
    std::cout<<"C5_JOB_SLIDE_DEST steps="<<job.steps()<<" state="<<static_cast<int>(job.state())<<" x="<<job.motion().position[0]<<" arbitration="<<job.arbitration_ops()<<std::endl;
    CHECK(work==ScoutWork::Complete&&job.sealed()&&!job.approximate());
    CHECK(job.committed_slide()&&job.destination(11).id==0);
    CHECK(job.revalidate_destination(get,7,4096)==DependencyState::Ready);
    CHECK(job.destination(11).kind==ScoutEncounter::Receiver&&job.destination(11).id==2);
    CHECK(job.destination(12).id==0);
    job.advance_destination(get,dom,level,9,sinks,7,1,12);
    CHECK(job.state()==ScoutControllerState::Stale&&job.destination(11).id==0);
    std::cout<<"C5_JOB_SLIDE_DEST PASS supported receiver sealed revalidated epoch invalidation"<<std::endl;
}
