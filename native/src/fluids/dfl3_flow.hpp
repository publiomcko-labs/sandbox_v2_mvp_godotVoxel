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
};
struct Preflight {
    bool touches_water=false, allowed=false, creates_link=false;
    BreachPlan breach;
};
struct Route {
    Id id,source,placeholder;
    std::vector<WorldPoint> points;
    WorldPoint direction;
    std::uint64_t revision=0;
    std::size_t discovery_probes=0;
    bool certified=false,unavailable=false;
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
    Preflight preflight(WorldPoint edit,double radius,bool add,
                         std::uint64_t revision,SdfAuthority& sdf) const {
        Preflight out;
        ensure(radius>=0.5 && radius<=8 && std::isfinite(edit.x) &&
               std::isfinite(edit.y) && std::isfinite(edit.z),
               "invalid DFL3 preflight brush");
        // DFL3 protects all owned hydraulic geometry, even outside the
        // original lake's radial influence. Adding solid across a wet link
        // could teleport water through terrain; basin remapping is DFL4.
        for(const auto& [owner,route]:routes_) {
            (void)owner;
            const auto& points=route.points;
            if(add) {
                for(std::size_t i=1;i<points.size();++i) {
                    const WorldPoint delta=points[i]-points[i-1];
                    const auto from=edit-points[i-1];
                    const auto norm=delta.x*delta.x+delta.y*delta.y+delta.z*delta.z;
                    if(norm<1e-9)continue;
                    const auto fraction=std::clamp(
                        (from.x*delta.x+from.y*delta.y+from.z*delta.z)/norm,0.0,1.0);
                    const auto nearest=points[i-1]+delta*fraction;
                    if(length(edit-nearest)<radius+0.5) {
                        out.touches_water=true;
                        return out; // BLOCK until conservative remap DFL4
                    }
                }
            }
            if(route.certified) {
                const auto center=route.receiver;
                if(std::hypot(edit.x-center.x,edit.z-center.z)<radius+6.0 &&
                   std::abs(edit.y-center.y)<radius+7.0) {
                    out.touches_water=true;
                    return out; // no modification to live capacity C(h)
                }
            }
        }
        const auto cx=StaticRecipe::cell(edit.x,recipe_.period)*recipe_.period+recipe_.center_x;
        const auto cz=StaticRecipe::cell(edit.z,recipe_.period)*recipe_.period+recipe_.center_z;
        const double dx=edit.x-cx,dz=edit.z-cz,dist=std::hypot(dx,dz);
        if(edit.z<recipe_.coast_z+40) {
            // DFL5 owns ocean-finite exchange. Reject underwater edits.
            out.touches_water=edit.z<recipe_.coast_z+radius &&
                std::abs(edit.y-recipe_.ocean_head)<radius+10;
            out.allowed=!out.touches_water;
            return out;
        }
        out.touches_water=(dist<=recipe_.radius+recipe_.rim+radius+2 &&
                            dist+radius>=recipe_.island_radius &&
                            std::abs(edit.y-recipe_.head)<radius+8);
        if(!out.touches_water) {out.allowed=true;return out;}
        if(add || dist<recipe_.radius-2.0 || dist>recipe_.radius+recipe_.rim+radius) {
            // Changes to capacity inside the basin or occupied channels are DFL4.
            return out;
        }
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
        // Existing route: only permit excavation beyond its certified segments.
        // Protect occupied geometry from edits that need DFL4 remapping.
        auto existing=routes_.find(out.breach.lake_id);
        if(existing!=routes_.end()) {
            // Removal outside the original basin can only increase space,
            // not erase or displace an already owned link parcel.
            // Existing path points remain certified against the old SDF;
            // future probes must use the new revision, never skip solids.
            // ADD and edits inside the basin remain blocked (DFL4 remap).
            out.allowed=true;
            return out;
        }
        // The actual tool must certify a local SDF region and a counterfactual
        // opening. Unknown read => defer. No terrain mutation occurs here.
        for(const auto& p:{out.breach.inside,out.breach.mouth}) {
            double old=0;
            if(!sdf.sample(p,revision,old))return out;
            const double predicted=std::max(old,radius-length(p-edit));
            if(!(std::isfinite(predicted) && predicted>0.15))return out;
        }
        out.allowed=true;
        out.creates_link=true;
        return out;
    }
    void on_edit(const Preflight& plan,std::uint64_t revision) {
        ensure(plan.allowed && revision>current_revision_,"stale/unaccepted DFL3 edit");
        current_revision_=revision;
        for(auto& [id,route]:routes_) {
            (void)id;
            if(!route.certified)route.revision=revision; // only pending probes invalidated
        }
        if(!plan.creates_link)return;
        const auto& p=plan.breach;
        ensure(!routes_.contains(p.lake_id),"duplicate DFL3 source");
        // Only a finite, pristine, tightly bounded lake is materialized.
        if(core_.reservoir_count()>128)throw std::length_error("bounded DFL3 reservoirs");
        if(!source_exists(p.lake_id))
            add_pristine_lake(core_,recipe_,p.center.x,p.center.z);
        const Id id=p.lake_id+":route:0";
        const Id pending=id+":unresolved";
        core_.add_fixed_head(pending,"hydro:water",-100);
        Portal portal;
        portal.id=id; portal.source=p.lake_id;
        portal.destination=pending; portal.material_id="hydro:water";
        portal.sill_m=recipe_.head-0.85;
        portal.area_m2=0.28;portal.max_lps=12000;
        OneSegment first({3.0,0.7,0.1});
        core_.add_link(id,portal,first,false);
        Route route;
        route.id=id; route.source=p.lake_id;route.placeholder=pending;
        route.direction=p.direction;route.revision=revision;
        route.points={p.inside,p.mouth};
        routes_.emplace(route.source,std::move(route));
    }
    Frame step(std::uint64_t elapsed_ns,std::size_t discovery_budget,
               SdfAuthority& authority,std::uint64_t revision) {
        ensure(revision>=current_revision_,"DFL3 terrain revision rollback");
        current_revision_=revision;
        if(elapsed_ns>std::numeric_limits<std::uint64_t>::max()-accumulated_ns_)
            throw std::overflow_error("DFL3 scheduler time debt overflow");
        accumulated_ns_+=elapsed_ns;
        Frame report;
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
            (void)id;
            if(used>=discovery_budget)break;
            if(route.certified)continue;
            const auto was=route.discovery_probes;
            discover_one(route,authority,revision);
            used+=route.discovery_probes-was;
        }
        report.probes=used;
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
        if(air<=0.1) {route.certificate_state="next_solid";return;} // solid barrier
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
