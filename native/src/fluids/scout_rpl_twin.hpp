#pragma once
// SCOUT2 stage 4: a persistent "twin" graph that evolves next to the live RPL and is
// driven ONLY by the RPL's own external inflow into headwater basins. It never writes
// to the RPL. Purpose: compare the scout transfer physics (weir, no relay) against
// the RPL level behaviour over time. Option 2 of the design: keep weir physics.
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "fluids/scout_rpl_shadow.hpp"

namespace sandbox::scout {

struct TwinBasinRow {
    std::string id;
    bool headwater = false;
    double twin_litres = 0, twin_excess = 0, twin_surface_y = 0, rpl_litres = 0, rpl_surface_y = 0;
};
struct TwinLinkRow {
    std::string mouth, receiver;
    double debited = 0, delivered = 0, in_transit = 0, transit_s = 0, channel_cap_lps = 0;
};
struct TwinReport {
    bool ok = false, rebuilt = false, ledger_exact = true;
    std::string error;
    double sim_s = 0, dt_s = 0, twin_now_s = 0, step_ms = 0;
    std::size_t sdf_queries = 0, mouths_loaded = 0, pending = 0, openings_total = 0;
    std::string rebuild_reason;
    double injected_total = 0;
    std::vector<TwinBasinRow> basins;
    std::vector<TwinLinkRow> links;
};

struct Twin {
    std::uint64_t revision = ~0ull;
    double last_sim_s = -1;
    std::unique_ptr<AuthorityTerrain> terrain;
    std::unique_ptr<Graph> graph;
    std::map<std::string, double> last_received;
    std::set<std::string> headwater;
    std::vector<std::string> basin_ids;
    double injected_total = 0;
    std::string signature;
};

inline TwinReport twin_step(Twin& tw, const sandbox::rpl::ReservoirSystem& sim,
                            sandbox::fluids::SdfAuthority& authority, std::uint64_t revision) {
    TwinReport rep;
    const auto t0 = std::chrono::steady_clock::now();
    try {
        const auto& core = sim.core();
        const double sim_s = sim.simulated_seconds();
        rep.sim_s = sim_s;
        std::string sig;
        for (const auto& [id, b] : sim.basins()) sig += id + ";";
        sig += "|";
        for (const auto& [oid, o] : core.openings()) sig += oid + ";";
        std::string why;
        if (!tw.graph) why = "first";
        else if (tw.revision != revision) why = "revision";
        else if (sim_s < tw.last_sim_s) why = "time_back";
        else if (sim_s - tw.last_sim_s > 30.0) why = "time_gap";
        else if (tw.signature != sig) why = "topology";
        const bool stale = !why.empty();
        rep.rebuild_reason = why;
        rep.openings_total = core.openings().size();
        if (!tw.terrain) tw.terrain = std::make_unique<AuthorityTerrain>();
        tw.terrain->bind(&authority, revision);
        if (stale) {
            rep.rebuilt = true;
            std::vector<RplBasinIn> basins;
            tw.basin_ids.clear();
            for (const auto& [id, b] : sim.basins()) {
                const auto& res = core.reservoir(id);
                if (res.kind != sandbox::rpl::ReservoirKind::Finite || b.geometry.capacity.size() < 2) continue;
                RplBasinIn in;
                in.id = id;
                for (const auto& cp : b.geometry.capacity) in.capacity.push_back({cp.head_m, cp.litres});
                in.bottom_y_m = 0;
                in.top_area_m2 = 10.0;
                in.litres = std::min<Litres>(res.litres, in.capacity.back().litres);
                in.excess = 0;
                in.contains = make_domain_test(b.geometry, res.head());
                basins.push_back(std::move(in));
                tw.basin_ids.push_back(id);
            }
            std::vector<RplOpeningIn> openings;
            for (const auto& [oid, o] : core.openings()) {
                RplOpeningIn in;
                in.id = oid;
                in.source = o.geometry.source;
                in.throat = o.geometry.throat;
                in.outward = o.geometry.outward;
                in.sill_y_m = o.geometry.sill_m;
                in.weir_width_m = std::max(0.1, o.geometry.weir_width_m);
                openings.push_back(std::move(in));
            }
            GraphParams gp;
            gp.channel_cap_enabled = false;  // twin: mouth weir law only, no placeholder cap
            tw.graph = std::make_unique<Graph>(tw.terrain->view(), gp, nullptr);
            const BridgeReport br = load_rpl(*tw.graph, basins, openings, true);
            rep.mouths_loaded = br.mouths;
            tw.signature = sig;
            for (std::size_t i = 0; i < 600; ++i) {
                tw.graph->step(0.05);
                if (tw.graph->pending_scouts() == 0) break;
            }
            // Headwaters: basins no resolved link delivers into.
            std::set<std::string> receivers;
            for (const auto& [lid, l] : tw.graph->links())
                if (!l.sink) receivers.insert(l.receiver);
            tw.headwater.clear();
            for (const auto& id : tw.basin_ids)
                if (!receivers.count(id)) tw.headwater.insert(id);
            tw.last_received.clear();
            for (const auto& id : tw.basin_ids) {
                const auto r = sim.received_litres().find(id);
                tw.last_received[id] = r == sim.received_litres().end() ? 0.0 : static_cast<double>(r->second);
            }
            tw.revision = revision;
            tw.last_sim_s = sim_s;
            tw.injected_total = 0;
        } else {
            rep.dt_s = sim_s - tw.last_sim_s;
            // Inject exactly the litres the RPL says each headwater received since last call.
            for (const auto& id : tw.headwater) {
                const auto r = sim.received_litres().find(id);
                const double now_r = r == sim.received_litres().end() ? 0.0 : static_cast<double>(r->second);
                const double d = now_r - tw.last_received[id];
                if (d > 0) {
                    tw.graph->inject(id, static_cast<Litres>(d));
                    tw.injected_total += d;
                }
                tw.last_received[id] = now_r;
            }
            double left = rep.dt_s;
            while (left > 1e-9) {
                const double h = std::min(0.1, left);
                tw.graph->step(h);
                left -= h;
            }
            tw.last_sim_s = sim_s;
        }
        rep.sdf_queries = tw.graph->sdf_queries();
        rep.pending = tw.graph->pending_scouts();
        rep.twin_now_s = tw.graph->now();
        rep.injected_total = tw.injected_total;
        rep.ledger_exact = tw.graph->audit().exact();
        for (const auto& id : tw.basin_ids) {
            const auto& b = tw.graph->basin(id);
            const auto& res = core.reservoir(id);
            TwinBasinRow row;
            row.id = id;
            row.headwater = tw.headwater.count(id) != 0;
            row.twin_litres = static_cast<double>(b.litres);
            row.twin_excess = static_cast<double>(b.excess);
            row.twin_surface_y = b.surface_y();
            row.rpl_litres = static_cast<double>(res.litres);
            row.rpl_surface_y = res.head();
            rep.basins.push_back(row);
        }
        for (const auto& [lid, l] : tw.graph->links()) {
            TwinLinkRow row;
            row.mouth = l.mouth;
            row.receiver = l.receiver;
            row.debited = static_cast<double>(l.debited);
            row.delivered = static_cast<double>(l.delivered);
            for (const auto& p : l.queue) row.in_transit += static_cast<double>(p.litres);
            row.transit_s = l.transit_s;
            row.channel_cap_lps = std::isfinite(l.channel_cap_lps) ? l.channel_cap_lps : -1;
            rep.links.push_back(row);
        }
        rep.ok = true;
        tw.terrain->unbind();
    } catch (const std::exception& e) {
        rep.error = e.what();
        if (tw.terrain) tw.terrain->unbind();
        tw.graph.reset();
    }
    rep.step_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return rep;
}

}  // namespace sandbox::scout
