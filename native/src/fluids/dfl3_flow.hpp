#pragma once
// DFL3 bounded, event-driven editor/terrain interface.
// Geometry comes exclusively from a revision-aware VoxelTool read adapter.
// This module is pure C++20; Godot nodes are never accessed here.
#include "transport_core.hpp"
#include "static_adapter.hpp"
#include "dfl4_domain.hpp"
#include "dfl4_edit_preview.hpp"
#include "dfl4_partition.hpp"
#include "dfl4_spill.hpp"
#include "dfl4r_gravity.hpp"
#include "dfl4r_annex.hpp"
#include "dfl4r_surface.hpp"
#include <optional>
#include <numbers>
#include <map>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <chrono>
#include <deque>
#include <array>
#include <utility>
#include <set>
#include <queue>
#include <tuple>

namespace sandbox::fluids {
struct WorldPoint {
    double x=0, y=0, z=0;
};
inline WorldPoint operator+(WorldPoint a,WorldPoint b) {
    return {a.x+b.x,a.y+b.y,a.z+b.z};
}
inline WorldPoint operator-(WorldPoint a,WorldPoint b) {
    return {a.x-b.x,a.y-b.y,a.z-b.z};
}
inline WorldPoint operator*(WorldPoint a,double v) {
    return {a.x*v,a.y*v,a.z*v};
}
inline double length(WorldPoint a) {return std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z);}
struct SdfAuthority {
    virtual ~SdfAuthority()=default;
    // false means UNKNOWN, not air. Caller owns VoxelTool's main-thread API.
    virtual bool sample(WorldPoint point,std::uint64_t revision,double& sdf)=0;
};
struct BreachPlan {
    Id lake_id;
    WorldPoint center,mouth,inside,direction;
    std::uint64_t terrain_revision=0;
    std::vector<WorldPoint> certified_path;
};
struct PartitionDelta {
    Id original_owner;
    PartitionComponent retained;
    std::vector<std::pair<Id,PartitionComponent>> children;
};
struct Preflight {
    bool touches_water=false, allowed=false, creates_link=false, candidate=false;
    bool carving=false;
    std::string reason="edit permitted";
    BreachPlan breach;
    WorldPoint edit;
    double radius=1.5;
    bool has_topology_patch=false;
    TopologyPatch topology_patch;
    std::optional<PartitionDelta> partition_delta;
};
struct Route {
    Id id,source,placeholder;
    bool is_spill=false;
    bool autonomous=false;
    bool reach_relay=false; // bounded physical transit stage, not a pond
    std::vector<WorldPoint> points;
    std::vector<WorldPoint> visual_points;
    WorldPoint direction;
    std::uint64_t revision=0;
    std::size_t discovery_probes=0;
    bool certified=false,unavailable=false,portal_dirty=false;
    bool sealed_reopen_requested=false;
    bool capacity_dirty=false;
    bool capacity_shrink_pending=false;
    std::uint64_t capacity_survey_revision=0;
    std::uint64_t blocked_revision=0;
    double blocked_head=std::numeric_limits<double>::quiet_NaN();
    Litres blocked_tip_litres=-1;
    std::string certificate_state="not_evaluated";
    double certificate_probe_sdf=0;
    double certificate_bottom_m=0;
    WorldPoint certificate_position;
    WorldPoint receiver;
    WorldPoint last_edit;
    std::uint64_t last_edit_tick=0;
    WorldPoint lake_center;
    std::vector<double> half_widths;
    // Immutable geometric slices, derived from revisioned authoritative SDF.
    // No cells tick, transport parcels, or own water.
    std::vector<DomainFootprint> domain_slices;
    std::vector<WorldPoint> domain_surface_triangles;
    // Local lake shore patch reconciles the inherited procedural mask
    // with the current revisioned SDF at the actual lake head. It carries
    // no litres and is never a second terrain streamer.
    std::vector<WorldPoint> lake_fringe_triangles;
    std::uint64_t lake_fringe_revision=0;
    double lake_fringe_head=1.0e9;
    bool lake_fringe_unknown=false;
    std::size_t lake_fringe_probes=0;
    double domain_spacing_m=0.75;
    double domain_surface_head=1.0e9;
    std::uint64_t domain_surface_revision=0;
    std::uint64_t domain_revision=0;
    double spill_head_m=0;
    std::vector<std::array<WorldPoint,2>> spill_edges;
    double receiver_radius_m=0;
};
// An excavation can open a bottom-height corridor without producing a
// newly closed C(h) survey. In that case ONLY the previously certified,
// smaller capacity remains valid until a later contiguous re-survey.
// A separate six-neighbour SDF proof may safely create a causal link
// between the two existing finite owners; this never owns new cells.
inline bool eligible_existing_spill_owner(const Route& route) {
    if(!route.certified || route.is_spill || route.unavailable ||
       route.domain_slices.empty())return false;
    if(!route.capacity_dirty)return true;
    return !route.capacity_shrink_pending &&
           route.certificate_state=="domain_unbounded_at_floor" &&
           route.domain_revision>0;
}
struct Frame {
    std::uint64_t completed_ticks=0,backlog_ticks=0;
    std::size_t active_links=0;
    Litres admitted=0,delivered=0,in_flight=0;
    std::size_t probes=0;
    std::size_t aperture_probes=0;
    std::size_t activation_count=0;
    double solver_ms=0;
    double discovery_total_ms=0;
};
struct OneSegment : GeometryProvider {
    SegmentGeometry segment;
    explicit OneSegment(SegmentGeometry p):segment(p){}
    std::vector<SegmentGeometry> describe(const Id&) const override {return {segment};}
};
class FlowRuntime {
    StaticRecipe recipe_;
    Core core_{8};
    std::map<Id,Route> routes_;
    Id discovery_cursor_; // round-robin fairness; independent of map order
    // IDs of physically opened, domain-level spills. An already opened
    // spill does not require any subsequent player edit to be reconsidered.
    std::set<Id> autonomous_spills_;
    // Only geometry caches, never independent liquid owners or cell ticks.
    std::map<Id,std::map<AnnexCell,Litres>> annex_cells_;
    struct AnnexCarve {
        WorldPoint center;
        Id source;
        double radius;
    };
    std::deque<AnnexCarve> annex_carves_;
    struct PendingAnnex {
        Id link_id,source;
        CapacityCurve capacity;
        std::map<AnnexCell,Litres> geometry;
    };
    std::optional<PendingAnnex> pending_annex_;
    std::size_t absorbed_annexes_=0;
    std::string annex_last_state_="not_surveyed";
    std::size_t annex_last_probes_=0;
    std::uint64_t annex_last_revision_=0;
    std::map<Id,std::vector<WorldPoint>> annex_surfaces_;
    struct AnnexMeshJob {
        std::vector<std::pair<int,int>> sites;
        std::size_t next=0;
        std::vector<WorldPoint> triangles;
        double head=0;
        std::uint64_t revision=0;
    };
    std::map<Id,AnnexMeshJob> annex_mesh_jobs_;
    std::map<Id,std::pair<std::uint64_t,double>> annex_mesh_stamps_;
    struct DetachedBasin {
        Id id,parent;
        PartitionComponent domain;
        std::vector<WorldPoint> surface;
        double last_surface_head=1.0e9;
        std::uint64_t surface_revision=0;
        double spacing=0.75;
    };
    std::map<Id,DetachedBasin> detached_;
    bool merge_dirty_=false;
    std::string merge_last_state_="not_requested";
    std::uint64_t merge_last_edit_tick_=0;
    // The only spill discovery trigger is a committed terrain edit.
    // The work occurs once after receivers have been re-certified.
    bool spill_dirty_=false;
    std::uint64_t spill_last_edit_tick_=0;
    WorldPoint spill_last_edit_;
    std::string spill_last_state_="not_scanned";
    std::size_t spill_last_probes_=0;
    std::uint64_t spill_last_revision_=0;
    struct Candidate {
        BreachPlan plan;
        bool queued=false;
        int last_failed_at=-1;
        double last_sdf=0;
        std::uint64_t checked_revision=0;
        std::size_t checks=0;
        std::uint64_t last_open_mask=0;
    };
    std::map<Id,Candidate> candidates_;
    std::deque<Id> candidate_queue_;
    std::size_t activations_=0;
    std::uint64_t accumulated_ns_=0;
    std::uint64_t current_revision_=0;
    std::uint64_t tick_counter_=0;
    std::uint64_t total_admitted_=0;
    std::uint64_t total_delivered_=0;
    bool domain_survey_mode_=false; // promote after DFL4-C integrated gate
public:
    explicit FlowRuntime(StaticRecipe recipe):recipe_(recipe) {
        ensure(recipe_.period>recipe_.radius*2+recipe_.rim*2 &&
               recipe_.head>recipe_.head-recipe_.depth &&
               recipe_.radius>recipe_.island_radius,"invalid static DFL3 source");
    }
    void add_material(const Material& material) {core_.register_material(material);}
    void set_domain_survey_mode(bool enabled) {domain_survey_mode_=enabled;}
    bool domain_survey_mode() const {return domain_survey_mode_;}
    const Core& core() const {return core_;}
    // A source gate controls all its outlets; callers may also select one
    // specific route ID without affecting independent outflows.
    bool set_gate(const Id& source_or_route,bool open) {
        bool changed=false;
        for(const auto& [key,route]:routes_) {
            (void)key;
            if(route.source==source_or_route || route.id==source_or_route) {
                core_.set_portal_open(route.id,open);
                changed=true;
            }
        }
        return changed;
    }
    const std::map<Id,Route>& routes() const {return routes_;}
    const auto& detached_basins() const {return detached_;}
    std::size_t detached_count() const {return detached_.size();}
    const std::string& merge_last_state() const {return merge_last_state_;}
    std::size_t outlet_count(const Id& source) const {
        std::size_t n=0;
        for(const auto& [key,route]:routes_) {
            (void)key;
            if(route.source==source)++n;
        }
        return n;
    }
    std::uint64_t terrain_revision() const {return current_revision_;}
    const std::string& spill_last_state() const {return spill_last_state_;}
    std::size_t spill_last_probes() const {return spill_last_probes_;}
    std::uint64_t spill_last_revision() const {return spill_last_revision_;}
    bool has_dynamic_water() const {
        return !routes_.empty()||!annex_cells_.empty()||!detached_.empty();
    }
    std::uint64_t total_admitted() const {return total_admitted_;}
    std::uint64_t total_delivered() const {return total_delivered_;}
    std::size_t pending_openings() const {return candidate_queue_.size();}
    std::size_t activation_count() const {return activations_;}
    std::size_t annex_count() const {return absorbed_annexes_;}
    const std::string& annex_last_state() const {
        return annex_last_state_;
    }
    std::size_t annex_last_probes() const {
        return annex_last_probes_;
    }
    std::uint64_t annex_last_revision() const {
        return annex_last_revision_;
    }
    const auto& annex_geometry() const {return annex_cells_;}
    const auto& annex_surfaces() const {return annex_surfaces_;}
    struct OpeningDiagnostic {
        int failed_at=-1;
        double sdf=0;
        std::uint64_t revision=0;
        std::size_t checks=0;
        std::uint64_t open_mask=0;
        WorldPoint mouth;
    };
    std::vector<OpeningDiagnostic> opening_diagnostics() const {
        std::vector<OpeningDiagnostic> rows;
        for(const auto& [id,c]:candidates_) {
            (void)id;
            if(c.checks)
                rows.push_back({c.last_failed_at,c.last_sdf,
                                c.checked_revision,c.checks,c.last_open_mask,c.plan.mouth});
        }
        return rows;
    }

