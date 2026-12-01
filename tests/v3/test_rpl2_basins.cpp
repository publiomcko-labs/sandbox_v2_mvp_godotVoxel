#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <optional>
using namespace sandbox::rpl;
static auto dry=[](Vec3,std::uint64_t)->std::optional<double>{return 100.0;};
static sandbox::fluids::StaticRecipe recipe(){
    sandbox::fluids::StaticRecipe s;s.seed=12;return s;
}
static ReservoirSystem system(){
    return ReservoirSystem(recipe(),
        {"hydro:water",1000,1},{"hydro:lava",3000,15},128);
}
static Opening test_lip(const ReservoirSystem& world){
    Opening o;
    o.id="focal:test_shore";
    o.source=world.primary_id();
    o.terrain_revision=7;
    o.throat={0,0.85,0};o.exit={0,0.85,0};
    o.outward={0,-1,0};
    o.sill_m=0.25;
    o.area_m2=0.09;o.max_lps=20;
    o.target_parcel_litres=3;
    o.wet_connection_certified=true;
    return o;
}
static auto bowl=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
    if(rev!=7)return std::nullopt;
    const double radius=std::hypot(p.x,p.z);
    const double floor=radius>3.0&&radius<5.0?2.2:
                       radius>=5.0?-1.0:0.0;
    return p.y-floor;
};
int main(){
    {
        auto model=system();
        model.set_revision(7);
        assert(model.core().audit("hydro:water").exact());
        assert(model.core().parcels().empty());
        assert(model.basins().empty());
        // Source edits in untouched solid must not create ownership.
        auto rock=[](Vec3,std::uint64_t)->std::optional<double>{return -1;};
        assert(model.on_edit({recipe().center_x+recipe().radius,
                              recipe().head-1,recipe().center_z},
                            1.5,false,7,rock)==0);
        assert(model.core().parcels().empty());
        assert(model.core().audit("hydro:water").exact());
    }
    {
        auto model=system();
        model.set_revision(7);
        auto o=test_lip(model);
        model.core().add_opening(o);
        auto first=model.step(0.05,7,bowl);
        assert(first.ledger_exact);
        assert(model.core().parcels().size()>=1);
        model.core().close_opening(o.id);
        bool certified=false;
        for(int n=0;n<130;++n){
            auto q=model.step(0.05,7,bowl);
            assert(q.ledger_exact);
            if(!model.basins().empty()){certified=true;break;}
        }
        // Positive proof, NOT an optional assertion: actual SDF-connected
        // rock crest, automatically minted owner and physically absorbed
        // nonzero litres. Synthetic SDF is a CORE fixture only; GPU still
        // requires real VoxelTool SDF and A->B->C delivery.
        assert(certified);
        assert(model.basins().size()==1);
        const auto& basin=model.basins().begin()->second;
        assert(basin.geometry.certified());
        assert(basin.geometry.physical_sill);
        assert(basin.geometry.spill_edges.size()>=1);
        const auto& owner=model.core().reservoir(basin.id);
        assert(owner.litres>0);
        assert(owner.capacity.maximum()>=owner.litres);
        // The test lip is capped at 20 L/s: over a 50 ms tick its first
        // owner is exactly 1L, not the 3L target parcel size.
        assert(model.received_litres().at(basin.id)>0);
        assert(model.received_litres().at(basin.id)==owner.litres);
        assert(model.received_from_outlet().at(basin.id).at(o.id)==
               owner.litres);
        assert(model.core().audit("hydro:water").exact());
    }
    {
        auto model=system();
        auto no_data=[](Vec3,std::uint64_t)->std::optional<double>{
            return std::nullopt;
        };
        const auto q=model.step(0.05,7,no_data);
        assert(q.ledger_exact);
        assert(q.formed==0&&model.basins().empty());
        assert(model.core().audit("hydro:lava").exact());
    }
    {
        auto model=system();
        model.set_revision(7);
        const Vec3 edit{recipe().center_x+recipe().radius,
                        recipe().head-1,recipe().center_z};
        // Fully known air on a physical coast cut, not a route or receiver.
        const auto opened=model.on_edit(edit,1.5,false,7,dry);
        assert(opened==1);
        auto q=model.step(0.05,7,dry);
        assert(q.ledger_exact);
        // Unrelated edit changes the terrain revision: an unchanged physical
        // aperture is re-certified automatically without a second brush.
        q=model.step(0.05,8,dry);
        assert(q.ledger_exact);
        assert(model.core().opening("rpl:lake-opening:0").geometry.
               terrain_revision==8);
        assert(model.core().opening("rpl:lake-opening:0").emitted_litres>0);
        auto no_data=[](Vec3,std::uint64_t)->std::optional<double>{
            return std::nullopt;
        };
        model.step(0.05,9,no_data);
        assert(model.core().opening("rpl:lake-opening:0").state==
               OutletState::Unknown);
        for(int t=0;t<22;++t){
            q=model.step(0.05,9,dry);
            assert(q.ledger_exact);
        }
        assert(model.core().opening("rpl:lake-opening:0").geometry.
               terrain_revision==9);
        assert(model.core().opening("rpl:lake-opening:0").state!=
               OutletState::Unknown);
        const auto emitted=model.core().audit("hydro:water").parcels;
        assert(emitted>0);
        assert(model.core().reservoir(model.primary_id()).litres==
               recipe().capacity_litres(recipe().head)-emitted);
        // Multiple outlets must not fabricate source ownership.
        model.on_edit({edit.x,edit.y,edit.z+8},1.5,false,7,dry);
        for(int n=0;n<5;++n){
            q=model.step(0.05,7,dry);assert(q.ledger_exact);
        }
        assert(model.core().audit("hydro:water").exact());
    }
    // Diagnostic payload and requested discharge both 10x; never mint mass.
    {
        auto normal=system();
        ReservoirSystem accelerated(recipe(),{"hydro:water",1000,1},
            {"hydro:lava",3000,15},128,10);
        const Vec3 edit{recipe().center_x+recipe().radius,
                        recipe().head-1,recipe().center_z};
        assert(normal.on_edit(edit,1.5,false,7,dry)==1);
        assert(accelerated.on_edit(edit,1.5,false,7,dry)==1);
        const auto a=normal.core().step(0.05,7,dry);
        const auto b=accelerated.core().step(0.05,7,dry);
        assert(a.emitted_litres>0&&b.emitted_litres>=10*a.emitted_litres);
        assert(b.emitted_litres<=10*a.emitted_litres+9);
        assert(normal.core().parcels().front().litres==20);
        assert(accelerated.core().parcels().front().litres==200);
        assert(accelerated.core().audit("hydro:water").exact());
        assert(normal.core().audit("hydro:water").exact());
        std::cout<<"RPL2_DIAGNOSTIC_10X_PASS baseline="<<a.emitted_litres
                 <<" diagnostic="<<b.emitted_litres<<" target=200L\n";
    }
    std::cout<<"RPL2_BASINS_GCC_MSVC_FOCAL_PASS\n";
}
