#pragma once
// SCOUT0 (prototype, PROPOSED / NOT_AUTHORIZED for integration).
// Zero-volume gravitational scout + basin-owned water + transfer links with
// an integer-litre transit queue. See docs/V3_4_DFL_SCOUT_TRANSFER_PROPOSAL.md.
//
// Independent of the SceneTree and of RPL parcel motion. Terrain is reached
// only through TerrainView (revisioned SDF supplied by the Voxel Tools adapter;
// std::nullopt means UNKNOWN, never air). Hydraulic constants are placeholders
// to be calibrated against RPL fixtures; nothing here is a measured result.
#include "fluids/rpl0_core.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace sandbox::scout {
using rpl::Capacity;
using rpl::Id;
using rpl::Litres;
using rpl::Vec3;
using rpl::add_exact;
using rpl::require;
constexpr double g_mps2 = rpl::gravity_mps2;
constexpr double inf = std::numeric_limits<double>::infinity();

inline double dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Vec3 unit_or_zero(Vec3 v) {
    const double n = v.norm();
    return n > 1e-12 ? v * (1.0 / n) : Vec3{};
}

// ---------------------------------------------------------------- terrain
struct TerrainView {
    // Signed distance, positive in air, negative in solid. nullopt = UNKNOWN.
    std::function<std::optional<double>(Vec3)> sdf;
    // Stable key of the terrain block that contains a point (edit tracking).
    std::function<std::uint64_t(Vec3)> block_key;
};
struct Hit {
    Id id;
    bool sink = false;
};
using ReceiverQuery = std::function<std::optional<Hit>(Vec3)>;

// ------------------------------------------------------------------ scout
struct ScoutParams {
    double step_m = 0.25;              // spatial step (path is found in meters)
    double fall_dt_max_s = 0.02;
    double slide_dt_max_s = 0.25;
    double slide_min_speed_mps = 0.5;  // floor used only to size slide steps
    double slide_friction_per_s = 1.5;
    double impact_retention = 0.5;     // fraction of tangential speed kept
    double detach_m = 0.125;           // SDF above this = surface fell away
    double rest_speed_mps = 0.05;
    double rest_slope = 0.02;          // |g_t| / g below this counts as flat
    double normal_probe_m = 0.05;
    double record_spacing_m = 0.5;
    double width_spacing_m = 1.0;
    double lateral_step_m = 0.25;
    double lateral_probe_m = 3.0;      // per side; width is capped at 2x this
    double probe_height_m = 0.05;
    double max_length_m = 400.0;
    std::size_t max_steps = 20000;
};
enum class ScoutState {
    Running, Receiver, Sink, Pit, PendingUnknown, Unresolved, ClosedMouth
};
struct ScoutResult {
    ScoutState state = ScoutState::Running;
    Id receiver;
    Vec3 end{};
    std::vector<Vec3> polyline;
    double length_m = 0, transit_s = 0, min_width_m = inf;
    std::set<std::uint64_t> blocks;   // every terrain block the path touched
    std::uint64_t unknown_key = 0;
    std::size_t sdf_queries = 0, steps = 0;
};

class Scout {
public:
    Scout(Vec3 start, Vec3 outward, double v0_mps, ScoutParams p = {})
        : p_(p), pos_(start), v_(unit_or_zero(outward) * v0_mps) {
        require(start.finite() && outward.finite() && std::isfinite(v0_mps) && v0_mps >= 0,
                "invalid scout start");
        require(p.step_m > 0 && p.max_steps > 0, "invalid scout parameters");
    }
    // Advances at most `budget` committed steps. A step that meets UNKNOWN
    // terrain commits nothing, so resuming repeats it and the final path is
    // identical to an uninterrupted run.
    ScoutState advance(const TerrainView& t, const ReceiverQuery& hit, std::size_t budget) {
        if (r_.state != ScoutState::Running && r_.state != ScoutState::PendingUnknown)
            return r_.state;
        r_.state = ScoutState::Running;
        std::size_t used = 0;
        while (used < budget) {
            if (r_.steps >= p_.max_steps || r_.length_m >= p_.max_length_m) {
                finish(ScoutState::Unresolved);
                return r_.state;
            }
            const Outcome o = step(t, hit);
            if (o == Outcome::Unknown) {
                r_.state = ScoutState::PendingUnknown;
                return r_.state;
            }
            ++used;
            ++r_.steps;
            if (o == Outcome::Done) return r_.state;
        }
        return r_.state;
    }
    const ScoutResult& result() const { return r_; }

private:
    enum class Mode { Start, Fall, Slide };
    enum class Outcome { Continue, Done, Unknown };

