#include "clean_hydraulics/scout_controller.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2F7 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    auto get=[](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=true;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-5.5);
        return f;
    };
    ScoutMotion m{{0.5,5.875,0.5},{0,-1,0}};
    for(std::size_t b:{1u,7u,4096u}){
        ScoutController c(m,10,0.5,10,20,7,1);
        auto state=ScoutControllerState::Running;
        for(int i=0;i<200000&&state==ScoutControllerState::Running;++i)state=c.advance(get,7,1,b);
        CHECK(state==ScoutControllerState::ContactUnresolved);
        CHECK(c.first_impact()&&c.contact_interval());
        const double t=(-1+std::sqrt(8.5))/10;
        CHECK(c.first_impact()->free_time<=t+1e-12&&c.first_impact()->solid_time>=t-1e-12);
        CHECK(c.steps()==0&&c.motion().position==m.position);
        CHECK(c.advance(get,8,1,b)==ScoutControllerState::Stale&&!c.first_impact());
    }
    std::cout<<"SCOUT2F7 PASS"<<std::endl;
}
