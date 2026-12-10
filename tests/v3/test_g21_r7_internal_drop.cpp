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
static bool run(int mode,bool logical=false,bool physical=false){
    G20RuntimeCertificate progress;progress.selected=true;progress.revision=7;
    progress.geometry.initialize({0,0,0},0,7);
    progress.geometry.allow_local_partition=false;
    const auto base=terrain(mode);
    const auto sdf=[=](Vec3 p,std::uint64_t rev)->std::optional<double>{
        const auto d=base(p,rev);
        if(!d||(!logical&&!physical))return d;
        // A real rising bank on the LEFT is reached only after the
        // first lower retained prefix; right-hand saddle is unchanged.
        return std::min(*d,p.y-(.30-.8*(p.x+1.125)));
    };
    const G20OwnerQuery owners=[physical](Vec3 p,double low,double high,double spacing){
        std::vector<G20OwnerBoundary> hits;
        if(p.x-spacing*.5<-.9375-1e-7)
            hits.push_back({"left",7,1,{-.9375,(low+high)*.5,p.z},
                low,high,physical?.8:.2,0,.8,true,physical,!physical});
        return hits;
    };
    RevisionCache cache(7);
    SurveyResult result;
    bool saw_prefix=false,saw_logical=false,saw_physical=false,saw_mixed=false;
    for(int n=0;n<14000;++n){
        cache.next_frame(1800);
        result=progress.advance({0,.008,0},nullptr,7,sdf,cache,
            std::numeric_limits<double>::quiet_NaN(),(logical||physical)?&owners:nullptr);
        auto& g=progress.geometry;
        if(g.retained.capacity.size()>1){
            saw_prefix=true;
            if((logical||physical)&&!g.independent_owner_growth&&!g.retained.physical_sill)
                g.enable_independent_owner_growth();
        }
        if(logical||physical){
            for(const auto* f:{&g.trial,&g.open_trial})
                for(const auto& face:f->owner_frontier){
                    if(face.receipt.logical_partition){
                        if(face.known_connection)return false;
                        saw_logical=true;
                    }else if(face.receipt.owner=="left")saw_physical=true;
                }
            saw_mixed|=g.internal_drop.mixed&&!g.internal_drop.edges.empty();
            saw_mixed|=g.open_internal_drop.mixed&&!g.open_internal_drop.edges.empty();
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
        <<" logical="<<logical<<" logical_seen="<<saw_logical
        <<" physical="<<physical<<" physical_seen="<<saw_physical<<" mixed="<<saw_mixed<<"\n";
    if(!saw_prefix||(logical&&!saw_logical)||(physical&&(!saw_physical||!saw_mixed)))return false;
    if(mode==1)return downstream&&!g.retained.physical_sill;
    if(mode==2)return !downstream&&!g.retained.physical_sill&&result.certified();
    if(mode==3)return !downstream&&!g.retained.physical_sill&&cache.pending_unknown();
    if(!result.certified()||!internal||!birth||downstream||g.closed.radius!=12)return false;
    // Geometry gate: a certified physical mouth and minimum birth pose.
    // Real autonomous transfer/formation is a separate integration gate.
    return true;
}

static bool mixed_guard(){
    using Cell=sandbox::fluids::DomainCell;
    G20Flood closed;closed.levels={10,20};
    for(int x:{-1,0,1})for(int y:{0,1})closed.insert_cell({x,y,0});
    G20Flood trial=closed;trial.levels.push_back(50);trial.done=true;
    // Two new arms, sharing only the retained prefix. The right arm
    // has lower nodes and a rooted upper approach. The left owner must
    // not veto the independent candidate, but an owner on the RIGHT
    // must veto all of that arm, even an alternative parent path.
    for(int x:{-3,-2,2,3,4})for(int y:{0,1,2}){
        trial.insert_cell({x,y,0});
        const Cell p=y?Cell{x,y-1,0}:Cell{x+(x<0?1:-1),0,0};
        trial.set_parent({x,y,0},p);
    }
    const G20OwnerBoundary left{"left",7,1,{-1.5,.15,0},0,.2,.5,0,.5,true,true,false};
    trial.owner_frontier.push_back({{{-3,0,0},{-4,0,0}},left,true});
    G21InternalDropWork work;work.prepare(trial,closed,false);
    assert(work.mixed&&work.edges.empty()); // ordinary formation unchanged
    work.prepare(trial,closed,true);
    assert(work.mixed&&!work.guard_limited&&!work.edges.empty());
    for(const auto& e:work.edges)assert(e.second.x>1);
    assert(work.rejected_peer_branches>0);
    const G20OwnerBoundary right{"right",7,1,{1.875,.15,0},0,.2,.5,0,.5,true,true,false};
    trial.owner_frontier.push_back({{{4,0,0},{5,0,0}},right,true});
    work.prepare(trial,closed,true);
    assert(work.mixed&&!work.guard_limited&&work.edges.empty()&&work.rejected_peer_branches>0);
    assert(work.retention_ambiguous());
    // A veto never changes the installed bounds. A smaller cut is a
    // scheduling action, not a false physical sill or closed verdict.
    G20Geometry geometry;
    geometry.search.closed_cm=20;geometry.search.local_cm=20;
    geometry.search.target_cm=50;geometry.active_cm=50;
    assert(geometry.refine_ambiguous_retention());
    assert(geometry.search.target_cm==35&&geometry.search.retained_cm()==20&&geometry.search.open_cm<0);
    geometry.search.target_cm=21;
    assert(!geometry.refine_ambiguous_retention()&&geometry.retention_ambiguous);
    assert(geometry.search.retained_cm()==20&&geometry.search.open_cm<0);
    // UNKNOWN/stale physical contact still prevents anonymous relabeling.
    trial.owner_frontier.back().known_connection=false;
    trial.owner_frontier.back().receipt.usable=false;
    G21InternalDropWork pending;pending.prepare(trial,closed,true);
    assert(pending.edges.empty());
    // Logical-only boundaries never receive physical-flow authority,
    // and do not disqualify an otherwise independent lower pocket.
    trial.owner_frontier.clear();
    auto logical=left;logical.logical_partition=true;
    trial.owner_frontier.push_back({{{-3,0,0},{-4,0,0}},logical,false});
    work.prepare(trial,closed,true);
    assert(!work.mixed&&!work.edges.empty());
    std::cout<<"G21_R8_MIXED_DROP_BRANCH_GUARD_PASS\n";
    return true;
}
static void existing_column_lower_band(){
    G20Flood closed;closed.levels={10,20,30};
    closed.insert_cell({0,0,0});
    closed.insert_cell({0,1,0});closed.set_parent({0,1,0},{0,0,0});
    closed.insert_cell({0,2,0});closed.set_parent({0,2,0},{0,1,0});
    closed.insert_cell({1,2,0});closed.set_parent({1,2,0},{0,2,0});
    G20Flood trial=closed;trial.levels.push_back(50);trial.done=true;
    trial.insert_cell({1,3,0});trial.set_parent({1,3,0},{1,2,0});
    // Lower cell in the same XZ column as the retained upper passage.
    // Graph scaffold tests candidate selection only; the terrain cases
    // below independently test physical crest and body certification.
    trial.insert_cell({1,0,0});trial.set_parent({1,0,0},{1,3,0});
    G21InternalDropWork work;work.prepare(trial,closed,true);
    assert(work.newly_lower_existing_columns==1&&work.edges.size()==1);
    assert(g20_same_cell(work.edges.front().second,{1,0,0}));
    assert(!work.retention_ambiguous());
    std::cout<<"G21_R9_EXISTING_XZ_LOWER_BAND_PASS\n";
}
static void band_guard_terrain(){
    auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        const double walls=std::min({p.x+1.0,3.0-p.x,.60-std::abs(p.z)});
        const double main=std::min({p.x+.95,.20-p.x,p.y,.80-p.y});
        const double under=std::min({p.x+.1,p.y,.16-p.y});
        const double ridge=.22+.18*std::max(0.0,1.0-std::abs(p.x-.75)/.40);
        const double upper=std::min({p.x-.05,p.y-ridge,.70-p.y});
        return std::min(walls,std::max({main,under,upper}));
    };
    const G20OwnerQuery owners=[](Vec3 p,double low,double high,double spacing){
        std::vector<G20OwnerBoundary> out;
        if(p.x+spacing*.5>1.50&&high<=.16)
            out.push_back({"below",7,1,{p.x,p.y,p.z},low,high,.14,0,.16,true,true,false});
        return out;
    };
    RevisionCache cache(7);
    auto flood=[&](int cm){
        G20Flood f;f.anchor={0,0,0};f.bottom=0;f.extend(40);
        if(cm>40)f.extend(cm);
        for(int i=0;i<3000&&!f.done;++i){cache.next_frame(1800);f.advance(7,sdf,cache,280,&owners);}
        assert(f.done&&!cache.pending_unknown()&&!f.owner_frontier.empty());
        return f;
    };
    auto closed=flood(40),trial=flood(50);
    G21InternalDropWork work;work.prepare(trial,closed,true);
    std::cout<<"G21_R9_B2_BANDS nodes="<<trial.node_count()<<" contacts="<<trial.owner_frontier.size()
        <<" projected="<<work.peer_columns.size()<<" recovered="<<work.band_recovered
        <<" ready="<<work.peer_bands.ready<<" rejected="<<work.rejected_peer_branches<<"\n";
    assert(work.mixed&&work.peer_bands.ready&&work.band_recovered>0);
    assert(work.peer_columns.contains({3,0}));
    // A real SDF route to a lower endpoint above the separated peer;
    // not merely matching horizontal coordinates.
    bool proved=false;
    for(int i=0;i<3000&&work.pending();++i){
        cache.next_frame(1800);
        auto path=g20_exterior(trial,work.profile,7,sdf,cache,.395,true,&work.edges,&work.peer_columns,&work.peer_bands);
        if(path&&std::abs(path->proof.sill_m-.4)<.015&&!path->receiving_owner){
            proved=true;break;
        }
    }
    assert(proved);
    // All projected candidates revert to the old guard on uncertain contact.
    for(auto& face:trial.owner_frontier)face.receipt.usable=false;
    G21InternalDropWork uncertain;uncertain.prepare(trial,closed,true);
    assert(!uncertain.peer_bands.ready&&uncertain.band_recovered==0);
    assert(uncertain.retention_ambiguous());
    // Conservative graph adjacency must detect alternate routes beyond
    // the BFS parent tree. Inject a bridge only in this negative graph test.
    // All added cells must be outside the proved prefix: a bridge through
    // the common retained domain is intentionally NOT a peer suffix.
    for(auto& face:trial.owner_frontier)face.receipt.usable=true;
    for(int y=0;y<static_cast<int>(trial.levels.size());++y){
        assert(!closed.contains_cell({3,y,2}));
        trial.insert_cell({3,y,2});
    }
    assert(trial.contains_cell({3,3,1})&&trial.contains_cell({3,3,0}));
    assert(!closed.contains_cell({3,3,1})&&!closed.contains_cell({3,3,0}));
    G21PeerBandGuard blocked;blocked.prepare(trial,closed);
    assert(blocked.ready&&!blocked.independent({3,3,2}));
    assert(!blocked.independent({3,3,1})&&!blocked.independent({3,3,0}));
    std::cout<<"G21_R9_B2_VERTICAL_PEER_ISOLATION_PASS\n";
}
int main(){
    std::cout<<std::unitbuf;
    existing_column_lower_band();
    band_guard_terrain();
    for(int mode:{0,1,2,3})if(!run(mode))return 1;
    if(!run(0,true))return 1;
    std::cout<<"G21_R8_LOGICAL_FRONTIER_DROP_PASS\n";
    if(!mixed_guard()||!run(0,false,true))return 1;
    std::cout<<"G21_R8_PHYSICAL_FRONTIER_INDEPENDENT_DROP_PASS\n";
    std::cout<<"G21_R7_C_INTERNAL_DROP_GEOMETRY_PASS\n";
    return 0;
}
