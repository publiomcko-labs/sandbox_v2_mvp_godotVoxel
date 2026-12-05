#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
namespace sandbox::rpl {
struct G21RuntimeFixture {
    static Basin retained(Id id,double x,double floor,double top,Litres litres){
        Basin b;b.id=std::move(id);b.anchor={x,floor,0};b.bottom_m=floor;
        b.spill_m=top;b.revision=7;b.spacing_m=r14::g20_horizontal_spacing;
        b.r14_status="PENDING_G20_DEMAND";b.g20.initialized=true;
        b.g20.state=b.r14_status;b.g20.certified_top_m=top;b.g20.capacity_litres=litres;
        auto& g=b.geometry;g.state="r14_retained_pending";g.bottom_m=floor;
        g.top_m=top;g.spill_head_m=top;g.capacity={{floor,0},{top,litres}};
        sandbox::fluids::DomainFootprint s;s.head=top;s.connected_volume=litres;
        s.centers_xz={{x,0}};g.slices.push_back(s);
        index_certified_basin(b);return b;
    }
    static void insert(ReservoirSystem& w,Basin b,Litres litres){
        Reservoir r;r.id=b.id;r.material="hydro:water";r.terrain_revision=7;
        r.litres=litres;std::vector<CapacityPoint> knots;
        for(const auto& p:b.geometry.capacity)knots.push_back({p.head_m,p.litres});
        r.capacity=Capacity(std::move(knots));w.core_.add_reservoir(r);
        const Id id=b.id;assert(w.basins_.emplace(id,std::move(b)).second);
    }
    static bool existing_owner_node_limit(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::min({p.y,7.9-std::abs(p.x),7.9-std::abs(p.z),2.8-p.y});
        };
        r14::G20RuntimeCertificate progress;
        r14::RevisionCache cache(7);r14::SurveyResult survey;
        for(int n=0;n<12000;++n){
            cache.next_frame(1800);
            survey=progress.tracked({0,.008,0},nullptr,7,sdf,cache);
            if(survey.retained_certified()&&progress.geometry.closed.node_count()>=20000)break;
        }
        assert(survey.retained_certified()&&survey.domain.capacity.size()>=2);
        const auto old=survey.domain;
        const auto initial=old.capacity.back().litres;
        Basin owner=retained("large",0,old.bottom_m,old.top_m,initial);
        owner.geometry=old;owner.anchor=progress.geometry.closed.anchor;
        owner.g20=progress.diagnostic(cache);index_certified_basin(owner);
        insert(w,std::move(owner),initial);
        const auto cap=progress.geometry.closed.max_nodes;
        assert(cap==32768&&progress.geometry.closed.node_count()<cap);
        w.g20_owner_progress_.emplace("large",std::move(progress));
        for(int n=0;n<12000&&w.core_.reservoir("large").capacity.maximum()==initial;++n)
            assert(w.step(.05,7,sdf).ledger_exact);
        const auto& actual=w.core_.reservoir("large");
        const auto& installed=w.basins_.at("large");
        const bool advanced=actual.capacity.maximum()>initial;
        assert(actual.litres==initial&&w.basins_.size()==1);
        assert(!installed.geometry.physical_sill&&installed.outlets.empty());
        if(advanced){
            assert(installed.g20.work_pages>0&&installed.g20.work_page_migrations>0);
            assert(installed.g20.nodes>cap);
            assert(r14_same_retained_prefix(old,installed.geometry));
        }
        std::cout<<"G21_EXISTING_NODE_LIMIT initial="<<initial<<" final="<<actual.capacity.maximum()
                 <<" threshold="<<cap<<" visited="<<w.g20_last_cut_.nodes
                 <<" state="<<installed.r14_status<<" advanced="<<advanced<<" ledger=1"<<std::endl;
        return advanced;
    }
};
}
int main(){assert(sandbox::rpl::G21RuntimeFixture::existing_owner_node_limit());}
