#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;

// Two depressions separated by a measured rock ridge, both INSIDE
// radius12 (4.5 m). No preexisting downstream owner. Mode 1 is a
// communicating floor, 2 a solid isolated cavity, 3 missing terrain.
static auto terrain(int mode){
    return [mode](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7||(mode==3&&p.x>1.55&&p.x<2.20))return std::nullopt;
        const double floor=mode==1?0.0:std::max(0.0,.40-.80*std::abs(p.x-1.50));
        double d=std::min({p.y-floor,1.0-p.y,.82-std::abs(p.z),p.x+1.5,3.6-p.x});
        if(mode==2)d=std::min(d,std::abs(p.x-1.5)-.11);
        return d;
    };
}
static bool run(int mode,bool logical=false){
    G20RuntimeCertificate progress;progress.selected=true;progress.revision=7;
    progress.geometry.initialize({0,0,0},0,7);
    progress.geometry.allow_local_partition=false;
    const auto base=terrain(mode);
    const auto sdf=[=](Vec3 p,std::uint64_t rev)->std::optional<double>{
        const auto d=base(p,rev);
        if(!d||!logical)return d;
        // A real rising bank on the LEFT is reached only after the
        // first lower retained prefix; right-hand saddle is unchanged.
        return std::min(*d,p.y-(.30-.8*(p.x+1.125)));
    };
    const G20OwnerQuery owners=[](Vec3 p,double low,double high,double spacing){
        std::vector<G20OwnerBoundary> hits;
        if(p.x-spacing*.5<-.9375-1e-7)
            hits.push_back({"left",7,1,{-.9375,(low+high)*.5,p.z},
                low,high,.2,0,.8,true,false,true});
        return hits;
    };
    RevisionCache cache(7);
    SurveyResult result;
    bool saw_prefix=false,saw_logical=false;
    for(int n=0;n<14000;++n){
        cache.next_frame(1800);
        result=progress.advance({0,.008,0},nullptr,7,sdf,cache,
            std::numeric_limits<double>::quiet_NaN(),logical?&owners:nullptr);
        auto& g=progress.geometry;
        if(g.retained.capacity.size()>1){
            saw_prefix=true;
            if(logical&&!g.independent_owner_growth&&!g.retained.physical_sill)
                g.enable_independent_owner_growth();
        }
        if(logical){
            for(const auto* f:{&g.trial,&g.open_trial})
                for(const auto& face:f->owner_frontier)if(face.receipt.logical_partition){
                    if(face.known_connection)return false;
                    saw_logical=true;
                }
            for(const auto& slice:g.retained.slices)for(const auto& xz:slice.centers_xz)
                if(xz.first-.1875<-.9375-1e-7)return false;
        }
        if(mode==0||mode==2||mode==3){
            for(const auto& slice:g.retained.slices)
                for(const auto& xz:slice.centers_xz)
                    if(xz.first>1.50){
                        std::cerr<<"G21_R7_C_PREMATURE_ANNEX mode="<<mode
                            <<" x="<<xz.first<<" head="<<slice.head<<" status="<<result.status<<"\n";
                        return false;
                    }
        }
        if(result.certified()||(mode==3&&cache.pending_unknown())||
           (mode==1&&g.retained.top_m>.5))break;
    }
    const auto& g=progress.geometry;
    bool downstream=false;
    for(const auto& slice:g.retained.slices)for(const auto& xz:slice.centers_xz)
        downstream|=xz.first>1.50;
    bool internal=false,birth=false;
    for(const auto& mouth:g.certified_mouths){
        internal|=mouth.proof.reason=="G21_SDF_INTERNAL_HYDRAULIC_DROP"&&
            std::abs(mouth.proof.sill_m-.4)<.015&&!mouth.receiving_owner&&
            !mouth.exterior_witness.empty();
        birth|=mouth.proof.minimum_birth_certified;
    }
    std::cout<<"G21_R7_C_GEOMETRY mode="<<mode<<" status="<<result.status
        <<" top="<<g.retained.top_m<<" sill="<<g.retained.spill_head_m
        <<" downstream="<<downstream<<" internal="<<internal<<" birth="<<birth
        <<" radius="<<g.closed.radius<<" probes="<<cache.queries()
        <<" logical="<<logical<<" logical_seen="<<saw_logical<<"\n";
    if(!saw_prefix||(logical&&!saw_logical))return false;
    if(mode==1)return downstream&&!g.retained.physical_sill;
    if(mode==2)return !downstream&&!g.retained.physical_sill&&result.certified();
    if(mode==3)return !downstream&&!g.retained.physical_sill&&cache.pending_unknown();
    if(!result.certified()||!internal||!birth||downstream||g.closed.radius!=12)return false;
    // Geometry gate: a certified physical mouth and minimum birth pose.
    // Real autonomous transfer/formation is a separate integration gate.
    return true;
}
int main(){
    std::cout<<std::unitbuf;
    for(int mode:{0,1,2,3})if(!run(mode))return 1;
    if(!run(0,true))return 1;
    std::cout<<"G21_R8_LOGICAL_FRONTIER_DROP_PASS\n";
    std::cout<<"G21_R7_C_INTERNAL_DROP_GEOMETRY_PASS\n";
    return 0;
}
