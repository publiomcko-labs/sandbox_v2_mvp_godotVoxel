#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;

// Same explicit basin and fixed SDF in baseline and candidate. A narrow
// pair of low physical saddles, with higher banks on the remaining rim.
static auto terrain=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
    if(rev!=7)return std::nullopt;
    const double r=std::hypot(p.x,p.z);
    const double rim=std::abs(p.z)<0.6?0.065:1.25;
    const double floor=r<0.9?0.0:r<1.8?rim:-0.35;
    return p.y-floor;
};
#ifdef G21_CANDIDATE
// >256 actual SDF-certified bands, not a larger fixed maximum.
// Constant geometry shares columns/index entries while preserving exact
// heads, all per-band litres, and the original spill capacity.
static void supply_head_intake(){
    Reservoir receiver;receiver.id="micro";receiver.material="water";
    receiver.capacity=Capacity({{0,0},{1,3},{5,1600},{10,3600}});
    receiver.litres=1000;
    Parcel p;p.litres=3000;p.position_m={0,2,0};p.energy_head_m=10;
    p.hydraulic_supply_head_m=5;
    const auto allowed=g21_intake_energy_limit(receiver,p);
    assert(allowed==600&&receiver.capacity.head(receiver.litres+allowed)==5);
    receiver.litres+=allowed;
    assert(g21_intake_energy_limit(receiver,p)==0);
    // A second source with a genuinely higher head is admissible, not
    // an arbitrary global ceiling. One-litre rounding cannot lift head.
    p.hydraulic_supply_head_m=5.001;
    assert(g21_intake_energy_limit(receiver,p)==0);
    p.hydraulic_supply_head_m=8;
    assert(g21_intake_energy_limit(receiver,p)==1200);
    std::cout<<"G21_SUPPLY_HEAD_INTAKE_PASS\\n";
}
static void lateral_escape_and_bank(){
    using sandbox::fluids::DomainCertificate;
    DomainCertificate cert;cert.state="r14_spill_bounded";
    cert.physical_sill=true;cert.open_boundary=true;
    cert.bottom_m=0;cert.top_m=0.2;cert.spill_head_m=0.1;
    cert.capacity={{0,0},{0.2,10}};
    cert.slices.push_back({0.2,10,{{0.0,0.0}}});
    auto open=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return p.y+0.10*p.x;
    };
    RevisionCache cache(7);G21SurchargeWork escape;
    for(int i=0;i<100&&!escape.blocked;++i){
        cache.next_frame(1800);
        assert(!escape.advance(cert,{0,0,0},g20_horizontal_spacing,7,open,cache));
    }
    assert(escape.blocked&&escape.state=="PENDING_LATERAL_ESCAPE_OR_OWNER");
    assert(cert.capacity.back().litres==10);
    // A real bank rises from the old basin, exposing a new connected
    // column only above the old cut; high surrounding rock contains it.
    auto bank=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=8)return std::nullopt;
        const double floor=p.x>0.18?0.21:0;
        return std::min({p.y-floor,p.x+0.25,0.65-p.x,0.24-std::abs(p.z)});
    };
    RevisionCache next(8);G21SurchargeWork growth;bool ready=false;
    for(int i=0;i<100&&!ready;++i){
        next.next_frame(1800);
        ready=growth.advance(cert,{0,0,0},g20_horizontal_spacing,8,bank,next);
    }
    assert(ready&&growth.lateral_columns>0&&growth.rock_edges>0);
    G21SurchargeWork sliced;RevisionCache sliced_cache(8);
    bool resumed=false,saw_limit=false;
    for(int i=0;i<100&&!resumed;++i){
        sliced_cache.next_frame(i==0?1:1800);
        if(i==1)sliced.layer.max_nodes=1;
        resumed=sliced.advance(cert,{0,0,0},g20_horizontal_spacing,8,bank,sliced_cache);
        if(sliced.state=="PENDING_LATERAL_WORK_LIMIT"){
            saw_limit=true;assert(!sliced.blocked);
        }
    }
    assert(resumed&&saw_limit);
    auto extended=cert;growth.commit(extended);
    // Curved exterior route: initial straight rays hit rock.
    G20Flood band;band.anchor={0,0,0};band.bottom=0.30;band.levels={10};
    band.visited={{0,0,0},{1,0,0}};
    band.parents.emplace(DomainCell{1,0,0},DomainCell{0,0,0});
    auto bend=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=9)return std::nullopt;
        const double a=std::min({p.x+0.25,0.98-p.x,0.23-std::abs(p.z)});
        const double b=std::min({p.z+0.23,0.98-p.z,0.23-std::abs(p.x-0.75)});
        const double c=std::min({p.x-0.52,3.0-p.x,0.23-std::abs(p.z-0.75)});
        const double floor=(p.x>0.18&&p.x<0.57&&std::abs(p.z)<0.24)?0.20:0.0;
        return std::min(p.y-floor,std::max({a,b,c}));
    };
    G21LateralEscapeWork curved;
    RevisionCache curve_cache(9);bool route=false;
    for(int i=0;i<160&&!route&&!curved.exhausted;++i){
        curve_cache.next_frame(1800);
        route=curved.advance(cert,band,{1,0,0},{2,0,0},9,bend,curve_cache,true);
    }
    assert(route&&curved.proved&&curved.extended_turns>0);
    assert(curved.proved->proof.sill_m>=0.19);
    std::cout<<"G21_CURVED_LATERAL_ESCAPE_PASS turns="<<curved.extended_turns<<"\\n";
    assert(extended.slices.back().centers_xz.size()>cert.slices.back().centers_xz.size());
    assert(r14_same_retained_prefix(cert,extended));
    std::cout<<"G21_LATERAL_ESCAPE_BANK_PASS columns="<<growth.lateral_columns<<"\\n";
}
static void long_capacity_curve(){
    sandbox::fluids::DomainCertificate cert;
    cert.state="r14_spill_bounded";cert.physical_sill=true;cert.open_boundary=true;
    cert.bottom_m=0;cert.top_m=0.1;cert.spill_head_m=0.1;
    cert.capacity={{0,0},{0.1,14}};
    cert.slices.push_back({0.1,14,{{0.0,0.0}}});
    const auto seed=cert;
    RevisionCache cache(7);
    // The old all-air fixture falsely exercised an unsupported tower.
    // A deep, physically walled shaft with a low rock-roofed side passage
    // tests >256 bands without requiring an uncontained column to pass.
    const auto clear=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        const double shaft=std::min({p.y+1.0,0.24-std::abs(p.x),0.24-std::abs(p.z)});
        const double low_passage=std::min({p.x,p.y+0.15,0.085-p.y,0.10-std::abs(p.z)});
        return std::max(shaft,low_passage);
    };
    for(int i=0;i<320;++i){
        G21SurchargeWork work;
        bool ready=false;
        for(int j=0;j<30&&!ready;++j){
            cache.next_frame(1800);
            ready=work.advance(cert,{0,0,0},g20_horizontal_spacing,7,clear,cache);
        }
        assert(ready);work.commit(cert);
    }
    assert(cert.capacity.size()==322&&cert.slices.size()==321);
    assert(r14_same_retained_prefix(seed,cert));
    assert(cert.spill_head_m==0.1);
    std::vector<CapacityPoint> points;
    for(const auto& k:cert.capacity)points.push_back({k.head_m,k.litres});
    Capacity curve(points);
    for(const auto& k:cert.capacity){
        assert(curve.volume_at(k.head_m)==k.litres);
        assert(curve.head(k.litres)==k.head_m);
    }
    Basin basin;basin.geometry=cert;basin.anchor={0,0,0};
    basin.bottom_m=0;basin.spacing_m=g20_horizontal_spacing;
    basin.g20.initialized=true;index_certified_basin(basin);
    assert(basin.connected_index.size()==1);
    assert(basin.connected_slice_groups.size()==cert.slices.size());
    for(const auto& band:cert.slices)
        assert(band.centers_xz.shares_storage(cert.slices.front().centers_xz));
    // Copy-on-write cannot mutate an already certified older band.
    auto copy=cert.slices.back();
    copy.centers_xz.emplace_back(1.0,1.0);
    assert(cert.slices.back().centers_xz.size()==1&&copy.centers_xz.size()==2);
    Parcel parcel;parcel.position_m={0,15.18,0};parcel.half_axes_m={.08,.08,.08};
    assert(g20_parcel_contact(basin,parcel,15.2,7,clear));
    std::cout<<"G21_LONG_CAPACITY_PASS knots="<<cert.capacity.size()
             <<" index="<<basin.connected_index.size()<<" volume="<<curve.maximum()<<"\n";
}
// A short crest can be wet before the original full-parcel throat.
// Prove real shallow section, two independent mouths and downstream head,
// with an explicit dry receiver used only for Core ledger accounting.
static void shallow_mouths_and_cold(){
    Core core(128,64);
    core.add_material({"water",1000,1});
    Reservoir b;b.id="B";b.material="water";b.terrain_revision=7;
    b.capacity=Capacity({{0,0},{0.1,10},{0.2,20},{0.4,40}});
    b.litres=19;core.add_reservoir(b);
    Reservoir c=b;c.id="C";c.litres=0;core.add_reservoir(c);
    Reservoir supply=b;supply.id="supply";supply.litres=40;core.add_reservoir(supply);
    auto mouth=[](Id id,double sign){
        Opening o;o.id=std::move(id);o.source="B";o.terrain_revision=7;
        o.kind=OpeningKind::Overflow;o.sill_m=0.1;
        o.throat={sign*0.1,0.25,0};o.exit=o.throat;o.outward={sign,0,0};
        o.area_m2=0.1;o.weir_width_m=0.5;o.max_lps=100;
        o.target_parcel_litres=1;o.wet_connection_certified=true;
        o.shallow_profile={{0,0.1,0},{sign*0.2,-0.4,0},{sign*0.6,-0.4,0}};
        return o;
    };
    auto east=mouth("east",1),west=mouth("west",-1);
    auto channel=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return p.y-(std::abs(p.x)<0.15?0.1:-0.4);
    };
    auto missing=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(p.x>0.02)return std::nullopt;
        return channel(p,rev);
    };
    auto rock=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(p.x>0.02&&p.x<0.18)return -0.1;
        return channel(p,rev);
    };
    east.downstream_head_m=0.1;west.downstream_head_m=0.3;
    core.add_opening(east);core.add_opening(west);
    assert(core.step(0.05,7,missing).emitted_litres==0);
    assert(core.opening("east").state==OutletState::Unknown);
    assert(core.opening("west").state==OutletState::NoHead);
    core.recertify_opening(east);
    assert(core.step(0.05,7,rock).emitted_litres==0);
    assert(core.reservoir("B").litres==19&&core.parcels().empty());
    core.recertify_opening(east);
    west.downstream_head_m=0.1;core.recertify_opening(west);
    for(int n=0;n<6000 && core.reservoir("B").litres>10;++n){
        core.step(0.05,7,channel);
        assert(core.reservoir("B").litres>=10);
        while(!core.parcels().empty())
            assert(core.absorb(core.parcels().front().id,"C"));
        assert(core.audit("water").exact());
    }
    assert(core.reservoir("B").litres==10&&core.reservoir("C").litres==9);
    assert(core.opening("east").emitted_litres>0&&core.opening("west").emitted_litres>0);
    std::size_t probes=0;
    auto counted=[&](Vec3 p,std::uint64_t rev){++probes;return channel(p,rev);};
    for(int n=0;n<100;++n)
        assert(core.step(0.05,7,counted).openings_checked==0);
    assert(probes==0);
    // Core accounting fixture: admit an actual source birth into B to
    // reawaken its mouths. Receiver geometry/transport is tested separately.
    Opening feed;feed.id="feed";feed.source="supply";feed.terrain_revision=7;
    feed.throat={0,0.25,0};feed.exit=feed.throat;feed.outward={1,0,0};
    feed.sill_m=0.2;feed.area_m2=0.1;feed.max_lps=60;
    feed.target_parcel_litres=3;feed.wet_connection_certified=true;
    core.add_opening(feed);
    assert(core.step(0.05,7,channel).emitted_litres==3);
    core.close_opening(feed.id);
    while(!core.parcels().empty())
        assert(core.absorb(core.parcels().front().id,"B"));
    assert(core.audit("water").exact()&&core.reservoir("B").litres==13);
    const auto old_out=core.opening("east").emitted_litres+core.opening("west").emitted_litres;
    for(int n=0;n<6000 && core.reservoir("B").litres>10;++n){
        core.step(0.05,7,channel);
        while(!core.parcels().empty())
            assert(core.absorb(core.parcels().front().id,"C"));
        assert(core.audit("water").exact());
    }
    assert(core.reservoir("B").litres==10);
    assert(core.opening("east").emitted_litres+core.opening("west").emitted_litres==old_out+3);
    std::cout<<"G21_SHALLOW_UNKNOWN_BLOCK_BACKPRESSURE_DORMANCY_PASS\n";
}
static void certified_extension(){
    G20RuntimeCertificate progress;progress.allow_local_partition=false;
    RevisionCache cache(7);SurveyResult survey;
    for(int i=0;i<3500;++i){
        cache.next_frame(1800);
        survey=progress.tracked({0,0.025,0},nullptr,7,terrain,cache);
        if(survey.certified())break;
    }
    assert(survey.certified()&&survey.domain.physical_sill);
    auto cert=survey.domain;
    const auto old=cert;
    const double top=old.top_m;
    G21SurchargeWork work;
    auto unknown=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        return p.y>top+0.005?std::nullopt:terrain(p,rev);
    };
    cache.next_frame(1800);
    assert(!work.advance(cert,progress.geometry.closed.anchor,g20_horizontal_spacing,7,unknown,cache));
    assert(work.state=="PENDING_UNKNOWN");
    assert(cert.capacity.back().litres==old.capacity.back().litres);
    // The same proof resumes at the same revision without fake capacity.
    bool ready=false;
    for(int i=0;i<100&&!ready;++i){
        cache.next_frame(1800);
        ready=work.advance(cert,progress.geometry.closed.anchor,g20_horizontal_spacing,7,terrain,cache);
    }
    if(!ready){
        std::cerr<<"G21_EXTENSION_UNRESOLVED state="<<work.state
            <<" depth="<<work.depth<<" top="<<work.base_top
            <<" from="<<work.escape_from.x<<","<<work.escape_from.y<<","<<work.escape_from.z
            <<" to="<<work.escape_to.x<<","<<work.escape_to.y<<","<<work.escape_to.z
            <<" rock="<<work.rock_edges<<" physical="<<work.physical_edges
            <<" bank="<<work.lateral_columns<<" paths="<<cert.spill_paths.size()<<"\n";
        for(const auto& path:cert.spill_paths){
            std::cerr<<"G21_CERTIFIED_PATH";
            for(const auto& at:path)std::cerr<<" ("<<at[0]<<","<<at[1]<<","<<at[2]<<")";
            std::cerr<<"\n";
        }
    }
    assert(ready);
    work.commit(cert);
    assert(r14_same_retained_prefix(old,cert)&&cert.physical_sill);
    assert(cert.spill_head_m==old.spill_head_m);
    assert(cert.spill_edges==old.spill_edges);
    assert(cert.top_m>top&&cert.capacity.back().litres>old.capacity.back().litres);
    const auto capacity=cert.capacity.back().litres;
    // A rock ceiling blocks every new column; do not count detached air
    // above it, and never commit a partially proved band.
    G21SurchargeWork blocked;RevisionCache new_cache(8);
    const double ceiling=cert.top_m+0.003;
    auto solid=[&](Vec3 p,std::uint64_t)->std::optional<double>{
        if(p.y>=ceiling&&p.y<ceiling+0.05)return -0.02;
        return std::abs(p.y-ceiling)+0.001;
    };
    for(int i=0;i<100&&!blocked.blocked;++i){
        new_cache.next_frame(1800);
        assert(!blocked.advance(cert,progress.geometry.closed.anchor,g20_horizontal_spacing,8,solid,new_cache));
    }
    assert(blocked.blocked&&cert.capacity.back().litres==capacity);
    std::cout<<"G21_CERTIFIED_SURCHARGE_PASS old="<<old.capacity.back().litres
             <<" new="<<capacity<<" old_top="<<top<<" new_top="<<cert.top_m
             <<" mouths="<<survey.candidates.size()<<"\n";
}
// An actual revised SDF removes free volume below the old top. The
// repair must not stop at the previous elevation if owned litres need
// more connected space. Excavation subsequently restores capacity.
static void recertify_edited_surplus(){
    auto survey_at=[](auto&& sdf,std::uint64_t rev,double target,Litres owned){
        G20RuntimeCertificate progress;progress.allow_local_partition=false;
        RevisionCache cache(rev);SurveyResult result;
        for(int n=0;n<6500;++n){
            cache.next_frame(1800);
            result=progress.tracked({0,0.45,0},nullptr,rev,sdf,cache,target,owned);
            if(result.certified())break;
        }
        if(!result.certified()||result.domain.capacity.empty()||
           result.domain.capacity.back().litres<owned){
            const auto& w=progress.surcharge;
            std::cerr<<"G21_REMAP_WITNESS revision="<<rev<<" target="<<target
                <<" owned="<<owned<<" capacity="<<(result.domain.capacity.empty()?0:result.domain.capacity.back().litres)
                <<" state="<<result.status<<" work="<<w.state<<" top="<<w.base_top
                <<" depth="<<w.depth<<" from="<<w.escape_from.x<<","<<w.escape_from.y<<","<<w.escape_from.z
                <<" to="<<w.escape_to.x<<","<<w.escape_to.y<<","<<w.escape_to.z
                <<" rock="<<w.rock_edges<<" physical="<<w.physical_edges
                <<" bank="<<w.lateral_columns<<" paths="<<result.domain.spill_paths.size()<<"\n";
            for(const auto& path:result.domain.spill_paths){
                std::cerr<<"G21_REMAP_PATH";
                for(const auto& p:path)std::cerr<<" ("<<p[0]<<","<<p[1]<<","<<p[2]<<")";
                std::cerr<<"\n";
            }
            if(!result.domain.slices.empty()){
                std::cerr<<"G21_REMAP_PRIOR";
                for(const auto& [x,z]:result.domain.slices.back().centers_xz)
                    std::cerr<<" ("<<x<<","<<z<<")";
                std::cerr<<"\n";
            }
        }
        assert(result.certified()&&result.domain.physical_sill);
        return result.domain;
    };
    auto before=survey_at(terrain,7,0.55,0);
    const auto retained=before.capacity.back().litres;
    const auto sill=before.spill_head_m;
    auto raised=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=8)return std::nullopt;
        const double r=std::hypot(p.x,p.z);
        const double rim=std::abs(p.z)<0.6?0.065:1.25;
        // Add banks inside the old retained lateral footprint. Leave
        // both actual low saddles along the X axis and the bed seed.
        const double floor=r<0.9?(std::abs(p.z)>0.32?1.25:0.035):
            r<1.8?rim:-0.35;
        return p.y-floor;
    };
    auto at_old_top=survey_at(raised,8,before.top_m,0);
    auto repaired=survey_at(raised,8,before.top_m,retained);
    assert(repaired.capacity.back().litres>=retained);
    assert(repaired.top_m>=before.top_m-0.005);
    assert(std::abs(repaired.spill_head_m-sill)<0.02);
    // The previous weak fixture had enough capacity even before repair.
    // Require real shortage, then a strictly higher certified cut.
    assert(at_old_top.capacity.back().litres<retained);
    assert(repaired.top_m>at_old_top.top_m);
    // The repaired high bank is actually overtopped: its higher
    // outlets must be installed from physical crest/drop/section proof.
    assert(repaired.spill_paths.size()>at_old_top.spill_paths.size());
    // Remove rock through a new SDF revision. Compare C(h) at a common
    // supported head, not at dissimilar tops.
    auto excavated=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=9)return std::nullopt;
        const double r=std::hypot(p.x,p.z);
        const double rim=std::abs(p.z)<0.6?0.065:1.25;
        return p.y-(r<0.9?0.0:r<1.8?rim:-0.35);
    };
    auto removed=survey_at(excavated,9,repaired.top_m,retained);
    auto capacity=[](const auto& cert){
        std::vector<CapacityPoint> knots;
        for(const auto& k:cert.capacity)knots.push_back({k.head_m,k.litres});
        return Capacity(std::move(knots));
    };
    const double common=std::min(removed.top_m,repaired.top_m);
    assert(capacity(removed).volume_at(common)>capacity(repaired).volume_at(common));
    auto slice_at=[](const auto& cert,double h)->const sandbox::fluids::DomainFootprint&{
        const auto it=std::lower_bound(cert.slices.begin(),cert.slices.end(),h,
            [](const auto& slice,double y){return slice.head<y;});
        assert(it!=cert.slices.end());return *it;
    };
    // Re-excavation must recover actual laterally connected columns,
    // not merely move the vertical top or change the capacity knots.
    // Above the former 1.25m bank both physical footprints can be
    // identical after genuine overtopping; strict lateral recovery must
    // be measured at the SAME pre-edit certified head below that bank.
    // Preserve the original common-top volume comparison above and
    // require no loss of connected footprint at that common upper cut.
    const double original=std::min({before.top_m,repaired.top_m,removed.top_m});
    assert(original<1.25);
    assert(slice_at(removed,common).centers_xz.size()>=
           slice_at(repaired,common).centers_xz.size());
    assert(slice_at(removed,original).centers_xz.size()>
           slice_at(repaired,original).centers_xz.size());
    assert(capacity(removed).volume_at(original)>capacity(repaired).volume_at(original));
    std::cout<<"G21_EDITED_LATERAL_RECOVERY_PASS common_head="<<original
        <<" columns="<<slice_at(repaired,original).centers_xz.size()
        <<"->"<<slice_at(removed,original).centers_xz.size()
        <<" upper_columns="<<slice_at(repaired,common).centers_xz.size()
        <<"->"<<slice_at(removed,common).centers_xz.size()<<"\n";
    std::cout<<"G21_EDITED_SURPLUS_RECERTIFICATION_PASS stored="<<retained
             <<" old_top_cap="<<at_old_top.capacity.back().litres
             <<" repaired="<<repaired.capacity.back().litres
             <<" removed="<<removed.capacity.back().litres<<"\n";
}
#endif

