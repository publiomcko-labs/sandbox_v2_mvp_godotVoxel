#include "clean_hydraulics/scout_inclined_departure.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_ORIENTED FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    for(std::size_t axis:{0u,2u})for(int sign:{-1,1})for(double slope:{-0.125,0.25}){
        const std::size_t other=2-axis;
        int mode=0;std::size_t reads=0;
        auto get=[&](const std::array<std::int32_t,3>& k){
            ++reads;FieldCell f;
            const bool adjacent=sign==1?k[axis]==1:k[axis]==-2;
            f.available=!(mode==1&&adjacent);f.revision=mode==2&&adjacent?8:7;
            for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y){
                const double u=sign*(double(k[axis])+(axis==0?x:z));
                f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-0.625+slope*u+
                    (mode==3?-0.5:0.5)*std::max(0.0,u-1));
            }
            if(mode==4&&adjacent)f.corners[7]+=0.125f;
            return f;
        };
        ScoutMotion m{};m.position[axis]=sign*0.875;m.position[1]=0.627-slope*0.875;m.position[other]=0.5;
        m.velocity[axis]=sign;m.velocity[1]=-slope;m.velocity[other]=0.1;
        std::array<double,3> n{};const double norm=std::sqrt(1+slope*slope);n[axis]=sign*slope/norm;n[1]=1/norm;
        for(double drag:{0.0,1.0}){
            reads=0;
            const auto e=scout_oriented_departure(get,m,n,10,drag,0.2,0.25,7,axis,sign);
            CHECK(e&&reads==2);
            CHECK(e->motion.position[axis]==sign);
            const auto expected=scout_slide(m,n,10,drag,e->supported_time);
            for(std::size_t i=0;i<3;++i){
                CHECK(std::abs(expected.position[i]-e->motion.position[i])<1e-10);
                CHECK(std::abs(expected.velocity[i]-e->motion.velocity[i])<1e-12);
            }
        }
        for(mode=1;mode<=4;++mode){
            reads=0;CHECK(!scout_oriented_departure(get,m,n,10,1,0.2,0.25,7,axis,sign));CHECK(reads<=2);
        }
        mode=0;
        CHECK(!scout_oriented_departure(get,m,n,10,1,0.2,0.25,7,1,sign));
        CHECK(!scout_oriented_departure(get,m,n,10,1,0.2,0.25,7,axis,0));
    }
    std::cout<<"C5_ORIENTED PASS signed XZ slopes drag continuity unknown stale obstacle curved"<<std::endl;
}