    Preflight preflight(WorldPoint edit,double radius,bool add,
                        std::uint64_t revision,SdfAuthority& authority) const {
        Preflight out;
        // DFL4 two-phase admission: a failed topology preparation must be
        // rejected while terrain is still unchanged. Post-edit commits no
        // longer discover an overfilled finite owner after VoxelTools edited.
        const auto finish=[this](Preflight result)->Preflight {
            if(result.allowed && result.has_topology_patch) {
                try {
                    core_.validate_topology(result.topology_patch);
                } catch(const std::exception& e) {
                    result.allowed=false;
                    result.reason=std::string(
                        "DFL4_B: precommit hydraulic capacity/topology ")+
                        e.what();
                }
            }
            if(!result.allowed) {
                result.has_topology_patch=false;
                result.topology_patch=TopologyPatch{};
                result.partition_delta.reset();
            }
            return result;
        };
        out.edit=edit;
        out.radius=radius;
        out.carving=!add;
        ensure(radius>=0.5 && radius<=8 && std::isfinite(edit.x) &&
               std::isfinite(edit.y) && std::isfinite(edit.z),
               "invalid DFL3 brush");
        // Permission is independent of whether this particular stroke opens
        // a portal. Certification uses the *post-edit* VoxelTool SDF.
        // Removing solid alongside an owned route cannot destroy or move
        // any litres; adding solid across an occupied route cannot be
        // mapped safely until DFL4.
        for(const auto& [owner,route]:routes_) {
            (void)owner;
            if(add && !preview_link_sections(
                    route,edit,radius,revision,authority,out)) {
                out.touches_water=true;
                if(out.reason.empty())
                    out.reason="DFL4_B: uncertified occupied link cross-section";
                // A rejected command must never export half-prepared
                // transaction fields to callers/retry logic.
                out.has_topology_patch=false;
                out.topology_patch=TopologyPatch{};
                return finish(std::move(out));
            }
            if(route.is_spill)continue;
            // Protect the *measured* receiving pocket, not a 6m/7m
            // spherical exclusion that blocks unrelated inlet widening.
            // The affected survey horizon extends beyond the last
            // certified wet footprint; stale receiver_radius_m cannot
            // exclude new excavated branches from preflight.
            const double receiver_influence=domain_survey_mode_?
                std::max(route.receiver_radius_m,
                         11.0*route.domain_spacing_m):
                route.receiver_radius_m;
            // A finite receiver is a 3D volume, not a sphere about its
            // bottom inlet. Tall wet constructions can intersect the
            // certified volume while lying > radius+2m above that inlet.
            // The previous height-only inlet check silently skipped G4 and
            // fell through to DFL4_REQUIRED, even with finite SDF refuges.
            const auto& endpoint=core_.link(route.id);
            const auto& certified_owner=
                core_.reservoir(endpoint.portal.destination);
            const double domain_floor=std::min(
                route.certificate_bottom_m,
                certified_owner.capacity.points.front().head_m);
            const double domain_ceiling=std::max({
                certified_owner.capacity.points.back().head_m,
                certified_owner.head(),recipe_.head-0.08});
            if(route.certified && std::hypot(edit.x-route.receiver.x,
                    edit.z-route.receiver.z) <
                    radius+receiver_influence+0.30 &&
                    edit.y+radius>=domain_floor-0.30 &&
                    edit.y-radius<=domain_ceiling+0.30) {
                out.touches_water=true;
                if(add) {
                    // Filling occupied space needs a proved displacement,
                    // split and endpoint re-map, not a removed preflight.
                    preview_wet_construction(
                        route,edit,radius,revision,authority,out);
                    if(!out.allowed) {
                        out.has_topology_patch=false;
                        out.topology_patch=TopologyPatch{};
                    }
                    return finish(std::move(out));
                }
                // Removing solid cannot reduce existing geometric capacity
                // or displace a litre. Keep the exact owner and revise C(h)
                // from post-edit authoritative SDF on an event, never from a
                // guessed aperture/fixture. No external mass injection.
                out.allowed=true;
                out.reason="DFL4_B: safe wet-carve; capacity survey queued by terrain revision";
                return finish(std::move(out));
            }
        }
        const auto cx=StaticRecipe::cell(edit.x,recipe_.period)*recipe_.period+recipe_.center_x;
        const auto cz=StaticRecipe::cell(edit.z,recipe_.period)*recipe_.period+recipe_.center_z;
        const auto dx=edit.x-cx,dz=edit.z-cz,dist=std::hypot(dx,dz);
        if(edit.z<recipe_.coast_z+40) {
            out.touches_water=edit.z<recipe_.coast_z+radius &&
                std::abs(edit.y-recipe_.ocean_head)<radius+10;
            out.allowed=!out.touches_water;
            if(!out.allowed)out.reason="DFL5_REQUIRED: ocean/finite water exchange";
            return finish(std::move(out));
        }
        out.touches_water=(dist<=recipe_.radius+recipe_.rim+radius+2 &&
              dist+radius>=recipe_.island_radius &&
              std::abs(edit.y-recipe_.head)<radius+8);
        if(!out.touches_water) {out.allowed=true;return finish(std::move(out));}
        if(add) {
            out.reason="DFL4_REQUIRED: adding terrain near liquid requires conservative remap";
            return finish(std::move(out));
        }
        // Monotone removal cannot displace existing water; an excavation
        // inside the procedural rim can be a submerged connected annex.
        // Classify its SDF AFTER the terrain edit, without a fictional
        // radial route or premature volume credit.
        if(dist<recipe_.radius-2.0) {
            out.allowed=true;
            out.reason="DFL4R: monotone carve; classify connected air post-edit";
            out.candidate=false;
            return finish(std::move(out));
        }
        out.allowed=true;
        out.reason="shore edit accepted; flow waits for certified SDF opening";
        if(dist<=recipe_.radius+recipe_.rim+radius && dist>1e-3 &&
           outlet_count(recipe_.reservoir_id(edit.x,edit.z))<16) {
            out.candidate=true;
            out.breach.center={cx,recipe_.head,cz};
            out.breach.direction={dx/dist,0,dz/dist};
            out.breach.inside=out.breach.center+
                out.breach.direction*(recipe_.radius-2.0);
            out.breach.mouth=out.breach.center+
                out.breach.direction*(recipe_.radius+1.0);
            out.breach.inside.y=recipe_.head-0.25;
            out.breach.mouth.y=recipe_.head-0.35;
            out.breach.lake_id=recipe_.reservoir_id(edit.x,edit.z);
            out.breach.terrain_revision=revision;
        }
        return finish(std::move(out));
    }
    void on_edit(const Preflight& plan,std::uint64_t revision) {
        ensure(plan.allowed && revision>current_revision_,
               "stale/unaccepted DFL3 edit");
        if(plan.has_topology_patch) {
            auto patch=plan.topology_patch;
            patch.terrain_revision=revision;
            core_.apply_topology(patch);
        }
        if(plan.partition_delta) {
            const auto& split=*plan.partition_delta;
            for(auto& [key,route]:routes_) {
                (void)key;
                if(!route.certified ||
                   core_.link(route.id).portal.destination!=split.original_owner)
                    continue;
                route.domain_slices=split.retained.slices;
                route.domain_revision=revision;
                route.domain_surface_revision=0;
                route.capacity_dirty=false;
                route.capacity_shrink_pending=false;
                break;
            }
            for(const auto& [child_id,component]:split.children)
                detached_.emplace(child_id,DetachedBasin{
                    child_id,split.original_owner,component,{},
                    1.0e9,0,0.75});
        }
        if(plan.carving && !detached_.empty()) {
            merge_last_state_="queued_post_carve";
            merge_dirty_=true;
            merge_last_edit_tick_=tick_counter_;
        }
        current_revision_=revision;
        if(plan.carving && plan.touches_water && domain_survey_mode_) {
            // Source annexes are event work, not frame-wide source scans.
            // Bounded candidates are retried only when SDF is UNKNOWN.
            if(annex_carves_.size()<128) {
                const Id lake=recipe_.reservoir_id(plan.edit.x,plan.edit.z);
                annex_carves_.push_back({plan.edit,lake,plan.radius});
            }
            spill_dirty_=true;
            spill_last_edit_tick_=tick_counter_;
            spill_last_edit_=plan.edit;
        }
        for(auto& [id,route]:routes_) {
            (void)id;
            if(route.is_spill) {
                // Terrain construction is screened by preview_link_sections.
                // A carving event cannot destroy this certified corridor;
                // it may enable a NEW one, handled independently below.
                route.revision=revision;
                continue;
            }
            // Invalidate the full 11-step local SDF survey, not the
            // potentially stale footprint. Match preflight's brush radius.
            const double receiver_influence=domain_survey_mode_?
                std::max(route.receiver_radius_m,
                         11.0*route.domain_spacing_m):
                route.receiver_radius_m;
            // Apply the SAME 3-D certified receiver envelope used by
            // preflight. Previously a valid upper solid edit skipped G4
            // post-CSG recertification and left stale C(h) ownership.
            const auto& edge=core_.link(route.id);
            const auto& owner=core_.reservoir(edge.portal.destination);
            const double domain_floor=std::min(
                route.certificate_bottom_m,
                owner.capacity.points.front().head_m);
            const double domain_ceiling=std::max({
                owner.capacity.points.back().head_m,
                owner.head(),recipe_.head-0.08});
            if((plan.carving || plan.has_topology_patch) &&
               route.certified &&
               std::hypot(plan.edit.x-route.receiver.x,
                          plan.edit.z-route.receiver.z) <
                    plan.radius+receiver_influence+0.30 &&
               plan.edit.y+plan.radius>=domain_floor-0.30 &&
               plan.edit.y-plan.radius<=domain_ceiling+0.30) {
                route.capacity_dirty=true;
                route.capacity_shrink_pending=plan.has_topology_patch;
                route.capacity_survey_revision=0;
                route.revision=revision;
                route.last_edit_tick=tick_counter_;
                route.portal_dirty=true;
            }
            if(!route.certified) {
                route.revision=revision;
                route.blocked_revision=0;
                route.last_edit_tick=tick_counter_;
                // Terrain changes at a curved downstream tip may lie beyond
                // the lake-rim edit mask. Keep their position as a local
                // SDF search hint; the physical path still requires samples.
                if(plan.touches_water ||
                   (!route.points.empty() &&
                    length(route.points.back()-plan.edit)<9.0))
                    route.last_edit=plan.edit;
            }
            if(plan.carving &&core_.link(route.id).sealed_by_terrain)
                route.sealed_reopen_requested=true;
            if(plan.touches_water) {
                route.portal_dirty=true;
                route.last_edit=plan.edit; // also on already certified widening
            }
        }
        if(!plan.candidate)return;
        const auto& intent=plan.breach;
        if(mouth_claimed(intent))return;
        // The angular 1m bins track ordinary 1.5m player brushes. Each
        // accepted shoreline edit rechecks nearby and previously edited
        // candidates; nothing is polled without an event, except UNKNOWN.
        const double angle=std::atan2(intent.direction.z,intent.direction.x);
        const int central=static_cast<int>(std::llround(angle*recipe_.radius));
        for(const int offset:{0,-1,1}) {
            const int bin=central+offset;
            const Id key=intent.lake_id+"#"+std::to_string(bin);
            const double a=static_cast<double>(bin)/recipe_.radius;
            BreachPlan proposal=intent;
            proposal.direction={std::cos(a),0,std::sin(a)};
            proposal.inside=proposal.center+proposal.direction*(recipe_.radius-2);
            proposal.mouth=proposal.center+proposal.direction*(recipe_.radius+1);
            proposal.inside.y=recipe_.head-0.25;
            proposal.mouth.y=recipe_.head-0.35;
            if(!candidates_.contains(key) && candidates_.size()>=128)
                continue; // capped pending event memory, no global sweep
            candidates_[key].plan=proposal;
        }
        // Most recently edited radial direction is the first candidate.
        // Neighbour bins are fallbacks for irregular brush patterns and
        // cannot preempt a straight, certified path.
        const Id center_key=intent.lake_id+"#"+std::to_string(central);
        auto main=candidates_.find(center_key);
        if(main!=candidates_.end() && !main->second.queued) {
            main->second.queued=true;candidate_queue_.push_front(center_key);
        }
        for(auto& [key,candidate]:candidates_) {
            if(candidate.plan.lake_id==intent.lake_id && !candidate.queued) {
                candidate.queued=true;candidate_queue_.push_back(key);
            }
        }
    }
    Frame step(std::uint64_t elapsed_ns,std::size_t discovery_budget,
               SdfAuthority& authority,std::uint64_t revision) {
        ensure(revision>=current_revision_,"DFL3 terrain revision rollback");
        current_revision_=revision;
        if(elapsed_ns>std::numeric_limits<std::uint64_t>::max()-accumulated_ns_)
            throw std::overflow_error("DFL3 scheduler time debt overflow");
        accumulated_ns_+=elapsed_ns;
        Frame report;
        // One bounded post-edit SDF aperture certification per frame.
        // Never debit a lake while the solid barrier is still intact.
        if(discovery_budget && !candidate_queue_.empty()) {
            const Id key=candidate_queue_.front();candidate_queue_.pop_front();
            auto it=candidates_.find(key);
            if(it!=candidates_.end()) {
                it->second.queued=false;
                if(!mouth_claimed(it->second.plan) &&
                   outlet_count(it->second.plan.lake_id)<16) {
                    bool unknown=false;
                    std::size_t probes=0;
                    int bad=-1;double value=0;
                    std::vector<WorldPoint> verified_path;
                    std::uint64_t sampled_mask=0;
                    const bool open=opening_ready(it->second.plan,authority,revision,
                        probes,unknown,bad,value,sampled_mask,verified_path);
                    it->second.last_open_mask=sampled_mask;
                    if(open)it->second.plan.certified_path=std::move(verified_path);
                    it->second.last_failed_at=bad;
                    it->second.last_sdf=value;
                    it->second.checked_revision=revision;
                    ++it->second.checks;
                    report.aperture_probes+=probes;
                    if(open && create_route(it->second.plan,revision)) {
                        ++activations_;
                        ++report.activation_count;
                    }else if(unknown && !it->second.queued) {
                        it->second.queued=true;
                        candidate_queue_.push_back(key);
                    }
                }
            }
        }
        // Begin transferring in the very next 20Hz tick, without waiting
        // for discovery to identify a recipient or full route.
        constexpr std::uint64_t period_ns=50000000ULL;
        const auto solver_started=std::chrono::steady_clock::now();
        while(accumulated_ns_>=period_ns && report.completed_ticks<4) {
            const auto t=core_.tick();
            accumulated_ns_-=period_ns;
            ++report.completed_ticks;
            ++tick_counter_;
            report.admitted=checked_sum(report.admitted,t.admitted);
            report.delivered=checked_sum(report.delivered,t.delivered);
        }
        report.solver_ms=std::chrono::duration<double,std::milli>(
            std::chrono::steady_clock::now()-solver_started).count();
        total_admitted_+=static_cast<std::uint64_t>(report.admitted);
        total_delivered_+=static_cast<std::uint64_t>(report.delivered);
        // Discovery is event-driven and bounded, not linked to player/camera.
        const auto discovery_started=std::chrono::steady_clock::now();
        std::size_t used=0;
        if(domain_survey_mode_ && discovery_budget &&
           !annex_carves_.empty()) {
            const auto job=annex_carves_.front();
            annex_carves_.pop_front();
            bool unknown=false;
            used+=survey_direct_annex(job.center,job.source,
                                      job.radius,authority,revision,unknown);
            if(unknown && annex_carves_.size()<128)
                annex_carves_.push_back(job);
        }
        // Iterate each nonterminal reach in round-robin order so a
        // costly source fringe/domain scan never starves a newly opened
        // autonomous downstream branch. No global terrain scan.
        if(!routes_.empty() && used<discovery_budget) {
            auto cursor=routes_.upper_bound(discovery_cursor_);
            if(cursor==routes_.end())cursor=routes_.begin();
            const std::size_t scheduled=routes_.size();
            for(std::size_t examined=0;examined<scheduled; ++examined) {
                if(cursor==routes_.end())cursor=routes_.begin();
                auto at=cursor++;
                const Id id=at->first;
                Route& route=at->second;
                discovery_cursor_=id;
                if(route.is_spill && !route.autonomous)continue;
                if(route.capacity_dirty && route.certified &&
               tick_counter_-route.last_edit_tick>=16 &&
               (route.capacity_survey_revision==0 || route.unavailable)) {
                route.capacity_survey_revision=revision;
                const auto before=route.discovery_probes;
                if(certify_local_receiver(route,authority,revision))
                    route.capacity_dirty=false;
                used+=route.discovery_probes-before;
            }
            if(route.certified && !route.domain_slices.empty()) {
                const auto& owner=core_.reservoir(
                    core_.link(route.id).portal.destination);
                if(route.domain_surface_revision!=revision ||
                   std::abs(route.domain_surface_head-owner.head())>0.22) {
                    const auto before=route.discovery_probes;
                    refresh_domain_surface(route,authority,revision);
                    used+=route.discovery_probes-before;
                }
            }
            if(domain_survey_mode_ && route.certified &&
               !route.is_spill && !route.reach_relay &&
               (route.lake_fringe_revision!=revision ||
                std::abs(route.lake_fringe_head-
                         core_.reservoir(route.source).head())>0.22)) {
                const auto before=route.lake_fringe_probes;
                refresh_lake_fringe(route,authority,revision);
                used+=route.lake_fringe_probes-before;
            }
            if(route.portal_dirty && !core_.link(route.id).sealed_by_terrain) {
                std::size_t samples=0;
                if(refresh_portal(route,authority,revision,samples))
                    route.portal_dirty=false;
                used+=samples;
            }
            // Never reopen on elapsed time alone: a carve must first
            // restore this EXACT centreline in the authoritative revision.
            if(core_.link(route.id).sealed_by_terrain &&
               route.sealed_reopen_requested && !route.capacity_dirty &&
               used<discovery_budget) {
                bool known_open=true;
                for(std::size_t j=0;j+1<route.points.size();++j) {
                    const auto a=route.points[j],d=route.points[j+1]-a;
                    for(double alpha:{0.0,0.25,0.5,0.75,1.0}) {
                        const auto p=a+d*alpha;
                        double v=0;
                        ++used;
                        if(!authority.sample(p,revision,v)||v<=0.16)
                            known_open=false;
                        if(!known_open)break;
                    }
                    if(!known_open)break;
                }
                if(known_open) {
                    TopologyPatch reopen;
                    reopen.expected_epoch=core_.topology_epoch();
                    reopen.terrain_revision=revision;
                    reopen.reopen_links.push_back(route.id);
                    core_.apply_topology(reopen);
                    route.sealed_reopen_requested=false;
                    route.portal_dirty=true;
                }
            }
                (void)id;
                if(used>=discovery_budget)break;
                if(route.certified)continue;
                if(route.blocked_revision==revision) {
                    const auto& src=core_.reservoir(route.source);
                    const auto& last=core_.link(route.id).segments.back();
                    const bool head_changed=
                        std::isfinite(route.blocked_head) &&
                        std::abs(src.head()-route.blocked_head)>=0.08;
                    const bool new_wet_front=
                        last.litres>route.blocked_tip_litres;
                    if(!head_changed &&!new_wet_front)continue;
                    route.blocked_revision=0;
                }
                const auto was=route.discovery_probes;
                discover_one(route,authority,revision);
                used+=route.discovery_probes-was;
                if(used>=discovery_budget)break;
            }
        }
        // DFL4-R: a rising finite basin wakes its known outlets, even
        // with no terrain revision or new human action.
        if(domain_survey_mode_ && discovery_budget>used)
            wake_autonomous_spills(authority,revision,used,discovery_budget);
        if(spill_dirty_ && domain_survey_mode_ &&
           tick_counter_-spill_last_edit_tick_>=16) {
            spill_dirty_=false;
            discover_local_spills(authority,revision,used);
        }
        if(!detached_.empty()) {
            // Detached finite owners stay visible without any incoming
            // active links. Surfaces are revisited only on revision/head
            // changes, never via global fluid ticks.
            for(auto& [id,fragment]:detached_) {
                (void)id;
                const auto& basin=core_.reservoir(fragment.id);
                if(fragment.surface_revision!=revision ||
                   std::abs(fragment.last_surface_head-basin.head())>0.22)
                    refresh_detached_surface(fragment,authority,revision,used);
            }
            if(merge_dirty_ &&
               tick_counter_-merge_last_edit_tick_>=16) {
                merge_dirty_=false;
                try_merge_detached(authority,revision,used);
            }
        }
        // Apply after the route iteration: erasing its provisional reach
        // inside the map traversal would invalidate the current iterator.
        if(pending_annex_) {
            auto patch=std::move(*pending_annex_);
            pending_annex_.reset();
            core_.absorb_provisional_annex(
                patch.link_id,patch.capacity,revision);
            auto& known=annex_cells_[patch.source];
            for(const auto& [cell,volume]:patch.geometry) {
                const auto previous=known.find(cell);
                if(previous==known.end() ||previous->second<volume)
                    known[cell]=volume;
            }
            for(auto it=routes_.begin();it!=routes_.end();++it)
                if(it->second.id==patch.link_id) {
                    routes_.erase(it);break;
                }
            ++absorbed_annexes_;
            annex_last_state_="connected_annex_reabsorbed";
            annex_last_revision_=revision;
            annex_mesh_stamps_.erase(patch.source);
        }
        // SDF-verified surface tiles are extracted from geometric ownership,
        // never from transport ribbons or a second liquid volume.
        refresh_annex_surfaces(authority,revision,used);
        report.probes=used+report.aperture_probes;
        report.discovery_total_ms=std::chrono::duration<double,std::milli>(
            std::chrono::steady_clock::now()-discovery_started).count();
        report.backlog_ticks=accumulated_ns_/period_ns;
        report.active_links=core_.active_link_count();
        for(const auto& [id,route]:routes_) {
            (void)id;
            report.in_flight=checked_sum(report.in_flight,core_.link(route.id).volume_litres);
        }
        return report;
    }
    void audit() const {core_.audit();}
    double lake_head(const Id& id) const {return core_.reservoir(id).head();}
    Litres lake_volume(const Id& id) const {return core_.reservoir(id).litres;}
private:
    // DFL4-R: wake on head crossing a geometrically certified outlet,
    // never on pair discovery, receiver positions or terrain edit events.
    void wake_autonomous_spills(SdfAuthority& sdf,std::uint64_t rev,
                                std::size_t& used,std::size_t budget) {
        struct Wake {
            Id key,owner;
            std::size_t index;
            WorldPoint inside,outside;
            double sill;
        };
        std::vector<Wake> pending;
        for(const auto& [key,route]:routes_) {
            if(!route.certified ||route.capacity_dirty||
               route.spill_edges.empty() ||route.unavailable)continue;
            const Id receiver=core_.link(route.id).portal.destination;
            const auto& source=core_.reservoir(receiver);
            if(source.type!=ReservoirType::Finite ||
               source.head()<=route.spill_head_m+0.08 ||
               source.litres<=source.capacity.volume_at(
                   route.spill_head_m+0.04))continue;
            // Select distinct openings by physical separation to avoid
            // allocating a link for every cell on one continuous spill lip.
            std::vector<WorldPoint> selected;
            for(std::size_t k=0;k<route.spill_edges.size();++k) {
                const auto& edge=route.spill_edges[k];
                bool same=false;
                for(const auto& p:selected)
                    if(length(p-edge[0])<1.75){same=true;break;}
                if(same)continue;
                selected.push_back(edge[0]);
                const Id id=receiver+":auto:"+std::to_string(k);
                if(autonomous_spills_.contains(id))continue;
                pending.push_back({id,receiver,k,edge[0],edge[1],
                                   route.spill_head_m});
                if(selected.size()>=3)break;
            }
        }
        std::size_t started=0;
        for(const auto& item:pending) {
            if(used>=budget ||started>=2)break;
            double a=0,b=0,m=0;
            const auto midpoint=(item.inside+item.outside)*0.5;
            used+=3;
            if(!sdf.sample(item.inside,rev,a) ||
               !sdf.sample(item.outside,rev,b) ||
               !sdf.sample(midpoint,rev,m))
                continue; // UNKNOWN owns no water and is resumable
            if(a<=0.16||b<=0.16||m<=0.16)continue;
            const double distance=length(item.outside-item.inside);
            if(distance<=0.1)continue;
            // A local edge is the entire initial owned transport section.
            // Subsequent expansion uses exactly the same gravity front
            // mechanism as an edited shoreline opening.
            const Id unresolved=item.key+":unresolved";
            core_.add_fixed_head(unresolved,
                core_.reservoir(item.owner).material_id,
                item.outside.y-0.5,rev);
            Portal portal;
            portal.id=item.key;
            portal.source=item.owner;
            portal.destination=unresolved;
            portal.material_id=core_.reservoir(item.owner).material_id;
            portal.sill_m=item.sill;
            portal.area_m2=0.18;
            portal.max_lps=12000.0;
            OneSegment section({distance,0.18,
                 std::max(0.0,item.inside.y-item.outside.y)});
            core_.add_link(item.key,portal,section,false);
            Route continuation;
            continuation.id=item.key;
            continuation.source=item.owner;
            continuation.placeholder=unresolved;
            continuation.is_spill=true;
            continuation.autonomous=true;
            continuation.revision=rev;
            continuation.points={item.inside,item.outside};
            continuation.visual_points=continuation.points;
            continuation.half_widths={0.20};
            continuation.direction=item.outside-item.inside;
            continuation.lake_center=item.inside;
            continuation.portal_dirty=false;
            continuation.certificate_state="autonomous_spill_reach";
            routes_.emplace(item.key,std::move(continuation));
            autonomous_spills_.insert(item.key);
            ++started;
            spill_last_state_="autonomous_spill_activated";
            spill_last_revision_=rev;
        }
    }
    // DFL4-C: link *existing* finite receivers only when a recent ordinary
    // player carve opened an SDF-proved six-connected corridor. This cannot
    // claim a new basin, and it is NOT an implicit ocean or invented sink.
    // Each link retains normal Core parcel FIFO, budgets and exact ledger.
    void discover_local_spills(SdfAuthority& sdf,std::uint64_t rev,
                               std::size_t& used) {
        spill_last_revision_=rev;
        spill_last_probes_=0;
        spill_last_state_="fewer_than_two_eligible_finite_owners";
        std::vector<const Route*> basins;
        for(const auto& [id,route]:routes_) {
            (void)id;
            if(eligible_existing_spill_owner(route))
                basins.push_back(&route);
        }
        if(basins.size()<2)return;
        spill_last_state_="no_local_geometric_pair";
        std::size_t attempted=0;
        for(std::size_t i=0;i<basins.size() && attempted<8;++i)
        for(std::size_t j=i+1;j<basins.size() && attempted<8;++j) {
            const Route* a=basins[i],*b=basins[j];
            const Id a_owner=core_.link(a->id).portal.destination;
            const Id b_owner=core_.link(b->id).portal.destination;
            if(a_owner==b_owner)continue;
            const double between=std::hypot(
                a->receiver.x-b->receiver.x,
                a->receiver.z-b->receiver.z);
            if(between<1.5 || between>16.0)continue;
            const WorldPoint midpoint=(a->receiver+b->receiver)*0.5;
            if(std::hypot(midpoint.x-spill_last_edit_.x,
                          midpoint.z-spill_last_edit_.z)>8.0)continue;
            bool present=false;
            for(const auto& [key,route]:routes_) {
                (void)key;
                if(!route.is_spill)continue;
                const auto& p=core_.link(route.id).portal;
                if((p.source==a_owner && p.destination==b_owner) ||
                   (p.source==b_owner && p.destination==a_owner)) {
                    present=true;break;
                }
            }
            if(present)continue;
            const auto& ra=core_.reservoir(a_owner);
            const auto& rb=core_.reservoir(b_owner);
            if(ra.type!=ReservoirType::Finite ||
               rb.type!=ReservoirType::Finite ||
               ra.material_id!=rb.material_id)continue;
            if(std::abs(ra.head()-rb.head())<0.18)continue;
            const Route* from=ra.head()>rb.head()?a:b;
            const Route* to=from==a?b:a;
            const Id from_id=from==a?a_owner:b_owner;
            const Id to_id=from==a?b_owner:a_owner;
            const auto& source=core_.reservoir(from_id);
            const auto& destination=core_.reservoir(to_id);
            if(source.head()<destination.head()+0.18)continue;
            ++attempted;
            const SpillProof proof=certify_spill_corridor(
                SpillPoint{from->receiver.x,from->receiver.y,
                           from->receiver.z},
                SpillPoint{to->receiver.x,to->receiver.y,
                           to->receiver.z},
                source.head(),
                [&](double x,double y,double z,double& value) {
                    return sdf.sample({x,y,z},rev,value);
                },1000);
            used+=proof.probes;
            spill_last_probes_+=proof.probes;
            if(spill_last_state_!="link_added")
                spill_last_state_=proof.state;
            // A downhill recipient may have a rim BELOW the spill
            // sill. Rejecting that geometry would suppress legitimate
            // falling jets; only the finite upstream source must have
            // head above the physically proven saddle. Core enforces
            // destination capacity, backpressure and integer mass.
            if(!proof.certified() ||
               proof.sill_m>=source.head()-0.08)
                continue;
            // A conservative 0.12 m2 section, with the actual path
            // independently checked at every 0.75m edge midpoint.
            struct SpillGeometry final : GeometryProvider {
                std::vector<SegmentGeometry> segments;
                std::vector<SegmentGeometry> describe(const Id&) const override {
                    return segments;
                }
            } geometry;
            for(std::size_t k=1;k<proof.path.size();++k) {
                const auto& p=proof.path[k-1];
                const auto& q=proof.path[k];
                const double len=std::sqrt((p.x-q.x)*(p.x-q.x)+
                    (p.y-q.y)*(p.y-q.y)+(p.z-q.z)*(p.z-q.z));
                geometry.segments.push_back({
                    len,0.12,std::max(0.0,p.y-q.y)});
            }
            if(geometry.segments.empty()||
               geometry.segments.size()>64)continue;
            // A portable deterministic ID does not depend on std::hash or
            // the compiler and leaves room within Core's 128-byte bound.
            std::uint64_t code=14695981039346656037ULL;
            const Id pair=from_id+"|"+to_id;
            for(const unsigned char v:pair) {
                code^=v;code*=1099511628211ULL;
            }
            const Id name="dfl4:spill:"+std::to_string(code);
            if(routes_.contains(name))continue;
            const Portal portal{name,from_id,to_id,source.material_id,
                proof.sill_m,0.12,0.62,12000.0,true};
            core_.add_link(name,portal,geometry,true);
            Route link;
            link.id=name;
            link.source=from_id;
            link.is_spill=true;
            link.revision=rev;
            link.lake_center=from->receiver;
            link.receiver=to->receiver;
            link.domain_revision=rev;
            link.certified=true;
            link.certificate_state="SDF_certified_finite_spill";
            link.last_edit=spill_last_edit_;
            for(const auto& p:proof.path) {
                link.points.push_back({p.x,p.y,p.z});
                link.visual_points.push_back({p.x,p.y,p.z});
            }
            link.half_widths.assign(
                geometry.segments.size(),0.12);
            routes_.emplace(name,std::move(link));
            spill_last_state_="link_added";
        }
    }
    // 2D connected free-space patch across a *local edited lake bank*,
    // at the Core-owned finite source's actual head. Samples use only
    // VoxelTool's revisioned SDF. This is mesh extraction, never a
    // volumetric fluid solver, global traversal or liquid owner.
    bool refresh_lake_fringe(Route& route,SdfAuthority& sdf,
                             std::uint64_t rev) {
        const auto& lake=core_.reservoir(route.source);
        if(lake.type!=ReservoirType::Finite)return false;
        const double head=lake.head();
        constexpr int radial=16,lateral_count=24;
        constexpr double unit=0.5,clearance=0.16;
        const WorldPoint axis{route.direction.x,0,route.direction.z};
        const double len=std::hypot(axis.x,axis.z);
        if(len<0.1)return false;
        const WorldPoint ahead{axis.x/len,0,axis.z/len};
        const WorldPoint across{-ahead.z,0,ahead.x};
        const auto center=[&](int i,int j,double y)->WorldPoint {
            const double d=recipe_.radius-1.25+
                (static_cast<double>(i)+0.5)*unit;
            const double u=(static_cast<double>(j)-
                lateral_count/2.0+0.5)*unit;
            return {route.lake_center.x+ahead.x*d+across.x*u,y,
                    route.lake_center.z+ahead.z*d+across.z*u};
        };
        const auto fetch=[&](WorldPoint p,double& val)->bool {
            ++route.lake_fringe_probes;
            return sdf.sample(p,rev,val);
        };
        struct Quad {
            bool discovered=false,wet=false;
        };
        std::array<std::array<Quad,lateral_count>,radial> status{};
        std::deque<std::pair<int,int>> queue;
        std::vector<WorldPoint> triangles;
        for(int j=0;j<lateral_count;++j) {
            double value=0;
            if(!fetch(center(0,j,head-0.05),value)) {
                route.lake_fringe_unknown=true;
                return false;
            }
            status[0][j].discovered=true;
            if(value<=clearance)continue;
            status[0][j].wet=true;
            queue.push_back({0,j});
        }
        const std::array<std::pair<int,int>,4> offsets={{
            {1,0},{-1,0},{0,1},{0,-1}
        }};
        while(!queue.empty()) {
            const auto [i,j]=queue.front();queue.pop_front();
            const auto origin=center(i,j,head-0.05);
            for(const auto& [dx,dz]:offsets) {
                const int ni=i+dx,nj=j+dz;
                if(ni<0||ni>=radial||nj<0||nj>=lateral_count ||
                   status[ni][nj].discovered)continue;
                double value=0;
                const auto p=center(ni,nj,head-0.05);
                if(!fetch(p,value)) {
                    route.lake_fringe_unknown=true;
                    return false;
                }
                status[ni][nj].discovered=true;
                if(value<=clearance)continue;
                double midpoint=0;
                if(!fetch((origin+p)*0.5,midpoint)) {
                    route.lake_fringe_unknown=true;
                    return false;
                }
                if(midpoint<=clearance)continue;
                status[ni][nj].wet=true;
                queue.push_back({ni,nj});
            }
        }
        // Each connected quad is clipped by four authoritative corner
        // SDFs, not by recipe circle. The small overlap with the pristine
        // lake mesh is intentional; it closes the edited shore seam.
        for(int i=0;i<radial;++i)
            for(int j=0;j<lateral_count;++j) {
                if(!status[i][j].wet)continue;
                const auto mid=center(i,j,head+0.047);
                const std::array<WorldPoint,4> points={{
                    mid-ahead*(unit*0.5)-across*(unit*0.5),
                    mid+ahead*(unit*0.5)-across*(unit*0.5),
                    mid+ahead*(unit*0.5)+across*(unit*0.5),
                    mid-ahead*(unit*0.5)+across*(unit*0.5)
                }};
                std::array<double,4> values{};
                for(std::size_t k=0;k<4;++k) {
                    if(!fetch({points[k].x,head-0.05,points[k].z},
                              values[k])) {
                        route.lake_fringe_unknown=true;
                        return false;
                    }
                }
                std::vector<WorldPoint> poly;
                for(std::size_t k=0;k<4;++k) {
                    const std::size_t l=(k+1)%4;
                    const bool ka=values[k]>clearance;
                    const bool kb=values[l]>clearance;
                    if(ka)poly.push_back(points[k]);
                    if(ka!=kb) {
                        const double t=std::clamp(
                            (clearance-values[k])/
                            (values[l]-values[k]),0.0,1.0);
                        poly.push_back(points[k]+(points[l]-points[k])*t);
                    }
                }
                for(std::size_t k=1;k+1<poly.size();++k) {
                    triangles.push_back(poly[0]);
                    triangles.push_back(poly[k]);
                    triangles.push_back(poly[k+1]);
                }
            }
        route.lake_fringe_triangles.swap(triangles);
        route.lake_fringe_revision=rev;
        route.lake_fringe_head=head;
        route.lake_fringe_unknown=false;
        return true;
    }

