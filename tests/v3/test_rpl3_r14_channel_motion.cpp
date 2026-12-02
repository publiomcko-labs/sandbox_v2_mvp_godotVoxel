#include "fluids/rpl1_motion.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <optional>
#include <algorithm>
using namespace sandbox::rpl;

int main(){
    Core c(64,1);
    c.add_material({"hydro:water",1000,1});
    Reservoir source;
    source.id="source";source.material="hydro:water";
    source.capacity=Capacity({{0,0},{1,10000},{2,20000},{3,30000}});
    source.litres=26000;source.terrain_revision=7;
    c.add_reservoir(source);
    Opening inlet;
    inlet.id="narrow-physical-jet";
    inlet.source="source";
    inlet.throat={0,0.75,-2.4};inlet.exit=inlet.throat;
    inlet.outward={0,0,1};
    inlet.sill_m=0.3;
    inlet.area_m2=0.8;inlet.max_lps=5000;
    inlet.coefficient=0.62;inlet.target_parcel_litres=100;
    inlet.terrain_revision=7;inlet.wet_connection_certified=true;
    c.add_opening(inlet);
    auto terrain=[](Vec3 p,std::uint64_t)->std::optional<double>{
        // Stress an actual 54cm channel after z>0: it is wide enough
        // for an anisotropic 100L sheet only when it elongates along z
        // and thickens vertically without crossing the real SDF banks.
        // A measured distance field is 1-Lipschitz. The former instant
        // 0.70->0.27m bank switch at z=0 was discontinuous by 43cm,
        // so a millimetre cache legitimately aliased two contradictory
        // pseudo-SDF samples. Test a physical 0.9m tapered rock throat.
        const double t=std::clamp((p.z+0.9)/0.9,0.0,1.0);
        const double bank=0.70-0.43*t;
        const double bevel=std::sqrt(1.0+(0.43/0.9)*(0.43/0.9));
        return std::min(p.y,(bank-std::abs(p.x))/bevel);
    };
    for(int i=0;i<16;++i){
        auto emitted=c.step(0.05,7,terrain);
        assert(emitted.parcels_spawned==1);
        assert(c.audit("hydro:water").exact());
    }
    c.close_opening("narrow-physical-jet");
    assert(c.parcels().size()==16);
    MotionCore motion(c);
    motion.enable_stream_growth(true);
    bool squeezed=false,crossed=false,lock_seen=false;
    bool first_invalid_reported=false;
    std::size_t total_deformations=0;
    const Litres original=c.audit("hydro:water").parcels;
    for(int t=0;t<260;++t){
        auto report=motion.step(0.05,7,terrain);
        total_deformations+=report.narrowing_morphs;
        assert(c.audit("hydro:water").exact());
        assert(c.audit("hydro:water").parcels==original);
        for(const auto& p:c.parcels()){
            if(!first_invalid_reported){
                const auto a=p.half_axes_m;
                const std::array<Vec3,17> offset={
                    Vec3{},Vec3{a.x,0,0},Vec3{-a.x,0,0},
                    Vec3{0,a.y,0},Vec3{0,-a.y,0},
                    Vec3{0,0,a.z},Vec3{0,0,-a.z},
                    Vec3{a.x*.7,a.y*.7,0},Vec3{-a.x*.7,a.y*.7,0},
                    Vec3{a.x*.7,-a.y*.7,0},Vec3{-a.x*.7,-a.y*.7,0},
                    Vec3{0,-a.y*.7,a.z*.7},Vec3{0,-a.y*.7,-a.z*.7},
                    Vec3{a.x*.70710678,0,a.z*.70710678},
                    Vec3{-a.x*.70710678,0,a.z*.70710678},
                    Vec3{a.x*.70710678,0,-a.z*.70710678},
                    Vec3{-a.x*.70710678,0,-a.z*.70710678}};
                for(const auto& probe:offset){
                    const auto sdf=terrain(p.position_m+probe,7);
                    if(sdf && *sdf<=.002){
                        std::cerr<<"R14_FIRST_BAD_END t="<<t
                            <<" id="<<p.id
                            <<" pos="<<p.position_m.x<<","
                                <<p.position_m.y<<","
                                <<p.position_m.z
                            <<" probe="<<probe.x<<","
                                <<probe.y<<","<<probe.z
                            <<" sdf="<<*sdf
                            <<" axes="<<a.x<<","<<a.y<<","<<a.z
                            <<" phase="<<static_cast<int>(
                                motion.state(p.id).phase)<<"\\n";
                        first_invalid_reported=true;
                        break;
                    }
                }
            }
            const auto& state=motion.state(p.id);
            if(state.channel_shape_locked){
                lock_seen=true;
                // The SDF-approved elongated ellipsoid survives the
                // generic kinematic reshaping pass in the same tick.
                assert(p.half_axes_m.y>0);
                assert(p.half_axes_m.x>0 && p.half_axes_m.z>0);
            }
            if(p.position_m.z>0.0 && p.half_axes_m.x<0.28)
                squeezed=true;
            if(p.position_m.z>0.8)crossed=true;
            // Never certify motion through a known rock bank.
            if(p.position_m.z>0.1)
                assert(std::abs(p.position_m.x)+p.half_axes_m.x<=
                       0.27+0.011);
        }
        if(t==30 || t==100 || t==200){
            double max_z=-1e9,min_z=1e9,min_energy=1e9,max_energy=-1e9;
            std::size_t locked=0;
            for(const auto& p:c.parcels()){
                max_z=std::max(max_z,p.position_m.z);
                min_z=std::min(min_z,p.position_m.z);
                min_energy=std::min(min_energy,p.energy_head_m);
                max_energy=std::max(max_energy,p.energy_head_m);
                if(motion.state(p.id).channel_shape_locked)++locked;
            }
            const Parcel* front=nullptr;
            for(const auto& p:c.parcels())
                if(!front || p.position_m.z>front->position_m.z)
                    front=&p;
            if(front)
                std::cerr<<"R14_FRONT_DIAG t="<<t<<" id="<<front->id
                    <<" pos="<<front->position_m.x<<","
                            <<front->position_m.y<<","
                            <<front->position_m.z
                    <<" v="<<front->velocity_mps.x<<","
                          <<front->velocity_mps.y<<","
                          <<front->velocity_mps.z
                    <<" axes="<<front->half_axes_m.x<<","
                             <<front->half_axes_m.y<<","
                             <<front->half_axes_m.z
                    <<" locked="<<motion.state(front->id).channel_shape_locked
                    <<" blocked="<<motion.state(front->id).blocked_contact_ticks
                    <<" phase="<<static_cast<int>(motion.state(front->id).phase)
                    <<" terrain_conflicts="<<report.terrain_conflicts
                    <<" suspended="<<report.suspended
                    <<" energy="<<front->energy_head_m<<"\\n";
            std::cerr<<"R14_DENSE_HEAD_DIAG t="<<t
                <<" z_range="<<min_z<<","<<max_z
                <<" head_range="<<min_energy<<","<<max_energy
                <<" locks="<<locked<<" energy_clamps="<<report.energy_limited
                <<" blocked="<<report.blocked_contacts<<"\\n";
        }
        if(total_deformations>0 && crossed)break;
    }
    if(total_deformations==0 || !crossed){
        std::cerr<<"R14_CHANNEL_CONGESTION_DIAG deformations="
                 <<total_deformations<<" crossed="<<crossed
                 <<" squeezed="<<squeezed
                 <<" first_z="<<c.parcels().front().position_m.z
                 <<" first_half_x="<<c.parcels().front().half_axes_m.x
                 <<" first_half_y="<<c.parcels().front().half_axes_m.y
                 <<" blocked="<<motion.state(c.parcels().front().id)
                                     .blocked_contact_ticks<<"\n";
    }
    assert(total_deformations>0 && squeezed && crossed && lock_seen);
    // F9-density focal: an individual 640L sheet is wider than the
    // certified 54cm throat at the normal supported height. Never teleport
    // or emit it through solid: record whether it legitimately deforms,
    // remains SDF-constrained, or is blocked for >100 real movement ticks.
    // Unlike the small-channel PASS, this is a diagnostic of large scale
    // limits, not a demand for an impossible 640L rigid-body crossing.
    {
        Core heavy(64,1);
        heavy.add_material({"hydro:water",1000,1});
        Reservoir lake;
        lake.id="heavy-source";lake.material="hydro:water";
        lake.capacity=Capacity({{0,0},{1,10000},{2,20000},{3,30000}});
        lake.litres=26000;lake.terrain_revision=7;
        heavy.add_reservoir(lake);
        Opening mouth=inlet;
        mouth.id="large-physical-jet";
        mouth.source="heavy-source";
        mouth.area_m2=3.5;
        mouth.max_lps=20000;
        mouth.target_parcel_litres=640;
        heavy.add_opening(mouth);
        for(int n=0;n<8;++n){
            const auto em=heavy.step(0.05,7,terrain);
            assert(em.parcels_spawned==1);
            assert(heavy.audit("hydro:water").exact());
        }
        heavy.close_opening(mouth.id);
        const Litres exact=heavy.audit("hydro:water").parcels;
        MotionCore thick(heavy);
        thick.enable_stream_growth(true);
        std::size_t max_blocked=0,all_morphs=0,limited=0,reconciled=0;
        double furthest=-100.0;
        for(int t=0;t<145;++t){
            const auto q=thick.step(0.05,7,terrain);
            assert(heavy.audit("hydro:water").exact());
            assert(heavy.audit("hydro:water").parcels==exact);
            assert(q.terrain_conflicts==0);
            all_morphs+=q.narrowing_morphs;
            limited+=q.energy_limited;
            reconciled+=q.stalled_velocity_reconciled;
            for(const auto& p:heavy.parcels()){
                assert(std::isfinite(p.velocity_mps.norm()));
                assert(std::isfinite(p.energy_head_m));
                max_blocked=std::max<std::size_t>(max_blocked,
                    thick.state(p.id).blocked_contact_ticks);
                furthest=std::max(furthest,p.position_m.z);
            }
        }
        // A repeated false high-speed wall contact must be reconciled
        // with actual, certified displacement instead of retried forever.
        assert(reconciled>0);
        assert(max_blocked<100);
        std::cout<<"R14_LARGE_PARCEL_SDF_DIAG litres="<<exact
                 <<" bodies="<<heavy.parcels().size()
                 <<" max_blocked_ticks="<<max_blocked
                 <<" morphs="<<all_morphs
                 <<" energy_limited_ticks="<<limited
                 <<" reconciled_ticks="<<reconciled
                 <<" max_z="<<furthest<<"\\n";
    }
    std::cout<<"RPL3_R14_NARROW_FLOW_PASS morphs="<<total_deformations
             <<" parcels="<<c.parcels().size()<<" litres="<<original<<"\n";
}
