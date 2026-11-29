#pragma once
// ED-DFL DFL2, deterministic, single-owner integer-litre transport core.
// Pure C++20. No Godot, terrain stream, 3D cellular grid or global water tick.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace sandbox::fluids {
using Litres = std::int64_t;
using Id = std::string;
constexpr double kTickSeconds = 0.05;
constexpr std::uint64_t kTickHz = 20;
constexpr std::size_t kMaxParcelsPerSegment = 4096;
inline void ensure(bool ok, const char* why) {
    if (!ok) throw std::invalid_argument(why);
}
inline Litres checked_sum(Litres a, Litres b) {
    if ((b > 0 && a > std::numeric_limits<Litres>::max() - b) ||
        (b < 0 && a < std::numeric_limits<Litres>::min() - b))
        throw std::overflow_error("DFL integer litres overflow");
    return a + b;
}
inline void id_ok(const Id& id) {
    ensure(!id.empty() && id.size() <= 128, "invalid DFL identifier");
    for (unsigned char c : id) ensure(c > 32 && c < 127, "invalid DFL ID character");
}
struct Material {
    Id id;
    double density_kg_m3 = 1000.0;
    double viscosity_ratio = 1.0; // normalized against water (water=1)
};
struct CapacityPoint {
    double head_m = 0;
    Litres litres = 0;
};
struct CapacityCurve {
    std::vector<CapacityPoint> points;
    explicit CapacityCurve(std::vector<CapacityPoint> p) : points(std::move(p)) {
        ensure(points.size() >= 2 && points.size() <= 256, "capacity knot count");
        ensure(points.front().litres == 0, "capacity must start at zero litres");
        for (std::size_t i = 0; i < points.size(); ++i) {
            ensure(std::isfinite(points[i].head_m) && points[i].litres >= 0,
                   "capacity point not finite/positive");
            if (i) ensure(points[i].head_m > points[i-1].head_m &&
                          points[i].litres > points[i-1].litres,
                          "capacity curve must be strictly monotonic");
        }
    }
    Litres maximum() const { return points.back().litres; }
    double head(Litres v) const {
        ensure(v >= 0 && v <= maximum(), "volume outside capacity");
        if (v == maximum()) return points.back().head_m;
        auto upper = std::upper_bound(points.begin(), points.end(), v,
            [](Litres x, const CapacityPoint& p){return x < p.litres;});
        if (upper == points.begin()) return points.front().head_m;
        const auto& b = *upper;
        const auto& a = *(upper-1);
        return a.head_m + (b.head_m-a.head_m) *
               (static_cast<double>(v-a.litres)/static_cast<double>(b.litres-a.litres));
    }
    Litres volume_at(double h) const {
        ensure(std::isfinite(h), "nonfinite head");
        if (h <= points.front().head_m) return 0;
        if (h >= points.back().head_m) return maximum();
        auto upper = std::upper_bound(points.begin(), points.end(), h,
            [](double x, const CapacityPoint& p){return x < p.head_m;});
        const auto& b = *upper;
        const auto& a = *(upper-1);
        auto v = static_cast<double>(a.litres) +
                 static_cast<double>(b.litres-a.litres) *
                 ((h-a.head_m)/(b.head_m-a.head_m));
        return std::clamp(static_cast<Litres>(std::llround(v)),
                          a.litres, b.litres);
    }
};
enum class Activity : std::uint8_t { Stable, Active };
enum class ReservoirType : std::uint8_t { Finite, FixedHead };
struct Reservoir {
    Id id, material_id;
    ReservoirType type = ReservoirType::Finite;
    CapacityCurve capacity{{{0,0},{1,1}}};
    Litres litres = 0; // fixed-head boundaries NEVER own finite mass
    double fixed_head_m = 0;
    Activity activity = Activity::Stable;
    std::uint64_t revision = 0;
    double head() const {
        return type == ReservoirType::FixedHead ? fixed_head_m : capacity.head(litres);
    }
    Litres free_litres() const {
        return type == ReservoirType::FixedHead ?
            std::numeric_limits<Litres>::max() : capacity.maximum()-litres;
    }
};
struct SegmentGeometry {
    double length_m = 1;
    double area_m2 = 0.5;
    double drop_m = 0; // >=0: horizontal channel or downward fall
};
struct GeometryProvider {
    virtual ~GeometryProvider() = default;
    virtual std::vector<SegmentGeometry> describe(const Id& link_id) const = 0;
};
struct Portal {
    Id id, source, destination, material_id;
    double sill_m = 0;
    double area_m2 = 0.2;
    double coefficient = 0.62;
    double max_lps = 10000;
    bool open = true;
};
enum class LinkPhase : std::uint8_t { Discover, Advance, Transfer, Drain, Dormant };
struct Parcel {
    Litres litres = 0;
    std::uint64_t ready_tick = 0;
};
struct WetSegment {
    Litres maximum = 0;
    Litres litres = 0;
    std::uint32_t travel_ticks = 1;
    double velocity_mps = 0; // deterministic geometry/material-derived approximate velocity
    SegmentGeometry geometry; // retain bounded abstract path for DFL3 renderer adapter
    std::deque<Parcel> fifo;
};
struct Link {
    Id id, material_id;
    Portal portal;
    std::vector<WetSegment> segments;
    std::uint64_t local_tick = 0;
    std::uint64_t due_ticks = 0;
    Litres volume_litres = 0;
    Litres lifetime_delivered = 0;
    Litres lifetime_admitted = 0;
    double discharge_remainder = 0;
    double last_head_difference_m = 0;
    double effective_area_m2 = 0;
    double last_admitted_lps = 0;
    double last_delivered_lps = 0;
    Litres last_admitted_litres = 0;
    Litres last_delivered_litres = 0;
    LinkPhase phase = LinkPhase::Discover;
    bool ever_reached_destination = false;
    std::size_t wet_start() const {
        for (std::size_t i=0;i<segments.size();++i) if (segments[i].litres) return i;
        return segments.size();
    }
    std::size_t wet_end() const {
        for (std::size_t i=segments.size();i>0;--i) if (segments[i-1].litres) return i-1;
        return segments.size();
    }
};
struct Ledger {
    Litres initial = 0;
    Litres injected = 0;
    Litres drained = 0;
    Litres finite_reservoirs = 0;
    Litres in_flight = 0;
    Litres inactive_owned = 0;
    bool exact() const {
        return checked_sum(initial,checked_sum(injected,-drained)) ==
               checked_sum(checked_sum(finite_reservoirs,in_flight),inactive_owned);
    }
};
struct StepReport {
    std::uint64_t tick = 0;
    std::size_t active_links = 0;
    std::size_t processed_link_ticks = 0;
    std::uint64_t pending_link_ticks = 0;
    Litres admitted = 0;
    Litres delivered = 0;
    std::size_t individual_reservoir_ticks = 0; // always zero by construction
};
class Core {
public:
    explicit Core(std::size_t work_budget = 8) : work_budget_(work_budget) {
        ensure(work_budget > 0 && work_budget <= 4096, "invalid per-tick link budget");
    }
    void register_material(Material m) {
        id_ok(m.id);
        ensure(std::isfinite(m.density_kg_m3) && m.density_kg_m3>0 &&
               std::isfinite(m.viscosity_ratio) && m.viscosity_ratio>=1.0 &&
               m.viscosity_ratio<=100000.0, "invalid material physics");
        const Id id=m.id;
        ensure(materials_.emplace(id,std::move(m)).second, "duplicate material ID");
        accounting_.try_emplace(id);
    }
    void add_finite(Id id, Id material, CapacityCurve curve, Litres volume,
                    std::uint64_t revision = 0) {
        id_ok(id); require_material(material);
        ensure(volume>=0 && volume<=curve.maximum(), "finite initial volume out of range");
        ensure(!reservoirs_.contains(id), "duplicate reservoir");
        auto r = Reservoir{ id, material, ReservoirType::Finite,
                            std::move(curve),volume,0,Activity::Stable,revision };
        auto& ledger = accounting_[material];
        ledger.initial = checked_sum(ledger.initial, volume);
        reservoirs_.emplace(std::move(id),std::move(r));
    }
    void add_fixed_head(Id id, Id material, double head_m,
                        std::uint64_t revision = 0) {
        id_ok(id); require_material(material);
        ensure(std::isfinite(head_m) && std::abs(head_m)<100000, "boundary head");
        ensure(!reservoirs_.contains(id), "duplicate boundary");
        reservoirs_.emplace(id,Reservoir{id,material,ReservoirType::FixedHead,
                 CapacityCurve({{0,0},{1,1}}),0,head_m,Activity::Stable,revision});
    }
    void add_link(Id id, Portal portal, const GeometryProvider& geometry) {
        id_ok(id); id_ok(portal.id);
        ensure(portal.id==id && !links_.contains(id),"duplicate/mismatched link ID");
        const auto& src = reservoir(portal.source);
        const auto& dst = reservoir(portal.destination);
        ensure(portal.source!=portal.destination,"self link");
        require_material(portal.material_id);
        ensure(src.material_id==portal.material_id &&
               dst.material_id==portal.material_id,"incompatible fluid mixing");
        ensure(std::isfinite(portal.sill_m) && std::abs(portal.sill_m)<100000 &&
               std::isfinite(portal.area_m2) && portal.area_m2>0 && portal.area_m2<=1000 &&
               std::isfinite(portal.coefficient) && portal.coefficient>0 &&
               portal.coefficient<=1 &&
               std::isfinite(portal.max_lps) && portal.max_lps>0 &&
               portal.max_lps<=1.0e9,"invalid portal geometry");
        auto path = geometry.describe(id);
        ensure(!path.empty() && path.size()<=64,"invalid bounded geometry path");
        Link link; link.id=id; link.material_id=portal.material_id; link.portal=std::move(portal);
        const auto visc = materials_.at(link.material_id).viscosity_ratio;
        for (const auto& part:path) {
            ensure(std::isfinite(part.length_m) && part.length_m>0 && part.length_m<=1000 &&
                   std::isfinite(part.area_m2) && part.area_m2>0 && part.area_m2<=1000 &&
                   std::isfinite(part.drop_m) && part.drop_m>=0 &&
                   part.drop_m<=part.length_m*10,"invalid segment geometry");
            const double cap = part.area_m2 * part.length_m * 1000.0;
            ensure(cap>=1 && cap<1.0e11,"segment volume outside supported range");
            const double speed = std::clamp(4.0/std::sqrt(visc) *
                                 (1.0 + std::sqrt(part.drop_m/part.length_m)),0.05,80.0);
            const double ticks = std::ceil(part.length_m/(speed*kTickSeconds));
            ensure(ticks>=1 && ticks<1000000,"unbounded segment latency");
            link.segments.push_back(WetSegment{static_cast<Litres>(std::floor(cap)),
                                               0,static_cast<std::uint32_t>(ticks),speed,part,{}});
        }
        const auto source_id=link.portal.source, dest_id=link.portal.destination;
        links_.emplace(id,std::move(link));
        adjacency_[source_id].insert(id);
        adjacency_[dest_id].insert(id);
        activate(id);
    }
    void set_portal_open(const Id& id,bool open) {
        auto& link = link_mut(id);
        if (link.portal.open==open) return;
        link.portal.open=open; 
        activate(id);
    }
    void set_fixed_head(const Id& id,double h) {
        ensure(std::isfinite(h) && std::abs(h)<100000, "invalid boundary level");
        auto& r=reservoir_mut(id);
        ensure(r.type==ReservoirType::FixedHead,"not a fixed-head boundary");
        r.fixed_head_m=h; ++r.revision; wake(id);
    }
    void inject(const Id& id,Litres volume) {
        ensure(volume>0, "injection must be positive");
        auto& r=reservoir_mut(id);
        ensure(r.type==ReservoirType::Finite,"inject only into finite owner");
        ensure(volume<=r.free_litres(),"injection exceeds capacity");
        auto& l=accounting_.at(r.material_id);
        const auto total=checked_sum(l.injected,volume);
        r.litres+=volume; l.injected=total; ++r.revision; wake(id);
    }
    void drain(const Id& id,Litres volume) {
        ensure(volume>0,"drain must be positive");
        auto& r=reservoir_mut(id);
        ensure(r.type==ReservoirType::Finite && volume<=r.litres,
               "drain exceeds owned volume");
        auto& l=accounting_.at(r.material_id);
        const auto total=checked_sum(l.drained,volume);
        r.litres-=volume; l.drained=total; ++r.revision; wake(id);
    }
    const Reservoir& reservoir(const Id& id) const {
        auto it=reservoirs_.find(id);
        if(it==reservoirs_.end())throw std::out_of_range("reservoir absent");
        return it->second;
    }
    const Link& link(const Id& id) const {
        auto it=links_.find(id);
        if(it==links_.end())throw std::out_of_range("link absent");
        return it->second;
    }
    const Material& material(const Id& id) const {
        auto it=materials_.find(id);
        if(it==materials_.end())throw std::out_of_range("material absent");
        return it->second;
    }
    std::size_t material_count() const {return materials_.size();}
    std::size_t reservoir_count() const {return reservoirs_.size();}
    std::size_t active_link_count() const {return active_.size();}
    std::uint64_t clock() const {return clock_;}
    Ledger ledger(const Id& material_id) const {
        require_material(material_id);
        Ledger out=accounting_.at(material_id);
        for (const auto& [id,r]:reservoirs_) {
            (void)id;
            if(r.material_id==material_id && r.type==ReservoirType::Finite)
                out.finite_reservoirs=checked_sum(out.finite_reservoirs,r.litres);
        }
        for (const auto& [id,l]:links_) {
            (void)id;
            if(l.material_id==material_id) {
                out.in_flight=checked_sum(out.in_flight,l.volume_litres);
                Litres seg_sum=0;
                for (const auto& s:l.segments) {
                    Litres parcels=0;
                    for (const auto& p:s.fifo) parcels=checked_sum(parcels,p.litres);
                    ensure(s.litres==parcels && s.litres>=0 && s.litres<=s.maximum,
                           "segment conservation violated");
                    seg_sum=checked_sum(seg_sum,s.litres);
                }
                ensure(seg_sum==l.volume_litres, "link conservation violated");
            }
        }
        ensure(out.exact(),"DFL2 integer ledger mismatch");
        return out;
    }
    void audit() const {
        for (const auto& [id,m]:materials_) {
            (void)m;
            (void)ledger(id);
        }
    }
    StepReport tick() {
        ensure(clock_<std::numeric_limits<std::uint64_t>::max()-1,"time overflow");
        ++clock_;
        for (const auto& id:active_) {
            auto& l=links_.at(id);
            ensure(l.due_ticks<std::numeric_limits<std::uint64_t>::max()-1,
                   "bounded scheduler debt overflow");
            ++l.due_ticks;
        }
        StepReport report; report.tick=clock_;
        while (report.processed_link_ticks<work_budget_ && !active_.empty()) {
            auto it=active_.lower_bound(cursor_);
            if(it==active_.end()) it=active_.begin();
            const auto id=*it;
            cursor_=id+std::string(1,'\0');
            auto& l=links_.at(id);
            if(l.due_ticks==0) break;
            --l.due_ticks;
            advance(l,report);
            ++report.processed_link_ticks;
            if(!can_feed(l) && !has_progress(l)) {
                l.phase=LinkPhase::Dormant;
                if(l.volume_litres==0)l.ever_reached_destination=false;
                l.due_ticks=0;
                active_.erase(id);
                refresh_activity(l.portal.source);
                refresh_activity(l.portal.destination);
            }
        }
        report.active_links=active_.size();
        for (const auto& id:active_) report.pending_link_ticks+=links_.at(id).due_ticks;
        return report;
    }
private:
    std::map<Id,Material> materials_;
    std::map<Id,Reservoir> reservoirs_;
    std::map<Id,Link> links_;
    std::map<Id,Ledger> accounting_;
    std::map<Id,std::set<Id>> adjacency_;
    std::set<Id> active_;
    std::size_t work_budget_;
    std::uint64_t clock_=0;
    Id cursor_;
    void require_material(const Id& id) const {
        ensure(materials_.contains(id),"unregistered material");
    }
    Reservoir& reservoir_mut(const Id& id) {
        auto it=reservoirs_.find(id);
        if(it==reservoirs_.end())throw std::out_of_range("reservoir absent");
        return it->second;
    }
    Link& link_mut(const Id& id) {
        auto it=links_.find(id);
        if(it==links_.end())throw std::out_of_range("link absent");
        return it->second;
    }
    void activate(const Id& id) {
        auto& l=links_.at(id);
        if(l.phase==LinkPhase::Dormant) l.phase=LinkPhase::Discover;
        active_.insert(id);
        reservoir_mut(l.portal.source).activity=Activity::Active;
        reservoir_mut(l.portal.destination).activity=Activity::Active;
    }
    void refresh_activity(const Id& id) {
        auto& r=reservoir_mut(id);
        bool engaged=false;
        if(auto it=adjacency_.find(id);it!=adjacency_.end())
            for(const auto& edge:it->second) if(active_.contains(edge)) {
                engaged=true;break;
            }
        r.activity=engaged ? Activity::Active : Activity::Stable;
    }
    void wake(const Id& reservoir_id) {
        const auto it=adjacency_.find(reservoir_id);
        if(it==adjacency_.end())return;
        for (const auto& id:it->second) activate(id);
    }
    static bool room_for_batch(const WetSegment& s,std::uint64_t ready_tick) {
        return s.fifo.size()<kMaxParcelsPerSegment ||
            (!s.fifo.empty() && s.fifo.back().ready_tick==ready_tick);
    }
    bool can_feed(const Link& l) const {
        if(!l.portal.open)return false;
        const auto& src=reservoir(l.portal.source);
        const auto& dst=reservoir(l.portal.destination);
        if(src.type==ReservoirType::Finite && src.litres==0)return false;
        if(src.head()<=l.portal.sill_m || src.head()<=dst.head()+1e-7)return false;
        return l.segments.front().litres<l.segments.front().maximum &&
               room_for_batch(l.segments.front(),
                   l.local_tick+l.segments.front().travel_ticks);
    }
    bool has_progress(const Link& l) const {
        // A fully backpressured link owns its parcels while dormant. Wake
        // only on capacity/head/portal events, not on every world tick.
        for (std::size_t i=0;i<l.segments.size();++i) {
            const auto& s=l.segments[i];
            if(s.fifo.empty())continue;
            if(s.fifo.front().ready_tick>l.local_tick)return true;
            const auto space=(i+1==l.segments.size()) ?
                reservoir(l.portal.destination).free_litres() :
                l.segments[i+1].maximum-l.segments[i+1].litres;
            if(space>0 && (i+1==l.segments.size() ||
                room_for_batch(l.segments[i+1],
                    l.local_tick+l.segments[i+1].travel_ticks)))return true;
        }
        return false;
    }
    Litres attempt_input(Link& l) {
        if(!can_feed(l))return 0;
        auto& src=reservoir_mut(l.portal.source);
        const auto& dest=reservoir(l.portal.destination);
        const auto& m=material(l.material_id);
        const double head=src.head();
        const double delta=std::min(head-l.portal.sill_m,head-dest.head());
        if(delta<=0.0)return 0;
        const double lps=std::min(l.portal.max_lps,
            l.portal.coefficient*l.portal.area_m2*1000.0*
            std::sqrt(2.0*9.81*delta)/std::sqrt(m.viscosity_ratio));
        const double exact=lps*kTickSeconds+l.discharge_remainder;
        ensure(std::isfinite(exact) && exact>=0 && exact<1000000000,
               "flow computation overflow");
        const auto requested=static_cast<Litres>(std::floor(exact));
        const auto& first=l.segments.front();
        const auto space=first.maximum-first.litres;
        Litres allowed=std::min(requested,space);
        if(src.type==ReservoirType::Finite)allowed=std::min(allowed,src.litres);
        if(allowed<=0) {
            if(requested==0 && space>0 &&
               (src.type==ReservoirType::FixedHead || src.litres>0)) {
                // Sub-litre flow accumulates deterministically. In particular
                // viscous lava must not stall at Q*dt < 1 litre.
                l.discharge_remainder=exact;
            } else {
                // No phantom credit while physically blocked or out of water.
                l.discharge_remainder=0;
            }
            return 0;
        }
        if(src.type==ReservoirType::FixedHead) {
            auto& ledger=accounting_.at(l.material_id);
            ledger.injected=checked_sum(ledger.injected,allowed);
        } else {
            src.litres-=allowed; ++src.revision;
            wake(src.id);
        }
        l.discharge_remainder=exact-static_cast<double>(requested);
        if(l.discharge_remainder<0)l.discharge_remainder=0;
        return allowed;
    }
    void push(WetSegment& s,Litres volume,std::uint64_t ready) {
        if(volume<=0)return;
        ensure(s.litres<=s.maximum-volume,"segment overflow");
        s.litres+=volume;
        ensure(room_for_batch(s,ready),"DFL2 segment parcel budget exhausted");
        if(!s.fifo.empty() && s.fifo.back().ready_tick==ready)
            s.fifo.back().litres=checked_sum(s.fifo.back().litres,volume);
        else s.fifo.push_back({volume,ready});
    }
    void advance(Link& l,StepReport& report) {
        ++l.local_tick;
        Litres delivered_local=0;
        // Process downstream first: no parcel may traverse multiple stages
        // on a single fixed tick, regardless of geometry or queue budget.
        for (std::size_t rev=l.segments.size();rev>0;--rev) {
            const auto i=rev-1;
            auto& seg=l.segments[i];
            while (!seg.fifo.empty() && seg.fifo.front().ready_tick<=l.local_tick) {
                Litres free_capacity=0;
                const bool last=(i+1==l.segments.size());
                if(last) free_capacity=reservoir(l.portal.destination).free_litres();
                else free_capacity=l.segments[i+1].maximum-l.segments[i+1].litres;
                if(free_capacity<=0)break;
                const auto moved=std::min(seg.fifo.front().litres,free_capacity);
                if(moved<=0)break;
                if(last) {
                    auto& dst=reservoir_mut(l.portal.destination);
                    if(dst.type==ReservoirType::FixedHead) {
                        auto& ledger=accounting_.at(l.material_id);
                        ledger.drained=checked_sum(ledger.drained,moved);
                    } else {
                        dst.litres=checked_sum(dst.litres,moved);
                        ++dst.revision;
                        wake(dst.id);
                    }
                    l.ever_reached_destination=true;
                    l.lifetime_delivered=checked_sum(l.lifetime_delivered,moved);
                    report.delivered=checked_sum(report.delivered,moved);
                    delivered_local=checked_sum(delivered_local,moved);
                } else {
                    auto& next=l.segments[i+1];
                    push(next,moved,l.local_tick+next.travel_ticks);
                }
                seg.litres-=moved;
                l.volume_litres-=last ? moved : 0;
                seg.fifo.front().litres-=moved;
                if(!seg.fifo.front().litres)seg.fifo.pop_front();
            }
        }
        l.last_head_difference_m=reservoir(l.portal.source).head()-
                                 reservoir(l.portal.destination).head();
        l.effective_area_m2=(l.portal.open &&
            reservoir(l.portal.source).head()>l.portal.sill_m) ? l.portal.area_m2 : 0.0;
        const Litres input=attempt_input(l);
        if(input) {
            auto& first=l.segments.front();
            push(first,input,l.local_tick+first.travel_ticks);
            l.volume_litres=checked_sum(l.volume_litres,input);
            l.lifetime_admitted=checked_sum(l.lifetime_admitted,input);
            report.admitted=checked_sum(report.admitted,input);
        }
        l.last_admitted_litres=input;
        l.last_delivered_litres=delivered_local;
        l.last_admitted_lps=static_cast<double>(input)/kTickSeconds;
        l.last_delivered_lps=static_cast<double>(delivered_local)/kTickSeconds;
        if(input>0) l.phase=l.ever_reached_destination ?
            LinkPhase::Transfer : LinkPhase::Advance;
        else if(l.volume_litres>0) l.phase=LinkPhase::Drain;
        else l.phase=LinkPhase::Dormant;
    }
};
} // namespace sandbox::fluids