    void refresh_detached_surface(DetachedBasin& fragment,
                                  SdfAuthority& sdf,std::uint64_t rev,
                                  std::size_t& probe_budget) {
        const auto& owner=core_.reservoir(fragment.id);
        const auto head=owner.head();
        std::vector<WorldPoint> triangles;
        if(owner.litres>0 && !fragment.domain.slices.empty()) {
            const DomainFootprint* level=&fragment.domain.slices.front();
            for(const auto& item:fragment.domain.slices) {
                if(item.head<=head+fragment.spacing*0.5)level=&item;
                else break;
            }
            const double half=fragment.spacing*0.5;
            triangles.reserve(level->centers_xz.size()*24);
            for(const auto& [x,z]:level->centers_xz) {
                if(!append_sdf_surface_quad(
                        triangles,x,z,half,head,sdf,rev,probe_budget))
                    return; // fail closed: never publish partially sampled mesh
            }
        }
        fragment.surface.swap(triangles);
        fragment.surface_revision=rev;
        fragment.last_surface_head=head;
    }
    void try_merge_detached(SdfAuthority& sdf,std::uint64_t rev,
                            std::size_t& probe_budget) {
        // One SDF-connected, edit-triggered merge per batch; no global
        // scan. Old fragment volumes are transferred in the same epoch
        // that installs a single C(h), with no initial-litre recount.
        for(auto it=detached_.begin();it!=detached_.end();++it) {
            auto& fragment=it->second;
            Route* parent_route=nullptr;
            for(auto& [key,route]:routes_) {
                (void)key;
                if(route.certified &&
                   core_.link(route.id).portal.destination==fragment.parent) {
                    parent_route=&route;
                    break;
                }
            }
            if(parent_route==nullptr) {
                merge_last_state_="parent_route_unavailable";
                continue;
            }
            auto& route=*parent_route;
            const auto& a=core_.reservoir(fragment.parent);
            const auto& b=core_.reservoir(fragment.id);
            const double bottom=std::min(
                a.capacity.points.front().head_m,
                b.capacity.points.front().head_m);
            const double top=std::min(recipe_.head-0.08,
                std::max(a.head(),b.head())+0.75);
            if(top-bottom<0.75) {
                merge_last_state_="head_horizon_below_resolution";
                continue;
            }
            // A hydraulic link is NOT a solid SDF barrier. In a merge
            // survey, excluding its centreline as "source territory"
            // disconnected the already carved parent from its real child:
            // the rock is known air, yet the flood-fill stopped at x96.75.
            // Only the pristine lake's actual radial footprint remains a
            // distinct mass owner. A real rock wall or UNKNOWN remains
            // rejected by the 6-neighbour SDF and midpoint checks below.
            const auto source_cut=[&](double x,double,double z) {
                return std::hypot(x-route.lake_center.x,
                                  z-route.lake_center.z)<
                       recipe_.radius+0.20;
            };
            auto measured=survey_local_domain(
                route.receiver.x,route.receiver.z,bottom,top,
                0.75,24,8192,
                [&](double x,double y,double z,double& value) {
                    return sdf.sample({x,y,z},rev,value);
                },source_cut);
            probe_budget+=measured.sdf_probes;
            // A bounded depression can have an OPEN physical spill lip.
            // DomainCertificate::certified() accepts it only with an
            // actual measured SDF rock crest. Rejection by open_boundary
            // here prohibited otherwise valid conservative wet merges.
            if(!measured.certified()) {
                merge_last_state_="SDF_"+measured.state;
                continue;
            }
            // The centroid of a rock-rimmed or crescent-shaped SDF
            // component need not itself be air. Connectivity is proved
            // by actual overlapped three-dimensional wet SDF cells, not
            // distance to a possibly-solid centroid. The entire measured
            // domain is already one face-connected BFS component.
            struct WetCell {
                std::int64_t x=0,y=0,z=0;
                bool operator<(const WetCell& other) const {
                    return std::tie(x,y,z)<
                           std::tie(other.x,other.y,other.z);
                }
            };
            const auto key=[](double x,double y,double z)->WetCell {
                constexpr double unit=0.75;
                return {static_cast<std::int64_t>(std::llround(x/unit)),
                        static_cast<std::int64_t>(std::llround(y/unit)),
                        static_cast<std::int64_t>(std::llround(z/unit))};
            };
            std::set<WetCell> measured_cells;
            // DomainCertificate::slices is a sequence of SURFACE layers,
            // NOT the volume of the connected component. The real 3D
            // face-connected SDF flood-fill is wet_connected_cells, and
            // contains all certified depths in the measured component.
            for(const auto& cell:measured.wet_connected_cells) {
                measured_cells.insert(key(
                    route.receiver.x+0.75*cell.x,
                    measured.bottom_m+0.75*(cell.y+0.5),
                    route.receiver.z+0.75*cell.z));
            }
            bool includes_child=false;
            for(const auto& layer:fragment.domain.slices) {
                for(const auto& [x,z]:layer.centers_xz) {
                    const double cell_y=layer.head-0.375;
                    if(measured_cells.contains(key(x,cell_y,z))) {
                        double current_sdf=0;
                        // This child cell must still be air post-CSG.
                        if(!sdf.sample({x,cell_y,z},rev,current_sdf) ||
                           current_sdf<=0.16)continue;
                        includes_child=true;
                        break;
                    }
                }
                if(includes_child)break;
            }
            if(!includes_child) {
                // One bounded trace at the failed edit, distinguishing
                // a genuinely disjoint SDF volume from survey alignment.
                double min_x=1e9,max_x=-1e9,min_z=1e9,max_z=-1e9;
                for(const auto& c:measured.wet_connected_cells) {
                    const double x=route.receiver.x+0.75*c.x;
                    const double z=route.receiver.z+0.75*c.z;
                    min_x=std::min(min_x,x);
                    max_x=std::max(max_x,x);
                    min_z=std::min(min_z,z);
                    max_z=std::max(max_z,z);
                }
                double wall_sdf=0;
                const bool wall_known=sdf.sample(
                    {97.75,-0.75,20.0},rev,wall_sdf);
                merge_last_state_=
                    "SDF_no_connection_to_child_component"+
                    std::string(" component_3d_cells=")+
                    std::to_string(measured.wet_connected_cells.size())+
                    " measured_x="+std::to_string(min_x)+":"+
                    std::to_string(max_x)+
                    " measured_z="+std::to_string(min_z)+":"+
                    std::to_string(max_z)+
                    " child_center="+std::to_string(fragment.domain.center_x)+
                    ":"+std::to_string(fragment.domain.center_z)+
                    " child_layers="+std::to_string(fragment.domain.slices.size())+
                    " bottom="+std::to_string(bottom)+
                    " top="+std::to_string(top)+
                    " wall_air="+std::to_string(wall_known?wall_sdf:-999.0);
                continue;
            }
            const Litres mass=checked_sum(a.litres,b.litres);
            if(measured.capacity.back().litres<mass) {
                merge_last_state_="SDF_insufficient_combined_capacity";
                continue;
            }
            TopologyPatch tx;
            tx.expected_epoch=core_.topology_epoch();
            tx.terrain_revision=rev;
            tx.resizes.push_back({a.id,CapacityCurve(measured.capacity)});
            if(b.litres)tx.transfers.push_back({b.id,a.id,b.litres});
            tx.retires.push_back(b.id);
            core_.apply_topology(tx);
            route.domain_slices=std::move(measured.slices);
            route.domain_revision=rev;
            route.domain_surface_revision=0;
            route.capacity_dirty=false;
            route.capacity_shrink_pending=false;
            detached_.erase(it);
            merge_last_state_="MERGED_CONSERVATIVE";
            return;
        }
    }

