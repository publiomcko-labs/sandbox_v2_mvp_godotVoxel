#include "fluids/dfl3_flow.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
using namespace sandbox::fluids;

struct RealSdf final:SdfAuthority {
    struct Brush {WorldPoint center;bool add;};
    StaticRecipe recipe;
    std::vector<Brush> edits;
    std::uint64_t revision=0;
    bool sample(WorldPoint p,std::uint64_t rev,double& value) override {
        if(rev!=revision)return false;
        const double radial=std::hypot(p.x-recipe.center_x,
                                       p.z-recipe.center_z);
        value=radial<recipe.radius-1.45 &&
              p.y<recipe.head-0.08?2.5:-2.5;
        for(const auto& brush:edits) {
            const double sdf=length(p-brush.center)-1.5;
            value=brush.add?std::min(value,sdf):
                            std::max(value,-sdf);
        }
        return true;
    }
    void apply(WorldPoint p,bool add) {
        edits.push_back({p,add});++revision;
    }
};
static void step(FlowRuntime& fluid,RealSdf& terrain,int n) {
    for(int i=0;i<n;++i) {
        fluid.step(50000000ULL,2,terrain,terrain.revision);
        fluid.audit();
    }
}
static void edit(FlowRuntime& fluid,RealSdf& terrain,WorldPoint p,
                 bool solid) {
    const auto plan=fluid.preflight(p,1.5,solid,
                                     terrain.revision,terrain);
    if(!plan.allowed)
        std::cerr<<"DFL4_C_EDIT_BLOCKED brush=("
                 <<p.x<<","<<p.y<<","<<p.z<<") add="
                 <<solid<<" reason="<<plan.reason<<"\n";
    assert(plan.allowed);
    terrain.apply(p,solid);
    fluid.on_edit(plan,terrain.revision);
    step(fluid,terrain,18);
}
int main() {
    RealSdf terrain;
    FlowRuntime fluid(terrain.recipe);
    fluid.add_material({"hydro:water",1000,1});
    fluid.set_domain_survey_mode(true);
    const double x=terrain.recipe.center_x,
                 z=terrain.recipe.center_z,
                 radius=terrain.recipe.radius,
                 head=terrain.recipe.head;
    for(int i=0;i<7;++i)
        edit(fluid,terrain,
             {x+radius-1.8+i*0.85,head-0.8-i*0.14,z},false);
    for(const double depth:{2.4,3.25,4.1})
        edit(fluid,terrain,{x+radius+3,head-depth,z},false);
    for(const double side:{-1.0,0.0,1.0})
        edit(fluid,terrain,{x+radius+3,head-3.3,z+side},false);
    step(fluid,terrain,200);
    const Id lake=terrain.recipe.reservoir_id(x,z);
    assert(fluid.outlet_count(lake)==1 &&
           fluid.routes().at(lake).certified);
    const auto& owner=fluid.core().reservoir(
        fluid.core().link(fluid.routes().at(lake).id).portal.destination);
    const Litres previous=owner.litres;
    // Dig an independent side lobe through a thin, normally excavated neck.
    // Brush locations are fixed in physical world coordinates and unrelated
    // to which graph path the solver happened to discover.
    for(const double side:{2.5,3.5,4.5,5.5,6.5}) {
        edit(fluid,terrain,{x+radius+3,head-3.3,z+side},false);
        const auto& live=fluid.routes().at(lake);
        std::cerr<<"DFL4_C_SIDE_AFTER side="<<side
                 <<" status="<<live.certificate_state
                 <<" dirty="<<live.capacity_dirty
                 <<" unavailable="<<live.unavailable
                 <<" domain_revision="<<live.domain_revision
                 <<" world_revision="<<terrain.revision
                 <<" capacity="<<fluid.core().reservoir(owner.id).capacity.maximum()
                 <<" slices="<<live.domain_slices.size()
                 <<"\n";
    }
    step(fluid,terrain,200);
    const auto initial=fluid.core().ledger("hydro:water");
    assert(initial.exact() && initial.initial>previous);
    std::cout<<"DFL4_C_SIDE_POCKET_GEOMETRY capacity="
             <<fluid.core().reservoir(owner.id).capacity.maximum()
             <<" litres="<<fluid.core().reservoir(owner.id).litres<<"\n";

    {
        const auto& live=fluid.routes().at(lake);
        const WorldPoint tip=live.points.back();
        const auto upstream=[&](double px,double py,double pz) {
            const WorldPoint p{px,py,pz};
            if(std::hypot(px-live.lake_center.x,pz-live.lake_center.z)<
               terrain.recipe.radius+0.20)return true;
            if(length(p-tip)<4.8)return false;
            for(std::size_t i=1;i<live.points.size();++i) {
                const auto a=live.points[i-1],b=live.points[i];
                const auto v=b-a,w=p-a;
                const double norm=v.x*v.x+v.y*v.y+v.z*v.z;
                if(norm<1e-9)continue;
                const double t=std::clamp((w.x*v.x+w.y*v.y+w.z*v.z)/norm,0.0,1.0);
                if(length(p-(a+v*t))<1.05)return true;
            }
            return false;
        };
        double side_sdf=0;
        terrain.sample({x+radius+3,live.certificate_bottom_m+0.375,z+3.5},
                       terrain.revision,side_sdf);
        const auto fresh=survey_local_domain(
            tip.x,tip.z,live.certificate_bottom_m,head-0.08,
            live.domain_spacing_m,11,4096,
            [&](double px,double py,double pz,double& v) {
                return terrain.sample({px,py,pz},terrain.revision,v);
            },upstream);
        double farz=-1.0e9;
        for(const auto& slice:fresh.slices)
            for(const auto& [px,pz]:slice.centers_xz) {
                (void)px;farz=std::max(farz,pz);
            }
        std::cerr<<"DFL4_C_DIRECT_RECERT state="<<fresh.state
                 <<" open="<<fresh.open_boundary
                 <<" capacity="<<(fresh.capacity.empty()?0:fresh.capacity.back().litres)
                 <<" slices="<<fresh.slices.size()
                 <<" far_z="<<farz
                 <<" side_sdf="<<side_sdf
                 <<" lake_source_cut="<<upstream(x+radius+3,head-3.3,z+3.5)
                 <<"\n";
    }
    // Log measured geometry, not an assumed two-pocket arrangement.
    {
        const auto& live=fluid.routes().at(lake);
        double xmin=1.0e9,xmax=-1.0e9,zmin=1.0e9,zmax=-1.0e9;
        std::size_t points=0;
        for(const auto& layer:live.domain_slices)
            for(const auto& [px,pz]:layer.centers_xz) {
                xmin=std::min(xmin,px);xmax=std::max(xmax,px);
                zmin=std::min(zmin,pz);zmax=std::max(zmax,pz);
                ++points;
            }
        const auto physical=partition_old_wet_footprint(
            live.domain_slices,live.receiver.x,live.receiver.z,
            live.certificate_bottom_m,live.domain_spacing_m,
            fluid.core().reservoir(owner.id).head(),8192,
            [&](double px,double py,double pz,double& sdf) {
                return terrain.sample({px,py,pz},terrain.revision,sdf);
            });
        std::cerr<<"DFL4_C_PRE_GEOMETRY receiver=("
                 <<live.receiver.x<<","<<live.receiver.y<<","
                 <<live.receiver.z<<") bounds_x=("<<xmin<<","<<xmax
                 <<") bounds_z=("<<zmin<<","<<zmax<<") points="<<points
                 <<" partition="<<physical.state
                 <<" parts="<<physical.components.size()
                 <<"\n";
    }
    // Sculpt a solid wall covering the whole wet cross-section of the
    // narrow neck with ordinary 1.5m build brushes, not a fake SDF fixture.
    bool split=false;
    const auto& route=fluid.routes().at(lake);
    std::cerr<<"DFL4_C_PHYSICAL_LANDSCAPE old_cmax="
             <<fluid.core().reservoir(owner.id).capacity.maximum()
             <<" water_head="<<fluid.core().reservoir(owner.id).head()
             <<" water_litres="<<fluid.core().reservoir(owner.id).litres
             <<" surveyed_layers="<<route.domain_slices.size()
             <<" bottom="<<route.certificate_bottom_m
             <<" spacing="<<route.domain_spacing_m
             <<"\n";
    for(const double y:{head-3.3,head-1.8}) {
        const WorldPoint barrier{x+radius+3,y,z+2.8};
        const auto pre=fluid.preflight(
            barrier,1.5,true,terrain.revision,terrain);
        std::cerr<<"DFL4_C_BARRIER_PREDICTION brush_height="<<y
                 <<" accepted="<<pre.allowed
                 <<" owner_preparations="<<pre.has_topology_patch
                 <<" splits="<<pre.partition_delta.has_value()
                 <<" state="<<pre.reason
                 <<" revision="<<terrain.revision<<"\n";
        std::cout<<"DFL4_C_BARRIER_PREFLIGHT allowed="<<pre.allowed
                 <<" reason="<<pre.reason
                 <<" split_plan="<<pre.partition_delta.has_value()
                 <<" head="<<fluid.core().reservoir(owner.id).head()
                 <<"\n";
        if(!pre.allowed) {
            std::cerr<<"DFL4_C_REJECTED_BARRIER reason="<<pre.reason
                     <<" terrain_rev="<<terrain.revision
                     <<" created_owners="<<fluid.detached_count()
                     <<"\n";
            // A real UNKNOWN here is a correctly deferred edit, but means
            // the split/rejoin gameplay gate has not been demonstrated.
            assert(pre.reason.find("UNKNOWN")==std::string::npos);
            continue;
        }
        terrain.apply(barrier,true);
        fluid.on_edit(pre,terrain.revision);
        step(fluid,terrain,36);
        std::cerr<<"DFL4_C_POST_SOLID geometry_rev="<<terrain.revision
                 <<" owner_litres="<<fluid.core().reservoir(owner.id).litres
                 <<" owner_capacity="<<fluid.core().reservoir(owner.id).capacity.maximum()
                 <<" children="<<fluid.detached_count()
                 <<" topology_epoch="<<fluid.core().topology_epoch()
                 <<" segment_count="<<fluid.core().link(fluid.routes().at(lake).id).segments.size()
                 <<"\n";
        {
            const auto& live=fluid.routes().at(lake);
            const auto measured=partition_old_wet_footprint(
                live.domain_slices,live.receiver.x,live.receiver.z,
                live.certificate_bottom_m,live.domain_spacing_m,
                fluid.core().reservoir(owner.id).head(),8192,
                [&](double px,double py,double pz,double& sdf) {
                    return terrain.sample({px,py,pz},terrain.revision,sdf);
                });
            std::cerr<<"DFL4_C_POST_GEOMETRY physical_partition="
                     <<measured.state<<" components="
                     <<measured.components.size()
                     <<" cells="<<measured.old_wet_cells
                     <<" wet_head="<<fluid.core().reservoir(owner.id).head()
                     <<"\n";
        }
        if(fluid.detached_count()>0) {
            split=true;break;
        }
    }
    assert(fluid.core().ledger("hydro:water").exact());
    assert(split && fluid.detached_count()>0);
    const auto count=fluid.detached_count();
    std::cout<<"DFL4_C_RUNTIME_SPLIT_PASS owner_children="<<count<<"\n";
    // Restore exactly the accepted normal build strokes in reverse order.
    // Rejoin is allowed only after a fresh SDF connection certification.
    for(const double y:{head-1.8,head-3.3})
        edit(fluid,terrain,{x+radius+3,y,z+2.8},false);
    step(fluid,terrain,100);
    assert(fluid.detached_count()==0);
    assert(fluid.core().ledger("hydro:water").exact());
    std::cout<<"DFL4_C_RUNTIME_REJOIN_PASS ledger="
             <<fluid.core().ledger("hydro:water").initial<<"\n";
}
