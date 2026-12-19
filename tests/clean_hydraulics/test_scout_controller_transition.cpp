#include "clean_hydraulics/scout_controller.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2F13 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    bool available=true;
    std::size_t reads=0;
    auto get=[&](const std::array<std::int32_t,3>& k){
        ++reads;FieldCell f;f.available=available;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-5.5);
        return f;
    };
    for(bool unknown:{false,true}){
        available=true;
        ScoutMotion m{{0.25,5.875,0.5},{0.5,-1,0}};
        ScoutController c(m,10,0.5,10,20,7,1);
        auto run=[&](){
            auto s=ScoutControllerState::Running;
            for(int i=0;i<200000&&s==ScoutControllerState::Running;++i)s=c.advance(get,7,1,7);
            return s;
        };
        CHECK(run()==ScoutControllerState::ContactUnresolved);
        CHECK(c.begin_slide(get,0,1.5,0.1,0.25,7,1));
        CHECK(run()==ScoutControllerState::SlideObserved&&c.confirm_slide(get,7,1));
        available=!unknown;
        const auto expected=unknown?ScoutControllerState::PendingUnknown:ScoutControllerState::RestCandidate;
        CHECK(c.evaluate_support(get,0.01,0.01,7,1)==expected);
        const auto before=reads;
        for(int i=0;i<10000;++i){
            CHECK(c.advance(get,7,1,7)==expected);
            CHECK(c.evaluate_support(get,0.01,0.01,7,1)==expected);
        }
        CHECK(reads==before);
        CHECK(c.advance(get,8,1,7)==ScoutControllerState::Stale);
    }
    ScoutMotion m{{0.5,5.8,0.5},{0.5,0,0}};
    ScoutSupport support;support.state=ScoutSupportState::FreeBelow;
    const auto t=scout_transition(m,support,10,0.01,0.01);
    CHECK(t.state==ScoutTransition::BallisticCandidate&&t.motion.position==m.position&&t.motion.velocity==m.velocity);
    std::cout<<"SCOUT2F13 PASS"<<std::endl;
}
