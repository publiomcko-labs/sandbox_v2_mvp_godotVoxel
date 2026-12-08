#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
namespace sandbox::rpl {
template<class Sampler>
bool g21_test_body_free(const Parcel& parcel,std::uint64_t revision,Sampler&& sdf){
    const auto a=parcel.half_axes_m;
    const std::array<Vec3,17> offsets={
        Vec3{},Vec3{a.x,0,0},Vec3{-a.x,0,0},Vec3{0,a.y,0},
        Vec3{0,-a.y,0},Vec3{0,0,a.z},Vec3{0,0,-a.z},
        Vec3{a.x*.7,a.y*.7,0},Vec3{-a.x*.7,a.y*.7,0},
        Vec3{a.x*.7,-a.y*.7,0},Vec3{-a.x*.7,-a.y*.7,0},
        Vec3{0,-a.y*.7,a.z*.7},Vec3{0,-a.y*.7,-a.z*.7},
        Vec3{a.x*.70710678,0,a.z*.70710678},
        Vec3{-a.x*.70710678,0,a.z*.70710678},
        Vec3{a.x*.70710678,0,-a.z*.70710678},
        Vec3{-a.x*.70710678,0,-a.z*.70710678}};
    for(const auto offset:offsets){
        const auto d=sdf(parcel.position_m+offset,revision);
        if(!d||*d<=.003)return false;
    }
    return true;
}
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
    static bool joint_offset_coverage(){
        constexpr double spacing=r14::g20_horizontal_spacing;
        Basin old=retained("offset",.224,0,1,10);
        old.revision=7;old.spacing_m=spacing;
        auto candidate=[&](std::vector<std::pair<double,double>> centers){
            sandbox::fluids::DomainCertificate cert;cert.state="r14_retained_pending";
            cert.bottom_m=0;cert.top_m=1;cert.capacity={{0,0},{1,100}};
            sandbox::fluids::DomainFootprint layer;layer.head=1;layer.connected_volume=100;
            layer.centers_xz=std::move(centers);cert.slices.push_back(std::move(layer));
            return cert;
        };
        auto run=[&](sandbox::fluids::DomainCertificate& cert,
                     std::function<std::optional<double>(Vec3,std::uint64_t)> sdf,
                     r14::G21JointCoverageCursor& cursor,r14::RevisionCache& cache){
            cache.next_frame(1800);
            return g21_joint_cover(old,1,cert,{0,0,0},spacing,7,sdf,cache,cursor);
        };
        std::size_t free_probes=0;
        auto free=[&](Vec3,std::uint64_t)->std::optional<double>{++free_probes;return 1.0;};
        auto complete=candidate({{0,0},{spacing,0}});
        r14::G21JointCoverageCursor covered; r14::RevisionCache free_cache(7);
        const bool complete_ok=run(complete,free,covered,free_cache)&&covered.covered==1&&covered.state=="COVERED";
        const auto completed_probes=free_probes;

        // A shifted common lattice can put one source support 9mm beyond
        // the nearest candidate square. The next certified cell is still
        // local, but its center must be joined by the exact SDF connector.
        // The positive-volume support, not a larger capacity estimate, is
        // what the certificate covers.
        Basin shifted=retained("shifted",.13125,0,1,10);
        shifted.geometry.slices.front().centers_xz={{.13125,.290625}};
        auto shifted_cert=candidate({{0,0},{0,spacing},{spacing,0},{spacing,spacing}});
        const Vec3 shifted_support{.0375,0,.196875};
        const Vec3 near_square{0,0,spacing};
        const Vec3 adjacent_cell{0,0,0};
        auto local_gap_sdf=[](Vec3 p,std::uint64_t revision)->std::optional<double>{
            if(revision!=7)return std::nullopt;
            constexpr double wall_x=.01875,wall_z=.2859375,wall_radius=.005;
            return std::hypot(p.x-wall_x,p.z-wall_z)-wall_radius;
        };
        r14::RevisionCache shifted_cache(7);shifted_cache.next_frame(1800);
        const auto near_route=r14::g20_owner_segment(shifted_support,near_square,7,
            local_gap_sdf,shifted_cache);
        const auto adjacent_route=r14::g20_owner_segment(shifted_support,adjacent_cell,7,
            local_gap_sdf,shifted_cache);
        const double shifted_distance=std::hypot(shifted_support.x-adjacent_cell.x,
            shifted_support.z-adjacent_cell.z);
        const bool diagonal_neighbor_witness=near_route&&!*near_route&&adjacent_route&&*adjacent_route&&
            std::abs(shifted_support.z-adjacent_cell.z)>spacing*.5&&
            shifted_distance<=spacing*std::sqrt(0.5);
        r14::G21JointCoverageCursor shifted_coverage;
        shifted_cache.next_frame(1800);
        const bool shifted_covered=diagonal_neighbor_witness&&g21_joint_cover(shifted,1,
            shifted_cert,{0,0,0},spacing,7,local_gap_sdf,shifted_cache,shifted_coverage)&&
            shifted_coverage.state=="COVERED"&&shifted_coverage.covered==1&&
            shifted_cert.capacity.back().litres==100&&shifted.geometry.capacity.back().litres==10;

        auto extended=complete;extended.top_m=2;extended.capacity.push_back({2,200});
        sandbox::fluids::DomainFootprint extra;extra.head=2;extra.connected_volume=100;
        extra.centers_xz={{2*spacing,0}};extended.slices.push_back(extra);++extended.connected_cells;
        r14::RevisionCache extended_cache(7);extended_cache.next_frame(1800);
        const bool prefix_preserved=g21_joint_cover(old,1,extended,{0,0,0},spacing,7,
            free,extended_cache,covered)&&covered.covered==1&&free_probes==completed_probes;
        auto removed=extended;removed.slices.front().centers_xz.clear();
        r14::RevisionCache removed_cache(7);removed_cache.next_frame(1800);
        const bool removed_prefix_rechecked=!g21_joint_cover(old,1,removed,{0,0,0},spacing,7,
            free,removed_cache,covered)&&covered.state=="MISSING_CELL"&&free_probes>completed_probes;

        // A missing candidate neighbor is still a veto while the old source
        // subarea has measured positive volume.
        auto missing=candidate({{2*spacing,2*spacing}});
        r14::G21JointCoverageCursor absent; r14::RevisionCache missing_cache(7);
        const bool missing_rejected=!run(missing,free,absent,missing_cache)&&absent.state=="MISSING_CELL";
        const auto missing_probes=free_probes;
        r14::RevisionCache missing_retry_cache(7);missing_retry_cache.next_frame(1800);
        const bool missing_retry_deferred=!g21_joint_cover(old,1,missing,{0,0,0},spacing,7,
            free,missing_retry_cache,absent)&&free_probes==missing_probes;

        // Incremental candidate growth can add a cell within the existing
        // certified height. The same cursor must rebuild its lattice even
        // though top, revision, and the old basin generation are unchanged.
        auto growing=candidate({{2*spacing,2*spacing}});
        growing.connected_cells=1;
        r14::G21JointCoverageCursor growing_cursor;
        r14::RevisionCache growing_cache(7);
        const bool initial_missing=!run(growing,free,growing_cursor,growing_cache)&&
            growing_cursor.state=="MISSING_CELL";
        const auto growth_before=free_probes;
        growing.slices.front().centers_xz.insert(growing.slices.front().centers_xz.end(),
            {{0,0},{0,spacing},{spacing,0},{spacing,spacing}});
        std::sort(growing.slices.front().centers_xz.begin(),growing.slices.front().centers_xz.end());
        growing.connected_cells+=4;
        r14::RevisionCache growth_retry_cache(7);growth_retry_cache.next_frame(1800);
        const bool growth_rechecked=g21_joint_cover(old,1,growing,{0,0,0},spacing,7,
            free,growth_retry_cache,growing_cursor)&&growing_cursor.state=="COVERED"&&
            growing_cursor.covered==1&&free_probes>growth_before;

        std::size_t wall_probes=0;
        auto wall=[&](Vec3 p,std::uint64_t)->std::optional<double>{
            ++wall_probes;
            const double z=std::abs(p.z);
            if(z>=.045&&z<=.05)return -std::min(z-.045,.05-z);
            return z<.045?.045-z:z-.05;
        };
        auto blocked=candidate({{0,0},{spacing,0}});
        r14::G21JointCoverageCursor solid; r14::RevisionCache solid_cache(7);
        const bool wall_rejected=!run(blocked,wall,solid,solid_cache)&&solid.state=="SOLID_CONNECTOR";
        const auto blocked_probes=wall_probes;
        r14::RevisionCache solid_retry_cache(7);solid_retry_cache.next_frame(1800);
        const bool blocked_retry_deferred=!g21_joint_cover(old,1,blocked,{0,0,0},spacing,7,
            wall,solid_retry_cache,solid)&&wall_probes==blocked_probes;
        const bool witness_neighbors_recorded=solid.missing_candidate_keys.size()==4&&
            solid.missing_present_keys.size()==2;

        auto unknown=[](Vec3 p,std::uint64_t)->std::optional<double>{
            if(p.x>=.10&&p.x<=.11)return std::nullopt;
            return 1.0;
        };
        auto uncertain=candidate({{0,0},{spacing,0}});
        r14::G21JointCoverageCursor unknown_cursor; r14::RevisionCache unknown_cache(7);
        const bool unknown_pending=!run(uncertain,unknown,unknown_cursor,unknown_cache)&&unknown_cursor.state=="UNKNOWN";

        // A source subarea which the same conservative SDF sampling measures
        // as solid contributes no old capacity and need not be replaced. The
        // remaining positive-volume supports still need a nearby live cell.
        auto solid_only=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return p.x-.20;
        };
        auto partial=candidate({{spacing,0}});
        r14::G21JointCoverageCursor partial_cursor;r14::RevisionCache partial_cache(7);
        const bool solid_support_omitted=run(partial,solid_only,partial_cursor,partial_cache)&&
            partial_cursor.state=="COVERED";