    // Queries below never mutate scout state except counters and unknown_key.
    std::optional<double> S(const TerrainView& t, Vec3 q, bool& unk) {
        ++r_.sdf_queries;
        const auto s = t.sdf(q);
        if (!s) {
            unk = true;
            r_.unknown_key = t.block_key(q);
        }
        return s;
    }
    bool normal(const TerrainView& t, Vec3 p, Vec3& n) {
        const double h = p_.normal_probe_m;
        bool unk = false;
        const Vec3 d[3] = {{h, 0, 0}, {0, h, 0}, {0, 0, h}};
        double gr[3] = {0, 0, 0};
        for (int i = 0; i < 3; ++i) {
            const auto a = S(t, p + d[i], unk);
            const auto b = S(t, p - d[i], unk);
            if (unk) return false;
            gr[i] = (*a - *b) / (2 * h);
        }
        n = unit_or_zero({gr[0], gr[1], gr[2]});
        if (n.norm() < 0.5) n = {0, 1, 0};
        return true;
    }
    // Open width across the flow at probe_height above the surface.
    bool width(const TerrainView& t, Vec3 p, Vec3 n, Vec3 flow, double& w,
               std::set<std::uint64_t>& keys) {
        const Vec3 lat = unit_or_zero(scout::cross(n, flow));
        w = inf;
        if (lat.norm() < 0.5) return true;
        const Vec3 base = p + n * p_.probe_height_m;
        bool unk = false;
        double total = 0;
        for (const double side : {1.0, -1.0}) {
            double dist = p_.lateral_probe_m;
            for (double d = p_.lateral_step_m; d <= p_.lateral_probe_m + 1e-9;
                 d += p_.lateral_step_m) {
                const auto s = S(t, base + lat * (side * d), unk);
                if (unk) return false;
                if (*s < 0) {
                    double lo = d - p_.lateral_step_m, hi = d;
                    for (int i = 0; i < 4; ++i) {
                        const double m = 0.5 * (lo + hi);
                        const auto sm = S(t, base + lat * (side * m), unk);
                        if (unk) return false;
                        (*sm < 0 ? hi : lo) = m;
                    }
                    dist = lo;
                    break;
                }
            }
            total += dist;
            keys.insert(t.block_key(base + lat * (side * dist)));
        }
        w = total;
        return true;
    }
    void record(Vec3 p, bool force) {
        if (r_.polyline.empty() || force ||
            (p - r_.polyline.back()).norm() >= p_.record_spacing_m)
            r_.polyline.push_back(p);
    }
    void finish(ScoutState s) {
        r_.state = s;
        r_.end = pos_;
        if (r_.polyline.empty() || (r_.polyline.back() - pos_).norm() > 1e-12)
            r_.polyline.push_back(pos_);
    }
    void move_to(const TerrainView& t, Vec3 np, double dt) {
        r_.length_m += (np - pos_).norm();
        r_.transit_s += dt;
        pos_ = np;
        r_.blocks.insert(t.block_key(pos_));
    }
    bool check_hit(const ReceiverQuery& hit) {
        const auto h = hit(pos_);
        if (!h) return false;
        r_.receiver = h->id;
        finish(h->sink ? ScoutState::Sink : ScoutState::Receiver);
        return true;
    }

    Outcome step(const TerrainView& t, const ReceiverQuery& hit) {
        bool unk = false;
        if (mode_ == Mode::Start) {
            const auto s = S(t, pos_, unk);
            if (unk) return Outcome::Unknown;
            r_.blocks.insert(t.block_key(pos_));
            record(pos_, true);
            if (*s < 0) {
                finish(ScoutState::ClosedMouth);
                return Outcome::Done;
            }
            mode_ = Mode::Fall;
            return Outcome::Continue;
        }
        if (mode_ == Mode::Fall) return fall(t, hit);
        return slide(t, hit);
    }