    // Local 3-D air connectivity is searched in Cartesian world space, not
    // along a prescribed radial section. The lake boundary determines only
    // the source and exit condition; every intermediate voxel is authoritative.
    // A bounded A* search is restarted by an edit event (or UNKNOWN retry).
    // A node and each connecting half-edge must both be open. Six-face
    // neighbours forbid corner tunnelling through a narrow solid diagonal.
    bool opening_ready(const BreachPlan& plan,SdfAuthority& sdf,
                       std::uint64_t rev,std::size_t& probes,bool& unknown,
                       int& bad,double& last_value,std::uint64_t& open_mask,
                       std::vector<WorldPoint>& certified_path) const {
        constexpr double spacing=0.75,clearance=0.16;
        struct Cell {
            int x,y,z;
            bool operator<(const Cell& b) const {
                return std::tie(x,y,z)<std::tie(b.x,b.y,b.z);
            }
        };
        const auto cell=[](WorldPoint p)->Cell {
            return {static_cast<int>(std::llround(p.x/spacing)),
                    static_cast<int>(std::llround(p.y/spacing)),
                    static_cast<int>(std::llround(p.z/spacing))};
        };
        const auto world=[](Cell c)->WorldPoint {
            return {spacing*c.x,spacing*c.y,spacing*c.z};
        };
        const auto radius_at=[&](WorldPoint p) {
            return std::hypot(p.x-plan.center.x,p.z-plan.center.z);
        };
        const auto within=[&](WorldPoint p) {
            const double r=radius_at(p);
            return r>=recipe_.radius-3.2 && r<=recipe_.radius+4.0 &&
                std::hypot(p.x-plan.mouth.x,p.z-plan.mouth.z)<=9.0 &&
                p.y<=recipe_.head-0.18 && p.y>=recipe_.head-6.0;
        };
        const auto open=[&](WorldPoint p)->bool {
            double value=0;
            ++probes;
            if(!sdf.sample(p,rev,value)) {unknown=true;return false;}
            if(value<=clearance) {
                if(bad<0)bad=static_cast<int>(probes);
                last_value=value;
                return false;
            }
            return true;
        };
        struct Item {double priority,g;Cell c;std::uint64_t serial;};
        struct Compare {
            bool operator()(const Item& a,const Item& b) const {
                if(a.priority!=b.priority)return a.priority>b.priority;
                return a.serial>b.serial;
            }
        };
        std::priority_queue<Item,std::vector<Item>,Compare> frontier;
        std::map<Cell,double> distance;
        std::map<Cell,Cell> parent;
        std::uint64_t serial=0;
        const WorldPoint tangent{-plan.direction.z,0,plan.direction.x};
        const WorldPoint inside=plan.center+plan.direction*(recipe_.radius-2.0);
        const auto heuristic=[&](WorldPoint p) {
            return 1.25*std::max(0.0,recipe_.radius+1.1-radius_at(p))+
                   0.10*std::hypot(p.x-plan.mouth.x,p.z-plan.mouth.z);
        };
        for(double side:{-0.75,0.0,0.75})for(double below:{0.45,1.20}) {
            const auto start=cell({inside.x+tangent.x*side,
                                   recipe_.head-below,inside.z+tangent.z*side});
            const auto p=world(start);
            if(!within(p)||distance.contains(start)||!open(p))continue;
            distance.emplace(start,0.0);
            frontier.push({heuristic(p),0,start,serial++});
        }
        int visited=0;
        bool found=false;
        Cell finish{};
        constexpr std::array<Cell,6> offsets={
            Cell{1,0,0},Cell{-1,0,0},Cell{0,0,1},
            Cell{0,0,-1},Cell{0,-1,0},Cell{0,1,0}};
        while(!frontier.empty() && visited<320) {
            const auto item=frontier.top();frontier.pop();
            if(item.g>distance[item.c]+1e-8)continue;
            ++visited;
            if(visited<=64)open_mask|=std::uint64_t{1}<<(visited-1);
            const auto p=world(item.c);
            if(radius_at(p)>=recipe_.radius+1.1) {
                found=true;finish=item.c;break;
            }
            for(const auto& d:offsets) {
                const Cell next{item.c.x+d.x,item.c.y+d.y,item.c.z+d.z};
                const auto q=world(next);
                if(!within(q))continue;
                const double ng=item.g+spacing+(q.y>p.y?0.35:0);
                if(auto it=distance.find(next);it!=distance.end() &&
                        ng>=it->second-1e-8)continue;
                const auto mid=(p+q)*0.5;
                if(!open(mid)||!open(q))continue;
                distance[next]=ng;parent[next]=item.c;
                frontier.push({ng+heuristic(q),ng,next,serial++});
            }
        }
        if(!found) {
            if(!frontier.empty())unknown=true; // bounded work continuation
            return false;
        }
        std::vector<WorldPoint> reverse;
        for(auto node=finish;;) {
            reverse.push_back(world(node));
            const auto it=parent.find(node);
            if(it==parent.end())break;
            node=it->second;
            if(reverse.size()>64)return false;
        }
        if(reverse.size()<2)return false;
        certified_path.assign(reverse.rbegin(),reverse.rend());
        // Compress only straight collinear spans; never bridge around a
        // corner or through a wall. Every kept straight edge was probed.
        std::vector<WorldPoint> compact;
        compact.reserve(certified_path.size());
        for(const auto& p:certified_path) {
            if(compact.size()<2) {compact.push_back(p);continue;}
            const auto a=compact[compact.size()-2];
            const auto b=compact.back();
            const auto v=b-a,w=p-b;
            const double cross_len=length({v.y*w.z-v.z*w.y,
                                           v.z*w.x-v.x*w.z,
                                           v.x*w.y-v.y*w.x});
            if(cross_len<1e-7 && v.x*w.x+v.y*w.y+v.z*w.z>0)
                compact.back()=p;
            else compact.push_back(p);
        }
        // R2/R3: a certified air corridor may cross an unsupported bank
        // lip horizontally before its next verified vertical descent. The
        // original A* proves air connectivity, NOT gravitational support.
        // Bridge only the actual horizontal-to-vertical corner by a
        // DOWNWARD SDF-certified edge; do not inject a target or receiver.
        // If that falling diagonal intersects rock, keep the opening closed
        // rather than admitting suspended water or cutting through solid.
        std::vector<WorldPoint> gravity_path;
        gravity_path.reserve(compact.size());
        for(std::size_t i=0;i<compact.size();++i) {
            if(i>0 && i+1<compact.size()) {
                const auto a=compact[i-1],b=compact[i],c=compact[i+1];
                const auto horizontal=std::hypot(b.x-a.x,b.z-a.z);
                const auto vertical_h=std::hypot(c.x-b.x,c.z-b.z);
                const bool descending_corner=
                    std::abs(a.y-b.y)<0.02 && horizontal>=0.75 &&
                    vertical_h<0.02 && c.y<b.y-0.35 &&
                    radius_at(a)<recipe_.radius &&
                    radius_at(b)>recipe_.radius;
                if(descending_corner) {
                    const auto outer=a+(b-a)*0.75;
                    const auto below=WorldPoint{outer.x,outer.y-0.75,outer.z};
                    double support=0;
                    ++probes;
                    if(!sdf.sample(below,rev,support)) {
                        unknown=true;return false;
                    }
                    if(support>clearance) {
                        // No solid or already-owned-water support beyond
                        // the shore: the first wet route must descend.
                        for(double t:{0.125,0.25,0.375,0.5,0.625,0.75,0.875}) {
                            const auto p=a+(c-a)*t;
                            double value=0;
                            ++probes;
                            if(!sdf.sample(p,rev,value)) {
                                unknown=true;return false;
                            }
                            if(value<=clearance) {
                                if(bad<0)bad=static_cast<int>(probes);
                                last_value=value;
                                return false;
                            }
                        }
                        continue; // replace two supported-air edges with one fall
                    }
                }
            }
            gravity_path.push_back(compact[i]);
        }
        certified_path=std::move(gravity_path);
        bad=-1;last_value=1;
        return certified_path.size()>=2 && certified_path.size()<=48;
    }
    // Do not duplicate two apertures whose radial entry footprints touch.
    // The angular comparison is only identity/coalescing, never a route path
    // or SDF connection shortcut.
    bool mouth_claimed(const BreachPlan& p) const {
        for(const auto& [key,route]:routes_) {
            (void)key;
            if(route.source!=p.lake_id)continue;
            const double dot=p.direction.x*route.direction.x+
                             p.direction.z*route.direction.z;
            const double cross=p.direction.x*route.direction.z-
                               p.direction.z*route.direction.x;
            const double arc=recipe_.radius*std::abs(std::atan2(cross,dot));
            if(arc<3.2)return true; // overlapping normal 1.5m inlet brushes
        }
        return false;
    }
    bool create_route(const BreachPlan& p,std::uint64_t revision) {
        if(mouth_claimed(p) || outlet_count(p.lake_id)>=16)return false;
        if(core_.reservoir_count()>128)
            throw std::length_error("bounded DFL3 reservoirs");
        if(!source_exists(p.lake_id))
            add_pristine_lake(core_,recipe_,p.center.x,p.center.z);
        const int bin=static_cast<int>(std::llround(
            std::atan2(p.direction.z,p.direction.x)*recipe_.radius));
        const Id id=p.lake_id+":route:"+std::to_string(
            outlet_count(p.lake_id)==0?0:bin);
        const Id pending=id+":unresolved";
        ensure(!source_exists(pending),"duplicate geometric outlet identity");
        // The unresolved endpoint is NOT a -100m infinite sink. Its head
        // tracks the last physically certified air level of this link.
        // Parcels remain owned by the provisional link until a real finite
        // receiving domain is certified.
        ensure(!p.certified_path.empty(),"missing certified provisional tip");
        core_.add_fixed_head(pending,"hydro:water",
                             p.certified_path.back().y);
        Portal portal;
        portal.id=id;portal.source=p.lake_id;
        portal.destination=pending;portal.material_id="hydro:water";
        ensure(p.certified_path.size()>=2 && p.certified_path.size()<=48,
               "unverified/oversized DFL3.1 aperture path");
        portal.sill_m=p.certified_path.front().y-0.2;
        portal.area_m2=0.28;portal.max_lps=12000;
        const auto first_delta=p.certified_path[1]-p.certified_path[0];
        OneSegment first({length(first_delta),0.7,
                          std::max(0.0,-first_delta.y)});
        core_.add_link(id,portal,first,false);
        for(std::size_t i=2;i<p.certified_path.size();++i) {
            const auto delta=p.certified_path[i]-p.certified_path[i-1];
            core_.append_segment(id,{length(delta),0.7,
                                     std::max(0.0,-delta.y)});
        }
        Route route;
        route.id=id;route.source=p.lake_id;route.placeholder=pending;
        route.direction=p.direction;route.lake_center=p.center;route.revision=revision;
        route.last_edit=p.mouth;
        route.last_edit_tick=tick_counter_;
        route.points=p.certified_path;
        route.visual_points=route.points;
        route.half_widths.assign(route.points.size()-1,0.30);
        route.portal_dirty=true;
        const Id route_key=outlet_count(p.lake_id)==0?
            p.lake_id:p.lake_id+"#"+std::to_string(bin);
        ensure(routes_.emplace(route_key,std::move(route)).second,
               "duplicate geometric route key");
        return true;
    }
    // A verified section at the real shoreline crossing, not at a fixed
    // radial test point. The connected component controls sill and area;
    // disconnected air beyond rock must not enlarge the portal.
    bool refresh_portal(Route& route,SdfAuthority& sdf,
                        std::uint64_t rev,std::size_t& probes) {
        if(route.points.size()<2)return false;
        const auto horizontal=[&](WorldPoint p) {
            return std::hypot(p.x-route.lake_center.x,p.z-route.lake_center.z);
        };
        WorldPoint mouth=(route.points[0]+route.points[1])*0.5;
        WorldPoint direction=route.points[1]-route.points[0];
        for(std::size_t i=1;i<route.points.size();++i) {
            const auto a=route.points[i-1],b=route.points[i];
            const double r0=horizontal(a),r1=horizontal(b);
            if(r0<=recipe_.radius && r1>=recipe_.radius) {
                const double t=(recipe_.radius-r0)/std::max(0.001,r1-r0);
                mouth=a+(b-a)*std::clamp(t,0.0,1.0);
                direction=b-a;break;
            }
        }
        const double horiz=std::hypot(direction.x,direction.z);
        if(horiz<0.001)return false;
        const WorldPoint side{-direction.z/horiz,0,direction.x/horiz};
        constexpr int N=9;
        std::array<std::array<bool,N>,N> open{};
        for(int u=0;u<N;++u)for(int h=0;h<N;++h) {
            auto q=mouth+side*(0.5*(u-4));
            q.y+=0.5*(h-4);
            if(q.y>=recipe_.head-0.08)continue;
            double value=0;
            ++probes;
            if(!sdf.sample(q,rev,value))return false;
            open[u][h]=value>0.16;
        }
        if(!open[4][4]) {
            core_.set_portal_geometry(route.id,recipe_.head,0.01);
            return true;
        }
        std::array<std::array<bool,N>,N> seen{};
        std::deque<std::pair<int,int>> q{{4,4}};
        seen[4][4]=true;
        double bottom=recipe_.head;
        std::size_t count=0;
        while(!q.empty()) {
            const auto [u,h]=q.front();q.pop_front();
            ++count;
            bottom=std::min(bottom,mouth.y+0.5*(h-4));
            for(const auto [du,dh]:{
                    std::pair{1,0},std::pair{-1,0},
                    std::pair{0,1},std::pair{0,-1}}) {
                const int x=u+du,y=h+dh;
                if(x<0||x>=N||y<0||y>=N||seen[x][y]||!open[x][y])continue;
                seen[x][y]=true;q.emplace_back(x,y);
            }
        }
        core_.set_portal_geometry(route.id,bottom, std::max(0.01,count*0.25));
        // Raise visual vertices inside the excavated SDF only; no arbitrary
        // ribbon elevation through a remaining solid roof. Each intermediate
        // upward sample is checked, and the hydraulic path stays unchanged.
        if(route.visual_points.size()!=route.points.size())
            route.visual_points=route.points;
        std::size_t refreshed_points=0;
        for(std::size_t i=0;i<route.points.size() &&
                refreshed_points<20;++i) {
            const auto p=route.points[i];
            if(route.revision<rev && length(p-route.last_edit)>4.0)
                continue;
            auto visible=p;
            for(double dz:{0.25,0.50,0.75}) {
                if(p.y+dz>=recipe_.head-0.08)break;
                double value=0;
                ++probes;
                if(!sdf.sample({p.x,p.y+dz,p.z},rev,value) ||
                   value<=0.18)break;
                visible.y=p.y+dz;
            }
            route.visual_points[i]=visible;
            ++refreshed_points;
        }
        // The visual cross-section is individually capped by the *actual*
        // SDF along each local path segment, not widened to the mouth area.
        if(route.half_widths.size()!=route.points.size()-1)
            route.half_widths.resize(route.points.size()-1,0.25);
        std::size_t renewed=0;
        for(std::size_t i=0;i+1<route.points.size() && renewed<16;++i) {
            const auto a=route.visual_points[i],b=route.visual_points[i+1];
            const auto middle=(a+b)*0.5;
            if(route.half_widths[i]>0.01 &&
               length(middle-route.last_edit)>4.0 &&
               route.revision<rev)continue;
            const auto d=b-a;
            const double hlen=std::hypot(d.x,d.z);
            if(hlen<0.001) {route.half_widths[i]=0.25;continue;}
            const WorldPoint lateral{-d.z/hlen,0,d.x/hlen};
            double width=0.0;
            bool known=true;
            for(double offset=0.25;offset<=1.75;offset+=0.25) {
                double left=0,right=0;
                probes+=2;
                if(!sdf.sample(middle+lateral*offset,rev,left)||
                   !sdf.sample(middle-lateral*offset,rev,right)) {
                    known=false;break;
                }
                if(left<=0.16||right<=0.16)break;
                width=offset;
            }
            if(known)route.half_widths[i]=std::max(0.08,width*0.90);
            ++renewed;
        }
        return true;
    }
    // SDF-certified CSG link cross-sections, not a fixed 2m exclusion
    // around a centreline. An edge that is dry/solid AFTER the brush can
    // only be changed through a causal parcel remap. Here we permit
    // *partial* narrowing if an adjacent finite endpoint can rehome every
    // excess FIFO litre. Complete severing remains separately protected.
    bool preview_link_sections(const Route& route,WorldPoint edit,
                               double radius,std::uint64_t rev,
                               SdfAuthority& sdf,Preflight& out) const {
        const auto& transport=core_.link(route.id);
        // Already cut, EMPTY and hydraulically closed. Further solid edits
        // affect the basin but cannot displace non-existent link parcels.
        if(transport.sealed_by_terrain)return true;
        if(route.points.size()!=transport.segments.size()+1)return false;
        const auto raw=[&](double x,double y,double z,double& v) {
            return sdf.sample({x,y,z},rev,v);
        };
        VirtualPostEditSdf after(raw,
            VirtualBrush{edit.x,edit.y,edit.z,radius,true});
        constexpr double cutoff=0.16;
        constexpr double sample_step=0.125;
        std::optional<std::size_t> first_cut,last_cut;
        const auto note_cut=[&](std::size_t index) {
            first_cut=std::min(first_cut.value_or(index),index);
            last_cut=std::max(last_cut.value_or(index),index);
        };
        const auto transverse=[&](const WorldPoint& a,const WorldPoint& b) {
            const auto delta=b-a;
            const double norm=std::hypot(delta.x,delta.z);
            return norm>0.001?WorldPoint{-delta.z/norm,0,delta.x/norm}:
                              WorldPoint{1,0,0};
        };
        for(std::size_t i=0;i<transport.segments.size();++i) {
            const auto a=route.points[i],b=route.points[i+1],dir=b-a;
            const auto rel=edit-a;
            const double n=dir.x*dir.x+dir.y*dir.y+dir.z*dir.z;
            if(n<1e-10)continue;
            const double projected=std::clamp(
                (rel.x*dir.x+rel.y*dir.y+rel.z*dir.z)/n,0.0,1.0);
            const auto closest=a+dir*projected;
            const double old_width=i<route.half_widths.size()?
                route.half_widths[i]:0.25;
            if(length(edit-closest)>radius+old_width+0.18)continue;
            if(!route.certified) {
                out.reason="DFL4_B: provisional link lacks finite parcel refuge";
                return false;
            }
            const auto& segment=transport.segments[i];
            const auto lateral=transverse(a,b);
            double worst_fraction=1.0;
            bool completely_blocked=false;
            for(double alpha:{0.25,0.50,0.75}) {
                const auto middle=a+dir*alpha;
                double centre_after=0;
                if(!after(middle.x,middle.y,middle.z,centre_after)) {
                    out.reason="DFL4_B: link SDF UNKNOWN";
                    return false;
                }
                if(centre_after<=cutoff) {
                    note_cut(i);
                    completely_blocked=true;
                    break;
                }
                for(int side:{-1,1}) {
                    double initial=0,remaining=0;
                    const double max_width=std::max(0.25,old_width*1.25);
                    for(double offset=sample_step;
                            offset<=max_width+1e-6;offset+=sample_step) {
                        const auto p=middle+lateral*(offset*side);
                        double old_sdf=0,post_sdf=0;
                        if(!raw(p.x,p.y,p.z,old_sdf) ||
                           !after(p.x,p.y,p.z,post_sdf)) {
                            out.reason="DFL4_B: link section UNKNOWN";
                            return false;
                        }
                        if(old_sdf>cutoff)initial=offset;
                        else break;
                    }
                    for(double offset=sample_step;
                            offset<=max_width+1e-6;offset+=sample_step) {
                        const auto p=middle+lateral*(offset*side);
                        double post_sdf=0;
                        if(!after(p.x,p.y,p.z,post_sdf)) {
                            out.reason="DFL4_B: link section UNKNOWN";
                            return false;
                        }
                        if(post_sdf>cutoff)remaining=offset;
                        else break;
                    }
                    if(initial>=sample_step &&
                       remaining<initial-sample_step*0.5) {
                        worst_fraction=std::min(worst_fraction,
                            remaining/initial);
                    }
                }
            }
            if(completely_blocked)continue;
            if(worst_fraction>=0.999)continue;
            if(worst_fraction<=0.03) {
                note_cut(i);
                continue;
            }
            const auto new_capacity=std::max<Litres>(1,
                static_cast<Litres>(std::floor(
                    static_cast<double>(segment.maximum)*worst_fraction)));
            if(new_capacity>=segment.maximum)continue;
            // A partly narrowed *interior* section is not a severed
            // link. A displaced incompressible column may push water back
            // along its existing open upstream corridor, provided the
            // entire centreline is still authoritative SDF-certified.
            // Moving youngest FIFO parcels upstream is a terrain
            // displacement event, never a normal solver shortcut.
            const auto path_open=[&](bool upstream)->bool {
                const std::size_t begin=upstream?0:i+1;
                const std::size_t end=upstream?i+1:
                                               transport.segments.size();
                for(std::size_t j=begin;j<end;++j) {
                    const auto origin=route.points[j];
                    const auto direction=route.points[j+1]-origin;
                    for(const double t:{0.0,0.25,0.5,0.75,1.0}) {
                        const auto point=origin+direction*t;
                        double value=0;
                        if(!after(point.x,point.y,point.z,value)) {
                            out.reason="DFL4_B: remap corridor SDF UNKNOWN";
                            return false;
                        }
                        if(value<=cutoff)return false;
                    }
                }
                return true;
            };
            const Litres displaced=std::max<Litres>(
                0,segment.litres-new_capacity);
            const auto can_refuge=[&](const Id& id)->bool {
                const auto& reservoir=core_.reservoir(id);
                if(reservoir.type!=ReservoirType::Finite ||
                   reservoir.material_id!=transport.material_id)
                    return false;
                Litres already=displaced;
                for(const auto& spec:out.topology_patch.segment_resizes) {
                    if(spec.refuge!=id)continue;
                    const auto& previous=core_.link(spec.link_id)
                        .segments.at(spec.index);
                    already=checked_sum(already,std::max<Litres>(
                        0,previous.litres-spec.capacity));
                }
                return reservoir.free_litres()>=already;
            };
            const auto& destination=transport.portal.destination;
            const auto& source=transport.portal.source;
            Id refuge;
            // Prefer the physically downstream basin when nearby and it
            // has spare capacity. Otherwise use the upstream finite owner
            // after proving a continuous still-open SDF connection.
            if(i+4>=transport.segments.size() &&
               can_refuge(destination) && path_open(false))
                refuge=destination;
            else if(can_refuge(source) && path_open(true))
                refuge=source;
            else if(can_refuge(destination) && path_open(false))
                refuge=destination;
            if(refuge.empty()) {
                if(out.reason.empty() ||
                   out.reason=="edit permitted")
                    out.reason="DFL4_B: partial link displacement has no certified finite refuge";
                return false;
            }
            if(!out.has_topology_patch) {
                out.has_topology_patch=true;
                out.topology_patch.expected_epoch=core_.topology_epoch();
                out.topology_patch.terrain_revision=rev+1;
            }
            out.topology_patch.segment_resizes.push_back(
                {route.id,i,new_capacity,refuge});
            out.touches_water=true;
        }
        if(first_cut) {
            // The full barrier takes precedence over partial narrowing of
            // this SAME route; never apply both to the same FIFO segment.
            auto& resized=out.topology_patch.segment_resizes;
            resized.erase(std::remove_if(resized.begin(),resized.end(),
                [&](const TopologyPatch::SegmentResize& item) {
                    return item.link_id==route.id;
                }),resized.end());
            const auto& source=core_.reservoir(transport.portal.source);
            const auto& destination=core_.reservoir(transport.portal.destination);
            if(source.type!=ReservoirType::Finite ||
               destination.type!=ReservoirType::Finite ||
               source.material_id!=destination.material_id) {
                out.reason="DFL4_B: full link cut lacks two finite refuges";
                return false;
            }
            // Every remaining half-edge must be known open *after* the
            // actual virtual solid edit. Neither side may route through
            // rock, UNKNOWN or the forbidden central cut.
            const auto corridor=[&](std::size_t begin,
                                    std::size_t end)->bool {
                for(std::size_t j=begin;j<end;++j) {
                    const auto a=route.points[j],d=route.points[j+1]-a;
                    for(double alpha:{0.0,0.25,0.50,0.75,1.0}) {
                        const auto p=a+d*alpha;
                        double value=0;
                        if(!after(p.x,p.y,p.z,value)) {
                            out.reason="DFL4_B: cut refuge corridor UNKNOWN";
                            return false;
                        }
                        if(value<=cutoff) {
                            out.reason="DFL4_B: no open corridor to cut refuge";
                            return false;
                        }
                    }
                }
                return true;
            };
            if(!corridor(0,*first_cut) ||
               !corridor(*last_cut+1,transport.segments.size()))
                return false;
            // The air adjacent to either end of the blocked span is
            // independently certified. A no-clearance endpoint cannot
            // be claimed as a refuge even if the distant lake is finite.
            for(const auto boundary:{route.points[*first_cut],
                        route.points[*last_cut+1]}) {
                double v=0;
                if(!after(boundary.x,boundary.y,boundary.z,v) ||
                   v<=cutoff) {
                    out.reason="DFL4_B: cut has no SDF-clear end face";
                    return false;
                }
            }
            if(!out.has_topology_patch) {
                out.has_topology_patch=true;
                out.topology_patch.expected_epoch=core_.topology_epoch();
                out.topology_patch.terrain_revision=rev+1;
            }
            out.topology_patch.link_seals.push_back({
                route.id,*first_cut,*last_cut,0.5,
                transport.portal.source,transport.portal.destination});
            out.touches_water=true;
        }
        return true;
    }

