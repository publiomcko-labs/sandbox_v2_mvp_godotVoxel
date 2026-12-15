// RF2.1 temporal micro-wall witness: identical fixture and public Motion API in RF1/RF2.
#include "fluids/rpl1_motion.hpp"
#include <cassert>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <string>
using namespace sandbox::rpl;
using Clock=std::chrono::steady_clock;
template<class R> std::size_t saved(const R& q){
    if constexpr(requires{q.rf2_refinement_saved_lookups;})return q.rf2_refinement_saved_lookups;
    else return 0;
}
int main(int argc,char** argv){
    assert(argc==2);const std::string mode=argv[1];assert(mode=="contract"||mode=="measure");
    std::cout<<std::setprecision(17);
    auto vec=[](Vec3 p){std::cout<<' '<<p.x<<' '<<p.y<<' '<<p.z;};
    for(Litres amount:{1,3,5,20}){
        Core c(16,1);c.add_material({"hydro:water"});
        Reservoir lake;lake.id="lake";lake.material="hydro:water";
        lake.capacity=Capacity({{0,0},{1,1000},{2,2000},{3,3000}});
        lake.litres=2500;lake.terrain_revision=7;c.add_reservoir(lake);
        Opening mouth;mouth.id="rf2";mouth.source="lake";mouth.throat={.25,1.6,.25};
        mouth.exit=mouth.throat;mouth.outward={0,-1,0};mouth.terrain_revision=7;
        mouth.sill_m=.1;mouth.area_m2=amount==20?.30:.15;mouth.coefficient=.65;
        mouth.target_parcel_litres=amount;mouth.max_lps=static_cast<double>(amount)*20.;
        mouth.wet_connection_certified=true;c.add_opening(mouth);
        auto air=[](Vec3,std::uint64_t)->std::optional<double>{return 100.;};
        auto out=c.step(.05,7,air);assert(out.parcels_spawned==1&&out.emitted_litres==amount);
        c.close_opening(mouth.id);MotionCore m(c);m.enable_stream_growth();
        const auto initial=c.parcels().front().position_m;
        const double edge=initial.x+c.parcels().front().half_axes_m.x+.0022;
        auto sdf=[&](Vec3 p,std::uint64_t r)->std::optional<double>{assert(r==7);return edge-p.x;};
        double ns=0;std::size_t hits=0,avoided=0,raw=0,quiet=0,collisions=0;
        for(int tick=0;tick<80;++tick){
            const auto start=mode=="measure"?Clock::now():Clock::time_point{};
            const auto q=m.step(.05,7,sdf);
            if(mode=="measure")ns+=std::chrono::duration<double,std::nano>(Clock::now()-start).count();
            assert(c.audit("hydro:water").exact()&&c.parcels().size()==1);
            const auto& p=c.parcels().front();const auto& s=m.state(p.id);const auto& h=s.retention;
            assert(p.litres==amount&&p.position_m.x==initial.x&&p.position_m.y==initial.y&&p.position_m.z==initial.z);
            assert(q.work_deferred==0&&!m.retention_candidate(p.id)&&!h.current_floor&&q.emission.emitted_litres==0);
            assert(std::abs(4*pi*p.half_axes_m.x*p.half_axes_m.y*p.half_axes_m.z/3-p.litres/1000.)<1e-10);
            hits+=q.sdf_cache_hits;avoided+=saved(q);raw+=q.sdf_queries;collisions+=q.collisions;
            quiet+=p.velocity_mps.norm()<=.001;
            // Exact cross-version comparison outside the measured interval.
            std::cout<<"STATE "<<amount<<' '<<tick<<' '<<c.reservoir("lake").litres<<' '<<p.id<<' '<<p.litres<<' '<<p.material<<' '<<p.source_opening;
            vec(p.position_m);vec(p.velocity_mps);vec(p.half_axes_m);vec(p.forward);
            std::cout<<' '<<p.energy_head_m<<' '<<p.terrain_revision<<' '<<p.relay_hops<<' '<<static_cast<int>(s.phase)<<' '<<s.quiet_contact_ticks<<' '<<s.blocked_contact_ticks<<' '<<s.supported<<' '<<s.channel_shape_locked<<' '<<s.realized_transport_mps;
            vec(s.surface_normal);std::cout<<' '<<s.last_relay_tick<<' '<<h.valid<<' '<<h.current_known<<' '<<h.current_floor<<' '<<h.ever_floor<<' '<<h.age_s<<' '<<h.revision<<' '<<h.resets;
            vec(h.minimum);vec(h.current);std::cout<<' '<<h.reason<<' '<<h.last_reset_reason<<' '<<q.sdf_queries<<' '<<q.substeps<<' '<<q.moved<<' '<<q.collisions<<' '<<q.suspended<<' '<<q.resumed<<' '<<q.settling<<' '<<q.blocked_contacts<<' '<<q.energy_limited<<' '<<q.narrowing_morphs<<' '<<q.offcentre_supports<<' '<<q.stalled_velocity_reconciled<<' '<<q.work_deferred<<' '<<q.terrain_conflicts<<'\n';
            std::cout<<"LOOKUP "<<amount<<' '<<tick<<' '<<q.sdf_cache_hits<<' '<<saved(q)<<'\n';
        }
        if(amount<=5)assert(quiet>=40&&collisions>=40);else assert(avoided==0);
        std::cout<<"TOTAL "<<amount<<' '<<raw<<' '<<hits<<' '<<avoided<<' '<<quiet<<' '<<collisions<<' '<<ns<<'\n';
    }
    std::cout<<"RF2_PAIR_COMPLETE\n";
}