    Outcome fall(const TerrainView& t, const ReceiverQuery& hit) {
        bool unk = false;
        const double speed = v_.norm();
        const double dt = std::min(p_.fall_dt_max_s, p_.step_m / std::max(speed, 1e-6));
        const Vec3 nv = v_ + Vec3{0, -g_mps2, 0} * dt;
        const Vec3 np = pos_ + (v_ + nv) * (0.5 * dt);
        const Vec3 prev = pos_;
        if (const auto h = hit(np)) {
            move_to(t, np, dt);
            v_ = nv;
            record(pos_, true);
            r_.receiver = h->id;
            finish(h->sink ? ScoutState::Sink : ScoutState::Receiver);
            return Outcome::Done;
        }
        const auto s = S(t, np, unk);
        if (unk) return Outcome::Unknown;
        if (*s >= 0) {
            move_to(t, np, dt);
            v_ = nv;
            record(pos_, false);
            return Outcome::Continue;
        }
        // Contact: bisect to the last air point, then switch to sliding.
        Vec3 a = prev, b = np;
        for (int i = 0; i < 8; ++i) {
            const Vec3 m = (a + b) * 0.5;
            const auto sm = S(t, m, unk);
            if (unk) return Outcome::Unknown;
            (*sm >= 0 ? a : b) = m;
        }
        Vec3 n;
        if (!normal(t, a, n)) return Outcome::Unknown;
        const double frac = (b - prev).norm() > 1e-12 ? (a - prev).norm() / (b - prev).norm() : 1.0;
        move_to(t, a, dt * std::min(1.0, frac));
        v_ = (nv - n * scout::dot(nv, n)) * p_.impact_retention;
        mode_ = Mode::Slide;
        record(pos_, true);
        if (check_hit(hit)) return Outcome::Done;
        return Outcome::Continue;
    }

    Outcome slide(const TerrainView& t, const ReceiverQuery& hit) {
        bool unk = false;
        Vec3 n;
        if (!normal(t, pos_, n)) return Outcome::Unknown;
        const Vec3 gv{0, -g_mps2, 0};
        const Vec3 gt = gv - n * scout::dot(gv, n);
        const double speed = v_.norm();
        const bool flat = gt.norm() < p_.rest_slope * g_mps2;
        if (speed < p_.rest_speed_mps && (flat || scout::dot(gt, v_) < 0)) {
            finish(ScoutState::Pit);
            return Outcome::Done;
        }
        const double dt = std::clamp(p_.step_m / std::max(speed, p_.slide_min_speed_mps),
                                     1e-4, p_.slide_dt_max_s);
        Vec3 nv = v_ + gt * dt;
        nv = (nv - n * scout::dot(nv, n)) * std::exp(-p_.slide_friction_per_s * dt);
        const Vec3 np = pos_ + nv * dt;
        const auto s = S(t, np, unk);
        if (unk) return Outcome::Unknown;
        if (*s > p_.detach_m) {  // ledge: the surface fell away, leave it
            move_to(t, np, dt);
            v_ = nv;
            mode_ = Mode::Fall;
            record(pos_, true);
            if (check_hit(hit)) return Outcome::Done;
            return Outcome::Continue;
        }
        if (*s < -0.5 * p_.step_m) {  // solid ahead: water accumulates here
            finish(ScoutState::Pit);
            return Outcome::Done;
        }
        const Vec3 proj = np - n * (*s);
        double w = inf;
        std::set<std::uint64_t> keys;
        const bool sample = width_acc_ + (proj - pos_).norm() >= p_.width_spacing_m;
        if (sample) {
            const Vec3 flow = unit_or_zero(nv - n * scout::dot(nv, n));
            if (!width(t, proj, n, flow, w, keys)) return Outcome::Unknown;
        }
        width_acc_ = sample ? 0.0 : width_acc_ + (proj - pos_).norm();
        if (sample) {
            r_.min_width_m = std::min(r_.min_width_m, w);
            r_.blocks.insert(keys.begin(), keys.end());
        }
        move_to(t, proj, dt);
        v_ = nv;
        record(pos_, false);
        if (check_hit(hit)) return Outcome::Done;
        return Outcome::Continue;
    }

    ScoutParams p_;
    ScoutResult r_;
    Mode mode_ = Mode::Start;
    Vec3 pos_, v_;
    double width_acc_ = 0;
};

// ----------------------------------------------------------------- basins
// A basin owns still water. `litres` stays inside the certified capacity;
// anything above it is held in `excess` (PENDING_EXTENSION) and is never
// discarded, so reception can be late to extend but can never lose mass.
struct Basin {
    Id id;
    Capacity capacity{{{0, 0}, {1, 1}}};
    double floor_y_m = 0;        // absolute y of head 0
    double top_area_m2 = 1;      // plan area used above the certified maximum
    Vec3 dmin{}, dmax{};         // domain box used by the scout to detect entry
    Litres litres = 0, excess = 0;
    // Fixed-head source (lake/ocean boundary): constant surface, never depletes; the water
    // it releases is an external injection (ledger `injected`).
    bool fixed = false;
    double fixed_y_m = 0;

