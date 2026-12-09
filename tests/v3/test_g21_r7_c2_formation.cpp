#include "fluids/rpl2_basins.hpp"
#include <iostream>
#include <set>
using namespace sandbox::rpl;
namespace sandbox::rpl {
struct G21RuntimeFixture {
    // Same internal saddle as C1. The ceiling control is a physical
    // rock roof over the downstream passage, not a search boundary.
    static auto terrain(bool tunnel){
        return [tunnel](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            const double floor=std::max(0.0,.40-.80*std::abs(p.x-1.50));
            const double roof=tunnel?std::min(1.0,.68+2.*std::max(0.0,1.125-p.x)):1.0;
            return std::min({p.y-floor,roof-p.y,.82-std::abs(p.z),p.x+1.5,3.6-p.x});
        };
    }
    static bool run(bool tunnel){
        auto sdf=terrain(tunnel);
        r14::G20RuntimeCertificate progress;progress.selected=true;progress.revision=7;
        progress.geometry.initialize({0,0,0},0,7);
        progress.geometry.allow_local_partition=false;
        r14::RevisionCache cache(7);
        r14::SurveyResult survey;
        for(int n=0;n<14000;++n){
            cache.next_frame(1800);
            survey=progress.advance({0,.008,0},nullptr,7,sdf,cache);
            for(const auto& slice:survey.domain.slices)
                for(const auto& xz:slice.centers_xz)
                    if(xz.first>1.50){
                        std::cout<<"G21_R7_C2_PREMATURE_ANNEX tunnel="<<tunnel<<"\n";
                        return false;
                    }
            if(survey.certified())break;
        }
        std::cout<<"G21_R7_C2_CERT tunnel="<<tunnel<<" status="<<survey.status
            <<" top="<<survey.domain.top_m<<" sill="<<survey.domain.spill_head_m
            <<" candidates="<<survey.candidates.size()<<" probes="<<cache.queries()<<"\n";
        if(survey.status!="SPILL_CERTIFIED"||!survey.domain.physical_sill)return false;
        bool internal=false;
        for(const auto& p:survey.candidates){
            internal|=p.reason=="G21_SDF_INTERNAL_HYDRAULIC_DROP"&&p.minimum_birth_certified;
        }
        if(!internal)return false;
        // Install only the real, measured upstream certificate as an
        // initial finite volume. No downstream owner or parcel injection.
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem world(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},256);
        Basin source;source.id="upstream";source.anchor=progress.geometry.closed.anchor;
        source.bottom_m=survey.domain.bottom_m;source.spill_m=survey.domain.spill_head_m;
        source.revision=7;source.spacing_m=survey.spacing_m;source.geometry=survey.domain;
        source.r14_status=survey.status;source.r14_outlets=survey.candidates;
        source.g20=progress.diagnostic(cache);
        index_certified_basin(source);
        Reservoir initial;initial.id=source.id;initial.material="hydro:water";initial.terrain_revision=7;
        std::vector<CapacityPoint> knots;
        for(const auto& p:survey.domain.capacity)knots.push_back({p.head_m,p.litres});
        initial.capacity=Capacity(std::move(knots));
        initial.litres=initial.capacity.maximum();
        const Litres starting=initial.litres;
        world.core_.add_reservoir(initial);world.basins_.emplace(source.id,std::move(source));
        world.g21_update_owner_index(initial.id);
        auto& owner=world.basins_.at(initial.id);
        if(!owner.g21_full_storage_reserved||world.install_g20_lips(owner,7)==0)return false;
        std::set<Id> source_mouths(owner.outlets.begin(),owner.outlets.end());
        for(const auto& id:source_mouths){
            const auto& o=world.core_.opening(id).geometry;
            const auto& path=world.spill_outlet_paths_.at(id);
            std::cout<<"G21_R7_C2_MOUTH tunnel="<<tunnel<<" id="<<id
                <<" throat="<<o.throat.x<<","<<o.throat.y<<","<<o.throat.z
                <<" dir="<<o.outward.x<<","<<o.outward.y<<","<<o.outward.z
                <<" end="<<path.back()[0]<<","<<path.back()[1]<<","<<path.back()[2]
                <<" particle="<<o.particle_route_certified<<"\n";
        }
        world.g21_save_spill_resume(initial.id,std::move(progress));
        if(!world.core_.parcels().empty()||world.basins_.size()!=1)return false;
        Litres emitted=0,arrived=0,stored=0,internal_return=0;
        bool physically_downstream=false,departure=false;
        double max_x=-1.e9;
        int step=0;
        for(;step<2400;++step){
            const auto report=world.step(.05,7,sdf);
            if(!report.ledger_exact)return false;
            emitted=0;internal_return=0;arrived=0;stored=0;
            for(const auto& id:source_mouths){
                emitted=add_exact(emitted,world.core_.opening(id).emitted_litres);
                const auto it=world.r14_internal_mouth_litres().find(id);
                if(it!=world.r14_internal_mouth_litres().end())internal_return=add_exact(internal_return,it->second);
            }
            for(const auto& p:world.core_.parcels()){
                if(!source_mouths.contains(p.source_opening))continue;
                max_x=std::max(max_x,p.position_m.x);
                if(p.position_m.x>1.75)physically_downstream=true;
                if(world.confirmed_departure_.contains(p.id))departure=true;
            }
            const auto live=world.basins_.find(initial.id);
            if(live==world.basins_.end())return false;
            for(const auto& slice:live->second.geometry.slices)
                for(const auto& xz:slice.centers_xz)
                    if(xz.first>1.50){
                        std::cout<<"G21_R7_C2_PREMATURE_ANNEX_RUNTIME tunnel="<<tunnel
                            <<" tick="<<step<<"\n";return false;
                    }
            for(const auto& [id,b]:world.basins_){
                if(id==initial.id||b.anchor.x<=1.75)continue;
                if(g20_domains_overlap(live->second.geometry,live->second.spacing_m,
                    b.geometry,b.spacing_m))return false;
                const auto from=world.received_from_outlet().find(id);
                if(from==world.received_from_outlet().end())continue;
                Litres credit=0;
                for(const auto& [mouth,amount]:from->second)
                    if(source_mouths.contains(mouth))credit=add_exact(credit,amount);
                arrived=add_exact(arrived,credit);
                if(credit>0){
                    const auto upstream=world.g21_prism_box(live->second);
                    const auto downstream=world.g21_prism_box(b);
                    if(!upstream||!downstream||world.g21_prism_overlap(*upstream,*downstream)){
                        std::cout<<"G21_R8_C2_INTERLOCKED_FORMATION tunnel="<<tunnel<<"\n";return false;
                    }
                    stored=add_exact(stored,world.core_.reservoir(id).litres);
                }
            }
            if(step%200==0||arrived>0){
                std::cout<<"G21_R7_C2_TICK tunnel="<<tunnel<<" tick="<<step
                    <<" emitted="<<emitted<<" internal="<<internal_return<<" arrived="<<arrived
                    <<" stored="<<stored<<" max_x="<<max_x<<" owners="<<world.basins_.size()
                    <<" source_head="<<world.core_.reservoir(initial.id).head()
                    <<" survey="<<world.last_survey_reason()<<"\n";
            }
            // Do not equate a relay or an outlet counter alone to arrival:
            // require measured mobile position, independent finite owner,
            // positive credited source provenance and retained water.
            if(emitted>1&&physically_downstream&&arrived>0&&stored>0)break;
        }
        std::cout<<"G21_R7_C2_RESULT tunnel="<<tunnel<<" steps="<<step
            <<" initial="<<starting<<" emitted="<<emitted<<" internal="<<internal_return
            <<" arrived="<<arrived<<" stored="<<stored<<" max_x="<<max_x
            <<" departed="<<departure<<" owners="<<world.basins_.size()
            <<" ledger="<<world.core_.audit("hydro:water").exact()<<"\n";
        return emitted>1&&physically_downstream&&arrived>0&&stored>0&&
            world.basins_.size()>=2&&world.core_.audit("hydro:water").exact();
    }
};
}
int main(){
    std::cout<<std::unitbuf;
    const bool open=G21RuntimeFixture::run(false);
    const bool tunnel=G21RuntimeFixture::run(true);
    if(!open||!tunnel)return 1;
    std::cout<<"G21_R7_C2_AUTONOMOUS_DOWNSTREAM_PASS\n";
    return 0;
}
