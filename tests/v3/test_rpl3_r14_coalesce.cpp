#include "fluids/rpl1_motion.hpp"
#include <cassert>
#include <iostream>
#include <cmath>
#include <optional>
using namespace sandbox::rpl;
int main(){
    Core c(2,1);
    c.add_material({"hydro:water",1000,1});
    Reservoir lake;
    lake.id="src";lake.material="hydro:water";
    lake.capacity=Capacity({{0,0},{1,10000},{2,20000}});
    lake.litres=16000;lake.terrain_revision=7;
    c.add_reservoir(lake);
    Opening o;
    o.id="lip";o.source="src";
    o.throat={0,1.25,0};o.exit=o.throat;
    o.outward={1,0,0};
    o.sill_m=0.5;o.area_m2=0.8;o.max_lps=8000;
    o.target_parcel_litres=100;
    o.terrain_revision=7;o.wet_connection_certified=true;
    c.add_opening(o);
    auto air=[](Vec3 p,std::uint64_t)->std::optional<double>{
        return p.y;
    };
    for(int i=0;i<2;++i){
        const auto rep=c.step(0.05,7,air);
        assert(rep.parcels_spawned==1);
    }
    assert(c.parcels().size()==2);
    // Reproduce the 512-slot GPU deadlock at a 2-slot focal scale.
    c.step(0.05,7,air);
    assert(c.opening("lip").state==OutletState::Budget);
    const Litres before=c.audit("hydro:water").parcels;
    const auto a=c.parcels()[0],b=c.parcels()[1];
    MotionCore motion(c);
    const bool merged=motion.coalesce_supported(a.id,b.id,7,air);
    assert(merged);
    assert(c.parcels().size()==1);
    assert(c.parcels()[0].litres==before);
    assert(c.audit("hydro:water").exact());
    assert(c.opening("lip").state==OutletState::Ready);
    const auto born=c.step(0.05,7,air);
    assert(born.parcels_spawned==1);
    assert(c.parcels().size()==2);
    assert(c.audit("hydro:water").exact());
    const auto &one=c.parcels()[0];
    const double volume=4*pi*one.half_axes_m.x*
                        one.half_axes_m.y*one.half_axes_m.z/3;
    assert(volume>=before/1000.0-1e-10);
    assert(c.audit("hydro:water").exact());
    // An unknown SDF must never authorize a mass-moving coalescence.
    Core d(32,1);d.add_material({"hydro:water",1000,1});
    lake.litres=16000;d.add_reservoir(lake);d.add_opening(o);
    for(int i=0;i<2;++i)assert(d.step(0.05,7,air).parcels_spawned==1);
    MotionCore n(d);
    auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{
        return std::nullopt;
    };
    assert(!n.coalesce_supported(d.parcels()[0].id,d.parcels()[1].id,
                                 7,unknown));
    assert(d.parcels().size()==2 && d.audit("hydro:water").exact());
    std::cout<<"RPL3_R14_SUPPORTED_COALESCE_PASS litres="<<before<<'\n';
}
