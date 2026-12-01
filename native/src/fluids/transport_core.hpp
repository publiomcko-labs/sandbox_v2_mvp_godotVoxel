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
// Union of two independently sampled subsets of the same *excavated* air
// domain. Carving never destroys prior cells: max(C_old,C_new) is a lower
// bound and never fabricates or duplicates litres. The true combined C(h)
// needs the contiguous local-domain survey from DFL4-C.
inline CapacityCurve conservative_capacity_union(const CapacityCurve& old_curve,
                                                  const CapacityCurve& new_curve) {
    std::vector<double> levels;
    levels.reserve(old_curve.points.size()+new_curve.points.size());
    for(const auto& p:old_curve.points)levels.push_back(p.head_m);
    for(const auto& p:new_curve.points)levels.push_back(p.head_m);
    std::sort(levels.begin(),levels.end());
    levels.erase(std::unique(levels.begin(),levels.end()),levels.end());
    ensure(levels.size()<=256,"capacity union exceeds local knot budget");
    std::vector<CapacityPoint> merged{{levels.front(),0}};
    for(std::size_t i=1;i<levels.size();++i) {
        const Litres value=std::max(old_curve.volume_at(levels[i]),
                                    new_curve.volume_at(levels[i]));
        if(value>merged.back().litres)
            merged.push_back({levels[i],value});
    }
    ensure(merged.size()>=2,"empty capacity union");
    return CapacityCurve(std::move(merged));
}
// Add disjoint SDF-certified capacity domains at a shared equilibrium
// head. Unlike max-union for a carved sample of the SAME domain, their
// independent connected free-space sets own non-overlapping capacity.
inline CapacityCurve summed_disjoint_capacity(const CapacityCurve& a,
                                              const CapacityCurve& b) {
    std::vector<double> levels;
    levels.reserve(a.points.size()+b.points.size());
    for(const auto& p:a.points)levels.push_back(p.head_m);
    for(const auto& p:b.points)levels.push_back(p.head_m);
    std::sort(levels.begin(),levels.end());
    levels.erase(std::unique(levels.begin(),levels.end()),levels.end());
    ensure(levels.size()<=256,"combined basin knot budget");
    std::vector<CapacityPoint> combined{{levels.front(),0}};
    for(std::size_t i=1;i<levels.size();++i) {
        const auto litres=checked_sum(a.volume_at(levels[i]),
                                      b.volume_at(levels[i]));
        if(litres>combined.back().litres)
            combined.push_back({levels[i],litres});
    }
    ensure(combined.size()>=2,"nonempty combined basin capacity");
    return CapacityCurve(std::move(combined));
}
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
    bool endpoint_certified = true;
    // CSG-cut topology handle: no owned parcels or admission while sealed.
    bool sealed_by_terrain = false;
    bool ever_reached_destination = false;
    // Purely visual occupancy envelope; no parcel or litre mutation.
    // A parcel's causal position is derived from FIFO ready_tick and segment
    // travel_ticks. Fluid below the segment's full cross section still forms
    // a shallow connected stream, not isolated "volume-percent dashes".
    // The small 0.08 bound keeps the first wet front visible without
    // teleporting it to the receiver or hiding trailing drainage.
    std::pair<double,double> visible_span(const WetSegment& segment) const {
        if(segment.litres==0 || segment.fifo.empty())return {0,0};
        auto position=[&](std::uint64_t ready) {
            const auto entered=ready>=segment.travel_ticks ?
                ready-segment.travel_ticks:0;
            return std::clamp(
                (static_cast<double>(local_tick)-static_cast<double>(entered))/
                static_cast<double>(segment.travel_ticks),0.0,1.0);
        };
        const double head=position(segment.fifo.front().ready_tick);
        const double tail=position(segment.fifo.back().ready_tick);
        const double a=std::clamp(tail-0.08,0.0,1.0);
        const double c=std::clamp(head+0.08,0.0,1.0);
        return {a,std::max(a,c)};
    }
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
// DFL4-A: bounded local topology transaction. Edits name only affected owners
// and links. Existing parcels remain on their causal link in FIFO order.
// Creation of an owner is NOT external water injection: owned litres must
// come from explicit transfers from existing finite reservoirs.
struct TopologyPatch {
    struct Create {Id id,material;CapacityCurve capacity;};
    struct Resize {Id id;CapacityCurve capacity;};
    struct Transfer {Id from,to;Litres litres;};
    struct Redirect {Id link_id,source,destination;};
    // A proved SDF edit may reduce a wet link segment without erasing its
    // FIFO. Excess owned parcels move only to the physically adjacent
    // finite endpoint, with exact integer accounting.
    struct SegmentResize {
        Id link_id;
        std::size_t index=0;
        Litres capacity=0;
        Id refuge;
    };
    // Immutable edit-time cut plan, physically screened by post-CSG SDF.
    // The old FIFO is disjointly displaced along its own still-open side.
    struct LinkSeal {
        Id link_id;
        std::size_t first_cut=0,last_cut=0;
        double cut_fraction=0.5;
        Id upstream_refuge,downstream_refuge;
    };
    std::uint64_t expected_epoch=0, terrain_revision=0;
    std::vector<Create> creates;
    std::vector<Resize> resizes;
    std::vector<Transfer> transfers;
    std::vector<Redirect> redirects;
    std::vector<SegmentResize> segment_resizes;
    std::vector<LinkSeal> link_seals;
    std::vector<Id> reopen_links;
    std::vector<Id> retires;
    // Links may be retired only AFTER their owned FIFO parcels have drained.
    // A link with one litre in transit is never silently collapsed.
    std::vector<Id> retire_links;
    bool fail_before_commit=false; // deterministic rollback fixture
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
    void add_link(Id id, Portal portal, const GeometryProvider& geometry, bool endpoint_certified = true) {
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
        link.endpoint_certified=endpoint_certified;
        for (const auto& part:path) link.segments.push_back(make_segment(link.material_id,part));
        const auto source_id=link.portal.source, dest_id=link.portal.destination;
        links_.emplace(id,std::move(link));
        adjacency_[source_id].insert(id);
        adjacency_[dest_id].insert(id);
        activate(id);
    }
    void append_segment(const Id& id,SegmentGeometry part) {
        auto& l=link_mut(id);
        ensure(!l.endpoint_certified && l.segments.size()<64,"only provisional links extend");
        l.segments.push_back(make_segment(l.material_id,part));
        activate(id);
    }
    void certify_endpoint(const Id& id,const Id& destination) {
        auto& l=link_mut(id);
        ensure(!l.endpoint_certified,"already certified");
        const auto& dest=reservoir(destination);
        ensure(dest.material_id==l.material_id && destination!=l.portal.source,
               "incompatible/invalid certified destination");
        const Id old=l.portal.destination;
        adjacency_[old].erase(id);
        adjacency_[destination].insert(id);
        l.portal.destination=destination;
        l.endpoint_certified=true;
        activate(id);
    }
    void set_portal_geometry(const Id& id,double sill_m,double area_m2) {
        ensure(std::isfinite(sill_m) && std::abs(sill_m)<100000 &&
               std::isfinite(area_m2) && area_m2>0 && area_m2<=128,
               "invalid edited portal geometry");
        auto& link=link_mut(id);
        if(link.portal.sill_m==sill_m && link.portal.area_m2==area_m2)return;
        link.portal.sill_m=sill_m;
        link.portal.area_m2=area_m2;
        link.discharge_remainder=0; // never transfer fractional old-geometry credit
        activate(id);
    }
    void set_portal_open(const Id& id,bool open) {
        auto& link = link_mut(id);
        ensure(!open || !link.sealed_by_terrain,
               "cannot open a physically severed link without SDF reproof");
        if (link.portal.open==open) return;
        link.portal.open=open; 
        activate(id);
    }
    // An endpoint placeholder is not a permanent reservoir. Remove it
    // after its last provisional link is certified against an actual owner.
    void retire_unlinked_boundary(const Id& id) {
        const auto& r=reservoir(id);
        ensure(r.type==ReservoirType::FixedHead,
               "cannot retire finite water as unresolved boundary");
        const auto adjacent=adjacency_.find(id);
        ensure(adjacent==adjacency_.end() ||adjacent->second.empty(),
               "cannot retire referenced boundary");
        if(adjacent!=adjacency_.end())adjacency_.erase(adjacent);
        reservoirs_.erase(id);
        ++topology_epoch_;
        audit();
    }
    void set_fixed_head(const Id& id,double h) {
        ensure(std::isfinite(h) && std::abs(h)<100000, "invalid boundary level");
        auto& r=reservoir_mut(id);
        ensure(r.type==ReservoirType::FixedHead,"not a fixed-head boundary");
        r.fixed_head_m=h; ++r.revision; wake(id);
    }
    // DFL4-R G1: merge a SDF-certified submerged annex into its source.
    // Caller must certify a connected closed volume and revised C(h).
    // No parcel can vanish, change material or become a second owner.
    Litres absorb_provisional_annex(const Id& id,
          const CapacityCurve& expanded,std::uint64_t revision) {
        ensure(revision>0,"annex revision required");
        const auto& l=link(id);
        ensure(!l.endpoint_certified,"annex link must be provisional");
        const auto& from=reservoir(l.portal.source);
        const auto& to=reservoir(l.portal.destination);
        ensure(from.type==ReservoirType::Finite &&
               to.type==ReservoirType::FixedHead &&
               from.material_id==l.material_id &&
               to.material_id==l.material_id,"annex owners/material");
        const auto a=adjacency_.find(from.id),b=adjacency_.find(to.id);
        ensure(a!=adjacency_.end() && a->second.contains(id) &&
               b!=adjacency_.end() && b->second.size()==1 &&
               b->second.contains(id),"annex shared unresolved end");
        const auto total=checked_sum(from.litres,l.volume_litres);
        ensure(total<=expanded.maximum() &&
               expanded.volume_at(from.head())>=from.litres,
               "annex has no certified storage for conserved litres");
        // Copy can allocate; complete all failure-prone preparation first.
        CapacityCurve prepared=expanded;
        const Id source=from.id,destination=to.id;
        const Litres moved=l.volume_litres;
        auto& owner=reservoir_mut(source);
        std::swap(owner.capacity,prepared);
        owner.litres=total;
        owner.revision=std::max(owner.revision,revision);
        active_.erase(id);
        adjacency_.at(source).erase(id);
        adjacency_.erase(destination);
        links_.erase(id);
        reservoirs_.erase(destination);
        ++topology_epoch_;
        wake(source);refresh_activity(source);
        audit();
        return moved;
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
    std::uint64_t topology_epoch() const {return topology_epoch_;}
    // Prepare all touched state locally, check invariants and revision,
    // then commit once. No global reservoir scan/copy, and no mutation on
    // invalid, unknown, capacity-conflicting or injected-failure plans.
    struct TopologyPreparation {
        std::map<Id,Reservoir> prepared;
        std::map<Id,Link> changed_links;
        std::map<Id,std::set<Id>> affected_adjacency;
        std::set<Id> fresh,retire,retiring_links;
    };
    // A pre-commit, read-only prepare step: two-phase terrain/hydraulic
    // transaction without copying the entire live world/ledger.
    TopologyPreparation prepare_topology(const TopologyPatch& patch) const {
        ensure(patch.expected_epoch==topology_epoch_,"stale topology epoch");
        ensure(patch.terrain_revision>0,"missing terrain revision");
        ensure(patch.creates.size()+patch.resizes.size()+
               patch.transfers.size()+patch.redirects.size()+
               patch.retires.size()+patch.retire_links.size()+
               patch.segment_resizes.size()+patch.link_seals.size()+
               patch.reopen_links.size()<=128,"unbounded topology patch");
        ensure(reservoirs_.size()+patch.creates.size()<=8192,
               "too many hydraulic owners");
        std::map<Id,Reservoir> prepared;
        std::set<Id> fresh,retire;
        auto get=[&](const Id& id)->Reservoir& {
            auto it=prepared.find(id);
            if(it!=prepared.end())return it->second;
            return prepared.emplace(id,reservoir(id)).first->second;
        };
        for(const auto& item:patch.creates) {
            id_ok(item.id);require_material(item.material);
            ensure(!reservoirs_.contains(item.id) &&
                   !prepared.contains(item.id),"created owner already exists");
            prepared.emplace(item.id,Reservoir{
                item.id,item.material,ReservoirType::Finite,
                item.capacity,0,0,Activity::Stable,patch.terrain_revision});
            fresh.insert(item.id);
        }
        for(const auto& item:patch.resizes) {
            auto& owner=get(item.id);
            ensure(owner.type==ReservoirType::Finite,
                   "resize requires finite owner");
            owner.capacity=item.capacity;
        }
        for(const auto& item:patch.transfers) {
            ensure(item.litres>0 && item.from!=item.to,
                   "invalid conservative owner transfer");
            auto& from=get(item.from);
            auto& to=get(item.to);
            ensure(from.type==ReservoirType::Finite &&
                   to.type==ReservoirType::Finite &&
                   from.material_id==to.material_id,
                   "incompatible topology owners");
            ensure(item.litres<=from.litres,"transfer exceeds owned mass");
            from.litres-=item.litres;
            to.litres=checked_sum(to.litres,item.litres);
        }
        std::map<Id,Link> changed_links;
        std::map<Id,std::set<Id>> affected_adjacency;
        auto neighbors=[&](const Id& owner)->std::set<Id>& {
            auto it=affected_adjacency.find(owner);
            if(it!=affected_adjacency.end())return it->second;
            auto old=adjacency_.find(owner);
            return affected_adjacency.emplace(owner,
                old==adjacency_.end()?std::set<Id>{}:old->second).first->second;
        };
        for(const auto& item:patch.redirects) {
            ensure(!changed_links.contains(item.link_id),
                   "duplicate link redirect");
            auto old=link(item.link_id);
            const auto& from=get(item.source);
            const auto& to=get(item.destination);
            ensure(item.source!=item.destination &&
                   from.material_id==old.material_id &&
                   to.material_id==old.material_id,
                   "invalid topology link endpoint/material");
            neighbors(old.portal.source).erase(item.link_id);
            neighbors(old.portal.destination).erase(item.link_id);
            neighbors(item.source).insert(item.link_id);
            neighbors(item.destination).insert(item.link_id);
            old.portal.source=item.source;
            old.portal.destination=item.destination;
            old.discharge_remainder=0;
            changed_links.emplace(item.link_id,std::move(old));
        }
        std::set<std::pair<Id,std::size_t>> resized_segments;
        for(const auto& spec:patch.segment_resizes) {
            ensure(resized_segments.insert({spec.link_id,spec.index}).second,
                   "duplicate segment resize");
            ensure(spec.capacity>=1 && spec.capacity<100000000000LL,
                   "invalid SDF-certified segment capacity");
            auto it=changed_links.find(spec.link_id);
            if(it==changed_links.end())
                it=changed_links.emplace(spec.link_id,link(spec.link_id)).first;
            auto& affected=it->second;
            ensure(spec.index<affected.segments.size(),
                   "segment index outside physical link");
            auto& segment=affected.segments[spec.index];
            const auto old_litres=segment.litres;
            if(old_litres>spec.capacity) {
                const Litres displaced=old_litres-spec.capacity;
                ensure(spec.refuge==affected.portal.source ||
                       spec.refuge==affected.portal.destination,
                       "displaced water refuge not on connected link");
                auto& refuge=get(spec.refuge);
                ensure(refuge.type==ReservoirType::Finite &&
                       refuge.material_id==affected.material_id,
                       "displaced water refuge not finite compatible");
                Litres remaining=displaced;
                const bool to_source=spec.refuge==affected.portal.source;
                while(remaining>0 && !segment.fifo.empty()) {
                    auto& parcel=to_source?segment.fifo.back():
                                           segment.fifo.front();
                    const Litres taken=std::min(remaining,parcel.litres);
                    parcel.litres-=taken;
                    remaining-=taken;
                    if(parcel.litres==0) {
                        if(to_source)segment.fifo.pop_back();
                        else segment.fifo.pop_front();
                    }
                }
                ensure(remaining==0,"orphan segment litres without FIFO");
                segment.litres-=displaced;
                ensure(affected.volume_litres>=displaced,
                       "segment relocation exceeds link ownership");
                affected.volume_litres-=displaced;
                refuge.litres=checked_sum(refuge.litres,displaced);
            }
            segment.maximum=spec.capacity;
            segment.geometry.area_m2=
                static_cast<double>(spec.capacity)/
                (segment.geometry.length_m*1000.0);
            affected.discharge_remainder=0;
        }
        // Atomic complete cut: every owned FIFO parcel is transferred to
        // its original SDF-reachable side at this accepted CSG event.
        // Normal advection never transports a parcel across the new wall.
        std::set<Id> sealed_ids;
        for(const auto& cut:patch.link_seals) {
            ensure(sealed_ids.insert(cut.link_id).second &&
                   !changed_links.contains(cut.link_id),
                   "duplicate/conflicting link seal");
            auto edge=link(cut.link_id);
            ensure(!edge.sealed_by_terrain &&edge.endpoint_certified &&
                   !edge.segments.empty() &&
                   cut.first_cut<=cut.last_cut &&
                   cut.last_cut<edge.segments.size() &&
                   std::isfinite(cut.cut_fraction) &&
                   cut.cut_fraction>0 &&cut.cut_fraction<1,
                   "invalid occupied-link seal plan");
            ensure(cut.upstream_refuge==edge.portal.source &&
                   cut.downstream_refuge==edge.portal.destination &&
                   cut.upstream_refuge!=cut.downstream_refuge,
                   "link cut would cross the wall to a wrong refuge");
            auto& upstream=get(cut.upstream_refuge);
            auto& downstream=get(cut.downstream_refuge);
            ensure(upstream.type==ReservoirType::Finite &&
                   downstream.type==ReservoirType::Finite &&
                   upstream.material_id==edge.material_id &&
                   downstream.material_id==edge.material_id,
                   "link cut requires same-material finite refuges");
            Litres source_litres=0,dest_litres=0,observed=0;
            const auto pivot=(cut.first_cut+cut.last_cut)/2;
            for(std::size_t j=0;j<edge.segments.size();++j) {
                auto& seg=edge.segments[j];
                Litres parcel_sum=0;
                for(const auto& parcel:seg.fifo) {
                    parcel_sum=checked_sum(parcel_sum,parcel.litres);
                    bool to_source=j<pivot;
                    if(j==pivot) {
                        const auto entered=parcel.ready_tick>=seg.travel_ticks?
                            parcel.ready_tick-seg.travel_ticks:0;
                        const auto elapsed=edge.local_tick>=entered?
                            edge.local_tick-entered:0;
                        const double fraction=std::min(1.0,
                            static_cast<double>(elapsed)/
                            static_cast<double>(seg.travel_ticks));
                        to_source=fraction<cut.cut_fraction;
                    }
                    if(to_source)
                        source_litres=checked_sum(source_litres,parcel.litres);
                    else dest_litres=checked_sum(dest_litres,parcel.litres);
                }
                ensure(parcel_sum==seg.litres,
                       "link cut parcel ownership mismatch");
                observed=checked_sum(observed,seg.litres);
                seg.fifo.clear();
                seg.litres=0;
            }
            ensure(observed==edge.volume_litres &&
                   checked_sum(source_litres,dest_litres)==observed,
                   "nonconservative occupied-link cut");
            ensure(source_litres<=upstream.free_litres() &&
                   dest_litres<=downstream.free_litres(),
                   "insufficient physical same-side cut refuge");
            upstream.litres=checked_sum(upstream.litres,source_litres);
            downstream.litres=checked_sum(downstream.litres,dest_litres);
            edge.volume_litres=0;
            edge.portal.open=false;
            edge.sealed_by_terrain=true;
            edge.phase=LinkPhase::Dormant;
            edge.discharge_remainder=0;
            edge.last_admitted_litres=0;
            edge.last_delivered_litres=0;
            edge.due_ticks=0;
            changed_links.emplace(cut.link_id,std::move(edge));
        }
        std::set<Id> reopened_ids;
        for(const auto& id:patch.reopen_links) {
            ensure(reopened_ids.insert(id).second &&
                   !changed_links.contains(id),
                   "duplicate/conflicting link reopen");
            auto edge=link(id);
            ensure(edge.sealed_by_terrain &&edge.volume_litres==0,
                   "only empty physically sealed links may reopen");
            edge.sealed_by_terrain=false;
            edge.portal.open=true;
            edge.discharge_remainder=0;
            changed_links.emplace(id,std::move(edge));
        }
        std::set<Id> retiring_links;
        for(const auto& id:patch.retire_links) {
            ensure(retiring_links.insert(id).second &&
                   !changed_links.contains(id),
                   "duplicate or redirected link retirement");
            const auto& link_to_retire=link(id);
            ensure(link_to_retire.volume_litres==0,
                   "cannot retire occupied FIFO link");
            for(const auto& segment:link_to_retire.segments)
                ensure(segment.litres==0 && segment.fifo.empty(),
                       "cannot retire occupied segment");
            neighbors(link_to_retire.portal.source).erase(id);
            neighbors(link_to_retire.portal.destination).erase(id);
        }
        for(const auto& id:patch.retires) {
            ensure(retire.insert(id).second && !fresh.contains(id),
                   "duplicate/created retirement");
            const auto& owner=get(id);
            ensure(owner.type==ReservoirType::Finite && owner.litres==0 &&
                   neighbors(id).empty(),"cannot retire wet/connected owner");
        }
        for(auto& [id,owner]:prepared) {
            (void)id;
            if(retire.contains(owner.id))continue;
            ensure(owner.litres>=0 && owner.litres<=owner.capacity.maximum(),
                   "capacity insufficient for redistributed mass");
            owner.revision=std::max(owner.revision,patch.terrain_revision);
        }
        ensure(!patch.fail_before_commit,"injected topology preparation failure");
        return TopologyPreparation{
            std::move(prepared),
            std::move(changed_links),
            std::move(affected_adjacency),
            std::move(fresh),
            std::move(retire),
            std::move(retiring_links)
        };
    }
    void validate_topology(const TopologyPatch& patch) const {
        // Prepare exactly the locally touched owners, links and adjacency.
        // This must succeed before any VoxelTool mutation occurs.
        (void)prepare_topology(patch);
    }
    void apply_topology(const TopologyPatch& patch) {
        auto state=prepare_topology(patch);
        auto& prepared=state.prepared;
        auto& changed_links=state.changed_links;
        auto& affected_adjacency=state.affected_adjacency;
        auto& fresh=state.fresh;
        auto& retire=state.retire;
        auto& retiring_links=state.retiring_links;
        // Staged nodes own their allocations. Existing values/sets are
        // swapped only after every validation. New map entries use node
        // handles and allocate nothing during commit.
        for(const auto& id:fresh)reservoirs_.insert(prepared.extract(id));
        for(auto& [id,owner]:prepared) {
            if(!retire.contains(id))std::swap(reservoirs_.at(id),owner);
        }
        for(auto& [id,edge]:changed_links)
            std::swap(links_.at(id),edge);
        for(auto it=affected_adjacency.begin();
                it!=affected_adjacency.end();) {
            if(!adjacency_.contains(it->first)) {
                auto moved=it++;
                adjacency_.insert(affected_adjacency.extract(moved));
            } else ++it;
        }
        for(auto& [id,neighbors_new]:affected_adjacency)
            std::swap(adjacency_.at(id),neighbors_new);
        for(const auto& id:retiring_links) {
            active_.erase(id);
            links_.erase(id);
        }
        for(const auto& id:retire) {
            adjacency_.erase(id);
            reservoirs_.erase(id);
        }
        ++topology_epoch_;
        for(const auto& [id,edge]:changed_links) {
            (void)edge;
            if(links_.at(id).sealed_by_terrain) {
                active_.erase(id);
                refresh_activity(links_.at(id).portal.source);
                refresh_activity(links_.at(id).portal.destination);
            } else activate(id);
        }
        for(const auto& [id,owner]:prepared) {
            (void)owner;
            if(!retire.contains(id))wake(id);
        }
        for(const auto& id:fresh)wake(id);
        for(const auto& [id,neighbors_updated]:affected_adjacency) {
            (void)neighbors_updated;
            if(reservoirs_.contains(id))refresh_activity(id);
        }
        audit();
    }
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
                if(l.sealed_by_terrain)
                    ensure(!l.portal.open &&l.volume_litres==0,
                           "sealed link retains flow or FIFO");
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
            // One causal substep per link per batch. A second batch may
            // discharge bounded scheduler debt if budget remains available.
            const auto limit=std::min(work_budget_-report.processed_link_ticks,
                                      active_.size());
            std::vector<Id> batch;
            batch.reserve(limit);
            auto it=active_.lower_bound(cursor_);
            if(it==active_.end())it=active_.begin();
            const auto population=active_.size();
            for(std::size_t visited=0;visited<population && batch.size()<limit;++visited) {
                const Id id=*it;
                if(++it==active_.end())it=active_.begin();
                if(links_.at(id).due_ticks>0)batch.push_back(id);
            }
            if(batch.empty())break;
            cursor_=batch.back()+std::string(1,'\0');
            // Phase 1a: progress already-owned parcels; every head snapshot
            // for new admission is taken AFTER these deliveries.
            for(const auto& id:batch) {
                auto& link=links_.at(id);
                --link.due_ticks;
                advance_delivery(link,report);
                ++report.processed_link_ticks;
            }
            // Phases 1b and 2: immutable source-head demands, followed by
            // integer conservative allocation and atomic source debits.
            allocate_and_admit(batch,report);
            for(const auto& id:batch) {
                auto& link=links_.at(id);
                if(link.last_admitted_litres>0)
                    link.phase=link.ever_reached_destination ?
                        LinkPhase::Transfer : LinkPhase::Advance;
                else if(link.volume_litres>0)
                    link.phase=LinkPhase::Drain;
                else link.phase=LinkPhase::Dormant;
                if(!can_feed(link) && !has_progress(link)) {
                    link.phase=LinkPhase::Dormant;
                    if(link.volume_litres==0)link.ever_reached_destination=false;
                    link.due_ticks=0;
                    active_.erase(id);
                    refresh_activity(link.portal.source);
                    refresh_activity(link.portal.destination);
                }
            }
        }
        report.active_links=active_.size();
        for(const auto& id:active_)
            report.pending_link_ticks+=links_.at(id).due_ticks;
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
    std::uint64_t topology_epoch_=0;
    Id cursor_;
    WetSegment make_segment(const Id& material_id,const SegmentGeometry& part) const {
        ensure(std::isfinite(part.length_m) && part.length_m>0 && part.length_m<=1000 &&
               std::isfinite(part.area_m2) && part.area_m2>0 && part.area_m2<=1000 &&
               std::isfinite(part.drop_m) && part.drop_m>=0 &&
               part.drop_m<=part.length_m*10,"invalid segment geometry");
        const double cap=part.area_m2*part.length_m*1000.0;
        ensure(cap>=1 && cap<1.0e11,"segment volume outside supported range");
        const double visc=material(material_id).viscosity_ratio;
        const double speed=std::clamp(4.0/std::sqrt(visc)*
              (1.0+std::sqrt(part.drop_m/part.length_m)),0.05,80.0);
        const double ticks=std::ceil(part.length_m/(speed*kTickSeconds));
        ensure(ticks>=1 && ticks<1000000,"unbounded segment latency");
        return {static_cast<Litres>(std::floor(cap)),0,
                static_cast<std::uint32_t>(ticks),speed,part,{}};
    }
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
        if(l.sealed_by_terrain) {
            active_.erase(id);
            return;
        }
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
        if(src.type==ReservoirType::Finite &&
           src.litres<=src.capacity.volume_at(l.portal.sill_m))return false;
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
    struct Admission {
        Id link_id;
        Litres demand=0;
        Litres granted=0;
        Litres sill_volume=0;
        double next_fraction=0;
    };
    // Portable exact integer floor(a*b/d) and remainder, no compiler-specific
    // 128-bit integer: the per-link Q*dt is capped at <1e9 L, and
    // b<d<=4096*1e9. A 64-bit shift/add remainder cannot overflow.
    static std::pair<Litres,Litres> scaled_share(Litres a,Litres b,Litres d) {
        ensure(a>=0 && a<1000000000 && b>=0 && b<d &&
               d<=4096000000000LL,"invalid bounded apportionment");
        std::uint64_t q=0,rem=0;
        const auto mul=static_cast<std::uint64_t>(b);
        const auto den=static_cast<std::uint64_t>(d);
        for(int bit=31;bit>=0;--bit) {
            q*=2;
            rem*=2;
            if((static_cast<std::uint64_t>(a)>>bit)&1ULL)rem+=mul;
            if(rem>=den){rem-=den;++q;}
            if(rem>=den){rem-=den;++q;}
        }
        return {static_cast<Litres>(q),static_cast<Litres>(rem)};
    }
    void apportion_band(std::vector<Admission>& requests,Litres band,
                        Litres boundary) const {
        std::vector<std::size_t> eligible;
        Litres total=0;
        for(std::size_t i=0;i<requests.size();++i) {
            const auto& v=requests[i];
            if(v.sill_volume<=boundary && v.demand>v.granted) {
                total=checked_sum(total,v.demand-v.granted);
                eligible.push_back(i);
            }
        }
        if(total==0 || band==0)return;
        if(total<=band) {
            for(auto idx:eligible)requests[idx].granted=requests[idx].demand;
            return;
        }
        struct Rank {std::size_t idx;Litres remainder;};
        std::vector<Rank> ranks;
        ranks.reserve(eligible.size());
        Litres committed=0;
        for(const auto idx:eligible) {
            auto& v=requests[idx];
            auto [quotient,remainder]=scaled_share(v.demand-v.granted,band,total);
            v.granted=checked_sum(v.granted,quotient);
            committed=checked_sum(committed,quotient);
            ranks.push_back({idx,remainder});
        }
        const auto rotation=static_cast<std::size_t>(clock_%requests.size());
        std::sort(ranks.begin(),ranks.end(),[&](const Rank& a,const Rank& b) {
            if(a.remainder!=b.remainder)return a.remainder>b.remainder;
            return ((a.idx+requests.size()-rotation)%requests.size()) <
                   ((b.idx+requests.size()-rotation)%requests.size());
        });
        const auto spare=band-committed; // < number of eligible candidates
        ensure(spare>=0 && spare<=static_cast<Litres>(ranks.size()),
               "apportionment roundoff error");
        for(Litres n=0;n<spare;++n)
            ++requests[ranks[static_cast<std::size_t>(n)].idx].granted;
    }
    void allocate_and_admit(const std::vector<Id>& batch,StepReport& report) {
        std::map<Id,std::vector<Admission>> grouped;
        for(const auto& id:batch) {
            auto& link=links_.at(id);
            const auto& src=reservoir(link.portal.source);
            const auto& dst=reservoir(link.portal.destination);
            link.last_head_difference_m=src.head()-dst.head();
            link.effective_area_m2=(link.portal.open &&
                src.head()>link.portal.sill_m) ? link.portal.area_m2 : 0;
            link.last_admitted_litres=0;
            link.last_admitted_lps=0;
            if(!can_feed(link)) {
                // Blocked ports cannot accumulate discharge credits.
                link.discharge_remainder=0;
                continue;
            }
            const auto sill=src.type==ReservoirType::Finite ?
                src.capacity.volume_at(link.portal.sill_m) : 0;
            if(src.type==ReservoirType::Finite && src.litres<=sill) {
                link.discharge_remainder=0;
                continue;
            }
            const auto difference=std::min(src.head()-link.portal.sill_m,
                                            src.head()-dst.head());
            if(difference<=0) {
                link.discharge_remainder=0;
                continue;
            }
            const auto& mat=material(link.material_id);
            const double lps=std::min(link.portal.max_lps,
                link.portal.coefficient*link.portal.area_m2*1000.0*
                std::sqrt(2.0*9.81*difference)/std::sqrt(mat.viscosity_ratio));
            const double exact=lps*kTickSeconds+link.discharge_remainder;
            ensure(std::isfinite(exact) && exact>=0 && exact<1000000000,
                   "flow computation overflow");
            const Litres whole=static_cast<Litres>(std::floor(exact));
            const auto& first=link.segments.front();
            const Litres requested=std::min(whole,first.maximum-first.litres);
            if(requested==0) {
                // Real sub-litre demand carries until a whole litre is
                // transferable; no credit if segment capacity is exhausted.
                link.discharge_remainder=(whole==0)?exact:0;
                continue;
            }
            grouped[src.id].push_back({id,requested,0,sill,exact-static_cast<double>(whole)});
        }
        for(auto& [source_id, requests]:grouped) {
            // Stable ID ordering is used only for deterministic remainder ties,
            // never for sequential source debit.
            std::sort(requests.begin(),requests.end(),[](const auto& a,const auto& b) {
                return a.link_id<b.link_id;
            });
            auto& src=reservoir_mut(source_id);
            if(src.type==ReservoirType::FixedHead) {
                for(auto& request:requests)request.granted=request.demand;
            } else {
                const Litres snapshot_volume=src.litres;
                std::vector<Litres> levels;
                levels.reserve(requests.size());
                for(const auto& request:requests)levels.push_back(request.sill_volume);
                std::sort(levels.begin(),levels.end(),std::greater<Litres>());
                levels.erase(std::unique(levels.begin(),levels.end()),levels.end());
                Litres upper=snapshot_volume;
                // Descend through head bands. An upper-sill outlet competes
                // only for litres actually above its sill; lower outlets may
                // receive the remaining bands. No per-ID first-come debit.
                for(const Litres floor:levels) {
                    if(upper>floor)apportion_band(requests,upper-floor,floor);
                    upper=std::min(upper,floor);
                }
            }
            Litres total=0;
            for(const auto& request:requests) {
                total=checked_sum(total,request.granted);
                const auto& link=links_.at(request.link_id);
                ensure(request.granted>=0 && request.granted<=request.demand &&
                       request.granted<=link.segments.front().maximum-
                                        link.segments.front().litres,
                       "admission exceeds demand/segment capacity");
                if(request.granted>0) {
                    (void)checked_sum(link.volume_litres,request.granted);
                    (void)checked_sum(link.lifetime_admitted,request.granted);
                }
            }
            if(src.type==ReservoirType::Finite) {
                ensure(total<=src.litres,"group debit exceeds finite source");
                if(total>0){src.litres-=total;++src.revision;wake(src.id);}
            } else if(total>0) {
                auto& ledger=accounting_.at(src.material_id);
                ledger.injected=checked_sum(ledger.injected,total);
            }
            for(const auto& request:requests) {
                auto& link=links_.at(request.link_id);
                const auto admitted=request.granted;
                // A positive physical transfer preserves only its sub-litre
                // residue; a denied transfer never banks a new credit.
                link.discharge_remainder=admitted>0?request.next_fraction:0;
                if(admitted==0)continue;
                auto& first=link.segments.front();
                push(first,admitted,link.local_tick+first.travel_ticks);
                link.volume_litres=checked_sum(link.volume_litres,admitted);
                link.lifetime_admitted=checked_sum(link.lifetime_admitted,admitted);
                link.last_admitted_litres=admitted;
                link.last_admitted_lps=static_cast<double>(admitted)/kTickSeconds;
                report.admitted=checked_sum(report.admitted,admitted);
            }
        }
    }
    void push(WetSegment& s,Litres volume,std::uint64_t ready) {
        if(volume<=0)return;
        ensure(s.litres<=s.maximum-volume,"segment overflow");
        ensure(room_for_batch(s,ready),"DFL2 segment parcel budget exhausted");
        s.litres+=volume;
        if(!s.fifo.empty() && s.fifo.back().ready_tick==ready)
            s.fifo.back().litres=checked_sum(s.fifo.back().litres,volume);
        else s.fifo.push_back({volume,ready});
    }
    void advance_delivery(Link& l,StepReport& report) {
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
                if(last) free_capacity=l.endpoint_certified ?
                    reservoir(l.portal.destination).free_litres():0;
                else free_capacity=l.segments[i+1].maximum-l.segments[i+1].litres;
                if(free_capacity<=0)break;
                if(!last && !room_for_batch(l.segments[i+1],
                    l.local_tick+l.segments[i+1].travel_ticks)) break;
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
        l.last_delivered_litres=delivered_local;
        l.last_delivered_lps=static_cast<double>(delivered_local)/kTickSeconds;
    }

};
inline TopologyPatch plan_equilibrated_merge(
        const Core& core,const Id& keep,const Id& absorb,
        const Id& bridge,const std::vector<Id>& absorb_external_edges,
        std::uint64_t terrain_revision) {
    const auto& a=core.reservoir(keep);
    const auto& b=core.reservoir(absorb);
    ensure(keep!=absorb && a.type==ReservoirType::Finite &&
           b.type==ReservoirType::Finite &&
           a.material_id==b.material_id,"invalid finite merge domains");
    // The caller must first prove the two SDF domains are connected by
    // submerged free space. This second gate forbids transporting remote
    // water across a live link merely because centres are near.
    ensure(std::abs(a.head()-b.head())<=0.15,
           "merge requires equilibrated hydraulic heads");
    const auto& crossing=core.link(bridge);
    ensure(crossing.volume_litres==0 &&
           ((crossing.portal.source==keep &&
             crossing.portal.destination==absorb) ||
            (crossing.portal.source==absorb &&
             crossing.portal.destination==keep)),
           "merge requires empty physically connecting link");
    TopologyPatch tx;
    tx.expected_epoch=core.topology_epoch();
    tx.terrain_revision=terrain_revision;
    tx.resizes.push_back({
        keep,summed_disjoint_capacity(a.capacity,b.capacity)});
    if(b.litres)tx.transfers.push_back({absorb,keep,b.litres});
    tx.retire_links.push_back(bridge);
    for(const auto& id:absorb_external_edges) {
        ensure(id!=bridge,"bridge cannot be redirected and retired");
        const auto& link=core.link(id);
        ensure(link.portal.source==absorb ||
               link.portal.destination==absorb,
               "unrelated adjacency in basin merge");
        tx.redirects.push_back({id,
            link.portal.source==absorb?keep:link.portal.source,
            link.portal.destination==absorb?keep:link.portal.destination});
    }
    tx.retires.push_back(absorb);
    return tx;
}
} // namespace sandbox::fluids