    Litres total() const { return add_exact(litres, excess); }
    double max_head_m() const { return capacity.head(capacity.maximum()); }
    double head() const {
        if (fixed) return fixed_y_m - floor_y_m;
        return capacity.head(litres) + static_cast<double>(excess) / 1000.0 / top_area_m2;
    }
    double surface_y() const { return floor_y_m + head(); }
    // Surface the basin will have once `extra` litres already in flight arrive.
    // Used as hydraulic back-pressure so a transit delay cannot cause overshoot.
    double surface_y_if(Litres extra) const {
        if (fixed) return fixed_y_m;
        const Litres t = add_exact(total(), extra);
        const Litres in_cap = std::min(t, capacity.maximum());
        return floor_y_m + capacity.head(in_cap) +
               static_cast<double>(t - in_cap) / 1000.0 / top_area_m2;
    }
    Litres volume_at_head(double h) const {
        if (h <= max_head_m()) return capacity.volume_at(h);
        return add_exact(capacity.maximum(),
                         static_cast<Litres>(std::llround((h - max_head_m()) * top_area_m2 * 1000.0)));
    }
    void receive(Litres l) {
        require(l >= 0, "negative reception");
        const Litres in = std::min(l, capacity.maximum() - litres);
        litres += in;
        excess = add_exact(excess, l - in);
    }
    void take(Litres l) {
        if (fixed) return;  // unlimited; Graph::transfer books the ledger
        require(l >= 0 && l <= total(), "invalid extraction");
        const Litres from_excess = std::min(l, excess);
        excess -= from_excess;
        litres -= l - from_excess;
    }
};
struct Sink {
    Id id;
    Vec3 lo{}, hi{};
    Litres received = 0;
};
struct Mouth {
    Id id, basin;
    Vec3 position{}, outward{};  // lip point in free air and exit direction
    double sill_head_m = 0, weir_width_m = 1, cw = 1.7;
    // Optional RPL-parity orifice law: Q = min(max_lps, coef * area * sqrt(2 g h)).
    bool orifice = false;
    double area_m2 = 0, coefficient = 0.62, max_lps = inf;
    // Open section above the first lip: crest width measured on the terrain at sill + h (non-decreasing in h).
    // Empty = constant weir_width_m (edit holes, test fixtures).
    std::vector<std::pair<double, double>> width_curve;
    double width_at(double h) const {
        if (width_curve.empty()) return weir_width_m;
        if (h <= width_curve.front().first) return width_curve.front().second;
        for (std::size_t i = 1; i < width_curve.size(); ++i)
            if (h <= width_curve[i].first) {
                const auto& a = width_curve[i - 1];
                const auto& b = width_curve[i];
                return a.second + (b.second - a.second) * (h - a.first) / (b.first - a.first);
            }
        return width_curve.back().second;
    }
    double law_lps(double h) const {
        if (h <= 0) return 0;
        const double q = orifice ? 1000.0 * coefficient * area_m2 * std::sqrt(2.0 * 9.81 * h)
                                 : 1000.0 * cw * width_at(h) * std::pow(h, 1.5);
        return std::min(q, max_lps);
    }
};

// ------------------------------------------------------------------ links
enum class LinkState { Active, Draining, Closed, Unresolved };
struct Packet {
    Litres litres = 0;
    double arrive_s = 0;
};
struct Link {
    Id id, mouth, receiver;
    bool sink = false;
    LinkState state = LinkState::Active;
    ScoutResult path;
    double transit_s = 0, channel_cap_lps = inf, residual = 0;
    std::deque<Packet> queue;
    bool merge_candidate = false;
    Litres debited = 0, delivered = 0;
    double scouted_at_s = 0;    // graph time of that scout (time-based Unresolved retry: terrain may have streamed in)
    double scouted_head_m = 0;  // head above the sill when the scout ran (Unresolved retry)
    double rate_lps = 0;        // last transfer rate (diagnostics / ribbon)
    double diag_h_m = 0, diag_sill_y = 0, diag_src_y = 0, diag_recv_y = 0;  // last transfer inputs
};
struct Ledger {
    Litres injected = 0, in_basins = 0, in_transit = 0, in_sinks = 0;
    bool exact() const { return injected == in_basins + in_transit + in_sinks; }
};
struct GraphParams {
    ScoutParams scout;
    std::size_t scout_budget_steps = 512;  // per step(), shared by all scouts
    double exit_velocity_coeff = 0.97, min_exit_mps = 0.3;
    double channel_cw = 1.7, channel_depth_m = 0.15;  // placeholder capacity law
    // Water still in transit raises the receiver's apparent surface (anti-overshoot). It also throttles a
    // source whose receiver is full but passes the water on, so it is off unless a test asks for it.
    bool inflight_backpressure = false;
    bool channel_cap_enabled = true;  // false: rate comes only from the mouth law
    double receiver_tol_m = 0.05;
};
// Result of the one-time local certification of a new pit: the empty basin and
// the mouths (lowest rim points) found for it.
struct Certified {
    Basin basin;
    std::vector<Mouth> mouths;
    std::function<bool(Vec3)> contains = nullptr;  // membership for the scout (optional)
};
// Called when a scout stops in a pit with no known owner. nullopt means the
// certifier could not close the pit (the link is left Unresolved, no debit).
using BasinFactory = std::function<std::optional<Certified>(Vec3 pit_point)>;

