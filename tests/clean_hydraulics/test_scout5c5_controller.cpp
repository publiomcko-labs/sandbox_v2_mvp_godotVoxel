#include "clean_hydraulics/scout_controller.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_CONTROLLER FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    bool available=true;
    auto get=[&](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=available;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-5.5);
        return f;
    };
    const ScoutMotion m{{0.25,5.875,0.5},{0.5,-1,0}};
    for(std::size_t budget:{1u,7u,4096u}){
        for(int mode=0;mode<4;++mode){
            ScoutController c(m,10,0.5,10,20,7,1);
            auto s=ScoutControllerState::Running;
            for(int i=0;i<200000&&s==ScoutControllerState::Running;++i)s=c.advance(get,7,1,budget);
            CHECK(s==ScoutControllerState::ContactUnresolved);
            CHECK(c.steps()==0&&c.motion().position==m.position);
            available=mode!=1;
            const bool ok=c.commit_contact_approach(get,0.5,1.5,mode==3?0.001:0.25,mode==2?8:7,1);
            available=true;
            if(mode!=0){
                CHECK(!ok&&!c.committed_arc()&&c.steps()==0&&c.motion().position==m.position);
                if(mode==1)CHECK(c.state()==ScoutControllerState::PendingUnknown);
                if(mode==2)CHECK(c.state()==ScoutControllerState::Stale);
                continue;
            }
            CHECK(ok&&c.state()==ScoutControllerState::Supported);
            CHECK(c.committed_arc()&&c.steps()==1&&c.charged_length()==0.5);
            const auto& arc=*c.committed_arc();
            CHECK(arc.start.position==m.position&&arc.start.velocity==m.velocity);
            const auto incoming=scout_ballistic(arc.start,10,arc.duration);
            CHECK(incoming.position==c.motion().position);
            CHECK(c.motion().position[1]>=5.502&&c.motion().position[1]<5.502001);
            CHECK(c.motion().velocity[0]==0.25&&c.motion().velocity[1]==0);
            CHECK(!c.commit_contact_approach(get,0.5,1.5,0.25,7,1));
            CHECK(c.steps()==1);
        }
    }
    std::cout<<"C5_CONTROLLER PASS contact arc continuity accounting unknown stale reach"<<std::endl;
}
