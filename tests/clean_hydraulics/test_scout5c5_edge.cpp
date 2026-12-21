#include "clean_hydraulics/scout_edge_departure.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_EDGE FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    int mode=0;std::size_t reads=0;
    auto get=[&](const std::array<std::int32_t,3>& k){
        ++reads;
        FieldCell f;f.available=!(mode==1&&k[0]==1);f.revision=mode==2&&k[0]==1?8:7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y){
            const double slope=mode==3?-0.5:mode==4?0:0.5;
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-0.5+(k[0]==1?slope*x:0));
        }
        if(k[0]==1&&mode==5)for(auto& v:f.corners)v+=0.125f;
        if(k[0]==1&&mode==6)f.corners[7]+=0.125f;
        return f;
    };
    const ScoutMotion m{{0.875,0.502,0.5},{0.5,0,0}};
    const auto e=scout_edge_departure(get,m,10,0,0.5,0.25,7);
    CHECK(e&&reads==2);
    CHECK(e->supported_time==0.25&&e->motion.position[0]==1);
    CHECK(e->motion.position[1]==m.position[1]&&e->motion.velocity==m.velocity);
    const auto expected=scout_slide(m,{0,1,0},10,0,e->supported_time);
    CHECK(expected.position==e->motion.position&&expected.velocity==e->motion.velocity);
    const auto fall=scout_ballistic(e->motion,10,0.01);
    CHECK(fall.position[0]>1&&fall.position[1]<e->motion.position[1]);
    CHECK(fall.position[1]-0.5+0.5*(fall.position[0]-1)>0.001);
    for(mode=1;mode<=6;++mode){
        reads=0;
        CHECK(!scout_edge_departure(get,m,10,0,0.5,0.25,7));
        CHECK(reads<=2);
    }
    mode=0;
    CHECK(!scout_edge_departure(get,m,10,0,0.1,0.25,7));
    auto oblique=m;oblique.velocity[2]=0.25;
    const auto drag=scout_edge_departure(get,oblique,10,1,0.5,0.25,7);
    CHECK(drag&&drag->supported_time>0.25);
    CHECK(std::abs(drag->motion.position[2]-0.5625)<1e-10);
    CHECK(std::abs(drag->motion.velocity[0]-0.375)<1e-10);
    CHECK(std::abs(drag->motion.velocity[2]-0.1875)<1e-10);
    CHECK(!scout_edge_departure(get,oblique,10,5,1,0.25,7));
    oblique.velocity[2]=3;
    CHECK(!scout_edge_departure(get,oblique,10,1,0.5,0.25,7));
    auto reverse=m;reverse.velocity[0]=-0.5;
    CHECK(!scout_edge_departure(get,reverse,10,0,0.5,0.25,7));
    std::cout<<"C5_EDGE PASS convex seam continuity unknown stale uphill flat discontinuity curved"<<std::endl;
}