class Graph {
public:
    Graph(TerrainView terrain, GraphParams params, BasinFactory factory)
        : terrain_(std::move(terrain)), params_(params), factory_(std::move(factory)) {}

    void add_basin(Basin b) {
        require(!basins_.count(b.id), "duplicate basin");
        require(b.litres >= 0 && b.excess >= 0 && b.litres <= b.capacity.maximum() &&
                    (b.excess == 0 || b.litres == b.capacity.maximum()),
                "basin litres must stay inside certified capacity; surplus belongs in excess");
        injected_ = add_exact(injected_, b.total());  // pre-filled water is a declared source
        const Id id = b.id;
        basins_.emplace(id, std::move(b));
    }
    void add_sink(Sink s) {
        require(!sinks_.count(s.id), "duplicate sink");
        const Id id = s.id;
        sinks_.emplace(id, std::move(s));
    }
    // The certified capacity of a basin can grow (reservoir extension) or shrink after an edit:
    // keep the total litres, re-split them between the curve and `excess`. Ledger unchanged.
    void set_capacity(const Id& id, Capacity cap, double top_area_m2 = -1) {
        Basin& b = basins_.at(id);
        if (top_area_m2 > 0) b.top_area_m2 = top_area_m2;
        const Litres total = b.total();
        b.capacity = std::move(cap);
        b.litres = std::min(total, b.capacity.maximum());
        b.excess = total - b.litres;
    }
    void add_mouth(Mouth m) {
        require(basins_.count(m.basin) && !mouths_.count(m.id), "invalid mouth");
        const Id id = m.id;
        mouths_.emplace(id, std::move(m));
    }
    // The mouth was superseded (a better spill point was certified): stop new outflow, let in-flight litres land.
    void retire_mouth(const Id& id) {
        pending_.erase(id);
        if (const auto ml = mouth_link_.find(id); ml != mouth_link_.end()) {
            const Id lid = ml->second;
            mouth_link_.erase(ml);
            if (const auto li = links_.find(lid); li != links_.end()) {
                if (li->second.state == LinkState::Active && !li->second.queue.empty())
                    li->second.state = LinkState::Draining;
                else
                    links_.erase(li);
            }
        }
        mouths_.erase(id);
    }
    void inject(const Id& basin, Litres l) {
        basins_.at(basin).receive(l);
        injected_ = add_exact(injected_, l);
    }
    // Manual link (tests, future persistence): no scout, no terrain queries.
    void connect(const Id& mouth, const Id& receiver, bool sink, double transit_s,
                 double channel_cap_lps) {
        require(!mouth_link_.count(mouth) && !pending_.count(mouth), "mouth already linked");
        Link l;
        l.id = "L" + std::to_string(++link_seq_);
        l.mouth = mouth;
        l.receiver = receiver;
        l.sink = sink;
        l.transit_s = transit_s;
        l.channel_cap_lps = channel_cap_lps;
        mouth_link_[mouth] = l.id;
        links_.emplace(l.id, std::move(l));
    }

