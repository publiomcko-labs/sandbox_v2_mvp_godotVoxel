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
static bool run(int mode){
    G20RuntimeCertificate progress;progress.selected=true;progress.revision=7;
    progress.geometry.initialize({0,0,0},0,7);
    progress.geometry.allow_local_partition=false;
    auto sdf=terrain(mode);
    RevisionCache cache(7);
    SurveyResult result;
    bool saw_prefix=false;
    for(int n=0;n<14000;++n){
        cache.next_frame(1800);
        result=progress.advance({0,.008,0},nullptr,7,sdf,cache);
        const auto& g=progress.geometry;
        if(g.retained.capacity.size()>1)saw_prefix=true;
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
        <<" radius="<<g.closed.radius<<" probes="<<cache.queries()<<"\n";
    if(!saw_prefix)return false;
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
    std::cout<<"G21_R7_C_INTERNAL_DROP_GEOMETRY_PASS\n";
    return 0;
}
