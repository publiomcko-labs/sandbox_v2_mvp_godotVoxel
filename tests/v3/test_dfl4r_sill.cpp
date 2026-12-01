#include "fluids/dfl4_domain.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandbox::fluids;
int main(){
    const auto cut=[](double,double,double){return false;};
    auto rock=[](double x,double y,double z,double& sdf) {
        // Deep local valley, an actual rock lip at x=2.5 and a dry
        // downstream corridor. The horizon at x=3m is not the sill.
        const double floor=x<2.5?-1.4:0.45;
        sdf=std::min({y-floor,2.5-y,1.3-std::abs(z),
                      x+2.5,3.8-x});
        return true;
    };
    const auto pond=survey_local_domain(0,0,-1.25,2.5,
        0.75,3,1024,rock,cut);
    assert(pond.certified());
    assert(pond.open_boundary && pond.physical_sill);
    assert(!pond.spill_edges.empty());
    assert(pond.spill_head_m>0.35 && pond.spill_head_m<1.35);
    const auto edge=pond.spill_edges.front();
    assert(edge[0]<2.5+0.5 &&edge[3]<3.1);
    // An infinite flat floor is not a finite basin with a fabricated
    // spill at the artificial sample horizon.
    auto plain=[](double,double y,double,double& sdf) {
        sdf=y+1.0;return true;
    };
    const auto no_basin=survey_local_domain(0,0,-0.75,2.25,
        0.75,3,1024,plain,cut);
    assert(!no_basin.certified());
    assert(no_basin.open_boundary && !no_basin.physical_sill);
    // Unknown at the crest must not be interpreted as rock or air.
    auto lost=[&](double x,double y,double z,double& sdf) {
        if(x>2.25 &&y>0.25)return false;
        return rock(x,y,z,sdf);
    };
    const auto unknown=survey_local_domain(0,0,-1.25,2.5,
        0.75,3,1024,lost,cut);
    assert(!unknown.certified() &&unknown.unknown);
    // Two rock sills in series: the first shelf is LOWER (-0.6m)
    // than the second (+0.65m). The first/min crest cannot authorize
    // overflow through the downstream high dam.
    auto serial_rock=[](double x,double y,double z,double& sdf) {
        const double floor=x<1.5?-2.0:
            (x<3.0?-0.6:(x<4.5?-2.0:
            (x<6.0?0.65:-2.0)));
        sdf=std::min({y-floor,3.0-y,1.1-std::abs(z),
                      x+2.5,9.0-x});
        return true;
    };
    const auto serial=survey_local_domain(0.0,0.0,
        -1.75,2.5,0.75,10,8192,serial_rock,cut);
    assert(serial.certified());
    assert(serial.open_boundary &&serial.physical_sill);
    assert(serial.spill_head_m>0.40 &&
           "the controlling saddle is the highest required crest");
    std::cout<<"DFL4R_SDF_SERIAL_SADDLE_PASS sill="
             <<serial.spill_head_m<<"\\n";
    std::cout<<"DFL4R_SDF_PHYSICAL_SILL_PASS height="
             <<pond.spill_head_m<<" edges="<<pond.spill_edges.size()
             <<"\n";
}