    // An Unresolved link was scouted at a given head; the exit speed grows with sqrt(head), so a
    // much higher head can clear the lip where the first scout fell short. Drop the stale link
    // (it holds no litres) and let schedule() scout again.
    void retry_unresolved() {
        std::vector<Id> drop;
        for (const auto& [id, l] : links_) {
            if (l.state != LinkState::Unresolved) continue;
            const auto mi = mouths_.find(l.mouth);
            if (mi == mouths_.end()) continue;
            const double h = basins_.at(mi->second.basin).head() - mi->second.sill_head_m;
            if (h > std::max(2.0 * l.scouted_head_m, l.scouted_head_m + 0.1) || (h > 0.0 && now_ - l.scouted_at_s >= 4.0))
                drop.push_back(id);
        }
        for (const Id& id : drop) {
            mouth_link_.erase(links_.at(id).mouth);
            links_.erase(id);
        }
    }
    void step(double dt_s) {
        require(dt_s > 0 && std::isfinite(dt_s), "invalid dt");
        now_ += dt_s;
        retry_unresolved();
        schedule();
        run_scouts();
        transfer(dt_s);
        deliver();
    }
    // Event inputs. No polling: nothing here runs unless the world reports it.
    void on_terrain_edit(const std::vector<std::uint64_t>& keys) {
        const std::set<std::uint64_t> k(keys.begin(), keys.end());
        std::vector<Id> ids;
        for (const auto& [id, l] : links_) ids.push_back(id);
        for (const Id& id : ids) {
            Link& l = links_.at(id);
            if (l.state == LinkState::Draining || !touches(l.path.blocks, k)) continue;
            if (mouth_link_.count(l.mouth) && mouth_link_.at(l.mouth) == id)
                mouth_link_.erase(l.mouth);
            if (l.state == LinkState::Active && !l.queue.empty())
                l.state = LinkState::Draining;  // in-flight litres still land
            else
                links_.erase(id);
        }
        for (auto it = pending_.begin(); it != pending_.end();)
            it = touches(it->second.scout.result().blocks, k) ? pending_.erase(it) : std::next(it);
    }
    void on_region_known(const std::vector<std::uint64_t>& keys) {
        const std::set<std::uint64_t> k(keys.begin(), keys.end());
        for (auto& [id, p] : pending_)
            if (p.waiting && k.count(p.key)) p.waiting = false;
    }

