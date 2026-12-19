#include "clean_hydraulics/scout_motion.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2A FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutMotion s{{0,10,0},{2,0,0}};
    const auto p=scout_ballistic(s,10,1);
    CHECK(p.position[0]==2&&p.position[1]==5&&p.velocity[1]==-10);
    const auto q=scout_ballistic(scout_ballistic(s,10,0.5),10,0.5);
    CHECK(q.position==p.position&&q.velocity==p.velocity);
    for(double speed:{0.0,1.0,10.0,90.0}){
        const double dt=scout_step_duration({speed,0,0},9.81,0.25);
        CHECK(dt>0&&dt<=1);
        CHECK(speed*dt+0.5*9.81*dt*dt<=0.25+1e-12);
    }
    bool rejected=false;
    try{(void)scout_step_duration({0,0,0},0,0.25);}catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected);
    std::cout<<"SCOUT2A PASS"<<std::endl;
}
