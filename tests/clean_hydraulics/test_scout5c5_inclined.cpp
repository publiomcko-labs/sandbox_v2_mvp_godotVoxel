#include "clean_hydraulics/scout_inclined_departure.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_INCLINED FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    for(double slope:{0.125,0.25,-0.125}){
        int mode=0;std::size_t reads=0;
        auto get=[&](const std::array<std::int32_t,3>& k){
            ++reads;FieldCell f;f.available=!(mode==1&&k[0]==1);f.revision=mode==2&&k[0]==1?8:7;
            for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y){
                const double wx=double(k[0])+x;
                f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-0.625+slope*wx+
                    (mode==3?-0.5:mode==4?0:0.5)*std::max(0.0,wx-1));
            }
            if(k[0]==1&&mode==5)f.corners[7]+=0.125f;
            if(k[0]==1&&mode==6)for(auto& v:f.corners)v+=0.125f;
            return f;
        };
        const double norm=std::sqrt(1+slope*slope);
        const std::array<double,3> n{slope/norm,1/norm,0};
        const ScoutMotion m{{0.875,0.627-slope*0.875,0.5},{1,-slope,0.1}};
        for(double drag:{0.0,1.0}){
            reads=0;
            const auto e=scout_inclined_departure(get,m,n,10,drag,0.2,0.25,7);
            CHECK(e&&reads==2);
            const auto expected=scout_slide(m,n,10,drag,e->supported_time);
            CHECK(e->motion.position[0]==1);
            CHECK(std::abs(expected.position[0]-1)<1e-10);
            CHECK(expected.velocity==e->motion.velocity);
            CHECK(std::abs(e->motion.position[1]-expected.position[1])<1e-12);
            CHECK(std::abs(e->motion.position[2]-expected.position[2])<1e-12);
            CHECK(e->clearance>0&&e->clearance<0.01);
        }
        for(mode=1;mode<=6;++mode){
            reads=0;
            CHECK(!scout_inclined_departure(get,m,n,10,1,0.2,0.25,7));
            CHECK(reads<=2);
        }
        mode=0;
        CHECK(!scout_inclined_departure(get,m,n,10,1,0.01,0.25,7));
        auto lateral=m;lateral.velocity[2]=10;
        CHECK(!scout_inclined_departure(get,lateral,n,10,1,0.2,0.25,7));
    }
    std::cout<<"C5_INCLINED PASS slopes drag continuity unknown stale uphill flat curved discontinuity"<<std::endl;
}
