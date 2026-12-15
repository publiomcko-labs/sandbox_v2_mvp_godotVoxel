// RF22A functional closure: new independent controls, no repeated GCC pairs.
#include "fluids/rpl1_motion.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
using namespace sandbox::rpl;
static constexpr double dt=.05;
static auto air=[](Vec3,std::uint64_t)->std::optional<double>{return 100.;};
static void seed(Core& c,int count){
    c.add_material({"hydro:water"});
    Reservoir lake;lake.id="lake";lake.material="hydro:water";
    lake.capacity=Capacity({{0,0},{1,1000},{2,2000},{3,3000}});
    lake.litres=2500;lake.terrain_revision=7;c.add_reservoir(lake);
    for(int i=0;i<count;++i){
        Opening mouth;mouth.id="closure"+std::to_string(i);mouth.source="lake";
        mouth.throat={2.*i,1.6,.25};mouth.exit=mouth.throat;mouth.outward={0,-1,0};
        mouth.terrain_revision=7;mouth.sill_m=.1;mouth.area_m2=.15;
        mouth.coefficient=.65;mouth.target_parcel_litres=3;mouth.max_lps=60.;
        mouth.wet_connection_certified=true;c.add_opening(mouth);
        auto q=c.step(dt,7,air);assert(q.parcels_spawned==1&&q.emitted_litres==3);
        c.close_opening(mouth.id);
    }
    assert(c.parcels().size()==static_cast<std::size_t>(count));
    assert(c.audit("hydro:water").exact());
}
// Only initial kinematics of real ledger-owned test parcels are arranged.
// Core is non-const; its public const view is not a runtime mutation API.
static std::vector<Parcel>& fixture_owners(Core& c){
    return const_cast<std::vector<Parcel>&>(c.parcels());
}
struct Plane {
    double wall,offset;
    Vec3 n;
    bool floor;
    bool left_wall=false;
    double left=0;
    double clearance(const Parcel& p)const{
        double v=wall-p.position_m.x-p.half_axes_m.x;
        if(left_wall)v=std::min(v,p.position_m.x-p.half_axes_m.x-left);
        if(floor){
            const auto a=p.half_axes_m;
            const double support=std::sqrt(std::pow(n.x*a.x,2)+std::pow(n.y*a.y,2)+std::pow(n.z*a.z,2));
            v=std::min(v,dot(n,p.position_m)-offset-support);
        }
        return v;
    }
    std::optional<double> sample(Vec3 x,std::uint64_t rev)const{
        if(rev!=7)return std::nullopt;
        double v=wall-x.x;if(left_wall)v=std::min(v,x.x-left);
        return floor?std::min(v,dot(n,x)-offset):v;
    }
    GeometryState certify(const Parcel& p,Vec3 from,Vec3 to,std::uint64_t rev)const{
        if(rev!=7)return GeometryState::Unknown;
        const auto a=p.half_axes_m;
        const Vec3 lo{std::min(from.x,to.x)-a.x-1e-6,
                      std::min(from.y,to.y)-a.y-1e-6,
                      std::min(from.z,to.z)-a.z-1e-6};
        const Vec3 hi{std::max(from.x,to.x)+a.x+1e-6,
                      std::max(from.y,to.y)+a.y+1e-6,
                      std::max(from.z,to.z)+a.z+1e-6};
        if(wall-hi.x<=.002||(left_wall&&lo.x-left<=.002))return GeometryState::Solid;
        if(floor){
            const Vec3 extremum{n.x>=0?lo.x:hi.x,n.y>=0?lo.y:hi.y,n.z>=0?lo.z:hi.z};
            if(dot(n,extremum)-offset<=.002)return GeometryState::Solid;
        }
        return GeometryState::Free;
    }
};
struct Stats {
    double distance=0,first_dx=0,first_dy=0,first_dz=0,first_vz=0,first_speed=0;
    std::size_t accepts=0,collisions=0,energy_limited=0,proofs=0,pressure_cells=0;
};
static Stats control(const std::string& kind,bool enabled,bool collective=false){
    const bool incline=kind=="incline",energy=kind=="energy",pressure=kind=="pressure";
    const int count=collective?3:1;
    Core c(16,1);seed(c,count);auto& owners=fixture_owners(c);
    const Vec3 n=incline?normalized_or({0,1,-.2}):Vec3{0,1,0};
    for(int i=0;i<count;++i){
        auto& p=owners[static_cast<std::size_t>(i)];
        p.position_m={.25,1.6,pressure?(i==0?.41:i==1?.25:.09):.25};
        // Three separately owned, nonoverlapping 3L ellipsoids in one
        // half-metre column. Preserve each geometric volume exactly.
        if(pressure){p.half_axes_m.y*=1.3;p.half_axes_m.z/=1.3;}
        p.velocity_mps=energy?Vec3{0,-12,0}:Vec3{};
        // Energy control deliberately starts with excess velocity and a
        // known finite head: the original energy limiter must clamp it.
        p.energy_head_m=p.position_m.y+(energy?.01:0.);
    }
    const auto initial=owners;
    const auto a=initial.front().half_axes_m;
    const double support=std::abs(n.x)*a.x+std::abs(n.y)*a.y+std::abs(n.z)*a.z;
    Plane plane{.25+a.x+.0022,dot(n,initial.front().position_m)-support-.035,n,!energy};
    if(pressure){plane.left_wall=true;plane.left=.25-a.x-.04;}
    if(kind=="rest")plane.offset=initial.front().position_m.y-a.y-.012;
    for(const auto& p:initial){
        assert(plane.clearance(p)>0);
        assert(plane.certify(p,p.position_m,p.position_m,7)==GeometryState::Free);
    }
    if(energy)assert(plane.certify(initial.front(),initial.front().position_m,initial.front().position_m+Vec3{0,0,0},8)==GeometryState::Unknown);
    MotionCore m(c);m.enable_stream_growth();Stats stats;
    auto sample=[&](Vec3 p,std::uint64_t rev){return plane.sample(p,rev);};
    // One integration step for isolated force causality, followed by a
    // longer immobility control. No geometry change or source injection.
    const int ticks=kind=="rest"?40:1;
    for(int t=0;t<ticks;++t){
        const auto before=owners;
        std::map<std::uint64_t,std::vector<Vec3>> proven;
        MotionCore::ContactSweepCertificate cert;
        if(enabled)cert=[&](const Parcel& p,Vec3 from,Vec3 to,std::uint64_t rev){
            ++stats.proofs;const auto verdict=plane.certify(p,from,to,rev);
            if(verdict==GeometryState::Free&&(to-from).norm()>1e-12){
                proven[p.id].push_back(to);
                assert(plane.certify(p,from,to,rev)==GeometryState::Free);
            }
            return verdict;
        };
        auto q=m.step(dt,7,sample,{}, {},cert);
        stats.accepts+=q.rf22a_contact_sweep_accepted;stats.collisions+=q.collisions;
        stats.energy_limited+=q.energy_limited;stats.pressure_cells=q.pressure_cells;
        assert(c.audit("hydro:water").exact()&&owners.size()==initial.size());
        for(std::size_t i=0;i<owners.size();++i){
            const auto& p=owners[i];const auto& old=before[i];const Vec3 delta=p.position_m-old.position_m;
            assert(p.id==initial[i].id&&p.litres==3&&p.material==initial[i].material);
            assert(std::abs(4*pi*p.half_axes_m.x*p.half_axes_m.y*p.half_axes_m.z/3-.003)<1e-10);
            assert(plane.clearance(p)>0);
            assert(p.energy_head_m<=old.energy_head_m+1e-9);
            const double own_column_bound=static_cast<double>(3*count)/(1000.*.25);
            assert(p.position_m.y+dot(p.velocity_mps,p.velocity_mps)/(2*gravity_mps2)<=
                   old.energy_head_m+own_column_bound+1e-9);
            if(proven.count(p.id)){
                assert((p.position_m-proven.at(p.id).back()).norm()<1e-9);
            }
            if(kind=="rest")assert(delta.norm()<1e-12&&p.velocity_mps.norm()<1e-12);
            if(t==0&&i==0){
                stats.first_dx=delta.x;stats.first_dy=delta.y;stats.first_dz=delta.z;
                stats.first_vz=p.velocity_mps.z;stats.first_speed=p.velocity_mps.norm();
            }
            stats.distance+=delta.norm();
        }
    }
    std::cout<<std::setprecision(17)<<"RF22A_CLOSURE "<<kind<<" enabled="<<enabled<<" collective="<<collective
        <<" distance="<<stats.distance<<" dx="<<stats.first_dx<<" dy="<<stats.first_dy<<" dz="<<stats.first_dz
        <<" vz="<<stats.first_vz<<" speed="<<stats.first_speed<<" accepted="<<stats.accepts
        <<" collisions="<<stats.collisions<<" energy_limited="<<stats.energy_limited
        <<" pressure_cells="<<stats.pressure_cells<<" proofs="<<stats.proofs<<" ledger=exact"<<std::endl;
    return stats;
}
int main(int argc,char** argv){
    assert(argc==1||(argc==2&&std::string(argv[1])=="remaining"));
    if(argc==1){
        const auto slope0=control("incline",false),slope1=control("incline",true);
        assert(slope0.distance==0&&slope1.accepts>0&&slope1.first_dy<0&&slope1.first_dz<0);
    }
    const auto solo0=control("pressure",false),solo1=control("pressure",true);
    assert(solo0.distance==0&&solo1.distance==0&&solo1.accepts==0);
    const auto dense0=control("pressure",false,true),dense1=control("pressure",true,true);
    assert(dense0.distance==0&&dense1.accepts>0&&dense1.first_dz>0&&dense1.first_vz>0);
    assert(std::abs(dense1.first_vz-dense0.first_vz)<1e-12);
    const auto e0=control("energy",false),e1=control("energy",true);
    assert(e0.energy_limited>0&&e1.energy_limited>0&&e1.accepts>0&&e1.first_dy<0);
    const double max_speed=std::sqrt(2*gravity_mps2*(.01+3./250.));
    assert(e1.first_speed<=max_speed+1e-9&&e1.distance<=max_speed*dt+1e-9);
    const auto rest0=control("rest",false),rest1=control("rest",true);
    assert(rest0.distance==0&&rest1.distance==0&&rest1.accepts==0&&rest1.proofs==0);
    std::cout<<"RF22A_FUNCTIONAL_CONTROLS_PASS"<<std::endl;
}