int main(){
#ifdef G21_CANDIDATE
    supply_head_intake();
    lateral_escape_and_bank();
    long_capacity_curve();
    shallow_mouths_and_cold();
    certified_extension();
    recertify_edited_surplus();
#endif
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},512);
    Opening source;source.id="g21:inlet";source.source=model.primary_id();
    source.terrain_revision=7;source.throat={0,0.85,0};source.exit=source.throat;
    source.outward={0,-1,0};source.sill_m=0.25;
    source.area_m2=0.09;source.max_lps=20;source.target_parcel_litres=3;
    source.wet_connection_certified=true;
    model.core().add_opening(source);
    assert(model.step(0.05,7,terrain).ledger_exact);
    model.core().close_opening(source.id);
    for(int i=0;i<500&&model.basins().empty();++i)
        assert(model.step(0.05,7,terrain).ledger_exact);
    assert(!model.basins().empty());
    const Id bid=model.basins().begin()->first;
    source.area_m2=.3;source.max_lps=300;source.target_parcel_litres=20;
    model.core().recertify_opening(source);
    Litres initial_spill_capacity=0,peak_volume=0,peak_capacity=0;
    Litres received_when_crossed=0,last_received=0,last_out=0;
    Litres first_cross_volume=0,blocked=0;
    double peak_head=0,initial_spill_top=0,peak_requested=0;
    std::uint64_t full_ticks=0,queries=0;
    double motion_ms=0,total_ms=0;
    auto observe=[&](int n){
        assert(model.basins().contains(bid));
        const auto& b=model.basins().at(bid);
        const auto& own=model.core().reservoir(bid);
        Litres out=0;
        for(const auto& id:b.outlets){
            const auto& o=model.core().opening(id);
            out=add_exact(out,o.emitted_litres);
#ifdef G21_CANDIDATE
            if(o.flow_step==model.core().flow_step())
                peak_requested=std::max(peak_requested,o.requested_lps);
#endif
        }
        const auto receipt=model.received_litres().find(bid);
        const Litres received=receipt==model.received_litres().end()?0:receipt->second;
        if(b.geometry.physical_sill&&initial_spill_capacity==0){
            initial_spill_capacity=own.capacity.maximum();
            initial_spill_top=b.geometry.top_m;
        }
        if(initial_spill_capacity&&own.litres>initial_spill_capacity&&first_cross_volume==0){
            first_cross_volume=own.litres;received_when_crossed=received;
        }
        if(initial_spill_capacity&&own.litres==own.capacity.maximum())++full_ticks;
        peak_volume=std::max(peak_volume,own.litres);
        peak_capacity=std::max(peak_capacity,own.capacity.maximum());
        peak_head=std::max(peak_head,own.head());
        last_received=received;last_out=out;
        if(n%400==0)std::cout<<"G21_RUNTIME_SAMPLE tick="<<n
             <<" stored="<<own.litres<<" cap="<<own.capacity.maximum()
             <<" head="<<own.head()<<" received="<<received<<" emitted="<<out
             <<" mobile="<<model.core().audit("hydro:water").parcels
             <<" parcels="<<model.core().parcels().size()
             <<" sill="<<b.geometry.physical_sill<<"\n";
    };
    // The source is identical across variants; no direct intake, fabricated
    // receiver or imposed pressure. Any excess remains real parcels.
    for(int n=0;n<4000;++n){
        const auto q=model.step(0.05,7,terrain);
        assert(q.ledger_exact);
        queries+=q.motion.sdf_queries;motion_ms+=q.motion_ms;total_ms+=q.total_ms;
        observe(n);
    }
    for(const auto& [id,st]:model.motion().states()){
        if(st.blocked_contact_ticks<100)continue;
        for(const auto& parcel:model.core().parcels())
            if(parcel.id==id)blocked=add_exact(blocked,parcel.litres);
    }
    std::cout<<"G21_RUNTIME_FEED first_cap="<<initial_spill_capacity<<" first_top="<<initial_spill_top
        <<" peak_volume="<<peak_volume<<" peak_capacity="<<peak_capacity
        <<" peak_head="<<peak_head<<" full_ticks="<<full_ticks
        <<" first_cross="<<first_cross_volume<<" received_at_cross="<<received_when_crossed
        <<" received="<<last_received<<" emitted="<<last_out
        <<" peak_requested="<<peak_requested<<" blocked100="<<blocked
        <<" mobile="<<model.core().audit("hydro:water").parcels
        <<" queries="<<queries<<" motion_ms="<<motion_ms<<" total_ms="<<total_ms<<"\n";
    assert(initial_spill_capacity>0&&last_received>0&&last_out>0);
    // Observe natural drainage after source closure. Keep the SDF and
    // current owner unchanged; output below the sill is always forbidden.
    model.core().close_opening(source.id);
    const auto before=model.core().reservoir(bid).litres;
    const auto& b=model.basins().at(bid);
    const auto nominal=model.core().reservoir(bid).capacity.volume_at(b.spill_m);
    for(int n=0;n<2400;++n){
        const auto q=model.step(0.05,7,terrain);
        assert(q.ledger_exact&&model.basins().contains(bid));
        observe(4000+n);
    }
    const auto& after=model.core().reservoir(bid);
    std::cout<<"G21_RUNTIME_DRAIN before="<<before<<" after="<<after.litres
        <<" nominal="<<nominal<<" head="<<after.head()<<" spill="<<b.spill_m
        <<" received="<<last_received<<" emitted="<<last_out<<"\n";
    assert(after.litres>=nominal);
#ifdef G21_CANDIDATE
    assert(first_cross_volume>initial_spill_capacity&&peak_capacity>initial_spill_capacity);
    assert(peak_head>initial_spill_top&&received_when_crossed>0&&peak_requested>0);
    std::cout<<"G21_CONTINUOUS_INTAKE_CROSS_CAPACITY_PASS\n";
#endif
}
