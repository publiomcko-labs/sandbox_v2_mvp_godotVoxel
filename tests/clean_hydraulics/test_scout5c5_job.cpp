#include "clean_hydraulics/scout_job.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_JOB FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    auto terrain=[](const DependencyRoot& k){
        FieldCell f;f.available=true;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-5.5+0.5*std::clamp(double(k[0])+x-1,0.0,1.0));
        return f;
    };
    ScoutRequest r;r.source=1;r.mouth=1;r.revision=7;r.generation=1;
    r.start={12,94,8};r.speed=std::sqrt(1.25);r.outward={0.5/r.speed,-1/r.speed,0};
    r.params.gravity=10;r.params.step_m=0.5;r.params.max_steps=100;r.params.max_length_m=20;
    r.params.impact_retention=1;r.params.friction=0;
    CHECK(r.valid());
    ScoutJob job(r,false,true);
    int contacts=0,slides=0,flights=0;bool done=false;
    for(int i=0;i<200000;++i){
        const auto old=job.motion();const auto steps=job.steps();
        const auto work=job.advance(terrain,7,1);
        CHECK(!job.approximate()&&job.steps()<=100&&job.roots()<=r.params.max_roots);
        CHECK(job.steps()==steps||job.steps()==steps+1);
        if(job.motion().position!=old.position||job.motion().velocity!=old.velocity){
            if(job.committed_arc()){
                const auto a=*job.committed_arc();
                CHECK(a.start.position==old.position&&a.start.velocity==old.velocity);
                const auto m=scout_ballistic(old,10,a.duration);
                CHECK(m.position==job.motion().position);
                if(job.state()==ScoutControllerState::Supported)++contacts;else ++flights;
            }else if(job.committed_slide()){
                CHECK(job.committed_slide()->start.position==old.position);++slides;
            }else CHECK(false);
        }else if(job.steps()!=steps){
            CHECK(job.state()==ScoutControllerState::Running&&!job.committed_arc()&&!job.committed_slide());
        }
        if(work==ScoutWork::Complete){done=true;break;}
    }
    std::cout<<"C5_JOB contacts="<<contacts<<" slides="<<slides<<" flights="<<flights<<" state="<<static_cast<int>(job.state())<<std::endl;
    CHECK(done&&contacts>=2&&slides>=2&&flights>=3);
    CHECK(job.roots()>0);
    const auto stopped=job.motion();const auto steps=job.steps();
    CHECK(job.advance(terrain,7,1)==ScoutWork::Complete);
    CHECK(job.motion().position==stopped.position&&job.steps()==steps);
    ScoutJob stale(r,false,true);
    CHECK(stale.advance(terrain,7,2)==ScoutWork::Complete);
    CHECK(stale.state()==ScoutControllerState::Stale&&!stale.sealed());
    std::cout<<"C5_JOB PASS autonomous contact slide departure recontact"<<std::endl;
}
