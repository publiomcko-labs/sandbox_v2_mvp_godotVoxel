#include "fluids/dfl3_flow.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandbox::fluids;

// Excavated lip: pure-air A* would cross x=90..92 at y=4.5 with no support.
// A physically valid drop and lower supported continuation are available.
struct LipPocket : SdfAuthority {
    bool sample(WorldPoint p,std::uint64_t,double& sdf) override {
        if(std::abs(p.z-20)>12.0) {sdf=-3;return true;}
        const double floor=(p.x>=89.6 && p.x<92.4)?2.25:3.6;
        sdf=p.y-floor;
        return true;
    }
};
int main() {
    StaticRecipe recipe;
    recipe.seed=20261119;
    FlowRuntime flow(recipe);
    flow.add_material({"hydro:water",1000.0,1.0});
    LipPocket sdf;
    auto edit=flow.preflight({91.8,4.65,20},6.0,false,0,sdf);
    assert(edit.allowed && edit.touches_water && edit.candidate);
    flow.on_edit(edit,1);
    bool admitted=false,downward=false;
    for(int tick=0;tick<120;++tick) {
        auto frame=flow.step(50000000ULL,32,sdf,1);
        flow.audit();
        if(frame.admitted>0)admitted=true;
        for(const auto& [key,r]:flow.routes()) {
            (void)key;
            for(std::size_t i=1;i<r.points.size();++i) {
                const auto a=r.points[i-1],b=r.points[i];
                if(b.y<a.y-0.35)downward=true;
                if(std::abs(a.y-b.y)>0.02)continue;
                for(double t:{0.0,0.25,0.5,0.75,1.0}) {
                    const auto p=a+(b-a)*t;
                    const double radius=std::hypot(p.x-45.0,p.z-20.0);
                    if(radius<=recipe.radius-0.5 && p.y<recipe.head-0.18)
                        continue;
                    double value=0;
                    assert(sdf.sample({p.x,p.y-0.75,p.z},1,value));
                    assert(value<=0.16 && "horizontal segment over dry void");
                }
            }
        }
        if(admitted && downward)break;
    }
    assert(admitted && "viable outlet must transfer positive litres");
    assert(downward && "unsupported lip requires downward initial motion");
    std::cout<<"DFL4R_T5A_POCKET_CAUSAL_GRAVITY_PASS\n";
}
