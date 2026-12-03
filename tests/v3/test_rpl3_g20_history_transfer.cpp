#include "fluids/rpl1_motion.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <optional>
using namespace sandbox::rpl;

static void source(Core& c){
    c.add_material({"hydro:water",1000,1});
    Reservoir lake;
    lake.id="src";lake.material="hydro:water";
    lake.capacity=Capacity({{0,0},{1,10000},{2,20000}});
    lake.litres=16000;lake.terrain_revision=7;
    c.add_reservoir(lake);
}
static Opening mouth(Vec3 p,Vec3 d,Litres size){
    Opening o;
    o.id="lip";o.source="src";o.throat=p;o.exit=p;o.outward=d;
    o.sill_m=0.2;o.area_m2=0.8;o.max_lps=8000;
    o.target_parcel_litres=size;o.terrain_revision=7;
    o.wet_connection_certified=true;
    return o;
}
int main(){
    auto floor=[](Vec3 p,std::uint64_t)->std::optional<double>{return p.y;};
    {
        Core c(16,1);source(c);
        c.add_opening(mouth({0,0.85,0},{0,-1,0},20));
        assert(c.step(0.05,7,floor).parcels_spawned==1);
        c.close_opening("lip");
        const auto id=c.parcels().front().id;
        MotionCore m(c);m.enable_stream_growth();
        for(int i=0;i<240&&!m.retention_candidate(id);++i)
            m.step(0.05,7,floor);
        assert(m.retention_candidate(id));
        const auto prior=m.state(id).retention;
        const auto volume=c.audit("hydro:water").parcels;
        assert(m.split(id,7,floor));
        assert(c.parcels().size()==2);
        for(const auto& p:c.parcels()){
            const auto& h=m.state(p.id).retention;
            assert(h.valid&&h.revision==prior.revision);
            assert(h.age_s==prior.age_s);
            assert(h.minimum.y==prior.minimum.y);
            assert(!h.current_floor&&!m.retention_candidate(p.id));
        }
        assert(c.audit("hydro:water").exact());
        assert(c.audit("hydro:water").parcels==volume);
        std::cout<<"G20_1_AGED_SPLIT_PASS age="<<prior.age_s<<'\n';
    }
    {
        Core c(8,1);source(c);
        auto channel=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return std::min(p.y,0.56-std::abs(p.x));
        };
        c.add_opening(mouth({0,0.68,0},{0,0,1},100));
        for(int i=0;i<2;++i)
            assert(c.step(0.05,7,channel).parcels_spawned==1);
        c.close_opening("lip");
        MotionCore m(c);m.enable_stream_growth();
        const auto a=c.parcels()[0].id,b=c.parcels()[1].id;
        const auto volume=c.audit("hydro:water").parcels;
        bool merged=false;
        for(int i=0;i<120;++i){
            m.step(0.05,7,channel);
            const auto ha=m.state(a).retention,hb=m.state(b).retention;
            if(!ha.current_floor||!hb.current_floor||
               std::min(ha.age_s,hb.age_s)<0.2||
               std::abs(ha.minimum.y-hb.minimum.y)>0.05)continue;
            if(!m.coalesce_supported(a,b,7,channel))continue;
            const auto& h=m.state(a).retention;
            assert(h.valid&&h.age_s==std::max(ha.age_s,hb.age_s));
            assert(h.minimum.y==std::min(ha.minimum.y,hb.minimum.y));
            assert(!h.current_floor&&!m.retention_candidate(a));
            assert(c.parcels().size()==1);
            assert(c.audit("hydro:water").exact());
            assert(c.audit("hydro:water").parcels==volume);
            std::cout<<"G20_1_AGED_MERGE_PASS age="<<h.age_s<<'\n';
            merged=true;break;
        }
        assert(merged);
    }
}
