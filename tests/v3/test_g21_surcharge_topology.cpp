#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;

// Two canonical tiles in a real connected valley, with a narrow lower
// outlet at each end, not a synthetic virtual wall or an invented sink.
// Rev8 adds a known rock barrier inside the common wet footprint.
static std::optional<double> terrain(Vec3 p,std::uint64_t rev){
    if(rev!=7&&rev!=8)return std::nullopt;
    const double x=std::abs(p.x),z=std::abs(p.z-4.5);
    const double floor=x<7.0?0.0:z<0.65?(x<7.75?0.16:-0.35):1.25;
    double d=std::min(p.y-floor,1.95-z);
    if(rev==8){
        const double rock=std::max({x-0.8,z-2.1,p.y-2.0,-p.y-0.1});
        d=std::min(d,rock);
    }
    return d;
}
static Capacity curve(const sandbox::fluids::DomainCertificate& cert){
    std::vector<CapacityPoint> knots;
    for(const auto& k:cert.capacity)knots.push_back({k.head_m,k.litres});
    return Capacity(std::move(knots));
}
static Basin tile(Id id,Vec3 seed,std::uint64_t rev,
                  double top=std::numeric_limits<double>::quiet_NaN(),
                  Litres required=0){
    G20RuntimeCertificate work;work.forced_tile_anchor=seed;
    RevisionCache cache(rev);SurveyResult result;
    for(int i=0;i<14000;++i){
        cache.next_frame(1800);
        result=work.tracked(seed,nullptr,rev,terrain,cache,top,required);
        if(result.certified())break;
    }
    std::cout<<"G21_TILE_CERT id="<<id<<" rev="<<rev<<" state="<<result.status
        <<" cap="<<(result.domain.capacity.empty()?0:result.domain.capacity.back().litres)
        <<" top="<<result.domain.top_m<<" sill="<<result.domain.spill_head_m
        <<" faces="<<result.domain.virtual_faces.size()<<" mouths="<<result.candidates.size()<<std::endl;
    assert(result.certified()&&result.domain.virtual_partition&&result.domain.physical_sill);
    assert(result.domain.capacity.back().litres>=required);
    Basin b;b.id=std::move(id);b.geometry=result.domain;b.anchor=work.geometry.closed.anchor;
    b.spacing_m=g20_horizontal_spacing;b.revision=rev;
    b.r14_outlets=result.candidates;b.bottom_m=b.geometry.bottom_m;
    b.spill_m=b.geometry.spill_head_m;b.g20=work.diagnostic(cache);
    index_certified_basin(b);return b;
}
static void extend(Basin& b){
    RevisionCache cache(b.revision);
    G21SurchargeWork work;bool ready=false;
    for(int i=0;i<400&&!ready;++i){
        cache.next_frame(1800);
        ready=work.advance(b.geometry,b.anchor,b.spacing_m,b.revision,terrain,cache);
    }
    assert(ready);
    const auto before=b.geometry;
    work.commit(b.geometry);
    assert(r14_same_retained_prefix(before,b.geometry));
    assert(before.spill_head_m==b.geometry.spill_head_m);
    index_certified_basin(b);
}
static void certified_topology(){
    const Vec3 l{-4.3125,0.045,4.3125},r{4.3125,0.045,4.3125};
    auto a=tile("A",l,7),b=tile("B",r,7);
    const auto ca=curve(a.geometry),cb=curve(b.geometry);
    const auto old_top=std::max(a.geometry.top_m,b.geometry.top_m);
    for(int n=0;n<4;++n){extend(a);extend(b);}
    const auto head=std::min(a.geometry.top_m,b.geometry.top_m)-0.02;
    const auto va=curve(a.geometry).volume_at(head),vb=curve(b.geometry).volume_at(head);
    assert(head>old_top&&va>ca.maximum()&&vb>cb.maximum());
    assert(!g20_domains_overlap(a.geometry,a.spacing_m,b.geometry,b.spacing_m));
    const auto sections=g20_match_virtual_faces(a.geometry,b.geometry,g20_horizontal_spacing);
    const auto wet=g20_wet_section_area(sections,head,head,7,terrain);
    assert(wet.state==GeometryState::Free&&wet.area_m2>0);
    auto joined=g20_join_disjoint_patches({a,b});
    assert(joined&&joined->domain.physical_sill);
    const auto combined=add_exact(va,vb);
    const auto merged_curve=curve(joined->domain);
    assert(combined<=merged_curve.maximum()&&std::abs(merged_curve.head(combined)-head)<0.002);
    // Explicit initial wet geometry in a Core transaction fixture. Each
    // integer litre is part of initial ledger, never credited twice.
    Core core(128,48);core.add_material({"water",1000,1});
    Reservoir left;left.id=a.id;left.material="water";left.terrain_revision=7;
    left.capacity=curve(a.geometry);left.litres=va;core.add_reservoir(left);
    Reservoir right=left;right.id=b.id;right.capacity=curve(b.geometry);
    right.litres=vb;core.add_reservoir(right);
    core.merge_finite_owners(a.id,b.id,merged_curve,7);
    assert(core.audit("water").exact()&&core.reservoir(a.id).litres==combined&&
        core.reservoir(b.id).litres==0);
    // Real revised SDF must separately reprove the old water volumes.
    auto anew=tile(a.id,l,8,head,va),bnew=tile(b.id,r,8,head,vb);
    assert(terrain({0,head,4.3125},8).value()<0.0);
    assert(!g20_domains_overlap(anew.geometry,anew.spacing_m,bnew.geometry,bnew.spacing_m));
    const auto split_sections=g20_match_virtual_faces(anew.geometry,bnew.geometry,g20_horizontal_spacing);
    if(!split_sections.empty()){
        const auto split_wet=g20_wet_section_area(split_sections,
            curve(anew.geometry).head(va),curve(bnew.geometry).head(vb),8,terrain);
        assert(split_wet.state==GeometryState::Solid||split_wet.area_m2==0.0);
    }
    core.repartition_finite_components(a.id,{{a.id,curve(anew.geometry)},
        {b.id,curve(bnew.geometry)}},{va,vb},8);
    assert(core.audit("water").exact()&&core.reservoir(a.id).litres==va&&core.reservoir(b.id).litres==vb);
    assert(core.reservoir(a.id).head()>anew.geometry.spill_head_m&&
           core.reservoir(b.id).head()>bnew.geometry.spill_head_m);
    std::cout<<"G21_CERTIFIED_SURCHARGE_MERGE_SPLIT_PASS litres="<<combined
        <<" old_caps="<<ca.maximum()<<":"<<cb.maximum()
        <<" pre_split_head="<<head<<" wet_area="<<wet.area_m2<<std::endl;
}
static Opening inlet(const ReservoirSystem& model,Id id,Vec3 p){
    Opening o;o.id=std::move(id);o.source=model.primary_id();o.terrain_revision=7;
    o.throat=p;o.exit=p;o.outward={0,-1,0};o.sill_m=0.25;
    o.area_m2=0.45;o.max_lps=300;o.target_parcel_litres=20;
    o.wet_connection_certified=true;return o;
}
// Independent production scheduler witness: real parcels, automatic
// formation/merge, surcharge demand, then revisioned split. No direct
// ledger absorption, no forced head or assigned capacity in this case.
static void runtime_topology(){
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},256);
    auto a=inlet(model,"feed:left",{-4.3125,0.85,4.3125});
    auto b=inlet(model,"feed:right",{4.3125,0.85,4.3125});
    model.core().add_opening(a);model.core().add_opening(b);
    Id merged;Litres before=0;
    for(int i=0;i<8000&&merged.empty();++i){
        assert(model.step(0.05,7,terrain).ledger_exact);
        for(const auto& [id,pool]:model.basins()){
            const auto& owner=model.core().reservoir(id);
            if(model.g20_patch_count(id)>=2&&pool.geometry.physical_sill&&
               pool.g21_extensions>0&&pool.g21_previous_capacity>0&&
               owner.litres>pool.g21_previous_capacity){
                merged=id;before=owner.litres;break;
            }
        }
        if(i%1000==0)std::cout<<"G21_RUNTIME_TOPOLOGY tick="<<i<<" basins="<<model.basins().size()
            <<" merges="<<model.g20_auto_merges()<<" mobile="<<model.core().audit("hydro:water").parcels<<std::endl;
    }
    if(merged.empty()){
        for(const auto& [id,pool]:model.basins()){
            const auto& owner=model.core().reservoir(id);
            std::cerr<<id<<" patches="<<model.g20_patch_count(id)<<" sill="<<pool.geometry.physical_sill
                <<" stored="<<owner.litres<<" cap="<<owner.capacity.maximum()
                <<" extensions="<<pool.g21_extensions<<" state="<<pool.g21_expansion_state<<"\n";
        }
        for(const auto& [why,n]:model.survey_reasons())std::cerr<<why<<":"<<n<<",";
        std::cerr<<std::endl;
    }
    assert(!merged.empty()&&model.g20_auto_merges()>0&&before>0);
    model.core().close_opening(a.id);model.core().close_opening(b.id);
    const auto splits=model.g20_virtual_splits();
    model.on_edit({0,0.95,4.5},3.2,true,8,terrain);
    for(int i=0;i<8000&&model.g20_virtual_splits()==splits;++i){
        assert(model.step(0.05,8,terrain).ledger_exact);
        if(i%1000==0)std::cout<<"G21_RUNTIME_SPLIT tick="<<i
            <<" dirty="<<model.pending_basins()<<" state="<<model.g20_last_cut().state<<std::endl;
    }
    if(model.g20_virtual_splits()==splits){
        for(const auto& [why,n]:model.survey_reasons())std::cerr<<why<<":"<<n<<",";
        std::cerr<<std::endl;
    }
    assert(model.g20_virtual_splits()>splits&&model.basins().size()>=2);
    std::size_t left=0,right=0;
    for(const auto& [id,pool]:model.basins()){
        if(model.basin_dirty(id)||pool.revision!=8||model.core().reservoir(id).litres<=0)continue;
        if(pool.anchor.x<-.8)++left;
        if(pool.anchor.x>.8)++right;
    }
    assert(left>0&&right>0&&model.core().audit("hydro:water").exact());
    std::cout<<"G21_RUNTIME_SURCHARGE_MERGE_SPLIT_PASS pre_edit="<<before
        <<" splits="<<model.g20_virtual_splits()<<std::endl;
}
int main(){certified_topology();runtime_topology();}
