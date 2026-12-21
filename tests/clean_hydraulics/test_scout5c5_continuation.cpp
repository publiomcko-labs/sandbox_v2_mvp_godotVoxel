#include "clean_hydraulics/scout_controller.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_CONTINUATION FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    bool missing=false;
    auto get=[&](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=!(missing&&k[0]>=1);f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-5.5);
        return f;
    };
    const ScoutMotion m{{0.75,5.875,0.5},{0.5,-1,0}};
    for(std::size_t budget:{1u,7u,4096u}){
        ScoutController c(m,10,0.5,10,20,7,1);
        auto run=[&](){
            auto s=ScoutControllerState::Running;
            for(int i=0;i<200000&&s==ScoutControllerState::Running;++i)s=c.advance(get,7,1,budget);
            return s;
        };
        CHECK(run()==ScoutControllerState::ContactUnresolved);
        CHECK(c.commit_contact_approach(get,1,0,0.25,7,1));
        CHECK(c.committed_arc());
        const auto start=c.motion();
        CHECK(start.position[0]<1);
        missing=true;
        CHECK(!c.continue_slide(get,0.5,7,1));
        CHECK(c.motion().position==start.position&&c.steps()==1);
        missing=false;
        CHECK(c.continue_slide(get,0.5,7,1));
        CHECK(run()==ScoutControllerState::SlideObserved);
        missing=true;
        CHECK(!c.confirm_slide(get,7,1));
        CHECK(c.motion().position==start.position&&!c.committed_slide());
        missing=false;
        CHECK(c.confirm_slide(get,7,1));
        CHECK(c.committed_slide()&&!c.committed_arc());
        const auto& arc=*c.committed_slide();
        CHECK(arc.start.position==start.position&&arc.duration==0.5);
        CHECK(c.motion().position[0]>1&&c.steps()==2);
        CHECK(std::abs(c.motion().position[1]-start.position[1])<1e-12);
        CHECK(c.continue_slide(get,0.1,7,1));
        CHECK(run()==ScoutControllerState::SlideObserved);
        CHECK(c.confirm_slide(get,7,1)&&c.steps()==3);
        CHECK(!c.continue_slide(get,0.1,8,1));
        CHECK(c.state()==ScoutControllerState::Stale);
    }
    std::cout<<"C5_CONTINUATION PASS crossing continuity receipts unknown stale"<<std::endl;
}
