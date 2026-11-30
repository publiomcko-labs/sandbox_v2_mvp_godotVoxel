#pragma once
// DFL3 bounded, event-driven editor/terrain interface.
// Geometry comes exclusively from a revision-aware VoxelTool read adapter.
// This module is pure C++20; Godot nodes are never accessed here.
#include "transport_core.hpp"
#include "static_adapter.hpp"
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
struct Preflight {
    bool touches_water=false, allowed=false, creates_link=false, candidate=false;
    std::string reason="edit permitted";
    BreachPlan breach;
};
struct Route {
    Id id,source,placeholder;
    std::vector<WorldPoint> points;
    WorldPoint direction;
    std::uint64_t revision=0;
    std::size_t discovery_probes=0;
    bool certified=false,unavailable=false,portal_dirty=false;
    std::uint64_t blocked_revision=0;
    std::string certificate_state="not_evaluated";
    double certificate_probe_sdf=0;
    double certificate_bottom_m=0;
    WorldPoint certificate_position;
    WorldPoint receiver;
};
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
public:
    explicit FlowRuntime(StaticRecipe recipe):recipe_(recipe) {
        ensure(recipe_.period>recipe_.radius*2+recipe_.rim*2 &&
               recipe_.head>recipe_.head-recipe_.depth &&
               recipe_.radius>recipe_.island_radius,"invalid static DFL3 source");
    }
    void add_material(const Material& material) {core_.register_material(material);}
    const Core& core() const {return core_;}
    bool set_gate(const Id& source,bool open) {
        const auto it=routes_.find(source);
        if(it==routes_.end())return false;
        core_.set_portal_open(it->second.id,open);
        return true;
    }
    const std::map<Id,Route>& routes() const {return routes_;}
    std::uint64_t terrain_revision() const {return current_revision_;}
    bool has_dynamic_water() const {return !routes_.empty();}
    std::uint64_t total_admitted() const {return total_admitted_;}
    std::uint64_t total_delivered() const {return total_delivered_;}
    std::size_t pending_openings() const {return candidate_queue_.size();}
    std::size_t activation_count() const {return activations_;}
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
                        std::uint64_t revision,SdfAuthority&) const {
        Preflight out;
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
            for(std::size_t i=1;add && i<route.points.size();++i) {
                const auto segment=route.points[i]-route.points[i-1];
                const auto offset=edit-route.points[i-1];
                const auto norm=segment.x*segment.x+
                                segment.y*segment.y+segment.z*segment.z;
                if(norm<1e-9)continue;
                const auto t=std::clamp((offset.x*segment.x+
                        offset.y*segment.y+offset.z*segment.z)/norm,0.0,1.0);
                if(length(edit-(route.points[i-1]+segment*t))<radius+0.5) {
                    out.touches_water=true;
                    out.reason="DFL4_REQUIRED: adding solid across occupied liquid link";
                    return out;
                }
            }
            if(route.certified && std::hypot(edit.x-route.receiver.x,
                    edit.z-route.receiver.z)<radius+6.0 &&
                    std::abs(edit.y-route.receiver.y)<radius+7.0) {
                out.touches_water=true;
                out.reason="DFL4_REQUIRED: receiving basin capacity would change";
                return out;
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
            return out;
        }
        out.touches_water=(dist<=recipe_.radius+recipe_.rim+radius+2 &&
              dist+radius>=recipe_.island_radius &&
              std::abs(edit.y-recipe_.head)<radius+8);
        if(!out.touches_water) {out.allowed=true;return out;}
        if(add) {
            out.reason="DFL4_REQUIRED: adding terrain near liquid requires conservative remap";
            return out;
        }
        // Only the inner volume of a finite basin is protected. Excavating
        // its OUTER shore is free, even if the water aperture is not yet open.
        if(dist<recipe_.radius-2.0) {
            out.reason="DFL4_REQUIRED: edit intersects owned reservoir capacity";
            return out;
        }
        out.allowed=true;
        out.reason="shore edit accepted; flow waits for certified SDF opening";
        if(dist<=recipe_.radius+recipe_.rim+radius && dist>1e-3 &&
           !routes_.contains(recipe_.reservoir_id(edit.x,edit.z))) {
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
        return out;
    }
    void on_edit(const Preflight& plan,std::uint64_t revision) {
        ensure(plan.allowed && revision>current_revision_,
               "stale/unaccepted DFL3 edit");
        current_revision_=revision;
        for(auto& [id,route]:routes_) {
            (void)id;
            if(!route.certified) {
                route.revision=revision;
                route.blocked_revision=0;
            }
            if(plan.touches_water)route.portal_dirty=true;
        }
        if(!plan.candidate)return;
        const auto& intent=plan.breach;
        if(routes_.contains(intent.lake_id))return;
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
                if(!routes_.contains(it->second.plan.lake_id)) {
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
                    if(open) {
                        create_route(it->second.plan,revision);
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
        for(auto& [id,route]:routes_) {
            if(route.portal_dirty) {
                std::size_t samples=0;
                if(refresh_portal(route,authority,revision,samples))
                    route.portal_dirty=false;
                used+=samples;
            }
            (void)id;
            if(used>=discovery_budget)break;
            if(route.certified || route.blocked_revision==revision)continue;
            const auto was=route.discovery_probes;
            discover_one(route,authority,revision);
            used+=route.discovery_probes-was;
        }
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
    bool opening_ready(const BreachPlan& plan,SdfAuthority& sdf,
                       std::uint64_t rev,std::size_t& probes,bool& unknown,
                       int& bad,double& last_value,std::uint64_t& open_mask,
                       std::vector<WorldPoint>& certified_path) const {
        // Finite 8x6 radial/vertical window, local to the last shoreline
        // edit; NEVER a global flood-fill. Each vertex samples VoxelTool
        // revisioned SDF. Positive air nodes form only a downhill or level
        // four-neighbour chain from inside the lake to beyond the rim.
        // Consecutive nodes are face-adjacent, so no diagonal shortcuts
        // through a solid corner, and not one litre moves until certified.
        constexpr int N=8,H=6;
        std::array<std::array<bool,H>,N> free{};
        std::array<std::array<int,H>,N> prev{};
        std::array<std::array<bool,H>,N> seen{};
        for(auto& line:prev)line.fill(-1);
        auto location=[&](int col,int layer) {
            WorldPoint p=plan.center+plan.direction*
                (recipe_.radius-3.0+static_cast<double>(col));
            p.y=recipe_.head-0.5-static_cast<double>(layer);
            return p;
        };
        for(int col=0;col<N;++col) {
            for(int layer=0;layer<H;++layer) {
                double v=0;
                ++probes;
                if(!sdf.sample(location(col,layer),rev,v)) {
                    unknown=true;
                    if(bad<0)bad=col*H+layer;
                    continue;
                }
                free[col][layer]=v>0.15;
                if(free[col][layer])
                    open_mask|=std::uint64_t{1}<<(col*H+layer);
                if(!free[col][layer] && bad<0) {
                    bad=col*H+layer;last_value=v;
                }
            }
        }
        std::deque<std::pair<int,int>> queue;
        for(int layer=0;layer<H;++layer)if(free[0][layer]) {
            queue.emplace_back(0,layer);seen[0][layer]=true;
        }
        int finish=-1;
        while(!queue.empty()) {
            const auto [col,layer]=queue.front();queue.pop_front();
            if(col>=5) {finish=col*H+layer;break;}
            for(const auto [c,l]:{
                    std::pair{col+1,layer},std::pair{col,layer+1}}) {
                if(c>=N || l>=H || !free[c][l] || seen[c][l])continue;
                seen[c][l]=true;
                prev[c][l]=col*H+layer;
                queue.emplace_back(c,l);
            }
        }
        if(finish<0)return false;
        std::vector<WorldPoint> reversed;
        int idx=finish;
        while(idx>=0) {
            const int col=idx/H,layer=idx%H;
            reversed.push_back(location(col,layer));
            idx=prev[col][layer];
        }
        certified_path.assign(reversed.rbegin(),reversed.rend());
        if(certified_path.size()<2)return false;
        bad=-1;last_value=1;
        return true;
    }
    void create_route(const BreachPlan& p,std::uint64_t revision) {
        if(routes_.contains(p.lake_id))return;
        if(core_.reservoir_count()>128)
            throw std::length_error("bounded DFL3 reservoirs");
        if(!source_exists(p.lake_id))
            add_pristine_lake(core_,recipe_,p.center.x,p.center.z);
        const Id id=p.lake_id+":route:0",pending=id+":unresolved";
        core_.add_fixed_head(pending,"hydro:water",-100);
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
        route.direction=p.direction;route.revision=revision;
        route.points=p.certified_path;
        route.portal_dirty=true;
        routes_.emplace(route.source,std::move(route));
    }
    bool refresh_portal(Route& route,SdfAuthority& sdf,
                        std::uint64_t rev,std::size_t& probes) {
        // Recompute only at edited openings. The flow capacity and sill
        // follow verified SDF open bands, without touching link parcels.
        const auto mouth=route.points[1];
        double lowest=recipe_.head;
        std::size_t open_bands=0;
        for(int band=0;band<6;++band) {
            auto p=mouth;
            p.y=recipe_.head-0.35-0.4*static_cast<double>(band);
            double value=0;
            ++probes;
            if(!sdf.sample(p,rev,value))return false;
            if(value>0.15) {++open_bands;lowest=p.y;}
        }
        if(open_bands==0) {
            // An UNKNOWN-free, newly plugged mouth must not admit more
            // liquid. Preserve all in-flight parcels and let them drain.
            core_.set_portal_geometry(route.id,recipe_.head,0.01);
        } else {
            core_.set_portal_geometry(route.id,lowest-0.15,
                std::max(0.08,0.14*static_cast<double>(open_bands)));
        }
        return true;
    }
    bool source_exists(const Id& id) const {
        try {(void)core_.reservoir(id);return true;}
        catch(const std::out_of_range&){return false;}
    }
    void discover_one(Route& route,SdfAuthority& authority,std::uint64_t rev) {
        ensure(rev>=route.revision,"DFL3 discovery snapshot went backwards");
        route.certificate_state="advance";
        const auto end=route.points.back();
        const auto next=WorldPoint{end.x+1.5*route.direction.x,
                                   end.y-0.45,
                                   end.z+1.5*route.direction.z};
        double air=0;
        ++route.discovery_probes;
        if(!authority.sample(next,rev,air)) {
            route.certificate_state="next_unknown";
            route.unavailable=true;
            return;
        }
        route.unavailable=false;
        if(air<=0.1) {
            route.certificate_state="next_solid";
            route.blocked_revision=rev;return;
        } // stop at solid, until a fresh terrain revision
        // Below the front, a legitimate solid floor should eventually stop
        // a descent. Never step through unprobed solid.
        double floor_sdf=0;
        ++route.discovery_probes;
        if(!authority.sample({next.x,next.y-1.2,next.z},rev,floor_sdf)) {
            route.certificate_state="floor_check_unknown";
            route.unavailable=true;
            return;
        }
        const double len=length(next-end);
        core_.append_segment(route.id,{len,0.7,0.45});
        route.points.push_back(next);
        route.revision=rev;
        // Certify a local *terminal* pocket, not an intermediate brush
        // crater: require a travelled descent, a closed downstream boundary,
        // an actual lower SDF floor and solid lateral boundaries. If still
        // open downstream, keep advancing without creating a false basin.
        // The first controlled ED-DFL domain uses a channel with a distinct
        // descending reach, not the cavity of a single intermediate brush.
        // A closed terminal basin is certified by SDF floor+side+forward
        // probes, never by distance alone. 24 m is the minimum distinct
        // descent; a downstream-open trench still cannot certify.
        constexpr double min_travel_m=24.0;
        if(length(next-route.points.front())<min_travel_m ||
           next.y>recipe_.head-5.0) {route.certificate_state="short_path";return;}
        route.certificate_position=next;
        const WorldPoint ahead={
            next.x+route.direction.x*1.5,next.y-0.45,
            next.z+route.direction.z*1.5};
        double ahead_sdf=0;
        ++route.discovery_probes;
        if(!authority.sample(ahead,rev,ahead_sdf)) {
            route.certificate_state="terminal_unknown";route.unavailable=true;return;
        }
        route.certificate_probe_sdf=ahead_sdf;
        if(ahead_sdf>0.1) {route.certificate_state="downstream_open";return;} // still a channel
        // One-metre downward scan, bounded to 12 metres at the verified
        // terminal centre. Never equate UNKNOWN to either solid or liquid.
        bool has_floor=false;
        double bottom=0;
        for(int j=1;j<=12;++j) {
            const WorldPoint below{next.x,next.y-static_cast<double>(j),next.z};
            double v=0;
            ++route.discovery_probes;
            if(!authority.sample(below,rev,v)) {
                route.certificate_state="floor_scan_unknown";route.unavailable=true;return;
            }
            if(v<=-0.1) {
                // The previous 1m sample was confirmed AIR. Use that
                // verified point as the conservative receiving floor: an
                // interpolated position just above a solid voxel may still
                // lie inside solid SDF, especially with sharp edits.
                bottom=below.y+1.0;
                has_floor=true;
                break;
            }
        }
        if(!has_floor) {route.certificate_state="no_floor";return;}
        route.certificate_bottom_m=bottom;
        const double test_y=bottom+0.75;
        double pocket_air=0;
        ++route.discovery_probes;
        if(!authority.sample({next.x,test_y,next.z},rev,pocket_air)) {
            route.certificate_state="pool_air_unknown";route.unavailable=true;return;
        }
        route.certificate_probe_sdf=pocket_air;
        if(pocket_air<=0.1) {route.certificate_state="pool_solid";return;}
        // Two perpendicular walls plus a solid downstream termination.
        // The upstream channel remains deliberately OPEN.
        const WorldPoint lateral{-route.direction.z,0,route.direction.x};
        int wall_index=0;
        for(const auto& offset: {
                lateral*8.0,lateral*(-8.0),route.direction*8.0}) {
            double wall=0;
            ++route.discovery_probes;
            if(!authority.sample({next.x+offset.x,test_y,
                                  next.z+offset.z},rev,wall)) {
                route.certificate_state="wall_unknown_"+std::to_string(wall_index);
                route.unavailable=true;return;
            }
            route.certificate_probe_sdf=wall;
            if(wall>=-0.1) {route.certificate_state="wall_open_"+std::to_string(wall_index);return;}
            ++wall_index;
        }
        // A short final fall into the certified pocket is owned by the
        // same link: its parcels retain causal travel delay and FIFO mass.
        const double drop=next.y-(bottom+0.5);
        if(drop<=0.2) {route.certificate_state="fall_too_short";return;}
        core_.append_segment(route.id,{drop,0.7,drop});
        route.points.push_back({next.x,bottom+0.5,next.z});
        route.revision=rev;
        const Id receiver=route.id+":receiver";
        // bottom was measured from the authoritative SDF, not guessed
        // Local 2.5m-radius pocket of height 3m. Topology beyond this
        // certified fixture is not inferred; DFL4 will own split/merge.
        const Litres max_litres=58000;
        core_.add_finite(receiver,"hydro:water",
            CapacityCurve({{bottom,0},{bottom+1.5,max_litres/2},
                           {bottom+3.0,max_litres}}),0,rev);
        core_.certify_endpoint(route.id,receiver);
        route.receiver=next;route.certified=true;
        route.certificate_state="certified";
    }
};
} // namespace sandbox::fluids