    Ledger audit() const {
        Ledger a;
        a.injected = injected_;
        for (const auto& [id, b] : basins_) a.in_basins = add_exact(a.in_basins, b.total());
        for (const auto& [id, l] : links_)
            for (const Packet& p : l.queue) a.in_transit = add_exact(a.in_transit, p.litres);
        for (const auto& [id, s] : sinks_) a.in_sinks = add_exact(a.in_sinks, s.received);
        return a;
    }
    // Optional: exact basin-domain membership. Without it the Basin dmin/dmax box is used.
    using DomainTest = std::function<bool(const Id&, Vec3)>;
    void set_domain_test(DomainTest f) { domain_test_ = std::move(f); }
    // Membership test for a basin created after the domain test was installed (scout-discovered pits).
    void set_basin_test(const Id& id, std::function<bool(Vec3)> f) { local_tests_[id] = std::move(f); }
    const Basin& basin(const Id& id) const { return basins_.at(id); }
    bool has_basin(const Id& id) const { return basins_.count(id) != 0; }
    const Sink& sink(const Id& id) const { return sinks_.at(id); }
    const Link* link_for_mouth(const Id& mouth) const {
        const auto it = mouth_link_.find(mouth);
        return it == mouth_link_.end() ? nullptr : &links_.at(it->second);
    }
    const std::map<Id, Link>& links() const { return links_; }
    const std::map<Id, Mouth>& mouths() const { return mouths_; }
    // Mouths whose scout landed inside their own source basin (the exit leads back into the same body).
    void set_self_policy(std::function<bool(const Id&)> f) { self_policy_ = std::move(f); }
    std::vector<Id> take_self_spills() { std::vector<Id> v; v.swap(self_spills_); return v; }
    std::size_t pending_scouts() const { return pending_.size(); }
    std::size_t sdf_queries() const { return queries_; }
    std::size_t scout_steps() const { return scout_steps_; }
    double now() const { return now_; }

private:
    DomainTest domain_test_;
    std::map<Id, std::function<bool(Vec3)>> local_tests_;
    struct Pending {
        Pending(Scout s, Id src) : scout(std::move(s)), source(std::move(src)) {}
        Scout scout;
        Id source;
        bool waiting = false;
        std::uint64_t key = 0;
    };
    static bool touches(const std::set<std::uint64_t>& a, const std::set<std::uint64_t>& b) {
        const auto& smaller = a.size() <= b.size() ? a : b;
        const auto& larger = a.size() <= b.size() ? b : a;
        for (const auto k : smaller)
            if (larger.count(k)) return true;
        return false;
    }
    std::optional<Hit> receiver_at(Vec3 p, const Id& exclude) const {
        if (domain_test_) {
            // Real-domain membership (e.g. RPL wet-domain certificate) replaces the AABB.
            for (const auto& [id, s] : sinks_)
                if (p.x >= s.lo.x && p.x <= s.hi.x && p.y >= s.lo.y && p.y <= s.hi.y &&
                    p.z >= s.lo.z && p.z <= s.hi.z)
                    return Hit{id, true};
            for (const auto& [id, b] : basins_)
                if (id != exclude && p.y <= b.surface_y() + params_.receiver_tol_m &&
                    (domain_test_(id, p) || (local_tests_.count(id) && local_tests_.at(id)(p))))
                    return Hit{id, false};
            return std::nullopt;
        }
        for (const auto& [id, s] : sinks_)
            if (p.x >= s.lo.x && p.x <= s.hi.x && p.y >= s.lo.y && p.y <= s.hi.y &&
                p.z >= s.lo.z && p.z <= s.hi.z)
                return Hit{id, true};
        for (const auto& [id, b] : basins_)
            if (id != exclude && p.x >= b.dmin.x && p.x <= b.dmax.x && p.z >= b.dmin.z &&
                p.z <= b.dmax.z && p.y >= b.dmin.y &&
                p.y <= b.surface_y() + params_.receiver_tol_m)
                return Hit{id, false};
        return std::nullopt;
    }
    void schedule() {
        for (const auto& [id, m] : mouths_) {
            if (mouth_link_.count(id) || pending_.count(id)) continue;
            const double h = basins_.at(m.basin).head() - m.sill_head_m;
            if (h <= 1e-9) continue;
            const double v0 = std::max(params_.min_exit_mps,
                                       params_.exit_velocity_coeff * std::sqrt(2 * g_mps2 * h));
            pending_.emplace(id, Pending(Scout(m.position, m.outward, v0, params_.scout), m.basin));
        }
    }
    void run_scouts() {
        std::size_t budget = params_.scout_budget_steps;
        std::vector<Id> ids;
        for (const auto& [id, p] : pending_) ids.push_back(id);
        for (const Id& id : ids) {
            if (budget == 0) break;
            Pending& p = pending_.at(id);
            if (p.waiting) continue;
            const std::size_t s0 = p.scout.result().steps, q0 = p.scout.result().sdf_queries;
            const Id src = p.source;
            const ReceiverQuery rq = [this, src](Vec3 q) { return receiver_at(q, src); };
            p.scout.advance(terrain_, rq, budget);
            const std::size_t used = p.scout.result().steps - s0;
            budget -= std::min(budget, used);
            scout_steps_ += used;
            queries_ += p.scout.result().sdf_queries - q0;
            settle(id);
        }
    }
    void settle(const Id& mouth) {
        Pending& p = pending_.at(mouth);
        const ScoutResult& r = p.scout.result();
        switch (r.state) {
            case ScoutState::Running: return;
            case ScoutState::PendingUnknown:
                p.waiting = true;
                p.key = r.unknown_key;
                return;
            case ScoutState::Receiver: make_link(mouth, r, r.receiver, false, LinkState::Active); break;
            case ScoutState::Sink: make_link(mouth, r, r.receiver, true, LinkState::Active); break;
            case ScoutState::ClosedMouth: make_link(mouth, r, "", false, LinkState::Closed); break;
            case ScoutState::Unresolved: make_link(mouth, r, "", false, LinkState::Unresolved); break;
            case ScoutState::Pit: {
                const auto own = receiver_at(r.end + Vec3{0, 0.01, 0}, "");
                const bool self = own && !own->sink && own->id == p.source;
                if (self && (!self_policy_ || self_policy_(mouth))) {
                    self_spills_.push_back(mouth);  // same body: no twin basin, the owner decides how to extend it
                    make_link(mouth, r, "", false, LinkState::Closed);
                } else if (const auto h = receiver_at(r.end + Vec3{0, 0.01, 0}, p.source)) {
                    make_link(mouth, r, h->id, h->sink, LinkState::Active);
                } else if (auto nb = factory_ ? factory_(r.end) : std::nullopt) {
                    const Id id = nb->basin.id;
                    require(!basins_.count(id), "factory returned an existing basin");
                    injected_ = add_exact(injected_, nb->basin.total());  // declared source
                    basins_.emplace(id, std::move(nb->basin));
                    if (nb->contains) local_tests_[id] = std::move(nb->contains);
                    for (Mouth& m : nb->mouths) {
                        require(m.basin == id && !mouths_.count(m.id), "invalid certified mouth");
                        const Id mid = m.id;
                        mouths_.emplace(mid, std::move(m));
                    }
                    make_link(mouth, r, id, false, LinkState::Active);
                } else {
                    make_link(mouth, r, "", false, LinkState::Unresolved);
                }
                break;
            }
        }
        pending_.erase(mouth);
    }
    void make_link(const Id& mouth, const ScoutResult& r, const Id& receiver, bool sink,
                   LinkState state) {
        Link l;
        l.id = "L" + std::to_string(++link_seq_);
        l.mouth = mouth;
        l.receiver = receiver;
        l.sink = sink;
        l.state = state;
        l.path = r;
        l.transit_s = r.transit_s;
        if (const auto mi = mouths_.find(mouth); mi != mouths_.end()) {
            l.scouted_at_s = now_;
            l.scouted_head_m = basins_.at(mi->second.basin).head() - mi->second.sill_head_m;
        }
        if (params_.channel_cap_enabled && std::isfinite(r.min_width_m))
            l.channel_cap_lps = 1000.0 * params_.channel_cw * r.min_width_m *
                                std::pow(params_.channel_depth_m, 1.5);
        mouth_link_[mouth] = l.id;
        links_.emplace(l.id, std::move(l));
    }
    void transfer(double dt) {
        // Litres already in flight per receiving basin (all links, any state).
        std::map<Id, Litres> inflight;
        for (const auto& [id, l] : links_)
            if (!l.sink)
                for (const Packet& p : l.queue) inflight[l.receiver] = add_exact(inflight[l.receiver], p.litres);
        for (auto& [id, l] : links_) {
            if (l.state != LinkState::Active) continue;
            const Mouth& m = mouths_.at(l.mouth);
            Basin& src = basins_.at(m.basin);
            const double sill_abs = src.floor_y_m + m.sill_head_m;
            const double recv_surf =
                l.sink ? -inf
                       : (params_.inflight_backpressure ? basins_.at(l.receiver).surface_y_if(inflight[l.receiver])
                                                        : basins_.at(l.receiver).surface_y());
            l.merge_candidate = !l.sink && recv_surf >= sill_abs - 1e-9;
            const double h = src.surface_y() - std::max(sill_abs, recv_surf);
            l.rate_lps = 0;
            l.diag_h_m = h;
            l.diag_sill_y = sill_abs;
            l.diag_src_y = src.surface_y();
            l.diag_recv_y = recv_surf;
            if (h <= 0) continue;
            // Litres above the certified top (`excess`) have no real geometry behind them: their "head" is an artefact of a
            // tiny top area and must not drive the weir law (it drained whole reservoirs in 0.1 s). The law only sees the
            // head the certified body can really hold above the sill, plus a small allowance.
            const double h_law = src.fixed ? h : std::min(h, std::max(0.0, src.max_head_m() - m.sill_head_m) + 0.5);
            const double q = std::min(m.law_lps(h_law), l.channel_cap_lps);
            l.rate_lps = q;
            const double f = q * dt + l.residual;
            Litres whole = static_cast<Litres>(std::floor(f));
            const Litres avail = src.fixed ? std::numeric_limits<Litres>::max()
                                           : std::max<Litres>(0, src.total() - src.volume_at_head(m.sill_head_m));
            if (whole > avail) {
                whole = avail;
                l.residual = 0;
            } else {
                l.residual = f - static_cast<double>(whole);
            }
            if (whole <= 0) continue;
            if (src.fixed) injected_ = add_exact(injected_, whole);  // external water enters the world
            src.take(whole);  // atomic debit; the litres now belong to the link
            l.queue.push_back({whole, now_ + l.transit_s});
            l.debited = add_exact(l.debited, whole);
            if (!l.sink) inflight[l.receiver] = add_exact(inflight[l.receiver], whole);
        }
    }
    void deliver() {
        std::vector<Id> done;
        for (auto& [id, l] : links_) {
            while (!l.queue.empty() && l.queue.front().arrive_s <= now_ + 1e-12) {
                const Litres n = l.queue.front().litres;
                if (l.sink) sinks_.at(l.receiver).received = add_exact(sinks_.at(l.receiver).received, n);
                else basins_.at(l.receiver).receive(n);
                l.delivered = add_exact(l.delivered, n);
                l.queue.pop_front();
            }
            if (l.state == LinkState::Draining && l.queue.empty()) done.push_back(id);
        }
        for (const Id& id : done) links_.erase(id);
    }

    TerrainView terrain_;
    GraphParams params_;
    BasinFactory factory_;
    std::map<Id, Basin> basins_;
    std::map<Id, Sink> sinks_;
    std::map<Id, Mouth> mouths_;
    std::map<Id, Link> links_;
    std::map<Id, Id> mouth_link_;
    std::vector<Id> self_spills_;
    std::function<bool(const Id&)> self_policy_;  // true: close the mouth (owner extends the body); false: treat as a normal exit
    std::map<Id, Pending> pending_;
    Litres injected_ = 0;
    std::size_t queries_ = 0, scout_steps_ = 0, link_seq_ = 0;
    double now_ = 0;
};
}  // namespace sandbox::scout
