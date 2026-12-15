// RF22A only. Analytic planar SDF, independent exact swept AABB certificate.
#include "fluids/rpl1_motion.hpp"
#include <cassert>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>
using namespace sandbox::rpl;
struct Scene {
    double edge, slab;
    bool obstacle=false, unknown=false, stale=false, channel=false;
    double left=0;
    std::uint64_t revision=7;
    std::optional<double> sample(Vec3 p,std::uint64_t rev) const {
        if(rev!=revision)return std::nullopt;
        if(unknown&&std::abs(p.y-slab)<.015)return std::nullopt;
        double v=edge-p.x;
        if(channel)v=std::min(v,p.x-left);
        if(obstacle)v=std::min(v,std::abs(p.y-slab)-.005);
        return v;
    }
    GeometryState proof(const Parcel& p,Vec3 from,Vec3 to,std::uint64_t rev) const {
        if(stale||rev!=revision)return GeometryState::Unknown;
        const auto a=p.half_axes_m;
        const double lx=std::min(from.x,to.x)-a.x-1e-6;
        const double hx=std::max(from.x,to.x)+a.x+1e-6;
        const double ly=std::min(from.y,to.y)-a.y-1e-6;
        const double hy=std::max(from.y,to.y)+a.y+1e-6;
        if(unknown&&ly<slab+.015&&hy>slab-.015)return GeometryState::Unknown;
        if(edge-hx<=.002||(channel&&lx-left<=.002))return GeometryState::Solid;
        if(obstacle&&ly<slab+.007&&hy>slab-.007)return GeometryState::Solid;
        return GeometryState::Free;
    }
    bool body_free(const Parcel& p)const{
        const auto a=p.half_axes_m;const auto x=p.position_m;
        return edge-x.x-a.x>0&&(!channel||x.x-a.x-left>0)&&
            (!obstacle||x.y-a.y>slab+.005||x.y+a.y<slab-.005);
    }
};
static void seed(Core& c,Litres amount,Vec3 direction){
    c.add_material({"hydro:water"});
    Reservoir lake;lake.id="lake";lake.material="hydro:water";
    lake.capacity=Capacity({{0,0},{1,1000},{2,2000},{3,3000}});
    lake.litres=2500;lake.terrain_revision=7;c.add_reservoir(lake);
    Opening mouth;mouth.id="rf22a";mouth.source="lake";mouth.throat={.25,1.6,.25};
    mouth.exit=mouth.throat;mouth.outward=direction;mouth.terrain_revision=7;
    mouth.sill_m=.1;mouth.area_m2=amount==20?.30:.15;mouth.coefficient=.65;
    mouth.target_parcel_litres=amount;mouth.max_lps=static_cast<double>(amount)*20.;
    mouth.wet_connection_certified=true;c.add_opening(mouth);
    auto air=[](Vec3,std::uint64_t)->std::optional<double>{return 100.;};
    auto q=c.step(.05,7,air);assert(q.parcels_spawned==1&&q.emitted_litres==amount);
    c.close_opening(mouth.id);assert(c.audit("hydro:water").exact());
}
struct Result{
    double distance=0,drop=0,first_distance=0;int exit_tick=-1;
    std::size_t collisions=0,parcel_ticks=0,zone_ticks=0,saved=0,proof_calls=0,proof_free=0,translation_denials=0,sweep_accepted=0,first_denials=0,first_accepted=0;
};
static Result run(Litres amount,const std::string& name,bool enable){
    Core c(16,1);seed(c,amount,{0,-1,0});MotionCore m(c);m.enable_stream_growth();
    const auto initial=c.parcels().front();const auto start=initial.position_m;
    Scene scene{start.x+initial.half_axes_m.x+.0022,start.y-initial.half_axes_m.y-.30};
    if(name=="free")scene.edge+=10;
    if(name=="channel"||name=="asym_channel"){
        scene.channel=true;
        scene.left=start.x-initial.half_axes_m.x-(name=="channel"?.0022:.04);
    }
    if(name=="obstacle"||name=="obstacle_inside")scene.obstacle=true;
    if(name=="unknown"||name=="unknown_inside")scene.unknown=true;
    if(name=="obstacle_inside"||name=="unknown_inside"){
        // Beyond the original 110mm support test (22mm underside
        // offset), but inside the first downward proposal (~226mm).
        scene.slab=start.y-initial.half_axes_m.y-.17;
        assert(scene.proof(initial,start,start+Vec3{0,-.22,0},7)==
            (scene.unknown?GeometryState::Unknown:GeometryState::Solid));
    }
    if(name=="stale")scene.stale=true;
    auto sample=[&](Vec3 p,std::uint64_t rev){return scene.sample(p,rev);};
    // Independent geometric witness: the complete initial body and a
    // 20mm vertical translation fit the planar wall/slot, not just 17 points.
    if(name=="wall"||name=="channel"||name=="asym_channel"){
        assert(scene.proof(initial,start,start+Vec3{0,-.02,0},7)==GeometryState::Free);
        assert(scene.edge-start.x-initial.half_axes_m.x>.002);
        assert(scene.edge-start.x-initial.half_axes_m.x<.0025);
    }
    Result result;
    for(int t=1;t<=40;++t){
        if(name=="revision"&&t==16){scene.revision=8;scene.stale=true;}
        if(name=="revision"&&t==24)scene.stale=false;
        const auto before=c.parcels().front();
        MotionReport q;
#ifdef RF22A_CANDIDATE
        MotionCore::ContactSweepCertificate cert;
        if(enable)cert=[&](const Parcel& p,Vec3 from,Vec3 to,std::uint64_t rev){
            ++result.proof_calls;const auto v=scene.proof(p,from,to,rev);
            if(v==GeometryState::Free)++result.proof_free;
            else if((to-from).norm()>1e-9)++result.translation_denials;
            return v;
        };
        q=m.step(.05,scene.revision,sample,{}, {},cert);
        result.sweep_accepted+=q.rf22a_contact_sweep_accepted;
#else
        assert(!enable);q=m.step(.05,scene.revision,sample);
#endif
        assert(c.audit("hydro:water").exact()&&c.parcels().size()==1);
        const auto& p=c.parcels().front();
        assert(p.id==initial.id&&p.litres==amount&&p.material==initial.material);
        assert(std::abs(4*pi*p.half_axes_m.x*p.half_axes_m.y*p.half_axes_m.z/3-amount/1000.)<1e-10);
        assert(p.energy_head_m<=before.energy_head_m+1e-9);
        assert(scene.body_free(p));
        if(scene.obstacle)assert(p.position_m.y-p.half_axes_m.y>scene.slab+.005);
        if(scene.unknown)assert(p.position_m.y-p.half_axes_m.y>=scene.slab+.015-1e-9);
        result.distance+=(p.position_m-before.position_m).norm();
        if(t==1){
            result.first_distance=result.distance;
            result.first_denials=result.translation_denials;
            result.first_accepted=result.sweep_accepted;
        }
        result.drop=start.y-p.position_m.y;result.collisions+=q.collisions;
        result.saved+=q.rf2_refinement_saved_lookups;
        ++result.parcel_ticks;
        if(result.exit_tick<0){
            ++result.zone_ticks;
            if(result.drop>=.20)result.exit_tick=t;
        }
    }
    std::cout<<std::setprecision(17)<<"RF22A "<<name<<" volume="<<amount<<" enabled="<<enable
        <<" distance="<<result.distance<<" drop="<<result.drop<<" collisions="<<result.collisions
        <<" exit_tick="<<result.exit_tick<<" zone_ticks="<<result.zone_ticks<<" parcel_ticks="<<result.parcel_ticks
        <<" saved="<<result.saved<<" proof_calls="<<result.proof_calls<<" proof_free="<<result.proof_free
        <<" translation_denials="<<result.translation_denials<<" sweep_accepted="<<result.sweep_accepted
        <<" first_distance="<<result.first_distance<<" first_denials="<<result.first_denials
        <<" first_accepted="<<result.first_accepted<<" ledger=exact"<<std::endl;
    return result;
}
static void remaining(){
#ifdef RF22A_CANDIDATE
    for(const std::string name:{"obstacle_inside","unknown_inside"}){
        const auto old=run(3,name,false);
        const auto next=run(3,name,true);
        // Must refuse the FIRST intersecting whole proposal. Later smaller
        // genuinely free proposals may progress without crossing the band.
        assert(old.first_distance==0&&next.first_denials>0&&
               next.first_accepted==0&&next.first_distance==0);
    }
    const auto channel_old=run(3,"asym_channel",false);
    const auto channel_new=run(3,"asym_channel",true);
    assert(channel_old.distance==0&&channel_new.drop>.20&&channel_new.proof_free>0);
#endif
    const auto control=run(20,"wall",false);assert(control.saved==0&&control.distance==0);
#ifdef RF22A_CANDIDATE
    const auto other=run(20,"wall",true);assert(other.distance==control.distance&&other.collisions==control.collisions&&other.proof_calls==0);
#endif
}
int main(int argc,char** argv){
    if(argc==2&&std::string(argv[1])=="remaining"){
        remaining();std::cout<<"RF22A_FOCAL_PASS\n";return 0;
    }
    assert(argc==1);
    for(Litres amount:{1,3,5}){
        const auto old=run(amount,"wall",false);
        assert(old.distance==0&&old.exit_tick==-1&&old.collisions==40&&old.saved>0);
#ifdef RF22A_CANDIDATE
        const auto next=run(amount,"wall",true);
        assert(next.drop>.20&&next.exit_tick>0&&next.zone_ticks<old.zone_ticks&&next.collisions<old.collisions&&next.proof_free>0);
#endif
    }
    for(const std::string name:{"channel","free","obstacle","unknown","stale","revision"}){
        const auto old=run(3,name,false);
        if(name=="channel"||name=="stale")assert(old.distance==0&&old.collisions==40);
        if(name=="free")assert(old.drop>.20&&old.collisions==0);
#ifdef RF22A_CANDIDATE
        const auto next=run(3,name,true);
        // The exactly symmetric channel may have zero proposed motion
        // (central normal degeneracy); no new acceleration is authorized.
        if(name=="channel"){
            if(next.proof_free==0)assert(next.distance==old.distance&&next.collisions==old.collisions);
            else assert(next.drop>.20);
        }
        if(name=="revision")assert(next.drop>.20&&next.proof_free>0);
        if(name=="free"||name=="stale")assert(next.distance==old.distance&&next.collisions==old.collisions&&next.proof_free==0);
        // Either the original sampled guard or the full proof can
        // safely refuse. The inside controls below specifically force a
        // whole-sweep rejection when the first sampled piece is clear.
        if(name=="obstacle"||name=="unknown")assert(next.exit_tick==-1||next.translation_denials>0||next.proof_free>0);
#endif
    }
    remaining();
    std::cout<<"RF22A_FOCAL_PASS\n";
}
