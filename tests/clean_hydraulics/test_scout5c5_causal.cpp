#include "clean_hydraulics/scout_job.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_CAUSAL FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    auto plane=[](const DependencyRoot& k){
        FieldCell f;f.available=true;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-5.5);
        return f;
    };
    ScoutRequest r;r.source=1;r.mouth=1;r.revision=7;r.generation=1;
    r.start={4,94,8};r.speed=std::sqrt(1.25);
    r.outward={0.5/r.speed,-1.0/r.speed,0};
    r.params.gravity=10;r.params.step_m=0.5;r.params.max_steps=20;r.params.max_length_m=10;
    CHECK(r.valid());
    auto run=[&](ScoutJob& job){
        for(int i=0;i<200000;++i){
            if(job.advance(plane,7,1)==ScoutWork::Complete)return true;
        }
        return false;
    };
    ScoutJob production(r);
    CHECK(run(production));
    CHECK(production.state()==ScoutControllerState::ContactUnresolved);
    CHECK(!production.approximate()&&production.steps()==0);
    ScoutJob diagnostic(r,true);
    CHECK(run(diagnostic));
    CHECK(diagnostic.approximate()&&diagnostic.steps()==1);
    CHECK(diagnostic.state()==ScoutControllerState::Supported);
    CHECK(diagnostic.motion().position[0]>production.motion().position[0]);
    CHECK(diagnostic.motion().position[1]>5.5);
    const auto stopped=diagnostic.motion();
    CHECK(diagnostic.advance(plane,7,1)==ScoutWork::Complete);
    CHECK(diagnostic.motion().position==stopped.position&&diagnostic.steps()==1);
    std::cout<<"C5_CAUSAL PASS default_contact diagnostic_single_slide"<<std::endl;
}
