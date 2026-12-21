#include "clean_hydraulics/scout_controller.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_RECONTACT_GUARDS FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    // Continuous piecewise affine floor: flat, descending, flat.
    int mode=0;
    auto get=[&](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=mode!=1;f.revision=mode==2?8:7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y){
            const double u=double(k[0])+x;
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-5.5+0.5*std::clamp(u-1,0.0,1.0));
        }
        return f;
    };
    for(int scenario=0;scenario<5;++scenario){
    mode=0;
    ScoutController c({{0.75,5.875,0.5},{0.5,-1,0}},10,0.5,20,scenario==4?7u:200u,7,1);
    auto run=[&](){
        for(int i=0;i<200000&&c.state()==ScoutControllerState::Running;++i)c.advance(get,7,1,1);
        return c.state();
    };
    CHECK(run()==ScoutControllerState::ContactUnresolved);
    CHECK(c.commit_contact_approach(get,1,0,0.25,7,1));
    CHECK(c.continue_slide(get,0.1,7,1));
    CHECK(run()==ScoutControllerState::SlideObserved);
    CHECK(c.confirm_slide(get,7,1));
    CHECK(c.commit_edge_departure(get,0.5,7,1));
    auto previous=c.motion();auto length=c.charged_length();auto steps=c.steps();
    int arcs=0;
    for(int i=0;i<200000&&c.state()==ScoutControllerState::Running;++i){
        c.advance(get,7,1,1);
        if(c.committed_arc()){
            const auto a=*c.committed_arc();
            CHECK(a.start.position==previous.position&&a.start.velocity==previous.velocity);
            const auto next=scout_ballistic(previous,10,a.duration);
            CHECK(next.position==c.motion().position&&next.velocity==c.motion().velocity);
            CHECK(c.charged_length()>length&&c.steps()==steps+1);
            previous=next;length=c.charged_length();steps=c.steps();++arcs;
        }else CHECK(c.motion().position==previous.position);
    }
    std::cout<<"C5_RECONTACT arcs="<<arcs<<" state="<<static_cast<int>(c.state())
             <<" x="<<c.motion().position[0]<<" y="<<c.motion().position[1]<<std::endl;
    if(scenario==4){
        CHECK(arcs==4&&c.state()==ScoutControllerState::ResourceLimit);
        CHECK(steps==7&&c.steps()==7);
        CHECK(!c.commit_contact_approach(get,1,0,0.25,7,1));
        CHECK(c.state()==ScoutControllerState::ResourceLimit);
        CHECK(c.motion().position==previous.position&&c.motion().velocity==previous.velocity);
        CHECK(c.steps()==steps&&c.charged_length()==length);
        CHECK(!c.committed_arc()&&!c.committed_slide());
        continue;
    }
    CHECK(arcs>=3&&c.state()==ScoutControllerState::ContactUnresolved);
    mode=scenario==1?1:scenario==2?2:0;
    const bool accepted=c.commit_contact_approach(get,1,0,0.25,7,scenario==3?2:1);
    if(scenario!=0){
        CHECK(!accepted);
        CHECK(c.motion().position==previous.position&&c.motion().velocity==previous.velocity);
        CHECK(c.steps()==steps&&c.charged_length()==length);
        CHECK(!c.committed_arc()&&!c.committed_slide());
        CHECK(c.state()==(scenario==3?ScoutControllerState::Stale:
            ScoutControllerState::PendingUnknown));
        continue;
    }
    CHECK(accepted);
    CHECK(c.committed_arc()&&!c.committed_slide());
    CHECK(c.committed_arc()->start.position==previous.position);
    CHECK(c.state()==ScoutControllerState::Supported&&c.steps()==steps+1);
    CHECK(c.continue_slide(get,0.02,7,1));
    CHECK(run()==ScoutControllerState::SlideObserved);
    CHECK(c.confirm_slide(get,7,1));
    CHECK(c.committed_slide()&&!c.committed_arc());
    CHECK(c.charged_length()<=20&&c.steps()<=200);
    }
    std::cout<<"C5_RECONTACT_GUARDS PASS positive unknown stale field generation step limit"<<std::endl;
}
