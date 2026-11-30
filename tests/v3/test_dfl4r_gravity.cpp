#include "fluids/dfl4r_gravity.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandbox::fluids;
int main() {
    auto flat=[](GravityPoint p,double& sdf){sdf=p.y+0.25;return true;};
    auto empty=[](GravityPoint){return false;};
    const auto ground=propose_gravity_front({0,0,0},{-0.75,0,0},
        2.0,flat,empty);
    assert(ground.mode==GravityMode::Supported);
    assert(ground.next.x>0.5 && std::abs(ground.next.y)<1e-9);
    assert(ground.area_m2>0 && ground.probes>0);
    auto cliff=[](GravityPoint p,double& sdf){
        sdf=(p.x>=0.2)?8.0:p.y+0.25;return true;
    };
    const auto edge=propose_gravity_front({0,0,0},{-0.75,0,0},
        2.0,cliff,empty);
    assert(edge.mode==GravityMode::Fall);
    assert(edge.next.y<0 && edge.next.x>0);
    auto shaft=[](GravityPoint,double& sdf){sdf=5.0;return true;};
    const auto falling=propose_gravity_front({0,0,0},{0,0,0},
        2.0,shaft,empty);
    assert(falling.mode==GravityMode::Fall);
    assert(falling.next.x==0 && falling.next.y<0);
    auto limited=[](GravityPoint p,double& sdf){
        if(p.y<0)return false;
        sdf=2.0;return true;
    };
    const auto pending=propose_gravity_front({0,0,0},{0,0,0},
        2.0,limited,empty);
    assert(pending.mode==GravityMode::Unknown);
    const auto nohead=propose_gravity_front({0,0,0},{0,0,0},
        0.05,flat,empty);
    assert(nohead.mode==GravityMode::Pond);
    std::cout << "DFL4-R local gravity SDF cases PASS\n";
}
