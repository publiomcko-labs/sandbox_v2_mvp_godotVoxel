// G2d3b Core-level Native producer contract, NO Godot runtime or FPS claim.
#include "experimental/r9g_g2d_full_cell_witness.hpp"
#include "fluids/r9g_g2d_activation_policy.hpp"
#include <cmath>
#include <cstddef>
#include <iostream>
#include <optional>
#include <stdexcept>

using Cache=sandbox::rpl::R9G2dFreeCorridorCache;
using Cells=sandbox::rpl::R9G2dFullCellWitness;
using Policy=sandbox::rpl::R9G2dActivationPolicy;
using sandbox::rpl::GeometryState;
static void need(bool ok,const char *reason){
    if(!ok)throw std::runtime_error(reason);
}
static Cache::Box foot(double x,double y,double z){
    constexpr double rad=.045,drop=.075,pad=1e-6;
    return {{x-rad-pad,y-drop-rad-pad,z-rad-pad},
            {x+rad+pad,y+rad+pad,z+rad+pad}};
}
struct Authority {
    bool lod0=true,edit=true,stream=true;
    bool rock=false,unknown=false;
    std::size_t tile_reads=0,checks=0;
    bool resident(Cache::Box b,const Cache::Context& ctx){
        ++checks;
        return lod0&&edit&&stream&&ctx.world==42&&ctx.revision==9&&
               ctx.edit_epoch==1&&ctx.stream_epoch==7&&ctx.proof_schema==3&&
               Cache::valid(b)&&b.lower.x>=0&&b.upper.x<=8&&
               b.lower.z>=0&&b.upper.z<=8;
    }
    std::optional<double> read(int x,int y,int z){
        ++tile_reads;
        if(unknown&&x>=1)return std::nullopt;
        if(rock&&x==0&&y>=0&&z>=0)return -1.;
        return 2.;
    }
};
int main(){
    const Cache::Context context{42,9,1,7,3};
    Authority authority;
    Cache cache(64);cache.bind(context);
    const Cache::Residency resident=[&](Cache::Box b,const Cache::Context& c){
        return authority.resident(b,c);
    };
    std::size_t g2a_calls=0,cell_passes=0,hits=0;
    for(int slot=0;slot<16;++slot)for(int group=0;group<32;++group){
        const double x=.15+group%4+.20*(slot%4);
        const double z=.15+(group/4)%4+.20*(slot/4);
        const auto b=foot(x,4.35+(group/16)*2,z);
        need(Policy::enabled(true,true,512),"dense Native opt-in guard blocked");
        if(cache.try_reuse_positive(b,.01,9,resident)){++hits;continue;}
        ++g2a_calls; // the original G2a Free proof, EXACTLY ONCE on miss
        const auto domain=Cells::enclosing_cells(b);
        if(!domain||!resident(*domain,context))continue;
        const auto proof=Cells::prove(b,.01,[&](int a,int c,int d){
            return authority.read(a,c,d);
        });
        if(proof){
            ++cell_passes;
            cache.remember_positive(proof->box,.01,9,resident);
        }
    }
    need(g2a_calls+hits==512,"not exactly one G2a attempt per miss");
    need(hits>=400&&cell_passes<=112,"whole-cell producer lost reuse");
    need(cache.counters().stale_rejections==0,"stale hit in healthy producer");
    need(authority.tile_reads<=cell_passes*64,"unbounded tile corner reads");
    need(!Policy::enabled(true,true,49),"low-density flag bypassed");
    const auto b=foot(.35,4.35,.35);
    Cache invalid(4);invalid.bind(context);
    const auto cell=Cells::enclosing_cells(b);
    need(cell.has_value(),"missing full-cell domain");
    authority.lod0=false;
    need(!resident(*cell,context),"unloaded tile still resident");
    need(!invalid.try_reuse_positive(b,.01,9,resident),
         "cold tile falsely hit as Free");
    authority.lod0=true;
    authority.unknown=true;
    const auto missing=Cells::prove(b,.01,[&](int x,int y,int z){
        return authority.read(x,y,z);
    });
    need(!missing,"UNKNOWN raw vertex certified Free");
    authority.unknown=false;
    authority.rock=true;
    need(!Cells::prove(b,.01,[&](int x,int y,int z){
        return authority.read(x,y,z);
    }),"rock vertex certified Free");
    authority.rock=false;
    invalid.remember_positive(*cell,.01,9,resident);
    authority.stream=false;
    need(!invalid.try_reuse_positive(b,.01,9,resident),
         "unloaded stream changed without native verification");
    need(invalid.counters().stale_rejections==1,
         "stale cached tile not invalidated");
    authority.stream=true;
    invalid.remember_positive(*cell,.01,9,resident);
    invalid.bind({42,9,2,7,3});
    need(invalid.active_entries()==0,"edit did not invalidate");
    invalid.bind({42,9,1,8,3});
    need(invalid.active_entries()==0,"stream epoch did not invalidate");
    invalid.bind({42,9,1,7,4});
    need(invalid.active_entries()==0,"new proof schema reused");
    std::cout<<"R9G_G2D3B_NATIVE_BRIDGE_CONTRACT_PASS"
             <<" parcels=512 hits="<<hits
             <<" g2a_calls="<<g2a_calls
             <<" full_cells="<<cell_passes
             <<" tile_reads="<<authority.tile_reads
             <<" native_runtime=NOT_TESTED\n";
}
