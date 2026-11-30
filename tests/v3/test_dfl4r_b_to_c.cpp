#define DFL4R_NATURAL_FIXTURE_ONLY
#include "test_dfl4r_autonomous_spill.cpp"
int main(){
    NaturalDepressions terrain;
    terrain.recipe.seed=20261130;
    FlowRuntime world(terrain.recipe);
    world.add_material({"hydro:water",1000,1});
    world.set_domain_survey_mode(true);
    const WorldPoint brush{89.9,4.5,20};
    const auto pre=world.preflight(brush,1.5,false,0,terrain);
    assert(pre.allowed&&pre.touches_water&&pre.candidate);
    terrain.opened=brush;
    terrain.revision=1;
    world.on_edit(pre,1);
    bool source_b=false,spill_started=false,second_owned=false;
    std::size_t active_spills=0;
    Litres in_c=0;
    int last_tick=0;
    for(int t=0;t<7000;++t) {
        world.step(50000000ULL,32,terrain,1);
        world.audit();
        last_tick=t;
        active_spills=0;
        for(const auto& [name,route]:world.routes()) {
            (void)name;
            if(!route.is_spill&&route.certified)source_b=true;
            if(route.autonomous){
                spill_started=true;
                ++active_spills;
                // A finite transport relay carries exact litres but
                // is NOT a naturally discovered depression C.
                if(route.certified && !route.reach_relay &&
                   !route.domain_slices.empty()) {
                    const Id dest=world.core().link(route.id).portal.destination;
                    const auto& basin=world.core().reservoir(dest);
                    if(basin.type==ReservoirType::Finite &&
                       basin.litres>0) {
                        second_owned=true;
                        in_c=std::max(in_c,basin.litres);
                    }
                }
            }
        }
        if(second_owned&&in_c>1000)break;
    }
    const auto ledger=world.core().ledger("hydro:water");
    std::cerr<<"DFL4R_B_TO_C_TRACE ticks="<<last_tick
             <<" source_b="<<source_b
             <<" spill_started="<<spill_started
             <<" spill_outlets="<<active_spills
             <<" second_owned="<<second_owned
             <<" in_c="<<in_c
             <<" routes="<<world.routes().size()
             <<" ledger="<<ledger.exact()<<"\n";
    for(const auto& [key,route]:world.routes()){
        const auto end=route.points.back();
        const auto& link=world.core().link(route.id);
        std::cerr<<"DFL4R_B_TO_C_ROUTE "<<key
                 <<" status="<<route.certificate_state
                 <<" cert="<<route.certified
                 <<" autonomous="<<route.autonomous
                 <<" end=("<<end.x<<","<<end.y<<","<<end.z<<")"
                 <<" fifo_l="<<link.volume_litres
                 <<" segments="<<link.segments.size()<<"\n";
    }
    assert(ledger.exact());
    assert(source_b && spill_started);
    assert(second_owned && in_c>1000 &&
           "the newly discovered C must receive water without new edits");
    assert(world.activation_count()==1);
    std::cout<<"DFL4R_B_TO_C_FILL_SPILL_PASS c_litres="
             <<in_c<<" ticks="<<last_tick<<"\n";
}
