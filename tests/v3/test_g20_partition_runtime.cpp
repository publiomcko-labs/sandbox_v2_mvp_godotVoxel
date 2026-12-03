#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
static Opening inlet(const ReservoirSystem& model,Id id,double x){
    Opening o;o.id=std::move(id);o.source=model.primary_id();o.terrain_revision=7;
    o.throat={x,0.85,0.1};o.exit=o.throat;o.outward={0,-1,0};
    o.sill_m=0.25;o.area_m2=0.09;o.max_lps=20;o.target_parcel_litres=3;
    o.wet_connection_certified=true;return o;
}
static void verify_merge(const ReservoirSystem& model){
    assert(model.g20_last_merge().has_value());
    const auto& m=*model.g20_last_merge();
    assert(m.owner_a!=m.owner_b && m.revision==7 && m.material=="hydro:water");
    assert(m.owners_before>=2 && m.owners_before==m.owners_after+1);
    assert(std::abs(m.head_a-m.head_b)<=0.02);
    assert(m.wet_area_m2>0 && m.wet_sections>0 && m.wet_sections<=m.sections && m.probes>0);
    assert(m.litres_a>0 && m.litres_b>0 && add_exact(m.litres_a,m.litres_b)==m.merged_litres);
    assert(m.merged_litres<=m.merged_capacity && m.merged_head+0.002>=std::min(m.head_a,m.head_b));
    assert(model.basins().contains(m.owner_a)&&!model.basins().contains(m.owner_b));
    assert(model.g20_patch_count(m.owner_a)==2);
    std::cout<<"G20_MERGE_RECEIPT revision="<<m.revision<<" material="<<m.material
             <<" heads="<<m.head_a<<":"<<m.head_b<<" wet_area="<<m.wet_area_m2
             <<" sections="<<m.wet_sections<<"/"<<m.sections<<" probes="<<m.probes
             <<" litres="<<m.litres_a<<"+"<<m.litres_b<<"="<<m.merged_litres
             <<" capacity="<<m.merged_capacity<<" direct_before="<<m.direct_before
             <<" owners="<<m.owners_before<<"->"<<m.owners_after<<"\n";
}
// Independent scenario: all initial and subsequent litres travel through
// ordinary model.step; no direct test-only absorption or owner placement.
static void natural_valley_merge(){
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
    auto valley=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return std::min(p.y,4.5-std::abs(p.z));
    };
    auto left=inlet(model,"natural:left",-4),right=inlet(model,"natural:right",4);
    left.area_m2=0.4;right.area_m2=0.4;
    left.max_lps=80;right.max_lps=20;
    left.target_parcel_litres=8;right.target_parcel_litres=3;
    model.core().add_opening(left);model.core().add_opening(right);
    std::size_t max_owners=0;
    bool merged=false;
    for(int i=0;i<5000;++i){
        const auto report=model.step(0.05,7,valley);
        assert(report.ledger_exact);
        max_owners=std::max(max_owners,model.basins().size());
        if(model.g20_auto_merges()>0){
            merged=true;break;
        }
    }
    if(!merged){
        std::cerr<<"G20_NATURAL_MERGE_DIAG owners="<<model.basins().size()
                 <<" peak="<<max_owners<<" transfers="<<model.g20_direct_litres()
                 <<" merges="<<model.g20_auto_merges()
                 <<" mobile="<<model.core().parcels().size()<<" reasons=";
        for(const auto& [why,n]:model.survey_reasons())std::cerr<<why<<":"<<n<<",";
        std::cerr<<"\n";
        for(const auto& [id,b]:model.basins()){
            const auto& owner=model.core().reservoir(id);
            std::cerr<<id<<" litres="<<owner.litres<<" head="<<owner.head()
                     <<" capacity="<<owner.capacity.maximum()<<" patches="<<model.g20_patch_count(id)<<"\n";
        }
    }
    assert(merged);
    verify_merge(model);
    assert(model.g20_auto_merges()==1 && model.basins().size()==1);
    // Both natural births may coexist and merge within one model.step.
    // The transaction receipt measures the real peak, not just the post-tick snapshot.
    assert(std::max(max_owners,model.g20_last_merge()->owners_before)>=2);
    for(const auto& [id,basin]:model.basins()){
        assert(basin.outlets.empty());
        (void)id;
    }
    std::cout<<"G20_3_NATURAL_VALLEY_MERGE_PASS transfer="<<model.g20_direct_litres()
             <<" merges="<<model.g20_auto_merges()<<"\n";
}
// Disconnected cups within the SAME coarse 4m XZ retention patch:
// a duplicate of the first certificate must never starve the second cup.
static void separate_same_patch(){
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
    auto cups=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        const double a=0.72-std::hypot(p.x-0.85,p.z-1.0);
        const double b=0.72-std::hypot(p.x-2.85,p.z-1.0);
        return std::min(p.y,std::max(a,b));
    };
    auto a=inlet(model,"cups:a",0.85),b=inlet(model,"cups:b",2.85);
    for(auto* o:{&a,&b}){
        o->throat.z=1.0;o->exit=o->throat;o->area_m2=0.12;
        o->max_lps=20;o->target_parcel_litres=3;
    }
    model.core().add_opening(a);
    for(int i=0;i<1200&&model.basins().empty();++i)
        assert(model.step(0.05,7,cups).ledger_exact);
    assert(model.basins().size()==1);
    model.core().add_opening(b);
    for(int i=0;i<2400&&model.basins().size()<2;++i)
        assert(model.step(0.05,7,cups).ledger_exact);
    if(model.basins().size()!=2){
        std::cerr<<"G20_SAME_PATCH_DIAG basins="<<model.basins().size()<<" reasons=";
        for(const auto& [why,n]:model.survey_reasons())std::cerr<<why<<":"<<n<<",";
        std::cerr<<"\n";
    }
    assert(model.basins().size()==2&&model.g20_auto_merges()==0);
    auto i=model.basins().begin();const auto& first=i->second;++i;const auto& second=i->second;
    assert(!g20_domains_overlap(first.geometry,first.spacing_m,second.geometry,second.spacing_m));
    assert(std::abs(first.anchor.x-second.anchor.x)>1.0);
    assert(model.core().reservoir(first.id).litres>0&&model.core().reservoir(second.id).litres>0);
    std::cout<<"G20_SAME_PATCH_INDEPENDENT_CUPS_PASS\n";
}
// A parcel has travelled over a wide bed: the historical minimum still
// points to the left tile although its current floor is in the next tile.
// The same known-free floor witnesses must certify distinct reciprocal
// tiles after the duplicate recovery, not repeat the old owner.
static void adjacent_tile_reanchor(){
    using namespace sandbox::rpl::r14;
    auto valley=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return std::min(p.y,4.5-std::abs(p.z));
    };
    RetentionHistory history;
    history.valid=history.current_known=history.current_floor=true;
    history.revision=7;history.age_s=10;
    history.minimum={-6,0,0.1};history.current={2,0,0.1};
    G20RuntimeCertificate prior;
    RevisionCache cache;
    for(int i=0;i<500&&prior.geometry.retained.capacity.size()<2;++i){
        cache.next_frame(1800);
        prior.tracked(history.current+Vec3{0,0.045,0},&history,7,valley,cache);
    }
    assert(prior.minimum_used&&prior.geometry.retained.virtual_partition);
    assert(g20_tile_of(prior.geometry.closed.anchor)!=g20_tile_of(history.current));
    bool adjacent=false;
    for(const auto& f:prior.geometry.retained.virtual_faces)
        if(g20_tile_of({f.outside[0],f.outside[1],f.outside[2]})==g20_tile_of(history.current))adjacent=true;
    assert(adjacent);
    cache.next_frame(1800);
    const auto seed=g20_adjacent_tile_seed(history,7,valley,cache);
    assert(seed&&g20_tile_of(*seed)==g20_tile_of(history.current));
    G20RuntimeCertificate next;next.forced_tile_anchor=*seed;
    for(int i=0;i<500&&next.geometry.retained.capacity.size()<2;++i){
        cache.next_frame(1800);next.tracked(*seed,&history,7,valley,cache);
    }
    assert(next.seed_reason=="current_adjacent_tile_sdf"&&!next.minimum_used);
    assert(next.geometry.retained.virtual_partition&&next.geometry.retained.certified());
    assert(g20_tile_of(next.geometry.closed.anchor)==g20_tile_of(history.current));
    assert(!g20_domains_overlap(prior.geometry.retained,g20_horizontal_spacing,
        next.geometry.retained,g20_horizontal_spacing));
    const auto sections=g20_match_virtual_faces(prior.geometry.retained,next.geometry.retained,g20_horizontal_spacing);
    assert(!sections.empty());
    // UNKNOWN cannot be turned into a tile seed.
    RevisionCache unknown_cache;unknown_cache.next_frame(1800);
    auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
    assert(!g20_adjacent_tile_seed(history,7,unknown,unknown_cache));
    std::cout<<"G20_ADJACENT_TILE_REANCHOR_PASS sections="<<sections.size()<<"\n";
}
int main(){
    adjacent_tile_reanchor();
    natural_valley_merge();
    separate_same_patch();
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
    auto valley=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return std::min(p.y,4.5-std::abs(p.z));
    };
    auto a=inlet(model,"valley:a",-4),b=inlet(model,"valley:b",4);
    model.core().add_opening(a);model.core().add_opening(b);
    assert(model.step(0.05,7,valley).ledger_exact);
    model.core().close_opening(a.id);model.core().close_opening(b.id);
    for(int i=0;i<2200&&model.basins().size()<2;++i)
        assert(model.step(0.05,7,valley).ledger_exact);
    if(model.basins().size()!=2){
        std::cerr<<"G20_PARTITION_FORMATION_DIAG basins="<<model.basins().size()
            <<" state="<<model.last_survey_reason()<<" cut="<<model.g20_last_cut().state
            <<" local_cm="<<model.g20_last_cut().local_cm<<" reasons=";
        for(const auto& [why,n]:model.survey_reasons())std::cerr<<why<<":"<<n<<",";
        std::cerr<<"\n";
    }
    assert(model.basins().size()==2);
    Id left,right;
    for(const auto& [id,basin]:model.basins()){
        assert(basin.geometry.virtual_partition && !basin.geometry.physical_sill);
        assert(basin.outlets.empty());
        if(basin.anchor.x<0)left=id;else right=id;
    }
    assert(!left.empty()&&!right.empty());
    assert(!g20_domains_overlap(model.basins().at(left).geometry,0.375,
                                model.basins().at(right).geometry,0.375));
    // Controlled, ledger-audited physical RPL births establish unequal
    // volumes for the topology test. The initial owners above were formed
    // by normal moving parcels, not manufactured by the fixture.
    auto fill=[&](Opening o,const Id& id,Litres wanted){
        o.id+=":fill";o.area_m2=0.4;o.target_parcel_litres=20;
        o.max_lps=20;model.core().add_opening(o);
        for(int i=0;i<500 && model.core().reservoir(id).litres<wanted;++i){
            const auto remaining=wanted-model.core().reservoir(id).litres;
            o.max_lps=std::min(4000.0,static_cast<double>(remaining)/0.05);
            model.core().recertify_opening(o);
            model.core().step(0.05,7,valley);
            for(std::size_t p=0;p<model.core().parcels().size();){
                const auto parcel=model.core().parcels()[p];
                if(parcel.source_opening!=o.id){++p;continue;}
                assert(model.core().absorb_at(p,id,parcel.litres)==parcel.litres);
            }
            assert(model.core().audit("hydro:water").exact());
        }
        model.core().close_opening(o.id);
        assert(model.core().reservoir(id).litres==wanted);
    };
    fill(a,left,model.core().reservoir(left).capacity.maximum()*8/10);
    fill(b,right,model.core().reservoir(right).capacity.maximum()*2/10);
    const Litres initial=model.core().reservoir(left).litres+model.core().reservoir(right).litres;
    assert(model.core().reservoir(left).head()>model.core().reservoir(right).head()+0.02);
    // One normal parcel arrival wakes the otherwise dormant interface.
    model.core().recertify_opening(a);
    assert(model.step(0.05,7,valley).ledger_exact);
    model.core().close_opening(a.id);
    for(int i=0;i<5000 && model.g20_auto_merges()==0;++i)
        assert(model.step(0.05,7,valley).ledger_exact);
    if(model.g20_auto_merges()==0){
        std::cerr<<"G20_PARTITION_MERGE_DIAG transferred="<<model.g20_direct_litres()
                 <<" basins="<<model.basins().size()<<" links="<<model.g20_interfaces().size()<<"\n";
        for(const auto& [key,link]:model.g20_interfaces())
            std::cerr<<key.first<<" "<<key.second<<" "<<link.state
                <<" area="<<link.area_m2<<" head="<<link.head_a<<":"<<link.head_b
                <<" sections="<<link.sections.size()<<"\n";
    }
    assert(model.g20_direct_litres()>0);
    assert(model.g20_auto_merges()==1 && model.basins().size()==1);
    verify_merge(model);
    assert(model.g20_last_merge()->direct_before>0);
    const auto& merged=model.basins().begin()->second;
    const auto& owner=model.core().reservoir(merged.id);
    assert(model.g20_patch_count(merged.id)==2);
    assert(owner.litres>=initial && owner.litres<=initial+1);
    assert(merged.outlets.empty() && model.g20_interfaces().empty());
    bool west=false,east=false;
    for(const auto& layer:merged.geometry.slices)
        for(const auto& [x,z]:layer.centers_xz){(void)z;west=west||x<0;east=east||x>0;}
    assert(west&&east);
    for(const auto& f:merged.geometry.virtual_faces)
        assert(!(f.inside[0]<0&&f.outside[0]>0) && !(f.inside[0]>0&&f.outside[0]<0));
    std::cout<<"G20_3_RUNTIME_VIRTUAL_MERGE_PASS transfer="<<model.g20_direct_litres()
        <<" litres="<<owner.litres<<" capacity="<<owner.capacity.maximum()
        <<" patches="<<model.g20_patch_count(merged.id)<<"\n";
    std::size_t probes=0;
    auto counted=[&](Vec3 p,std::uint64_t rev){++probes;return valley(p,rev);};
    for(int i=0;i<100;++i){
        const auto report=model.step(0.05,7,counted);
        assert(report.ledger_exact&&report.surveyed==0);
    }
    assert(model.core().parcels().empty() && probes==0);
    std::cout<<"G20_3_MERGED_DORMANCY_PASS probes="<<probes<<"\n";

    const Litres before_split=model.core().reservoir(merged.id).litres;
    const auto direct_before=model.g20_direct_litres();
    auto wall=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=8)return std::nullopt;
        return std::min({p.y,4.5-std::abs(p.z),std::abs(p.x)-0.08});
    };
    model.on_edit({0,0.05,0.1},1.5,true,8,wall);
    for(int i=0;i<2600&&model.g20_virtual_splits()==0;++i)
        assert(model.step(0.05,8,wall).ledger_exact);
    if(model.g20_virtual_splits()==0){
        std::cerr<<"G20_VIRTUAL_SPLIT_DIAG pending="<<model.pending_basins()<<" reasons=";
        for(const auto& [why,n]:model.survey_reasons())std::cerr<<why<<":"<<n<<",";
        std::cerr<<"\n";
    }
    assert(model.g20_virtual_splits()==1 && model.basins().size()==2);
    Litres after_split=0;
    for(const auto& [id,basin]:model.basins()){
        after_split=add_exact(after_split,model.core().reservoir(id).litres);
        assert(!model.basin_dirty(id)&&basin.revision==8);
        assert(model.g20_patch_count(id)==1);
    }
    assert(after_split==before_split);
    for(int i=0;i<100;++i)assert(model.step(0.05,8,wall).ledger_exact);
    assert(model.g20_direct_litres()==direct_before && model.basins().size()==2);
    std::cout<<"G20_3_RUNTIME_VIRTUAL_SPLIT_PASS litres="<<after_split<<"\n";
}
