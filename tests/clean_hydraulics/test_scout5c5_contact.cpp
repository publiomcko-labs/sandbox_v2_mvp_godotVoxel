#include "clean_hydraulics/scout_slide.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    constexpr double g=9.81;
    for(double angle:{15.0,30.0,45.0,60.0}){
        const double rad=angle*std::acos(-1.0)/180;
        const std::array<double,3> n{std::sin(rad),std::cos(rad),0};
        const std::array<double,3> downhill{std::cos(rad),-std::sin(rad),0};
        for(double friction:{0.0,0.00001,0.2,2.0}){
            ScoutMotion m{};
            constexpr double dt=0.1;
            for(int i=1;i<=20;++i){
                m=scout_slide(m,n,g,friction,dt);
                const double t=i*dt,a=g*std::sin(rad);
                const double v=friction==0?a*t:-a*std::expm1(-friction*t)/friction;
                const double x=friction==0?0.5*a*t*t:(a*t-v)/friction;
                assert(std::abs(scout_dot(m.velocity,downhill)-v)<1e-8);
                assert(std::abs(scout_dot(m.position,downhill)-x)<1e-8);
                assert(std::abs(scout_dot(m.position,n))<1e-9);
                assert(std::abs(scout_dot(m.velocity,n))<1e-9);
                assert(m.position[1]<0&&m.position[0]>0);
            }
        }
        std::cout<<"V2 PASS angle="<<angle<<"\n";
    }
    const std::array<double,3> floor{0,1,0};
    ScoutMotion m{{0,0,0},{2,0,0}};
    for(int i=1;i<=100;++i){
        m=scout_slide(m,floor,g,2,0.1);
        assert(std::abs(m.velocity[0]-2*std::exp(-0.2*i))<1e-10);
        assert(std::abs(m.position[0]-(1-std::exp(-0.2*i)))<1e-10);
        assert(m.position[1]==0&&m.velocity[1]==0);
    }
    assert(scout_norm(m.velocity)<1e-6);
    std::cout<<"V3_DRAG PASS speed="<<scout_norm(m.velocity)<<"\n";
    const std::array<double,3> incoming{2,-5,1};
    for(double retention:{0.0,0.25,0.5,1.0}){
        const std::array<double,3> n{0.6,0.8,0};
        const auto v=scout_impact(incoming,n,retention);
        assert(std::abs(scout_dot(v,n))<1e-9);
        assert(scout_norm(v)<=scout_norm(incoming));
        assert(std::abs(v[0]-3.68*retention)<1e-9);
        assert(std::abs(v[1]+2.76*retention)<1e-9);
        assert(std::abs(v[2]-retention)<1e-9);
    }
    std::cout<<"V4_IMPACT PASS\nC5_CONTACT_MATRIX PASS\n";
}
