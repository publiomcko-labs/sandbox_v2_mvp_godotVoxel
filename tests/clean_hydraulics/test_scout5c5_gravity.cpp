#include "clean_hydraulics/scout_motion.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    constexpr double g=9.81;
    for(double step:{0.0625,0.25,1.0}){
        for(double vx:{0.0,2.0}){
            ScoutMotion m{{0,22,18},{vx,-1,0}};
            const auto initial=m;
            double t=0,previous_dt=1;
            for(int i=0;i<20;++i){
                const double dt=scout_step_duration(m.velocity,g,step);
                assert(dt>0&&dt<=previous_dt+1e-12);
                auto next=scout_ballistic(m,g,dt);
                std::array<double,3> delta{};
                for(int j=0;j<3;++j)delta[j]=next.position[j]-m.position[j];
                assert(scout_norm(delta)<=step+1e-10);
                t+=dt;
                assert(std::abs(next.position[1]-(initial.position[1]-t-0.5*g*t*t))<1e-9);
                assert(std::abs(next.velocity[1]-(-1-g*t))<1e-9);
                assert(std::abs(next.position[0]-vx*t)<1e-9);
                assert(next.velocity[0]==vx&&next.position[2]==18);
                assert(next.velocity[1]<m.velocity[1]);
                if(vx==0)assert(std::abs(scout_norm(delta)-step)<1e-9);
                m=next;previous_dt=dt;
            }
            std::cout<<"V1 PASS step="<<step<<" vx="<<vx<<" time="<<t<<" y="<<m.position[1]<<" vy="<<m.velocity[1]<<" last_dt="<<previous_dt<<"\n";
        }
    }
    std::cout<<"C5_GRAVITY_MATRIX PASS\n";
}
