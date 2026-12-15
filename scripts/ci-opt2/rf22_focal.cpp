// Diagnostic only: unchanged production helpers.
#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandbox::rpl;
static void retention(){
    Parcel p;p.litres=3;p.position_m={0,.6,0};
    p.half_axes_m={.22,.06,.003/(4*pi/3*.22*.06)};
    const double nx=std::sqrt(.96),ny=.2;
    auto flank=[&](Vec3 at,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return nx*at.x+ny*(at.y-.6)+.22;
    };
    const auto near=flank({-.22,.6,0},7);
    assert(near&&*near>0&&*near<.025&&ny>.15);
    RetentionConfig cfg;RetentionHistory h;
    for(int t=0;t<60;++t){
        const auto o=retention_observe(p,7,flank);
        assert(o&&!o->floor);h.observe(*o,7,.05,cfg);
    }
    assert(h.current_known&&!h.current_floor&&h.age_s>cfg.seconds&&!h.candidate(cfg));
    std::cout<<"RF22_FLANK_NO_FLOOR age="<<h.age_s<<" candidate="<<h.candidate(cfg)<<"\n";
    auto floor=[](Vec3 at,std::uint64_t)->std::optional<double>{return at.y-.50;};
    RetentionHistory f;
    for(int t=0;t<60;++t){
        const auto o=retention_observe(p,7,floor);
        assert(o&&o->floor);f.observe(*o,7,.05,cfg);
    }
    assert(f.candidate(cfg));
    auto unknown=[](Vec3 at,std::uint64_t)->std::optional<double>{
        if(at.y<.53)return std::nullopt;
        return at.y-.50;
    };
    assert(!retention_observe(p,7,unknown));f.pause("bottom_unknown");
    assert(!f.candidate(cfg));const auto age=f.age_s;
    f.observe(*retention_observe(p,7,floor),7,.05,cfg);
    assert(f.age_s==age&&f.candidate(cfg));
    f.observe(*retention_observe(p,8,floor),8,.05,cfg);
    assert(f.age_s==0&&!f.candidate(cfg));
    std::cout<<"RF22_FLOOR_UNKNOWN_REVISION_PASS\n";
}
static void admission(Litres initial){
    Core c(16,1);c.add_material({"hydro:water"});
    Reservoir source;source.id="source";source.material="hydro:water";
    source.capacity=Capacity({{0,0},{1,1000},{2,2000},{3,3000}});
    source.litres=2500;source.terrain_revision=7;c.add_reservoir(source);
    Opening mouth;mouth.id="rf22";mouth.source="source";
    mouth.throat={.25,1.6,.25};mouth.exit=mouth.throat;mouth.outward={0,-1,0};
    mouth.terrain_revision=7;mouth.sill_m=.1;mouth.area_m2=.15;
    mouth.coefficient=.65;mouth.target_parcel_litres=3;mouth.max_lps=60.;
    mouth.wet_connection_certified=true;c.add_opening(mouth);
    auto air=[](Vec3,std::uint64_t)->std::optional<double>{return 100.;};
    const auto spawn=c.step(.05,7,air);
    assert(spawn.parcels_spawned==1&&spawn.emitted_litres==3);
    c.close_opening(mouth.id);const auto p=c.parcels().front();
    const double bottom=p.position_m.y-p.half_axes_m.y-.08;
    Reservoir receiver;receiver.id="receiver";receiver.material=p.material;
    receiver.capacity=Capacity({{bottom,0},{bottom+.20,10}});
    receiver.litres=initial;receiver.terrain_revision=7;c.add_reservoir(receiver);
    Basin b;b.id="receiver";b.anchor={p.position_m.x,bottom,p.position_m.z};
    b.bottom_m=bottom;b.spacing_m=.375;b.revision=7;b.g20.initialized=true;
    b.geometry.slices.push_back({bottom+.10,5,{{p.position_m.x,p.position_m.z}}});
    index_certified_basin(b);
    const double head=c.reservoir("receiver").head();
    auto floor=[&](Vec3 at,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return at.y-bottom;
    };
    G20ContactEvidence ev;
    assert(g20_parcel_contact(b,p,head,7,floor,&ev));
    assert(ev.reason==G20ContactReason::Accepted);
    auto far=p;far.position_m.x+=8;
    assert(!g20_parcel_contact(b,far,head,7,floor,&ev)&&ev.reason==G20ContactReason::Footprint);
    auto high=p;high.position_m.y+=2;
    assert(!g20_parcel_contact(b,high,head,7,floor,&ev)&&ev.reason==G20ContactReason::Height);
    assert(!g20_parcel_contact(b,p,head,8,floor,&ev)&&ev.reason==G20ContactReason::Unknown);
    auto solid=[](Vec3,std::uint64_t)->std::optional<double>{return -1.;};
    assert(!g20_parcel_contact(b,p,head,7,solid,&ev)&&ev.reason==G20ContactReason::Solid);
    const auto limit=g21_admission_limit(b,c.reservoir("receiver"));
    const auto free=std::max<Litres>(0,limit-initial);
    assert(free==10-initial&&c.audit(p.material).exact());
    const auto intake=c.absorb_at(0,"receiver",free);
    assert(intake==std::min<Litres>(3,free)&&c.audit(p.material).exact());
    assert(c.reservoir("receiver").litres==initial+intake);
    const auto mobile=c.parcels().empty()?0:c.parcels().front().litres;
    assert(mobile==3-intake);
    if(mobile)assert(c.parcels().front().id==p.id);
    std::cout<<"RF22_ADMISSION initial="<<initial<<" headroom="<<free<<" accepted="<<intake<<" mobile="<<mobile<<" ledger=exact\n";
}
int main(){
    retention();admission(10);admission(8);admission(7);
    std::cout<<"RF22_CAUSAL_COMPONENTS_PASS\n";
}