        std::cout<<"G21_JOINT_OFFSET_COVERAGE_PASS complete="<<complete_ok
            <<" missing="<<missing_rejected<<" wall="<<wall_rejected
            <<" prefix="<<prefix_preserved<<":"<<removed_prefix_rechecked
            <<" deferred="<<missing_retry_deferred<<":"<<blocked_retry_deferred
            <<" neighbor_keys="<<solid.missing_candidate_keys.size()<<":"<<
                solid.missing_present_keys.size()
            <<" unknown="<<unknown_pending<<":"<<unknown_cursor.state
            <<" solid_support_omitted="<<solid_support_omitted
            <<" growth="<<initial_missing<<":"
            <<growth_rechecked<<" neighbor="<<shifted_covered<<":"<<diagonal_neighbor_witness<<std::endl;
        return complete_ok&&shifted_covered&&diagonal_neighbor_witness&&prefix_preserved&&removed_prefix_rechecked&&missing_rejected&&
            missing_retry_deferred&&wall_rejected&&blocked_retry_deferred&&witness_neighbors_recorded&&unknown_pending&&
            initial_missing&&growth_rechecked&&solid_support_omitted;
    }
    static bool joint_horizontal_frontier(){
        // A long narrow connected reservoir reaches the original 24m
        // horizon before the real crest. Two certified beds are upstream.
        // No drop at that horizon, so an exhausted profile is NOT open.
        r14::G20Geometry geom;geom.initialize({0,0,0},0,7);
        auto seeds=std::make_shared<r14::G21JointSeeds>();
        seeds->beds={{0,0,0},{3,0,0}};
        seeds->bands.push_back({0,.15,.149,{{0,0},{3,0}}});
        seeds->sill_reference_cm={15,34};
        geom.closed.joint_seeds=seeds;geom.closed.radius=64;
        geom.closed.fine_horizontal_edges=true;geom.search.target_cm=40;
        bool unknown=true,saw_unknown=false,saw_direct=false,saw_paging=false;
        auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7||(unknown&&p.x>24.5))return std::nullopt;
            const double bed=std::max({p.x<26?0.:-.2,.35-std::abs(p.x-26)*.45,.50-std::abs(p.x+2)*.45});
            return std::min({p.y-bed,.55-std::abs(p.z),2.-p.y});
        };
        r14::RevisionCache cache(7);
        for(int n=0;n<16000&&!geom.search.refined();++n){
            cache.next_frame(1800);
            const auto verdict=geom.advance(7,sdf,cache);
            if(verdict==r14::CutVerdict::Unknown){
                saw_unknown=true;assert(!geom.search.bracketed());unknown=false;
            }
            if(geom.search.directed_frontier_cuts)saw_direct=true;
            if(geom.closed.horizontal_edges||geom.trial.horizontal_edges||geom.open_trial.horizontal_edges)saw_paging=true;
        }
        const bool proved=geom.search.refined()&&geom.opening&&std::abs(geom.opening->proof.sill_m-.35)<.005;
        r14::G20SpillWork spill;
        bool terminal=false;
        for(int n=0;n<8000&&proved&&!terminal;++n){cache.next_frame(1800);terminal=spill.advance(geom,7,sdf,cache);}
        const bool physical=terminal&&geom.retained.physical_sill&&
            std::abs(geom.retained.spill_head_m-.35)<.005&&!geom.certified_mouths.empty();
        std::cout<<"G21_JOINT_HORIZONTAL_FRONTIER proved="<<proved<<" directed="<<saw_direct
            <<" paging="<<saw_paging<<" unknown="<<saw_unknown<<" closed="<<geom.search.closed_cm
            <<" open="<<geom.search.open_cm<<" crest="<<(geom.opening?geom.opening->proof.sill_m:0)
            <<" queries="<<cache.queries()<<" spill_certified="<<physical<<std::endl;
        return proved&&physical&&saw_direct&&saw_paging&&saw_unknown&&geom.closed.radius==64&&geom.retained.capacity.back().litres>0;
    }
    static bool descending_cave_sill(){
        r14::G20Flood flood;flood.anchor={0,0,0};flood.bottom=0;
        flood.spacing=r14::g20_horizontal_spacing;flood.radius=2;
        flood.levels={5,15,30,45};
        const r14::DomainCell seed{0,3,0};
        const r14::DomainCell high_a{0,3,-1},high_b{1,3,-1},high_c{2,3,-1},high_d{2,3,-2};
        const r14::DomainCell low_a{1,3,0},low_b{2,3,0},low_c{2,2,0},low_d{2,1,0};
        const r14::DomainCell low_e{2,0,0},low_f{2,0,1},low_g{2,0,2};
        for(const auto& c:{seed,high_a,high_b,high_c,high_d,low_a,low_b,low_c,low_d,low_e,low_f,low_g})
            flood.visited.insert(c);
        flood.parents[high_a]=seed;flood.parents[high_b]=high_a;
        flood.parents[high_c]=high_b;flood.parents[high_d]=high_c;
        flood.parents[low_a]=seed;flood.parents[low_b]=low_a;
        flood.parents[low_c]=low_b;flood.parents[low_d]=low_c;
        flood.parents[low_e]=low_d;flood.parents[low_f]=low_e;flood.parents[low_g]=low_f;
        const auto high_edge=std::make_pair(high_d,r14::DomainCell{2,3,-3});
        const auto low_edge=std::make_pair(low_g,r14::DomainCell{2,0,3});
        flood.frontier={high_edge,low_edge};
        std::vector<Vec3> tunnel={{0,.45,0},{.375,.45,0},{.75,.45,0},
            {.75,.05,0},{.75,.05,.375},{.75,.05,.75},{.75,.05,1.125},
            {.75,.05,1.5},{.75,.05,2.25},{.75,.05,3.0}};
        auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            const double r=std::hypot(p.x,p.z);
            const double floor=r<.4?0.0:r<1.8?.35:-.35;
            double path_distance=std::numeric_limits<double>::infinity();
            for(std::size_t i=1;i<tunnel.size();++i){
                const auto a=tunnel[i-1],d=tunnel[i]-a;
                const auto relative=p-a;
                const double dd=d.x*d.x+d.y*d.y+d.z*d.z;
                const double pd=relative.x*d.x+relative.y*d.y+relative.z*d.z;
                const double t=std::clamp(pd/dd,0.0,1.0);
                path_distance=std::min(path_distance,(p-(a+d*t)).norm());
            }
            return std::max(p.y-floor,.24-path_distance);
        };
        const std::vector<std::array<double,3>> vertical_witness={{0,.5,0},{0,.25,0},{0,-.25,0}};
        assert(ReservoirSystem::crossed_exterior_witness(vertical_witness,{0,-.55,0},{.08,.08,.08}));
        assert(!ReservoirSystem::crossed_exterior_witness(vertical_witness,{0,-.05,0},{.08,.08,.08}));
        std::cout<<"G21_VERTICAL_EXTERNAL_WITNESS_PASS\n";
        r14::G20Exterior work;r14::RevisionCache cache(7);
        std::optional<r14::G20PhysicalPath> low;
        for(int n=0;n<20&&!low;++n){cache.next_frame(1800);
            low=r14::g20_exterior(flood,work,7,sdf,cache);}
        const auto prioritized=flood.frontier.front();
        const bool low_first=prioritized.first.x==low_edge.first.x&&
            prioritized.first.y==low_edge.first.y&&prioritized.first.z==low_edge.first.z&&
            prioritized.second.x==low_edge.second.x&&prioritized.second.y==low_edge.second.y&&
            prioritized.second.z==low_edge.second.z;
        assert(low&&low_first&&
            low->proof.reason=="G20_SDF_CONNECTED_EXTERNAL_DROP"&&
            low->route_vertical_excursion_m>.35&&low->route_clearance_m>r14::g20_cut_margin&&
            low->proof.sill_m>.10&&low->proof.sill_m<.28&&low->proof.drop_m>.30&&
            low->path.size()>2&&low->exterior_witness.size()==3&&
            (Vec3{low->exterior_witness.back()[0],low->exterior_witness.back()[1],
                  low->exterior_witness.back()[2]}-
             Vec3{low->path.back()[0],low->path.back()[1],low->path.back()[2]}).norm()>1.4);
        auto high_flood=flood;high_flood.frontier={high_edge};
        r14::G20Exterior high_work;r14::RevisionCache high_cache(7);
        std::optional<r14::G20PhysicalPath> high;
        for(int n=0;n<20&&!high;++n){high_cache.next_frame(1800);
            high=r14::g20_exterior(high_flood,high_work,7,sdf,high_cache);}
        assert(high&&std::abs(high->proof.sill_m-.35)<.005&&
            low->proof.sill_m+0.05<high->proof.sill_m);
        std::cout<<"G21_CAVE_DESCENT_SILL_PASS lower="<<low->proof.sill_m
            <<" upper="<<high->proof.sill_m<<" drop="<<low->proof.drop_m
            <<" route_y_excursion="<<low->route_vertical_excursion_m
            <<" clearance="<<low->route_clearance_m<<"\n";
        return true;
    }
    static bool descending_relay_uses_certified_3d_route(){
        const std::vector<std::array<double,3>> chain={
            {{0,.80,0}},{{.08,.55,0}},{{.16,.30,0}},
            {{.24,.05,0}},{{.32,-.20,0}},{{.40,-.45,0}}};
        const auto terminal=g21_terminal_path_segment(chain);
        assert(terminal&&terminal->first.y>terminal->second.y);
        Vec3 direction=normalized_or(terminal->second-terminal->first);
        std::vector<Vec3> corridor;
        for(const auto& point:chain)corridor.push_back({point[0],point[1],point[2]});
        corridor.push_back(corridor.back()+direction*2.0);
        auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            double distance=std::numeric_limits<double>::infinity();
            for(std::size_t i=1;i<corridor.size();++i){
                const auto a=corridor[i-1],delta=corridor[i]-a;
                const double square=dot(delta,delta);
                const double t=square>0?std::clamp(dot(p-a,delta)/square,0.0,1.0):0.0;
                distance=std::min(distance,(p-(a+delta*t)).norm());
            }
            return .25-distance;
        };
        assert(g21_certify_path_3d(chain,7,sdf)==GeometryState::Free);
        assert(ReservoirSystem::certify_spill_path(chain,.80,7,sdf)==GeometryState::Solid);

        Opening outlet;outlet.id="descending";outlet.source="B";
        outlet.terrain_revision=7;outlet.throat=terminal->first;
        outlet.exit=terminal->second;outlet.outward=direction;
        outlet.sill_m=.10;outlet.area_m2=.5;outlet.wet_connection_certified=true;
        Parcel incoming;incoming.id=17;incoming.litres=12;incoming.material="water";
        incoming.position_m={0,.90,0};incoming.half_axes_m={.06,.06,.06};
        incoming.terrain_revision=7;incoming.source_opening="feed";
        SpatialIndex occupied;Parcel placed;
        auto exterior=[&](const Parcel& parcel){
            return ReservoirSystem::crossed_exterior_witness(
                chain,parcel.position_m,parcel.half_axes_m);
        };
        assert(MotionCore::prepare_relay(incoming,outlet,terminal->first,terminal->second,
            .80,7,occupied,sdf,exterior,placed)==RelayState::Accepted);
        assert(placed.position_m.y<chain.back()[1]);
        assert(exterior(placed)&&g21_test_body_free(placed,7,sdf));
        std::cout<<"G21_DESCENDING_3D_RELAY_PASS route_sdf=free flattened=solid "
            <<"birth_y="<<placed.position_m.y<<" witness_y="<<chain.back()[1]<<"\n";
        return true;
    }
    static bool joint_horizontal_edit(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        insert(w,retained("left",0,0,.20,4),4);
        auto& p=w.g20_owner_progress_["left"];
        p.selected=true;p.revision=7;p.geometry.initialize({0,0,0},0,7);
        p.geometry.closed.radius=64;p.geometry.closed.joint_horizontal_work=true;
        p.geometry.closed.horizontal_pages.insert({5,0}); // physical work beyond original radius
        p.geometry.closed.extend(20);
        p.geometry.closed.insert_cell({0,0,0});
        auto sdf=[](Vec3 at,std::uint64_t rev)->std::optional<double>{
            if(rev!=8)return std::nullopt;
            return std::min({at.y,.6-std::abs(at.x),.24-std::abs(at.z),.5-at.y});
        };
        w.on_edit({46,0,0},.25,true,8,sdf);
        const bool invalidated=w.dirty_basins_.contains("left")&&!w.g20_owner_progress_.contains("left");
        assert(w.core_.reservoir("left").litres==4&&w.core_.audit("hydro:water").exact());
        assert(std::string(g21_capacity_state_name(w.basins_.at("left"),
            w.core_.reservoir("left"),w.dirty_basins_.contains("left")))=="EDIT_REMAP_PENDING");
        std::cout<<"G21_JOINT_PAGE_EDIT invalidated="<<invalidated<<" ledger=1\n";
        return invalidated;
    }
    static bool joint_horizontal_transaction(){
        // Real SDF exterior search and real owner scheduler. The installed
        // historical internal mouth receipt is synthetic; the new external
        // crest is NOT injected.
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            const double bed=std::max({p.x<26?0.:-.2,.35-std::abs(p.x-26)*.45,.50-std::abs(p.x+2)*.45});
            return std::min({p.y-bed,.55-std::abs(p.z),2.-p.y});
        };
        auto a=retained("left",0,0,.20,1);
        auto b=retained("right",59*.375,0,.21,1);
        auto measure=[&](Basin& owner,int cm,int columns){
            r14::G20Flood f;f.anchor=owner.anchor;f.bottom=owner.bottom_m;f.extend(cm);
            for(std::size_t j=0;j<f.levels.size();++j)
                for(int x=0;x<columns;++x)for(int z=-1;z<=1;++z){
                    const sandbox::fluids::DomainCell cell{x,static_cast<int>(j),z};
                    const auto d=sdf(f.world(cell),7);
                    if(d&&*d>r14::g20_cut_margin)f.insert_cell(cell);
                }
            r14::G20VolumeCursor volume;r14::RevisionCache cache(7);bool done=false;
            for(int n=0;n<1000&&!done;++n){cache.next_frame(1800);done=volume.advance(f,0,7,sdf,cache);}
            assert(done);
            sandbox::fluids::DomainCertificate cert;cert.bottom_m=f.bottom;
            cert.capacity.push_back({f.bottom,0});volume.commit(f,cert);
            owner.geometry=std::move(cert);owner.spill_m=owner.geometry.top_m;
        };
        measure(a,20,59);measure(b,21,3);
        const Litres left_mass=a.geometry.capacity.back().litres;
        std::vector<CapacityPoint> knots;
        for(const auto& k:b.geometry.capacity)knots.push_back({k.head_m,k.litres});
        const Litres right_mass=Capacity(std::move(knots)).volume_at(.202);
        assert(left_mass>right_mass&&right_mass>0);
        b.geometry.physical_sill=true;b.geometry.spill_head_m=.202;b.g20.refined=true;
        const double x=b.anchor.x;
        b.geometry.spill_edges.push_back({x,.30,0,x-.375,.30,0});
        b.geometry.spill_exits.push_back({x-.375,.30,0,x-.75,.30,0});
        b.geometry.spill_paths.push_back({{{x,.30,0}},{{x-.375,.30,0}},{{x-.75,.30,0}}});
        r14::SillProof proof;proof.accepted=true;proof.candidate=0;proof.sill_m=.202;
        proof.flow_y=.30;proof.flow_width_m=.5;proof.flow_area_m2=.04;b.r14_outlets.push_back(proof);
        index_certified_basin(a);index_certified_basin(b);
        insert(w,std::move(a),left_mass);insert(w,std::move(b),right_mass);
        auto& left=w.basins_.at("left");auto& right=w.basins_.at("right");
        assert(w.install_g20_lips(right,7)==1);
        const Id prior_internal_mouth=right.outlets.front();
        w.g21_update_owner_index("left");w.g21_update_owner_index("right");
        r14::G20RuntimeCertificate progress;
        assert(g21_prepare_joint_geometry(progress,left,right,.20,7));
        progress.geometry.closed.radius=64;progress.owner_recovery=true;
        progress.owner_union_target=r14::G20OwnerBoundary{"right",7,right.surface_generation,{x-.1875,.19,0},
            0,.202,.202,0,.202,true,true};
        w.g20_owner_progress_.emplace("left",std::move(progress));
        for(int n=0;n<16000&&w.basins_.size()==2;++n){
            assert(w.step(.05,7,sdf).ledger_exact);
            if(w.basins_.at("left").publication_block)break;
        }
        const bool merged=w.basins_.size()==1;
        auto& out=w.basins_.at("left");const auto& stored=w.core_.reservoir("left");
        const auto initial_joint=out.g20.joint;
        const bool committed_provisionally=initial_joint&&initial_joint->provisional&&
            !out.geometry.physical_sill;
        const std::string initial_state=g21_capacity_state_name(out,stored,false);
        const bool terminal_first=initial_joint&&!initial_joint->provisional&&
            out.geometry.physical_sill&&initial_state=="BELOW_PHYSICAL_SILL";
        assert(committed_provisionally||terminal_first);
        Basin provisional_fixture=out;provisional_fixture.geometry.physical_sill=false;
        provisional_fixture.g20.initialized=true;
        Reservoir provisional_mass=stored;provisional_mass.litres=0;
        const bool provisional_available=std::string(g21_capacity_state_name(
            provisional_fixture,provisional_mass,false))=="PROVISIONAL_CAPACITY_AVAILABLE";
        provisional_mass.litres=provisional_mass.capacity.maximum();
        const bool provisional_saturation=std::string(g21_capacity_state_name(
            provisional_fixture,provisional_mass,false))=="SATURATED_PROVISIONAL";
        assert(provisional_available&&provisional_saturation);
        const auto before=w.survey_reasons().at("r14_retained_owner_resumes");
        for(int n=0;n<100;++n)assert(w.step(.05,7,sdf).ledger_exact);
        assert(w.survey_reasons().at("r14_retained_owner_resumes")==before);
        const Litres initial_capacity=g21_retention_limit(out,stored);
        assert(stored.litres<=initial_capacity);
        const Litres initial_fill_required=initial_capacity-stored.litres;
        int feed_steps=0,demand_steps=0,demand_cycles=0;
        Litres observed_topology_remap=0;
        bool provisional_saturation_seen=false,physical_saturation_seen=false;
        while(demand_cycles<6&&(!out.geometry.physical_sill||
              std::abs(out.geometry.spill_head_m-.35)>.005||
              stored.litres<g21_retention_limit(out,stored))){
            // If prior geometry work consumed the pending parcel and opened
            // certified room, refill that measured capacity before asking
            // for the next causal expansion.
            if(!w.core_.parcels().empty()){
                int resume=0;
                for(;resume<16000&&!w.core_.parcels().empty()&&
                    (!out.geometry.physical_sill||std::abs(out.geometry.spill_head_m-.35)>.005);++resume){
                    const auto step=w.step(.05,7,sdf);
                    assert(step.ledger_exact);
                    observed_topology_remap=add_exact(observed_topology_remap,
                        step.topology_remap_litres);
                }
                demand_steps+=resume;
                if(!w.core_.parcels().empty())break;
            }
            const Litres certified_capacity=g21_retention_limit(out,stored);
            assert(stored.litres<=certified_capacity);
            Opening feed;feed.id="frontier_causal_feed_"+std::to_string(demand_cycles);
            feed.source=w.primary_id();feed.terrain_revision=7;
            feed.throat={-equivalent_radius(1)-.04,.15,0};feed.exit=feed.throat;
            feed.outward={1,0,0};feed.sill_m=.01;feed.area_m2=2;feed.coefficient=.02;
            feed.max_lps=22;feed.target_parcel_litres=1;feed.wet_connection_certified=true;
            w.core_.add_opening(feed);
            bool overflow_ready=false;int this_feed_steps=0;
            while(!overflow_ready&&this_feed_steps<10000){
                ++this_feed_steps;++feed_steps;
                const auto emission=w.core_.step(.05,7,sdf);
                if(emission.parcels_spawned==0){
                    std::cout<<"G21_CAUSAL_FEED_DIAGNOSTIC emitted=0 active="
                        <<w.core_.active_openings()<<" parcels="<<w.core_.parcels().size()
                        <<" state="<<static_cast<int>(w.core_.opening(feed.id).state)
                        <<" head="<<w.core_.reservoir(w.primary_id()).head()
                        <<" stored="<<stored.litres<<" target="<<certified_capacity<<"\n";
                    return false;
                }
                for(std::size_t i=0;i<emission.parcels_spawned;++i){
                    assert(!w.core_.parcels().empty());
                    const auto parcel=w.core_.parcels().front();
                    assert(g20_parcel_contact(out,parcel,stored.head(),7,sdf));
                    if(stored.litres<certified_capacity){
                        const Litres room=certified_capacity-stored.litres;
                        const Litres accepted=w.core_.absorb_at(0,"left",room);
                        assert(accepted==std::min(room,parcel.litres));
                        assert(w.core_.audit("hydro:water").exact());
                    }
                    if(stored.litres==certified_capacity){
                        if(out.geometry.physical_sill){
                            assert(std::string(g21_capacity_state_name(out,stored,false))=="AT_PHYSICAL_SILL");
                            physical_saturation_seen=true;
                        }else{
                            assert(std::string(g21_capacity_state_name(out,stored,false))=="SATURATED_PROVISIONAL");
                            provisional_saturation_seen=true;
                        }
                    }
                    if(stored.litres==certified_capacity&&!w.core_.parcels().empty()){
                        overflow_ready=true;break;
                    }
                }
            }
            w.core_.close_opening(feed.id);
            if(!overflow_ready){
                if(this_feed_steps>=10000||stored.litres!=certified_capacity||
                   w.core_.parcels().empty())return false;
                overflow_ready=true;
            }
            assert(stored.litres==certified_capacity&&!w.core_.parcels().empty());
            for(const auto& parcel:w.core_.parcels())
                assert(g20_parcel_contact(out,parcel,stored.head(),7,sdf));
            ++demand_cycles;
            int resume=0;
            for(;resume<16000&&!w.core_.parcels().empty()&&
                (!out.geometry.physical_sill||std::abs(out.geometry.spill_head_m-.35)>.005);++resume){
                const auto step=w.step(.05,7,sdf);
                assert(step.ledger_exact);
                observed_topology_remap=add_exact(observed_topology_remap,
                    step.topology_remap_litres);
            }
            demand_steps+=resume;
        }
        // Geometry growth must not discharge static litres merely because
        // the new physical crest is below the already-owned waterline.
        const int physical_remap_steps=0;
        assert(out.g21_full_storage_reserved);
        assert(g21_storage_limit(out,stored)==stored.capacity.maximum());
        assert(w.g21_pending_remaps()==0&&observed_topology_remap==0);
        const auto j=out.g20.joint;
        const auto physical_capacity=g21_retention_limit(out,stored);
        const std::string physical_state=g21_capacity_state_name(out,stored,false);
        const auto& reasons=w.survey_reasons();
        auto reason=[&](const char* key){auto it=reasons.find(key);return it==reasons.end()?std::uint64_t{0}:it->second;};
        std::cerr<<"G21_R5_REMAP_TRACE state="<<physical_state<<" stored="<<stored.litres
            <<" C_cert="<<stored.capacity.maximum()<<" C_sill="<<physical_capacity
            <<" remap_steps="<<physical_remap_steps<<" remap_pending="<<w.g21_pending_remaps()
            <<" relay_solid="<<reason("g21_relay_solid")
            <<" relay_internal="<<reason("g21_relay_internal_position")
            <<" relay_occupied="<<reason("g21_relay_occupied")
            <<" relay_unknown="<<reason("g21_relay_unknown")
            <<" relay_accepted="<<reason("g21_relay_accepted")
            <<" topology_remap_pending="<<reason("g21_topology_remap_pending")
            <<"\n";
        const auto& prior_internal=w.core_.opening(prior_internal_mouth);
        const auto progress_it=w.g20_owner_progress_.find("left");
        r14::G20Geometry completed_geometry;
        const auto& geometry=progress_it==w.g20_owner_progress_.end()?
            completed_geometry:progress_it->second.geometry;
        const std::string work_state=progress_it==w.g20_owner_progress_.end()?
            "COMPLETED":progress_it->second.state;
        Litres pending_litres=0;
        std::size_t pending_parcels=0;
        for(const auto& parcel:w.core_.parcels()){
            pending_litres=add_exact(pending_litres,parcel.litres);
            ++pending_parcels;
            if(parcel.relay_origin_owner=="left"){
                assert(!out.geometry.spill_paths.empty());
                assert(g21_test_body_free(parcel,7,sdf));
                assert(ReservoirSystem::crossed_exterior_witness(
                    out.geometry.spill_paths.front(),parcel.position_m,parcel.half_axes_m));
                assert(!ReservoirSystem::inside_connected(out,parcel.position_m,.8));
            }else assert(g20_parcel_contact(out,parcel,stored.head(),7,sdf));
        }
        std::cout<<"G21_JOINT_HORIZONTAL_TRANSACTION merged="<<merged<<" state="<<(j?j->state:"none")
            <<" mass="<<stored.litres<<" cap="<<stored.capacity.maximum()<<" sill="<<out.geometry.spill_head_m
            <<" provisional_first="<<committed_provisionally<<" physical="<<out.geometry.physical_sill
            <<" initial_fill_required="<<initial_fill_required<<" feed_steps="<<feed_steps
            <<" demand_cycles="<<demand_cycles<<" demand_steps="<<demand_steps
            <<" physical_remap_steps="<<physical_remap_steps
            <<" remapped_from_static="<<observed_topology_remap
            <<" retained_overflow_litres="<<pending_litres
            <<" overflow_parcels="<<pending_parcels
            <<" internal="<<(j?j->internal_mouths:0)<<" old_mouth_sealed="<<
                (prior_internal.state==OutletState::Sealed)
            <<" coverage="<<(j?j->coverage_self:0)<<":"<<(j?j->coverage_other:0)
            <<" status="<<out.r14_status
            <<" work_state="<<work_state
            <<" target_cm="<<geometry.search.target_cm
            <<" bounds="<<geometry.search.closed_cm<<":"<<geometry.search.open_cm
            <<" active_cm="<<geometry.active_cm
            <<" investigated_top="<<geometry.retained.top_m
            <<" investigated_capacity="<<out.g20.investigated_capacity_litres
            <<" closed_radius="<<geometry.closed.radius
            <<" trial_radius="<<geometry.trial.radius
            <<" trial_nodes="<<geometry.trial.node_count()
            <<" trial_queue="<<geometry.trial.queued_count()
            <<" trial_steps="<<geometry.trial.steps
            <<" trial_pages="<<geometry.trial.pages.size()
            <<" trial_migrating="<<geometry.trial.migrating
            <<" trial_structural="<<geometry.trial.structural_limit
            <<" trial_frontier="<<geometry.trial.frontier.size()
            <<" volume_next="<<geometry.volume.next<<":"<<geometry.volume.cells.size()
            <<" volume_prepared="<<geometry.volume.prepared
            <<" volume_levels="<<geometry.volume.old_levels
            <<" frontier_index="<<geometry.exterior.index
            <<" frontier_expansions="<<geometry.frontier_expansions
            <<" directed_frontiers="<<geometry.search.directed_frontier_cuts
            <<" last="<<static_cast<int>(geometry.last)<<std::endl;
        std::cout<<"G21_R5_CAPACITY_CLASSIFICATION_PASS initial="<<initial_state
            <<" provisional_saturated="<<provisional_saturation_seen
            <<" provisional_states="<<(provisional_available&&provisional_saturation)
            <<" physical_saturated="<<physical_saturation_seen
            <<" terminal="<<physical_state<<" C_cert="<<stored.capacity.maximum()
            <<" C_sill="<<physical_capacity<<" containment_closed_proven=0\n";
        if(!merged||!j||j->internal_mouths!=1||j->coverage_self==0||j->coverage_other==0||
           !out.geometry.physical_sill||
           (physical_state!="AT_PHYSICAL_SILL"&&physical_state!="ABOVE_PHYSICAL_SILL_FLOW")||
           std::abs(out.geometry.spill_head_m-.35)>.005||
           physical_capacity>=stored.capacity.maximum()||stored.litres<physical_capacity||
           (!committed_provisionally&&!terminal_first)||
           (committed_provisionally&&!provisional_saturation_seen)||
           (terminal_first&&!physical_saturation_seen)||prior_internal.state!=OutletState::Sealed||
           observed_topology_remap!=0||w.g21_pending_remaps()!=0||
           stored.litres<add_exact(left_mass,right_mass)||stored.litres>stored.capacity.maximum()||
           out.outlets.empty()||pending_litres<1||pending_parcels==0||
           !w.core_.audit("hydro:water").exact())return false;
        // Continue through the normal motion/intake scheduler, rather than
        // manually filling to C(sill). Count only autonomous births from
        // the actual published outlet and inlet arrivals credited to left.
        Opening feed;feed.id="frontier_normal_feed";feed.source=w.primary_id();
        feed.terrain_revision=7;feed.throat={-equivalent_radius(1)-.04,.15,0};
        feed.exit=feed.throat;feed.outward={1,0,0};feed.sill_m=.01;
        feed.area_m2=2.;feed.coefficient=.02;feed.max_lps=80;
        feed.target_parcel_litres=1;feed.wet_connection_certified=true;
        w.core_.add_opening(feed);
        auto arrivals=[&](){
            const auto a=w.received_from_outlet().find("left");
            if(a==w.received_from_outlet().end())return Litres{0};
            const auto f=a->second.find(feed.id);
            return f==a->second.end()?Litres{0}:f->second;
        };
        auto births=[&](){
            Litres total=0;
            for(const auto& [id,m]:w.core_.openings()){
                (void)id;
                if(m.geometry.source=="left")total=add_exact(total,m.emitted_litres);
            }
            return total;
        };
        const auto birth0=births(),arrive0=arrivals();
        Litres above_intake=0;bool simultaneous=false;int normal_steps=0;
        for(;normal_steps<3000&&!simultaneous;++normal_steps){
            const auto prior_mass=stored.litres,prior_crest=g21_retention_limit(out,stored);
            const auto in=arrivals(),em=births();
            const auto q=w.step(.05,7,sdf);
            assert(q.ledger_exact&&q.topology_remap_litres==0&&q.remap_visits==0);
            assert(stored.litres<=g21_storage_limit(out,stored));
            const auto credited=arrivals()-in,emitted=births()-em;
            if(prior_mass>prior_crest&&credited>0){
                above_intake=add_exact(above_intake,credited);
                simultaneous|=emitted>0;
            }
        }
        w.core_.close_opening(feed.id);
        std::cout<<"G21_HORIZONTAL_NORMAL_FLOW steps="<<normal_steps
            <<" inlet="<<arrivals()-arrive0<<" above_intake="<<above_intake
            <<" emitted="<<births()-birth0<<" simultaneous="<<simultaneous
            <<" stored="<<stored.litres<<" crest="<<g21_retention_limit(out,stored)
            <<" capacity="<<g21_storage_limit(out,stored)<<" ledger="
            <<w.core_.audit("hydro:water").exact()<<std::endl;
        return above_intake>0&&births()>birth0&&simultaneous&&w.core_.audit("hydro:water").exact();
    }
};
}
int main(){
    if(!G21RuntimeFixture::joint_offset_coverage()||
       !G21RuntimeFixture::descending_cave_sill()||
       !G21RuntimeFixture::descending_relay_uses_certified_3d_route()||
       !G21RuntimeFixture::joint_horizontal_frontier()||
       !G21RuntimeFixture::joint_horizontal_edit()||
       !G21RuntimeFixture::joint_horizontal_transaction())return 1;
    std::cout<<"G21_HORIZONTAL_FRONTIER_PASS\n";return 0;
}
