#include "clean_hydraulics/scout_controller.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_EDGE_FLIGHT FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    bool missing=false;
    auto get=[&](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=!(missing&&k[0]>=1);f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-5.5+0.5*std::max(0.0,double(k[0])+x-1));
        return f;
    };
    for(std::size_t budget:{1u,7u,4096u}){
        ScoutController c({{0.75,5.875,0.5},{0.5,-1,0}},10,0.5,10,20,7,1);
        auto run=[&](){
            auto s=ScoutControllerState::Running;
            for(int i=0;i<200000&&s==ScoutControllerState::Running;++i)s=c.advance(get,7,1,budget);
            return s;
        };
        CHECK(run()==ScoutControllerState::ContactUnresolved);
        CHECK(c.commit_contact_approach(get,1,0,0.25,7,1));
        CHECK(c.continue_slide(get,0.1,7,1));
        CHECK(run()==ScoutControllerState::SlideObserved);
        CHECK(c.confirm_slide(get,7,1));
        const auto start=c.motion();
        const auto length=c.charged_length();
        missing=true;
        CHECK(!c.commit_edge_departure(get,0.5,7,1));
        CHECK(c.motion().position==start.position&&c.steps()==2&&c.charged_length()==length);
        missing=false;
        CHECK(c.commit_edge_departure(get,0.5,7,1));
        CHECK(c.state()==ScoutControllerState::Running&&c.steps()==3);
        CHECK(c.committed_slide()&&!c.committed_arc());
        const auto arc=*c.committed_slide();
        CHECK(arc.start.position==start.position);
        CHECK(c.motion().position[0]==1&&c.motion().velocity==start.velocity);
        CHECK(std::abs(c.charged_length()-length-0.5*arc.duration)<1e-12);
        auto edge=c.motion();
        unsigned ballistic=0;
        for(int i=0;i<200000&&c.state()==ScoutControllerState::Running;++i){
            c.advance(get,7,1,1);
            if(c.committed_arc()){
                CHECK(c.committed_arc()->start.position==edge.position);
                CHECK(c.motion().position[0]>1&&c.motion().position[1]<edge.position[1]);
                const auto& a=*c.committed_arc();
                const auto expected=scout_ballistic(edge,10,a.duration);
                CHECK(expected.position==c.motion().position&&expected.velocity==c.motion().velocity);
                CHECK(c.motion().position[1]-5.5+0.5*(c.motion().position[0]-1)>0.001);
                edge=c.motion();++ballistic;
            }
        }
        CHECK(ballistic>=3);
        CHECK(c.state()==ScoutControllerState::ContactUnresolved);
        CHECK(c.motion().position==edge.position);
    }
    std::cout<<"C5_EDGE_FLIGHT PASS continuous ballistic prefixes and safe recontact"<<std::endl;
}