    // Non-mutating virtual VoxelTool CSG: reject UNKNOWN, severed wet
    // components, covered live endpoint or insufficient displacement space
    // BEFORE the real terrain command. Successful preparation transfers only
    // already-owned integer litres after the accepted terrain revision.
    void preview_wet_construction(const Route& route,WorldPoint edit,
                                  double radius,std::uint64_t rev,
                                  SdfAuthority& sdf,Preflight& out) const {
        if(!domain_survey_mode_ || route.domain_slices.empty() ||
           route.capacity_dirty) {
            out.reason="DFL4_B: wet construction awaits current SDF domain";
            return;
        }
        const auto& edge=core_.link(route.id);
        const auto& basin=core_.reservoir(edge.portal.destination);
        if(basin.type!=ReservoirType::Finite) {
            out.reason="DFL4_B: finite basin required";return;
        }
        const auto raw=[&](double x,double y,double z,double& value) {
            return sdf.sample({x,y,z},rev,value);
        };
        VirtualPostEditSdf post(raw,
            VirtualBrush{edit.x,edit.y,edit.z,radius,true});
        const WorldPoint tip=route.points.back();
        double tip_sdf=0;
        if(!post(tip.x,tip.y,tip.z,tip_sdf) || tip_sdf<=0.16) {
            out.reason="DFL4_B: occupied inlet endpoint would be solid";
            return;
        }
        const auto upstream=[&](double x,double y,double z) {
            const WorldPoint p{x,y,z};
            if(std::hypot(x-route.lake_center.x,
                          z-route.lake_center.z)<recipe_.radius+0.20)
                return true;
            if(length(p-tip)<4.8)return false;
            for(std::size_t i=1;i<route.points.size();++i) {
                const auto a=route.points[i-1],b=route.points[i],v=b-a;
                const auto offset=p-a;
                const double norm=v.x*v.x+v.y*v.y+v.z*v.z;
                if(norm<1e-9)continue;
                const double t=std::clamp(
                    (offset.x*v.x+offset.y*v.y+offset.z*v.z)/norm,0.0,1.0);
                if(length(p-(a+v*t))<1.05)return true;
            }
            return false;
        };
        // Use precisely the same SDF floor crossing and vertical
        // resolution as the post-edit authoritative certificate. Using
        // the OLD floor in the preflight falsely overstated capacity and
        // could otherwise discover an overflow after VoxelTools mutated.
        double bottom=tip.y;
        double air_sdf=tip_sdf;
        double last_air_y=tip.y;
        bool solid_floor=false;
        for(int j=1;j<=32;++j) {
            const double y=tip.y-0.5*j;
            double value=0;
            if(!post(tip.x,y,tip.z,value)) {
                out.reason="DFL4_B: post-CSG floor SDF UNKNOWN";
                return;
            }
            if(value>0.16) {
                last_air_y=y;
                air_sdf=value;
                continue;
            }
            if(value>-0.12)continue;
            const double fraction=std::clamp(
                air_sdf/(air_sdf-value),0.0,1.0);
            bottom=last_air_y-(last_air_y-y)*fraction+0.20;
            double clear=0;
            if(!post(tip.x,bottom,tip.z,clear)) {
                out.reason="DFL4_B: crossing sample UNKNOWN";
                return;
            }
            if(clear<=0.16)bottom=last_air_y;
            if(!post(tip.x,bottom,tip.z,clear) || clear<=0.16) {
                out.reason="DFL4_B: projected floor not air";
                return;
            }
            solid_floor=true;
            break;
        }
        if(!solid_floor) {
            out.reason="DFL4_B: post-CSG receiver has no certified floor";
            return;
        }
        const double upper=recipe_.head-0.08;
        const double spacing=upper-bottom<2.0?0.50:0.75;
        const double prior_spacing=route.domain_spacing_m;
        if(upper-bottom<spacing) {
            out.reason="DFL4_B: post-CSG shallow basin not measurable";
            return;
        }
        auto next=survey_local_domain(
            route.receiver.x,route.receiver.z,
            bottom,upper,spacing,11,4096,post,upstream,basin.head());
        // A finite bowl with an SDF-certified physical rock spill lip
        // necessarily has an OPEN outlet at the head horizon. Rejecting
        // all open_boundary domains made every valid spill basin impossible
        // to edit with solid, even when its rock crest was measured.
        // DomainCertificate::certified() already rejects UNKNOWN and open
        // work horizons WITHOUT a physically measured sill.
        if(!next.certified()) {
            out.reason="DFL4_B: post-CSG basin unresolved "+next.state;
            return;
        }
        // A wet cell still free but no longer connected to the saved basin
        // would require a real split owner. Never teleport its litres away.
        std::set<DomainCell> connected(
            next.wet_connected_cells.begin(),
            next.wet_connected_cells.end());
        if(basin.litres>0 && connected.empty()) {
            out.reason="DFL4_B: wet domain below local SDF survey resolution";
            return;
        }
        const auto belongs=[&](WorldPoint p)->bool {
            const DomainCell grid_anchor{
                static_cast<int>(std::llround(
                    (p.x-route.receiver.x)/spacing)),
                static_cast<int>(std::llround(
                    (p.y-bottom)/spacing-0.5)),
                static_cast<int>(std::llround(
                    (p.z-route.receiver.z)/spacing))
            };
            for(int dx=-1;dx<=1;++dx)
                for(int dy=-1;dy<=1;++dy)
                    for(int dz=-1;dz<=1;++dz) {
                        const DomainCell cell{
                            grid_anchor.x+dx,grid_anchor.y+dy,grid_anchor.z+dz};
                        if(!connected.contains(cell))continue;
                        const WorldPoint center{
                            route.receiver.x+spacing*cell.x,
                            bottom+spacing*(cell.y+0.5),
                            route.receiver.z+spacing*cell.z};
                        if(length(center-p)>spacing*1.55)continue;
                        bool clear=true;
                        for(double t:{0.25,0.5,0.75}) {
                            const auto v=p+(center-p)*t;
                            double sdf_value=0;
                            if(!post(v.x,v.y,v.z,sdf_value) ||
                               sdf_value<=0.16) {
                                clear=false;break;
                            }
                        }
                        if(clear)return true;
                    }
            return false;
        };
        bool splitting=false;
        for(const auto& layer:route.domain_slices) {
            if(layer.head>basin.head()+prior_spacing*0.5)break;
            for(const auto& [x,z]:layer.centers_xz) {
                const WorldPoint p{x,layer.head-prior_spacing*0.5,z};
                double value=0;
                if(!post(p.x,p.y,p.z,value)) {
                    out.reason="DFL4_B: disconnected wet cell UNKNOWN";
                    return;
                }
                if(value>0.16 && !belongs(p))
                    splitting=true;
            }
        }
        if(splitting) {
            // Partition the already owned, previously wet SDF domain,
            // not a fabricated volume grid. The result contains the
            // original owner plus explicit child owners with deterministic
            // volume distribution at the shared pre-edit water head.
            const auto part=partition_old_wet_footprint(
                route.domain_slices,route.receiver.x,route.receiver.z,
                route.certificate_bottom_m,spacing,basin.head(),
                8192,post);
            if(!part.known() || part.components.empty() ||
               part.components.size()>16) {
                out.reason="DFL4_B: SDF partition UNKNOWN or over budget "+part.state;
                return;
            }
            if(part.components.size()==1) {
                // An old head-height SDF cell may drop outside the new
                // tip-anchored flood grid because its floor shifted by
                // construction, even though the post-CSG wet air remains
                // ONE connected owner. Check an actual common 3D sample
                // before treating this as a split. Never create an owner
                // from a false-negative membership test.
                bool common=false;
                for(const auto& layer:part.components.front().slices) {
                    for(const auto& [x,z]:layer.centers_xz) {
                        const WorldPoint p{
                            x,layer.head-prior_spacing*0.5,z};
                        if(belongs(p)) {
                            common=true;break;
                        }
                    }
                    if(common)break;
                }
                if(!common) {
                    out.reason="DFL4_B: old wet component isolated from certified inlet";
                    return;
                }
                splitting=false; // normal capacity/displacement transaction
            }
            if(splitting) {
            std::size_t keep=0;
            double nearest=std::numeric_limits<double>::infinity();
            for(std::size_t i=0;i<part.components.size();++i) {
                const auto& component=part.components[i];
                const double d=std::hypot(
                    component.center_x-tip.x,component.center_z-tip.z);
                if(d<nearest) {nearest=d;keep=i;}
            }
            if(nearest>spacing*5.0) {
                out.reason="DFL4_B: no component at certified inlet";
                return;
            }
            const auto allocation=apportion_partition(part,basin.litres);
            if(!allocation.valid) {
                out.reason="DFL4_B: cannot conserve partition litres";
                return;
            }
            const auto& source=core_.reservoir(route.source);
            if(allocation.displacement>0 &&
               (source.type!=ReservoirType::Finite ||
                source.free_litres()<allocation.displacement)) {
                out.reason="DFL4_B: displaced split volume lacks linked refuge";
                return;
            }
            PartitionDelta delta{basin.id,part.components[keep],{}};
            TopologyPatch patch;
            patch.expected_epoch=core_.topology_epoch();
            patch.terrain_revision=rev+1;
            patch.resizes.push_back({basin.id,
                part.components[keep].capacity});
            for(std::size_t i=0;i<part.components.size();++i) {
                if(i==keep)continue;
                const Id id=basin.id+":split:"+std::to_string(rev+1)+
                    ":"+std::to_string(i);
                patch.creates.push_back({
                    id,basin.material_id,part.components[i].capacity});
                if(allocation.assigned[i]>0)
                    patch.transfers.push_back({
                        basin.id,id,allocation.assigned[i]});
                delta.children.emplace_back(id,part.components[i]);
            }
            if(allocation.displacement>0)
                patch.transfers.push_back({
                    basin.id,route.source,allocation.displacement});
            // Any CSG pressure displacement in the attached corridor
            // must be included in the SAME topology epoch. Combined
            // capacity is verified later by Core::apply_topology.
            for(const auto& section:out.topology_patch.segment_resizes)
                patch.segment_resizes.push_back(section);
            for(const auto& cut:out.topology_patch.link_seals)
                patch.link_seals.push_back(cut);
            out.topology_patch=std::move(patch);
            out.partition_delta=std::move(delta);
            out.has_topology_patch=true;
            out.allowed=true;
            out.reason="DFL4_B: SDF-connected partitions and exact integer split";
            return;
            }
        }
        const auto displaced=classify_capacity_displacement(
            basin.litres,next);
        TopologyPatch transaction;
        transaction.expected_epoch=core_.topology_epoch();
        transaction.terrain_revision=rev+1;
        transaction.resizes.push_back({
            basin.id,CapacityCurve(next.capacity)});
        if(displaced.required_relocation>0) {
            const auto& source=core_.reservoir(route.source);
            if(source.type!=ReservoirType::Finite ||
               source.material_id!=basin.material_id ||
               source.free_litres()<displaced.required_relocation) {
                out.reason="DFL4_B: displaced water has no safe capacity";
                return;
            }
            transaction.transfers.push_back({
                basin.id,source.id,displaced.required_relocation});
        }
        // Combine basin CSG capacity with any local link-section changes:
        // together they must fit and be committed in one topology epoch.
        if(out.has_topology_patch) {
            for(const auto& section:out.topology_patch.segment_resizes)
                transaction.segment_resizes.push_back(section);
            for(const auto& cut:out.topology_patch.link_seals)
                transaction.link_seals.push_back(cut);
            Litres added_to_basin=0;
            // Core::prepare_topology finally validates the exact
            // parcel-by-parcel split and post-CSG finite owner capacities.
            // This local bound includes all inflight FIFO assigned to B;
            // it may conservatively reject a cut with insufficient storage.
            for(const auto& cut:transaction.link_seals) {
                if(cut.downstream_refuge==basin.id)
                    added_to_basin=checked_sum(added_to_basin,
                        core_.link(cut.link_id).volume_litres);
            }
            for(const auto& section:transaction.segment_resizes) {
                if(section.refuge!=basin.id)continue;
                const auto& old=core_.link(section.link_id)
                    .segments.at(section.index);
                if(old.litres>section.capacity)
                    added_to_basin=checked_sum(added_to_basin,
                        old.litres-section.capacity);
            }
            const Litres needed=std::max<Litres>(0,
                checked_sum(basin.litres,added_to_basin)-
                next.capacity.back().litres);
            if(needed>displaced.required_relocation) {
                const Litres extra=needed-displaced.required_relocation;
                auto& source=core_.reservoir(route.source);
                if(source.type!=ReservoirType::Finite ||
                   source.free_litres()<
                       checked_sum(needed,static_cast<Litres>(0))) {
                    out.reason="DFL4_B: combined receiver+FIFO remap overflows";
                    return;
                }
                if(transaction.transfers.empty())
                    transaction.transfers.push_back({basin.id,source.id,extra});
                else transaction.transfers.front().litres=
                    checked_sum(transaction.transfers.front().litres,extra);
            }
        }
        out.topology_patch=std::move(transaction);
        out.has_topology_patch=true;
        out.allowed=true;
        out.reason="DFL4_B: post-CSG capacity/continuity proven";
    }

    bool source_exists(const Id& id) const {
        try {(void)core_.reservoir(id);return true;}
        catch(const std::out_of_range&){return false;}
    }
    // DFL4-D: interpolate from NINE independently certified SDF surface
    // samples, not just four outer corners. Each 0.75m ownership cell is
    // subdivided into four 0.375m contour patches. A rock sheet through the
    // centre of a visually open corner-only quad must NOT be painted blue.
    // Geometry-only on revision/head change, never solver cells or mass.
    static bool append_sdf_surface_quad(
            std::vector<WorldPoint>& result,double x,double z,
            double half,double head,SdfAuthority& sdf,
            std::uint64_t revision,std::size_t& probes) {
        struct Sample {WorldPoint p;double sdf=0;};
        std::array<Sample,9> nodes;
        for(int j=0;j<3;++j)for(int i=0;i<3;++i) {
            auto& node=nodes[static_cast<std::size_t>(j*3+i)];
            node.p={x-half+half*i,head+0.025,z-half+half*j};
            ++probes;
            if(!sdf.sample({node.p.x,head-0.04,node.p.z},
                           revision,node.sdf))
                return false;
        }
        constexpr double cutoff=0.16;
        for(int j=0;j<2;++j)for(int i=0;i<2;++i) {
            const auto index=[&](int col,int row)->std::size_t {
                return static_cast<std::size_t>(row*3+col);
            };
            const std::array<Sample,4> ring={{
                nodes[index(i,j)],nodes[index(i+1,j)],
                nodes[index(i+1,j+1)],nodes[index(i,j+1)]}};
            std::vector<WorldPoint> poly;
            for(std::size_t k=0;k<ring.size();++k) {
                const auto& a=ring[k];
                const auto& b=ring[(k+1)%ring.size()];
                const bool inside_a=a.sdf>cutoff;
                const bool inside_b=b.sdf>cutoff;
                if(inside_a)poly.push_back(a.p);
                if(inside_a!=inside_b) {
                    const double div=b.sdf-a.sdf;
                    if(std::abs(div)<1e-12)continue;
                    const double t=std::clamp(
                        (cutoff-a.sdf)/div,0.0,1.0);
                    poly.push_back(a.p+(b.p-a.p)*t);
                }
            }
            // Midpoint and centroid checks are a second independent
            // proof against a thin rock sheet between air vertices.
            for(std::size_t k=1;k+1<poly.size();++k) {
                const auto a=poly[0],b=poly[k],d=poly[k+1];
                const std::array<WorldPoint,4> checks={{
                    (a+b+d)*(1.0/3.0),
                    (a+b)*0.5,(b+d)*0.5,(d+a)*0.5}};
                bool safe=true;
                for(const auto& check:checks) {
                    double solid=0;
                    ++probes;
                    if(!sdf.sample({check.x,head-0.04,check.z},
                                   revision,solid))
                        return false;
                    if(solid<=cutoff) {safe=false;break;}
                }
                if(!safe)continue;
                result.insert(result.end(),{a,b,d});
            }
        }
        return true;
    }
    // Source-of-truth SDF at the actual owner head; no disc scaled by
    // litres, no render cells owning fluid and no invisible patched source.
    bool refresh_domain_surface(Route& route,SdfAuthority& sdf,
                                std::uint64_t rev) {
        if(route.domain_slices.empty() || !route.certified)return false;
        const auto& link=core_.link(route.id);
        const auto& basin=core_.reservoir(link.portal.destination);
        const auto head=basin.head();
        std::vector<WorldPoint> triangles;
        if(basin.litres>0) {
            const DomainFootprint* slice=&route.domain_slices.front();
            for(const auto& candidate:route.domain_slices) {
                if(candidate.head<=head+0.25)
                    slice=&candidate;
                else break;
            }
            const double half=route.domain_spacing_m*0.5;
            triangles.reserve(slice->centers_xz.size()*24);
            for(const auto& [x,z]:slice->centers_xz) {
                if(!append_sdf_surface_quad(
                        triangles,x,z,half,head,sdf,rev,
                        route.discovery_probes)) {
                    route.unavailable=true;
                    route.certificate_state="surface_sdf_unknown";
                    return false;
                }
            }
        }
        route.domain_surface_triangles.swap(triangles);
        route.domain_surface_head=head;
        route.domain_surface_revision=rev;
        route.unavailable=false;
        return true;
    }
    // Confirm a local terminal depression by its SDF floor and measured
    // radial sections. The upstream direction is intentionally connected to
    // the link; a downstream or lateral opening is NOT a bounded receiver.
    // This is one finite, local catchment (DFL3), not DFL4 graph topology.
    bool certify_local_receiver(Route& route,SdfAuthority& sdf,
                                std::uint64_t rev) {
        if(route.points.size()<2)return false;
        const auto end=route.points.back();
        // DFL4-R: the receiving depression may start immediately inside
        // the procedural shore band. Detect physical descent, not radius.
        // A same-level submerged annex is not an independent basin.
        const double source_head=core_.reservoir(route.source).head();
        if(end.y>=source_head-0.65)return false;
        const auto sample=[&](WorldPoint p,double& value)->bool {
            ++route.discovery_probes;
            if(!sdf.sample(p,rev,value)) {
                route.unavailable=true;
                route.certificate_state="receiver_unknown";
                return false;
            }
            return true;
        };
        double bottom=end.y;
        double air_sdf=0;
        if(!sample(end,air_sdf) || air_sdf<=0.16) {
            route.certificate_state="receiver_floor_not_air";return false;
        }
        double last_air_y=end.y;
        bool solid_floor=false;
        for(int j=1;j<=32;++j) {
            const auto p=WorldPoint{end.x,end.y-0.5*j,end.z};
            double value=0;
            if(!sample(p,value))return false;
            if(value>0.16) {
                // Keep the nearest positively certified air sample.
                last_air_y=p.y;air_sdf=value;
                continue;
            }
            if(value>-0.12)continue; // boundary transition, not a floor
            const double length_to_floor=last_air_y-p.y;
            const double fraction=std::clamp(
                air_sdf/(air_sdf-value),0.0,1.0);
            const double crossing=last_air_y-length_to_floor*fraction;
            bottom=crossing+0.20;
            double confirmed=0;
            if(!sample({end.x,bottom,end.z},confirmed))return false;
            if(confirmed<=0.16)bottom=last_air_y;
            if(!sample({end.x,bottom,end.z},confirmed))return false;
            if(confirmed<=0.16) {
                route.certificate_state="receiver_floor_clearance";return false;
            }
            solid_floor=true;break;
        }
        if(!solid_floor) {route.certificate_state="receiver_no_floor";return false;}
        if(route.certified && !route.capacity_shrink_pending &&
           route.certificate_bottom_m<bottom) {
            // Removal-only CSG cannot turn a previously certified clear
            // sample into solid. The next SDF ray sometimes crosses a
            // different thin pocket and chooses a HIGHER floor, silently
            // dropping older wet arms from the sampled domain. Preserve
            // the deeper, independently rechecked original floor when
            // surveying connected excavations; solid construction must
            // always use the newly measured post-CSG floor instead.
            double old_floor_sdf=0;
            if(!sample({end.x,route.certificate_bottom_m,end.z},
                       old_floor_sdf))
                return false;
            if(old_floor_sdf>0.16)
                bottom=route.certificate_bottom_m;
            else {
                route.certificate_state=
                    "receiver_prior_floor_ambiguous_after_carve";
                route.unavailable=true;
                return false;
            }
        }
        std::vector<CapacityPoint> capacity{{bottom,0}};
        double min_radius=0.25;
        std::vector<DomainFootprint> pending_slices;
        std::vector<std::array<WorldPoint,2>> pending_spill_edges;
        double pending_spacing=route.domain_spacing_m;
        double pending_spill_head=route.spill_head_m;
        bool pending_domain=false;
        if(domain_survey_mode_) {
            const double upper=source_head-0.08;
            const double spacing=upper-bottom<2.0?0.50:0.75;
            if(upper-bottom<spacing) {
                route.certificate_state="domain_shallow_unresolved";
                return false;
            }
            // G3: exclude only previously owned 3D source capacity, not
            // a procedural 45m disc around any spill opening.
            // The 0.25m SDF quantization is a cached geometric ownership
            // query. It carries NO fluid state and never gets ticked.
            std::set<std::tuple<int,int,int>> source_cells;
            constexpr double quant=4.0;
            for(const auto& [key,known]:routes_) {
                (void)key;
                if(!known.certified||known.domain_slices.empty())continue;
                if(core_.link(known.id).portal.destination!=route.source)
                    continue;
                for(const auto& slice:known.domain_slices)
                    for(const auto& [x,z]:slice.centers_xz)
                        source_cells.emplace(
                            static_cast<int>(std::llround(x*quant)),
                            static_cast<int>(std::llround(slice.head*quant)),
                            static_cast<int>(std::llround(z*quant)));
            }
            const bool pristine_owner=route.source==
                recipe_.reservoir_id(route.lake_center.x,
                                     route.lake_center.z);
            const auto upstream=[&](double x,double y,double z) {
                const WorldPoint p{x,y,z};
                if(pristine_owner) {
                    const double layer=y-(recipe_.head-recipe_.depth);
                    const double dx=x-route.lake_center.x;
                    const double dz=z-route.lake_center.z;
                    const double r2=dx*dx+dz*dz;
                    if(layer>0&&layer<=recipe_.depth&&
                       r2>=recipe_.island_radius*recipe_.island_radius&&
                       r2<=recipe_.radius*recipe_.radius*
                         std::clamp(layer/recipe_.depth,0.0,1.0))
                        return true;
                }
                const int qx=static_cast<int>(std::llround(x*quant));
                const int qy=static_cast<int>(std::llround(y*quant));
                const int qz=static_cast<int>(std::llround(z*quant));
                for(int dy=-2;dy<=2;++dy)
                    for(int dx=-2;dx<=2;++dx)
                        for(int dz=-2;dz<=2;++dz)
                            if(source_cells.contains({
                                qx+dx,qy+dy,qz+dz}))
                                return true;
                if(length(p-end)<4.8)return false;
                for(std::size_t i=1;i<route.points.size();++i) {
                    const auto a=route.points[i-1],b=route.points[i];
                    const auto v=b-a,offset=p-a;
                    const double norm=v.x*v.x+v.y*v.y+v.z*v.z;
                    if(norm<1e-9)continue;
                    const double t=std::clamp(
                        (offset.x*v.x+offset.y*v.y+offset.z*v.z)/norm,
                        0.0,1.0);
                    if(length(p-(a+v*t))<1.05)return true;
                }
                return false;
            };
            // G3: a known open boundary at the current survey horizon
            // is a signal to acquire the next local ring, not an outlet
            // or a fictitious basin wall. Expand only on these states,
            // respecting the certified SDF/midpoint and bounded budget.
            DomainCertificate result;
            for(const int radius:{11,17,24}) {
                result=survey_local_domain(
                    end.x,end.z,bottom,upper,spacing,radius,8192,
                    [&](double x,double y,double z,double& value) {
                        return sample({x,y,z},value);
                    },upstream);
                if(result.certified()||result.unknown)break;
                const bool needs_more=
                    result.state=="domain_unbounded_at_floor" ||
                    result.state=="domain_horizon_without_physical_sill" ||
                    result.state=="domain_work_budget";
                if(!needs_more)break;
            }
            if(!result.certified()) {
                route.certificate_state=result.state;
                route.unavailable=result.unknown;
                return false;
            }
            capacity=result.capacity;
            pending_slices=result.slices;
            for(const auto& edge:result.spill_edges)
                pending_spill_edges.push_back({
                    WorldPoint{edge[0],edge[1],edge[2]},
                    WorldPoint{edge[3],edge[4],edge[5]}});
            pending_spacing=spacing;
            pending_spill_head=result.spill_head_m;
            pending_domain=true;
            for(const auto& slice:result.slices) {
                for(const auto& [x,z]:slice.centers_xz)
                    min_radius=std::max(min_radius,
                        std::hypot(x-end.x,z-end.z));
            }
        } else {
            // Historical DFL3.2 local ring remains only while the new
            // event-driven domain classifier is separately under test.
            const double upper=std::min(source_head-0.25,bottom+2.0);
            if(upper-bottom<0.9) {
                route.certificate_state="receiver_shallow";return false;
            }
            const auto delta=route.points.back()-route.points[route.points.size()-2];
            const double hlen=std::hypot(delta.x,delta.z);
            const WorldPoint forward=hlen>0.01?
                WorldPoint{delta.x/hlen,0,delta.z/hlen} : route.direction;
            const WorldPoint side{-forward.z,0,forward.x};
            constexpr double pi=3.14159265358979323846;
            constexpr int sectors=8;
            constexpr int levels=4;
            Litres volume=0;
            min_radius=7.0;
            for(int h=1;h<=levels;++h) {
                const double y=bottom+(upper-bottom)*h/levels;
                double central=0;
                if(!sample({end.x,y,end.z},central))return false;
                if(central<=0.16) {
                    route.certificate_state="receiver_center_solid";return false;
                }
                std::array<double,sectors> radii{};
                int closed=0;
                for(int k=0;k<sectors;++k) {
                    const double a=2*pi*static_cast<double>(k)/sectors;
                    const auto direction=forward*std::cos(a)+side*std::sin(a);
                    double furthest=0.25;
                    bool hit_solid=false;
                    for(int j=1;j<=7;++j) {
                        const auto p=WorldPoint{end.x+direction.x*j,
                                                y,end.z+direction.z*j};
                        double value=0;
                        if(!sample(p,value))return false;
                        if(value<=0.12) {hit_solid=true;break;}
                        furthest=static_cast<double>(j);
                    }
                    if((k<3 || k>5) && hit_solid)++closed;
                    if(k>=3 && k<=5)furthest=std::min(furthest,2.0);
                    radii[k]=furthest;
                    if(h==levels)min_radius=std::min(min_radius,furthest);
                }
                if(closed<5) {
                    route.certificate_state="receiver_open_boundary";
                    return false;
                }
                double area=0;
                for(int k=0;k<sectors;++k)
                    area+=0.5*std::sin(2*pi/sectors)*
                          radii[k]*radii[(k+1)%sectors];
                const double dh=(upper-bottom)/levels;
                const Litres added=static_cast<Litres>(
                    std::llround(std::max(0.0,area)*dh*1000.0));
                if(added<=0) {
                    route.certificate_state="receiver_zero_capacity";return false;
                }
                volume=checked_sum(volume,added);
                capacity.push_back({y,volume});
            }
        }
        // A real, bounded SDF depression is a valid receiver even when it
        // fits within a few ordinary 1.5m brushes. Do not impose a minimum
        // radius, 24m path, or fabricated fixed litre capacity. Its sampled
        // ring, floor and integral C(h) determine ownership. A short edit
        // quiescence (below) prevents claiming it mid-gesture.
        if(!route.certified && core_.reservoir_count()>=128) {
            route.certificate_state="receiver_budget";return false;
        }
        // A normal user brush gesture is a sequence of 1.5m strokes.
        // Keep a geometrically eligible pocket provisional until that
        // sequence becomes quiescent. The inlet continues to debit/advance
        // immediately; only finite basin ownership is delayed, preventing
        // DFL4-only remapping while the player is still sculpting it.
        constexpr std::uint64_t quiet_ticks=16; // 0.8s at Core 20Hz
        if(tick_counter_-route.last_edit_tick<quiet_ticks) {
            route.certificate_state="receiver_stabilizing";
            return false;
        }
        if(route.certified) {
            const Id receiver=core_.link(route.id).portal.destination;
            const auto& old=core_.reservoir(receiver);
            const CapacityCurve latest(std::move(capacity));
            const bool built_solid=route.capacity_shrink_pending;
            TopologyPatch tx;
            tx.expected_epoch=core_.topology_epoch();
            tx.terrain_revision=rev;
            const CapacityCurve resized=built_solid?latest:
                conservative_capacity_union(old.capacity,latest);
            tx.resizes.push_back({receiver,resized});
            if(old.litres>resized.maximum()) {
                // Any water admitted during the post-brush quiet period is
                // still owned by the receiver. Re-home the exact surplus
                // through its SDF-certified link, never erase or clamp it.
                // If the source lacks space, defer this capacity revision:
                // the integer ledger stays intact and admission pauses.
                const Litres displaced=old.litres-resized.maximum();
                const auto& source=core_.reservoir(route.source);
                bool path_open=true;
                for(std::size_t i=1;i<route.points.size();++i) {
                    const auto a=route.points[i-1],b=route.points[i];
                    for(const double t:{0.0,0.25,0.5,0.75,1.0}) {
                        const auto p=a+(b-a)*t;
                        double v=0;
                        if(!sample(p,v) || v<=0.16) {
                            path_open=false;break;
                        }
                    }
                    if(!path_open)break;
                }
                if(!path_open || source.type!=ReservoirType::Finite ||
                   source.material_id!=old.material_id ||
                   source.free_litres()<displaced) {
                    route.certificate_state=
                        "receiver_resize_waits_for_conservative_refuge";
                    route.unavailable=true;
                    core_.set_portal_open(route.id,false);
                    return false;
                }
                tx.transfers.push_back({
                    receiver,route.source,displaced});
            }
            try {
                core_.validate_topology(tx);
                core_.apply_topology(tx);
            } catch(const std::exception&) {
                route.certificate_state=
                    "receiver_resize_rejected_before_owner_commit";
                route.unavailable=true;
                core_.set_portal_open(route.id,false);
                return false;
            }
            if(pending_domain) {
                route.domain_slices=std::move(pending_slices);
                route.spill_edges=std::move(pending_spill_edges);
                route.domain_spacing_m=pending_spacing;
                route.spill_head_m=pending_spill_head;
                route.domain_revision=rev;
                route.domain_surface_revision=0;
            }
            route.receiver_radius_m=std::max(route.receiver_radius_m,
                                              min_radius*0.9);
            route.certificate_bottom_m=built_solid?
                bottom:std::min(route.certificate_bottom_m,bottom);
            route.capacity_shrink_pending=false;
            route.unavailable=false;
            route.certificate_state="receiver_resized_conservative";
            return true;
        }
        if(pending_domain) {
            route.domain_slices=std::move(pending_slices);
            route.spill_edges=std::move(pending_spill_edges);
            route.domain_spacing_m=pending_spacing;
            route.spill_head_m=pending_spill_head;
            route.domain_revision=rev;
            route.domain_surface_revision=0;
        }
        route.certificate_bottom_m=bottom;
        route.certificate_position=end;
        route.certificate_probe_sdf=1.0;
        route.receiver=end;
        route.receiver_radius_m=std::max(0.20,min_radius*0.9);
        const Id receiver=route.id+":receiver";
        core_.add_finite(receiver,"hydro:water",
            CapacityCurve(std::move(capacity)),0,rev);
        core_.certify_endpoint(route.id,receiver);
        route.certified=true;route.unavailable=false;
        route.certificate_state="certified_geometric_receiver";
        return true;
    }
    // A bounded 3D breadth-first lookahead chooses a *reachable* downstream
    // direction. Unlike the old one-step greedy walker, it does not spiral
    // around a brush crater or append a detour through already wet links.
    // All candidate nodes and every edge midpoint are checked against the
    // current VoxelTool SDF. The search only keeps its local frontier for
    // this event; it neither streams terrain nor simulates grid-cell liquid.
    // DFL4-R G1: ordinary 1.5m terrain carve can enlarge the *existing*
    // lake without inventing a transport link or a second basin. Revisioned
    // air, connection to source, closed bounds, non-overlap, C(h), and integer
    // ownership are checked before the Core topology commit.
    std::size_t survey_direct_annex(WorldPoint edit,const Id& source,
                                    double brush_radius,SdfAuthority& sdf,
                                    std::uint64_t rev,bool& unknown) {
        const double cx=StaticRecipe::cell(edit.x,recipe_.period)*
                         recipe_.period+recipe_.center_x;
        const double cz=StaticRecipe::cell(edit.z,recipe_.period)*
                         recipe_.period+recipe_.center_z;
        const double current_head=source_exists(source)?
            core_.reservoir(source).head():recipe_.head;
        const auto original=[&](double x,double y,double z) {
            const double delta=y-(recipe_.head-recipe_.depth);
            if(delta<=0 ||delta>recipe_.depth)return false;
            const double dx=x-cx,dz=z-cz;
            const double r2=dx*dx+dz*dz;
            const double portion=std::clamp(
                delta/recipe_.depth,0.0,1.0);
            return r2>=recipe_.island_radius*recipe_.island_radius &&
                   r2<=recipe_.radius*recipe_.radius*portion;
        };
        // The edit centre can already lie inside pristine water. Probe
        // the six local brush directions for NEW air beyond the old
        // capacity mask, without treating the old source as a giant
        // annex component. UNKNOWN remains fail-closed.
        const std::array<WorldPoint,6> axes={{
            {1,0,0},{-1,0,0},{0,-1,0},{0,1,0},
            {0,0,1},{0,0,-1}
        }};
        WorldPoint seed=edit;
        bool outside=false;
        std::size_t candidate_probes=0;
        for(const auto& axis:axes) {
            const auto p=edit+axis*(brush_radius*0.75);
            if(original(p.x,p.y,p.z))continue;
            double v=0;
            ++candidate_probes;
            if(!sdf.sample(p,rev,v)) {
                unknown=true;return candidate_probes;
            }
            if(v>0.16) {
                seed=p;outside=true;break;
            }
        }
        if(!outside)return candidate_probes;
        const auto shape=survey_connected_annex(
            seed.x,seed.y,seed.z,current_head,
            [&](double x,double y,double z,double& result) {
                return sdf.sample({x,y,z},rev,result);
            },original);
        unknown=shape.unknown;
        annex_last_state_=shape.state;
        annex_last_probes_=shape.probes+candidate_probes;
        annex_last_revision_=rev;
        if(!shape.certified())return shape.probes+candidate_probes;
        // Do not materialize pristine mass before geometry proves the
        // added volume is connected and outside the old static domain.
        if(!source_exists(source))
            add_pristine_lake(core_,recipe_,cx,cz);
        const auto& owner=core_.reservoir(source);
        const auto known=annex_cells_.find(source);
        const std::map<AnnexCell,Litres> empty;
        const auto enlarged=enlarged_annex_curve(owner.capacity,
            known==annex_cells_.end()?empty:known->second,shape);
        if(enlarged.maximum()>owner.capacity.maximum()) {
            TopologyPatch tx;
            tx.expected_epoch=core_.topology_epoch();
            tx.terrain_revision=rev;
            tx.resizes.push_back({source,enlarged});
            core_.validate_topology(tx);
            core_.apply_topology(tx);
            ++absorbed_annexes_;
            annex_last_state_="direct_annex_committed";
            annex_last_revision_=rev;
            annex_mesh_stamps_.erase(source);
        }
        auto& saved=annex_cells_[source];
        for(const auto& [cell,volume]:shape.new_air) {
            auto i=saved.find(cell);
            if(i==saved.end() ||i->second<volume)saved[cell]=volume;
        }
        return shape.probes+candidate_probes;
    }
    // DFL4-R G5: bounded per-frame meshing from SDF-certified annex
    // occupancy. Geometry has no water state; Core remains sole ledger.
    // On a terrain/head change the stale mesh is evicted immediately and
    // newly SDF-probed tiles publish only when the local job is complete.
    void refresh_annex_surfaces(SdfAuthority& sdf,std::uint64_t rev,
                               std::size_t& used) {
        constexpr double spacing=0.75;
        constexpr std::size_t max_sites_per_frame=24;
        std::size_t remaining=max_sites_per_frame;
        for(const auto& [owner,cells]:annex_cells_) {
            if(!remaining)break;
            const auto& reservoir=core_.reservoir(owner);
            const double head=reservoir.head();
            const auto prior=annex_mesh_stamps_.find(owner);
            const bool fresh=prior!=annex_mesh_stamps_.end() &&
                prior->second.first==rev &&
                std::abs(prior->second.second-head)<0.15;
            if(fresh && !annex_mesh_jobs_.contains(owner))continue;
            auto job_it=annex_mesh_jobs_.find(owner);
            if(job_it==annex_mesh_jobs_.end() ||
               job_it->second.revision!=rev ||
               std::abs(job_it->second.head-head)>=0.15) {
                AnnexMeshJob job;
                job.revision=rev;job.head=head;
                std::set<std::pair<int,int>> unique;
                for(const auto& [cell,volume]:cells)
                    if(volume>0 &&
                       cell.y*spacing-spacing*0.5<head)
                        unique.emplace(cell.x,cell.z);
                job.sites.assign(unique.begin(),unique.end());
                annex_surfaces_.erase(owner);
                job_it=annex_mesh_jobs_.insert_or_assign(
                    owner,std::move(job)).first;
            }
            auto& job=job_it->second;
            while(job.next<job.sites.size() && remaining) {
                const auto [x,z]=job.sites[job.next];
                const auto clipped=sample_water_surface_tile_refined(
                    x*spacing,z*spacing,head,spacing,
                    [&](SurfacePoint p,double& v) {
                        return sdf.sample({p.x,p.y,p.z},rev,v);
                    });
                used+=clipped.probes;
                if(clipped.state==SurfaceTileState::Unknown)return;
                // The original DFL1 lake draws every radial-mask
                // pixel already owned by this finite source. Never render
                // a second translucent surface over it (GPU evidence
                // showed a bright rectangular overlay at the shore).
                const double site_x=x*spacing,site_z=z*spacing;
                const auto cx=recipe_.center_x+
                    recipe_.period*StaticRecipe::cell(
                        site_x,recipe_.period);
                const auto cz=recipe_.center_z+
                    recipe_.period*StaticRecipe::cell(
                        site_z,recipe_.period);
                const auto exterior=clip_annex_to_exterior(
                    clipped.triangles,cx,cz,recipe_.radius);
                for(const auto& p:exterior)
                    job.triangles.push_back({p.x,p.y,p.z});
                ++job.next;--remaining;
            }
            if(job.next==job.sites.size()) {
                annex_surfaces_[owner]=std::move(job.triangles);
                annex_mesh_stamps_[owner]={rev,head};
                annex_mesh_jobs_.erase(owner);
            }
        }
    }
    // DFL4-R G1: test a same-owner annex with revisioned SDF before
    // deciding that an open-to-source pit is a separate finite receiver.
    // This is an event-only geometry survey; it owns no mass or liquid cells.
    bool queue_connected_annex(Route& route,SdfAuthority& sdf,
                               std::uint64_t rev) {
        if(pending_annex_ ||route.is_spill ||!domain_survey_mode_)
            return false;
        if(route.certified ||route.points.empty())return false;
        const auto& owner=core_.reservoir(route.source);
        if(owner.type!=ReservoirType::Finite)return false;
        const auto p=route.points.back();
        // Recipe identifies which part of the existing lake's C(h) is
        // already counted; SDF remains the authority for real free space.
        const auto initially_owned=[&](double x,double y,double z) {
            const double height=y-(recipe_.head-recipe_.depth);
            if(height<=0 ||height>recipe_.depth)return false;
            const double dx=x-route.lake_center.x;
            const double dz=z-route.lake_center.z;
            const double r2=dx*dx+dz*dz;
            const double depth_fraction=std::clamp(
                height/recipe_.depth,0.0,1.0);
            return r2>=recipe_.island_radius*recipe_.island_radius &&
                   r2<=recipe_.radius*recipe_.radius*depth_fraction;
        };
        const auto survey=survey_connected_annex(
            p.x,p.y,p.z,owner.head(),
            [&](double x,double y,double z,double& value) {
                return sdf.sample({x,y,z},rev,value);
            },initially_owned);
        route.discovery_probes+=survey.probes;
        annex_last_state_=survey.state;
        annex_last_probes_=survey.probes;
        annex_last_revision_=rev;
        if(!survey.certified()) {
            route.certificate_state=survey.state;
            route.unavailable=survey.unknown;
            return false;
        }
        const auto previous=annex_cells_.find(route.source);
        const std::map<AnnexCell,Litres> empty;
        const auto capacity=enlarged_annex_curve(owner.capacity,
            previous==annex_cells_.end()?empty:previous->second,survey);
        const auto link_volume=core_.link(route.id).volume_litres;
        if(link_volume>owner.free_litres()+
                         capacity.maximum()-owner.capacity.maximum()) {
            route.certificate_state="annex_refuge_capacity_pending";
            return false;
        }
        pending_annex_=PendingAnnex{
            route.id,route.source,capacity,survey.new_air};
        annex_last_state_="connected_annex_queued";
        route.certificate_state="annex_connected_same_owner";
        return true;
    }
    // DFL4-R G2: a 64-segment FIFO capacity is a bounded *reach*,
    // never a physical end of the water body. Certify a small, known
    // transit cross-section and open a downstream causal continuation.
    // The intermediate owner starts at zero litres and is fed only from
    // the already-wet upstream FIFO: exact ledger is unchanged.
    void continue_long_reach(Route& route,std::uint64_t rev,
                             GravityProposal proposal,WorldPoint next) {
        const auto tip=route.points.back();
        const auto area=proposal.area_m2;
        ensure(area>0.01 &&area<=128.0,"invalid SDF reach area");
        std::uint64_t code=14695981039346656037ULL;
        const Id identity=route.id+"@"+std::to_string(rev);
        for(const unsigned char c:identity) {
            code^=c;code*=1099511628211ULL;
        }
        const Id relay="dfl4r:reach:"+std::to_string(code);
        const Id new_link="dfl4r:continuation:"+std::to_string(code);
        const Id pending="dfl4r:pending:"+std::to_string(code);
        ensure(!routes_.contains(new_link),"reach continuation collision");
        const auto& old=core_.link(route.id);
        const Id material=old.material_id;
        const auto previous=old.portal.destination;
        const Litres stage_capacity=std::max<Litres>(
            1,static_cast<Litres>(std::llround(area*0.75*1000.0)));
        core_.add_finite(relay,material,
            CapacityCurve({{tip.y-0.15,0},{tip.y+0.60,stage_capacity}}),
            0,rev);
        core_.certify_endpoint(route.id,relay);
        core_.retire_unlinked_boundary(previous);
        core_.add_fixed_head(pending,material,next.y-0.5,rev);
        Portal gate;
        gate.id=new_link;
        gate.source=relay;
        gate.destination=pending;
        gate.material_id=material;
        gate.sill_m=tip.y-0.10;
        gate.area_m2=area;
        gate.max_lps=12000.0;
        OneSegment first({length(next-tip),area,
            std::max(0.0,tip.y-next.y)});
        core_.add_link(new_link,gate,first,false);
        route.certified=true;
        route.reach_relay=true;
        route.certificate_state="gravity_reach_continued";
        route.receiver=tip;
        Route following;
        following.id=new_link;
        following.source=relay;
        following.placeholder=pending;
        following.is_spill=true; // no pristine-source fringe on the relay
        following.autonomous=true;
        following.revision=rev;
        following.lake_center=tip;
        following.last_edit=route.last_edit;
        following.points={tip,next};
        following.visual_points=following.points;
        following.half_widths={proposal.width_m*0.5};
        following.certificate_state="gravity_downstream_reach";
        routes_.emplace(new_link,std::move(following));
    }
    // DFL4-R: the new wet tip follows local gravity and verified support.
    // A dry SDF probe never becomes water or a virtual receiving owner.
    void discover_one(Route& route,SdfAuthority& sdf,std::uint64_t rev) {
        ensure(rev>=route.revision,"DFL4-R terrain revision rollback");
        route.unavailable=false;
        const auto& link=core_.link(route.id);
        if(link.segments.empty() || link.segments.back().litres==0) {
            route.certificate_state="gravity_awaiting_wet_front";
            return;
        }
        const auto tip=route.points.back();
        const auto prev=route.points.size()>=2?
            route.points[route.points.size()-2]:tip;
        const auto& src=core_.reservoir(route.source);
        const auto occupied=[&](GravityPoint p) {
            const WorldPoint q{p.x,p.y,p.z};
            for(std::size_t i=1;i<route.points.size();++i) {
                const auto a=route.points[i-1],b=route.points[i];
                const auto axis=b-a,v=q-a;
                const double length2=axis.x*axis.x+
                    axis.y*axis.y+axis.z*axis.z;
                if(length2<1.0e-9)continue;
                const double t=std::clamp((v.x*axis.x+v.y*axis.y+
                    v.z*axis.z)/length2,0.0,1.0);
                if(length(q-(a+axis*t))<0.65)return true;
            }
            return false;
        };
        const auto proposal=propose_gravity_front(
            GravityPoint{tip.x,tip.y,tip.z},
            GravityPoint{prev.x,prev.y,prev.z},src.head(),
            [&](GravityPoint p,double& v) {
                return sdf.sample({p.x,p.y,p.z},rev,v);
            },occupied);
        route.discovery_probes+=proposal.probes;
        if(proposal.mode==GravityMode::Unknown) {
            route.unavailable=true;
            route.certificate_state="gravity_sdf_unknown";
            return;
        }
        if(proposal.mode==GravityMode::Pond ||
           proposal.mode==GravityMode::Blocked) {
            if(queue_connected_annex(route,sdf,rev))return;
            if(certify_local_receiver(route,sdf,rev))return;
            // Keep SDF failure diagnosis; it identifies unresolved
            // floor/capacity rather than disguising it as equilibrium.
            if(route.certificate_state=="gravity_fall" ||
               route.certificate_state=="gravity_supported")
                route.certificate_state="gravity_awaiting_basin";
            // Stay dormant while neither the source head nor water at
            // the owned tip changes. Terrain revision alone is NOT the
            // only event that can reopen a basin or a connected spill.
            route.blocked_revision=rev;
            route.blocked_head=src.head();
            route.blocked_tip_litres=link.segments.back().litres;
            return;
        }
        const WorldPoint next{proposal.next.x,proposal.next.y,
                              proposal.next.z};
        const auto delta=next-tip;
        if(link.segments.size()>=64) {
            continue_long_reach(route,rev,proposal,next);
            return;
        }
        core_.append_segment(route.id,
            {length(delta),proposal.area_m2,std::max(0.0,-delta.y)});
        route.points.push_back(next);
        route.visual_points.push_back(next);
        route.half_widths.push_back(proposal.width_m*0.5);
        core_.set_fixed_head(route.placeholder,next.y);
        route.revision=rev;
        route.certificate_state=proposal.mode==GravityMode::Fall?
            "gravity_fall":"gravity_supported";
    }


};
} // namespace sandbox::fluids
