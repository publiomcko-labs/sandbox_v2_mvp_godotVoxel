#pragma once
// RPL0: event-driven, integer-litre reservoir -> Lagrangian parcel ownership.
// Independent of historical FIFO/reach transport and Godot SceneTree.
// A terrain adapter supplies revisioned positive Voxel Tools SDF clearance.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace sandbox::rpl {
using Litres = std::int64_t;
using Id = std::string;
constexpr double gravity_mps2=9.81;
constexpr double pi=3.14159265358979323846;
inline void require(bool ok,const char* message) {
    if(!ok)throw std::invalid_argument(message);
}
inline Litres add_exact(Litres a,Litres b) {
    if((b>0 && a>std::numeric_limits<Litres>::max()-b) ||
       (b<0 && a<std::numeric_limits<Litres>::min()-b))
        throw std::overflow_error("RPL0 litre overflow");
    return a+b;
}
struct Vec3 {
    double x=0,y=0,z=0;
    Vec3 operator+(Vec3 v)const{return {x+v.x,y+v.y,z+v.z};}
    Vec3 operator-(Vec3 v)const{return {x-v.x,y-v.y,z-v.z};}
    Vec3 operator*(double s)const{return {x*s,y*s,z*s};}
    double norm()const{return std::sqrt(x*x+y*y+z*z);}
    bool finite()const{return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z);}
};
inline Vec3 unit(Vec3 v) {
    require(v.finite()&&v.norm()>1e-9,"opening requires finite outward normal");
    return v*(1.0/v.norm());
}
struct CapacityPoint {double head_m=0;Litres litres=0;};
class Capacity {
public:
    explicit Capacity(std::vector<CapacityPoint> knots):points_(std::move(knots)){
        require(points_.size()>=2&&
                points_.front().litres==0,"invalid capacity endpoints");
        for(std::size_t i=0;i<points_.size();++i){
            require(std::isfinite(points_[i].head_m)&&points_[i].litres>=0,
                    "invalid capacity point");
            if(i)require(points_[i].head_m>points_[i-1].head_m&&
                         points_[i].litres>points_[i-1].litres,
                         "capacity must increase strictly");
        }
    }
    Litres maximum()const{return points_.back().litres;}
    void append_certified(CapacityPoint old_top,CapacityPoint next){
        require(points_.back().head_m==old_top.head_m &&
                points_.back().litres==old_top.litres &&
                std::isfinite(next.head_m)&&next.head_m>old_top.head_m &&
                next.litres>old_top.litres,"invalid append-only certified capacity");
        points_.push_back(next);
    }
    double head(Litres litres)const{
        require(litres>=0&&litres<=maximum(),"volume exceeds capacity");
        const auto it=std::upper_bound(points_.begin(),points_.end(),litres,
            [](Litres v,const CapacityPoint& p){return v<p.litres;});
        if(it==points_.begin())return it->head_m;
        if(it==points_.end())return points_.back().head_m;
        const auto& a=*(it-1);const auto& b=*it;
        return a.head_m+(b.head_m-a.head_m)*
            (static_cast<double>(litres-a.litres)/
             static_cast<double>(b.litres-a.litres));
    }
    Litres volume_at(double head_m)const{
        require(std::isfinite(head_m),"invalid head");
        if(head_m<=points_.front().head_m)return 0;
        if(head_m>=points_.back().head_m)return maximum();
        const auto it=std::upper_bound(points_.begin(),points_.end(),head_m,
            [](double h,const CapacityPoint& p){return h<p.head_m;});
        const auto& a=*(it-1);const auto& b=*it;
        const double v=static_cast<double>(a.litres)+
            static_cast<double>(b.litres-a.litres)*
            ((head_m-a.head_m)/(b.head_m-a.head_m));
        return std::clamp(static_cast<Litres>(std::llround(v)),a.litres,b.litres);
    }
private:
    std::vector<CapacityPoint> points_;
};
struct Material {Id id;double density_kg_m3=1000,viscosity_ratio=1;};
enum class ReservoirKind {Finite,FixedHead};
struct Reservoir {
    Id id,material;
    Capacity capacity{{{0,0},{1,1}}};
    Litres litres=0; // fixed head never owns globally finite mass
    ReservoirKind kind=ReservoirKind::Finite;
    double boundary_head_m=0;
    std::uint64_t terrain_revision=0;
    double head()const{return kind==ReservoirKind::FixedHead?
        boundary_head_m:capacity.head(litres);}
};
enum class OpeningKind {Orifice,Overflow};
struct Opening {
    Id id,source;
    OpeningKind kind=OpeningKind::Orifice;
    std::uint64_t terrain_revision=0;
    Vec3 throat,exit,outward;
    double sill_m=0,area_m2=0.1,coefficient=0.62,max_lps=100000;
    double weir_width_m=1,downstream_head_m=-1.0e6;
    Litres target_parcel_litres=20;
    // Must be set by real, revisioned reservoir/geometry aperture certificate.
    bool wet_connection_certified=false;
    // Optional measured local saddle-to-drop route, not an additional outlet.
    // G21: shallow flow can cross the crest before a full parcel fits there.
    std::vector<Vec3> shallow_profile;
};
struct Parcel {
    std::uint64_t id=0;
    Id source_opening,material;
    Litres litres=0;
    Vec3 position_m,velocity_mps,half_axes_m,forward;
    std::uint64_t terrain_revision=0;
    // Persist the head available at emission; never query the depleted
    // source or its maximum capacity to bound an in-flight parcel.
    double energy_head_m=std::numeric_limits<double>::quiet_NaN();
    // Independent hydraulic supply ceiling: the actual head at release.
    // Motion's local pressure/collision model may redistribute mechanical
    // energy, but it cannot credit a higher static receiving waterline.
    double hydraulic_supply_head_m=std::numeric_limits<double>::quiet_NaN();
};
inline double g21_supply_head(const Parcel& p){
    if(std::isfinite(p.hydraulic_supply_head_m))return p.hydraulic_supply_head_m;
    if(std::isfinite(p.energy_head_m))return p.energy_head_m;
    return p.position_m.y+p.velocity_mps.norm()*p.velocity_mps.norm()/(2.0*gravity_mps2);
}
// A passive receiving pool cannot lift its free surface above the head
// available at the incoming mass's release. This is an upper bound, NOT
// proof that all launch energy survives motion; contact/geometry still
// have to pass. No fixed elevation or stress-dependent ceiling.
inline Litres g21_intake_energy_limit(const Reservoir& receiver,const Parcel& p){
    const double available=g21_supply_head(p);
    if(!std::isfinite(available)||receiver.kind!=ReservoirKind::Finite)return 0;
    if(available<=receiver.head())return 0;
    auto limit=receiver.capacity.volume_at(available);
    // volume_at rounds to nearest integer; never round up through the
    // hydraulic head bound when the capacity is only a few litres.
    if(limit>0&&receiver.capacity.head(limit)>available)--limit;
    return std::max<Litres>(0,limit-receiver.litres);
}
struct Ledger {
    Litres initial=0,injected=0,drained=0,finite=0,parcels=0;
    bool exact()const{return add_exact(initial,add_exact(injected,-drained))==
                              add_exact(finite,parcels);}
};
enum class GeometryState {Free,Solid,Unknown};
template<class Sampler>
GeometryState known_clear(Vec3 p,double clearance,std::uint64_t revision,
                          Sampler&& sample){
    const std::optional<double> value=sample(p,revision);
    if(!value||!std::isfinite(*value))return GeometryState::Unknown;
    return *value>clearance?GeometryState::Free:GeometryState::Solid;
}
enum class OutletState {Ready,Sealed,Unknown,NoHead,OutOfWater,Budget};
struct OutletRuntime {
    Opening geometry;
    double fraction_litres=0;
    OutletState state=OutletState::Ready;
    Litres emitted_litres=0;  // strictly accepted parcel births, never attempts
    std::uint64_t emitted_parcels=0;
    // Stamp only serviced mouths; no cold-reservoir scan to clear a rate.
    std::uint64_t flow_step=0;
    double requested_lps=0,realizable_lps=0;
    Litres accepted_step_litres=0;
    bool shallow_birth=false;
    double shallow_width_m=0;
};
struct StepReport {
    Litres emitted_litres=0,stream_grown_litres=0;
    std::size_t parcels_spawned=0,openings_checked=0;
    std::size_t reservoir_ticks=0;
    std::size_t outstanding_parcels=0;
};
class Core {
    friend class MotionCore; // RPL1 updates parcel kinematics/ownership without exposing mutable owners
public:
    explicit Core(std::size_t max_parcels=1024,
                  std::size_t max_spawn_per_step=128):
            max_parcels_(max_parcels),max_spawn_per_step_(max_spawn_per_step){
        require(max_parcels>0&&max_parcels<=1000000&&
                max_spawn_per_step>0&&max_spawn_per_step<=max_parcels,
                "invalid RPL0 entity budget");
    }
    void add_material(Material m){
        require(!m.id.empty()&&std::isfinite(m.density_kg_m3)&&
                m.density_kg_m3>0&&std::isfinite(m.viscosity_ratio)&&
                m.viscosity_ratio>=1,"invalid mod material");
        const Id id=m.id;
        require(materials_.emplace(id,std::move(m)).second,"duplicate material");
        ledger_.emplace(id,Ledger{});
        owned_parcels_.emplace(id,0);
    }
    void add_reservoir(Reservoir r){
        require(!r.id.empty()&&materials_.contains(r.material),
                "unknown reservoir material");
        if(r.kind==ReservoirKind::Finite)
            require(r.litres>=0&&r.litres<=r.capacity.maximum(),
                    "invalid finite litres");
        else require(r.litres==0&&std::isfinite(r.boundary_head_m),
                     "fixed-head cannot own finite litres");
        const Id id=r.id,mat=r.material;
        const Litres volume=r.litres;
        const Litres initial=add_exact(ledger_.at(mat).initial,volume);
        require(reservoirs_.emplace(id,std::move(r)).second,"duplicate reservoir");
        ledger_.at(mat).initial=initial;
    }
    void add_opening(Opening o){
        validate_opening(o);
        require(reservoirs_.contains(o.source),"unknown opening source");
        const Id id=o.id;
        require(outlets_.emplace(id,OutletRuntime{std::move(o)}).second,
                "duplicate opening");
        active_.emplace(id);
    }
    void recertify_opening(Opening o){
        validate_opening(o);
        auto& state=outlets_.at(o.id);
        require(state.geometry.source==o.source,"cannot reparent opening");
        if(state.geometry.terrain_revision!=o.terrain_revision)
            state.fraction_litres=0;
        state.geometry=std::move(o);
        state.state=OutletState::Ready;
        active_.emplace(state.geometry.id);
    }
    void close_opening(const Id& id){
        auto& o=outlets_.at(id);
        o.state=OutletState::Sealed;
        active_.erase(id);
    }
    void suspend_opening_unknown(const Id& id){
        auto& o=outlets_.at(id);
        o.state=OutletState::Unknown;
        active_.erase(id);
    }
    void wake_source(const Id& id){
        require(reservoirs_.contains(id),"unknown source");
        for(auto& [oid,out]:outlets_)
            if(out.geometry.source==id&&out.state!=OutletState::Sealed&&
               out.state!=OutletState::Unknown)active_.emplace(oid);
    }
    // Atomic partial or complete intake. The returned amount is the sole
    // accepted debit; any remainder remains an independently moving owner.
    // The caller has already proved actual geometric contact using SDF.
    Litres absorb_at(std::size_t index,const Id& receiver,
                     Litres max_litres=std::numeric_limits<Litres>::max()){
        if(index>=parcels_.size() || max_litres<=0)return 0;
        auto& r=reservoirs_.at(receiver);
        Parcel& p=parcels_[index];
        if(r.material!=p.material||r.kind!=ReservoirKind::Finite)return 0;
        const Litres accepted=std::min({p.litres,max_litres,
                                        r.capacity.maximum()-r.litres});
        if(accepted<=0)return 0;
        const Litres remain=p.litres-accepted;
        const Litres owned=add_exact(owned_parcels_.at(p.material),-accepted);
        const Litres destination=add_exact(r.litres,accepted);
        if(remain==0){
            // Ownership is ID-based, not vector-position-based. Swap-and-pop
            // makes repeated basin absorption O(P), not O(P^2) shifts.
            // ReservoirSystem revisits this slot to process the moved owner.
            if(index+1<parcels_.size())
                parcels_[index]=std::move(parcels_.back());
            parcels_.pop_back();
        }else{
            // A partially accepted ellipsoid must shrink with exactly the
            // cubic volume ratio; never let a 200L rigid shape represent 1L.
            const double scale=std::cbrt(
                static_cast<double>(remain)/static_cast<double>(p.litres));
            p.litres=remain;
            p.half_axes_m=p.half_axes_m*scale;
        }
        r.litres=destination;
        owned_parcels_.at(r.material)=owned;
        wake_source(receiver);
        wake_budget();
        return accepted;
    }
    bool absorb(std::uint64_t parcel_id,const Id& receiver){
        const auto it=std::find_if(parcels_.begin(),parcels_.end(),
            [&](const Parcel& p){return p.id==parcel_id;});
        if(it==parcels_.end())return false;
        // Preserve the original RPL0 all-or-nothing bool contract.
        // Only RPL3 callers of absorb_at explicitly request a partial debit.
        const auto& destination=reservoirs_.at(receiver);
        if(destination.kind!=ReservoirKind::Finite ||
           destination.material!=it->material ||
           it->litres>destination.capacity.maximum()-destination.litres)
            return false;
        const auto index=static_cast<std::size_t>(
            std::distance(parcels_.begin(),it));
        const Litres original=it->litres;
        return absorb_at(index,receiver,original)==original;
    }
    // Atomic direct transfer: the geometry layer must already have
    // certified a wet, revisioned physical section and hydraulic direction.
    // No new parcel, injection, drainage or ledger entry is created.
    Litres transfer_finite_owners(const Id& from,const Id& to,Litres requested,
                                  std::uint64_t revision){
        if(from==to||requested<=0)return 0;
        auto& a=reservoirs_.at(from);auto& b=reservoirs_.at(to);
        if(a.kind!=ReservoirKind::Finite||b.kind!=ReservoirKind::Finite||
           a.material!=b.material||a.terrain_revision>revision||
           b.terrain_revision>revision)return 0;
        const Litres moved=std::min({requested,a.litres,b.capacity.maximum()-b.litres});
        if(moved<=0)return 0;
        const auto destination=add_exact(b.litres,moved);
        a.litres-=moved;b.litres=destination;
        wake_source(from);wake_source(to);
        return moved;
    }
    // Two certified wet owners may transfer exactly their integer litres.
    // Donor remains as a zero-litre historical source: already emitted
    // parcels can still resolve their provenance and source energy ceiling.
    void merge_finite_owners(const Id& survivor,const Id& donor,
                             Capacity joined_capacity,
                             std::uint64_t revision){
        require(survivor!=donor,"cannot merge identical reservoirs");
        auto& a=reservoirs_.at(survivor);
        auto& b=reservoirs_.at(donor);
        require(a.kind==ReservoirKind::Finite &&
                b.kind==ReservoirKind::Finite &&
                a.material==b.material,
                "merge requires same material finite owners");
        const Litres combined=add_exact(a.litres,b.litres);
        require(combined<=joined_capacity.maximum(),
                "merged connected capacity insufficient for water");
        a.capacity=std::move(joined_capacity);
        a.litres=combined;
        a.terrain_revision=revision;
        b.litres=0;
        b.terrain_revision=revision;
        for(auto& [outlet_id,outlet]:outlets_){
            if(outlet.geometry.source!=donor)continue;
            outlet.state=OutletState::Sealed;
            active_.erase(outlet_id);
        }
        wake_source(survivor);
        // No ledger edit: the exact finite total was not injected or lost.
    }
    // Repartition a previously joined wet body after a revisioned rock
    // barrier re-separates two SDF-certified components. No new water is
    // created and no mass is removed from the original ledger baseline.
    void repartition_finite_owners(const Id& source,const Id& recipient,
                                   Capacity source_capacity,
                                   Capacity recipient_capacity,
                                   Litres recipient_litres,
                                   std::uint64_t revision){
        require(source!=recipient,"invalid identical split owners");
        auto& a=reservoirs_.at(source);
        auto& b=reservoirs_.at(recipient);
        require(a.kind==ReservoirKind::Finite &&
                b.kind==ReservoirKind::Finite &&
                a.material==b.material && b.litres==0,
                "repartition requires same-material cold retired owner");
        require(recipient_litres>=0 && recipient_litres<=a.litres,
                "invalid conservative repartition share");
        const Litres remaining=a.litres-recipient_litres;
        require(remaining<=source_capacity.maximum() &&
                recipient_litres<=recipient_capacity.maximum(),
                "repartitioned physical capacity insufficient");
        a.capacity=std::move(source_capacity);
        a.litres=remaining;a.terrain_revision=revision;
        b.capacity=std::move(recipient_capacity);
        b.litres=recipient_litres;b.terrain_revision=revision;
        wake_source(source);
        // Recipient outlets remain sealed until SDF re-certification.
    }
    // Atomic N-component repartition after a geometric edit. Each
    // recipient already exists as a zero-litre retired finite owner.
    void repartition_finite_components(const Id& source,
            const std::vector<std::pair<Id,Capacity>>& capacities,
            const std::vector<Litres>& volumes,std::uint64_t revision){
        require(capacities.size()==volumes.size()&&!capacities.empty(),"invalid component split");
        auto& old=reservoirs_.at(source);
        require(old.kind==ReservoirKind::Finite,"split source not finite");
        Litres sum=0;std::set<Id> unique;
        for(std::size_t i=0;i<capacities.size();++i){
            const auto& [id,capacity]=capacities[i];const auto& target=reservoirs_.at(id);
            require(unique.insert(id).second&&target.kind==ReservoirKind::Finite&&
                target.material==old.material&&(id==source||target.litres==0)&&
                volumes[i]>=0&&volumes[i]<=capacity.maximum(),"invalid split recipient");
            sum=add_exact(sum,volumes[i]);
        }
        require(unique.contains(source)&&sum==old.litres,"split does not conserve mass");
        for(std::size_t i=0;i<capacities.size();++i){
            const auto& [id,capacity]=capacities[i];auto& target=reservoirs_.at(id);
            target.capacity=capacity;target.litres=volumes[i];target.terrain_revision=revision;
            wake_source(id);
        }
    }
    // Only after the caller has proved the new physical band and rejected
    // intersections. The existing prefix is immutable, so no O(N) rebuild
    // or revalidation of old knots is necessary on each surcharge turn.
    void append_certified_capacity(const Id& owner,CapacityPoint old_top,
                                   CapacityPoint next,std::uint64_t revision){
        auto& r=reservoirs_.at(owner);
        require(r.kind==ReservoirKind::Finite&&r.terrain_revision<=revision,
                "append requires finite owner at nonstale revision");
        r.capacity.append_certified(old_top,next);
        r.terrain_revision=revision;
        wake_source(owner);
    }
    void revise_capacity(const Id& owner,Capacity new_capacity,
                         std::uint64_t revision){
        auto& r=reservoirs_.at(owner);
        require(r.kind==ReservoirKind::Finite&&
                new_capacity.maximum()>=r.litres,
                "revised capacity cannot erase existing fluid ownership");
        r.capacity=std::move(new_capacity);
        r.terrain_revision=revision;
        wake_source(owner);
    }
    template<class Sampler>
    StepReport step(double dt_s,std::uint64_t terrain_revision,Sampler&& sample,
                    const std::function<bool(const Parcel&)>& birth_guard={},
                    const std::function<std::optional<std::pair<std::size_t,Parcel>>(
                        const Parcel&)>& stream_grow={}){
        require(std::isfinite(dt_s)&&dt_s>0&&dt_s<=0.25,
                "invalid RPL0 fixed step");
        StepReport out;
        ++flow_step_;flow_dt_=dt_s;
        if(active_.empty()){
            out.outstanding_parcels=parcels_.size();return out;
        }
        std::vector<Id> ids(active_.begin(),active_.end());
        std::rotate(ids.begin(),ids.begin()+
                    static_cast<std::ptrdiff_t>(tick_%ids.size()),ids.end());
        ++tick_;
        struct Credit {Id id;Litres remaining=0;double remainder=0;bool viable=false;
            std::optional<Opening> shallow;double proof_head=0;};
        std::vector<Credit> credits;
        credits.reserve(ids.size());
        for(const auto& id:ids){
            ++out.openings_checked;
            auto& runtime=outlets_.at(id);
            const auto& o=runtime.geometry;
            const auto& source=reservoirs_.at(o.source);
            Credit credit;credit.id=id;
            runtime.flow_step=flow_step_;
            runtime.requested_lps=runtime.realizable_lps=0;
            runtime.accepted_step_litres=0;
            runtime.shallow_birth=false;runtime.shallow_width_m=0;
            if(o.terrain_revision!=terrain_revision||
               source.terrain_revision>terrain_revision){
                runtime.state=OutletState::Unknown;active_.erase(id);
                credits.push_back(credit);continue;
            }
            const double head=source.head();
            const double effective_head=std::max(o.sill_m,o.downstream_head_m);
            const double delta=std::max(0.0,head-effective_head);
            if(delta<=1e-9){
                runtime.state=OutletState::NoHead;active_.erase(id);
                credits.push_back(credit);continue;
            }
            const Litres available=source.kind==ReservoirKind::FixedHead?
                std::numeric_limits<Litres>::max():
                std::max<Litres>(0,source.litres-
                    source.capacity.volume_at(effective_head));
            if(available==0){
                runtime.state=OutletState::OutOfWater;active_.erase(id);
                credits.push_back(credit);continue;
            }
            // Shared with G20 certification: the exact birth/entrance
            // proof must not disagree with the mouth's physical direction.
            double width=o.weir_width_m;
            if(o.throat.y>head+1e-9){
                if(o.kind!=OpeningKind::Overflow||o.shallow_profile.size()<3){
                    runtime.state=OutletState::NoHead;active_.erase(id);
                    credits.push_back(credit);continue;
                }
                // The wet sheet is proved at the current head, all along
                // the measured short controlling passage. Birth occurs only
                // at its known downhill end, where a real parcel fits.
                const double wet_y=effective_head+delta*0.5;
                auto shallow_proof=shallow_mouth(o,wet_y,terrain_revision,sample);
                if(shallow_proof.first!=GeometryState::Free){
                    runtime.state=shallow_proof.first==GeometryState::Unknown?
                        OutletState::Unknown:OutletState::NoHead;
                    active_.erase(id);credits.push_back(credit);continue;
                }
                credit.shallow=std::move(shallow_proof.second);
                credit.proof_head=wet_y;
                width=credit.shallow->weir_width_m;
                runtime.shallow_birth=true;runtime.shallow_width_m=width;
            }else{
                const auto entrance=check_entrance(o,terrain_revision,sample);
                if(entrance!=GeometryState::Free){
                    runtime.state=entrance==GeometryState::Unknown?
                        OutletState::Unknown:OutletState::Sealed;
                    active_.erase(id);credits.push_back(credit);continue;
                }
            }
            const double cubic_mps=o.kind==OpeningKind::Orifice?
                o.coefficient*o.area_m2*std::sqrt(2*gravity_mps2*delta):
                o.coefficient*1.7*width*std::pow(delta,1.5);
            runtime.requested_lps=cubic_mps*1000.0;
            runtime.realizable_lps=std::min(o.max_lps,runtime.requested_lps);
            if(source.kind==ReservoirKind::Finite)
                runtime.realizable_lps=std::min(runtime.realizable_lps,static_cast<double>(available)/dt_s);
            const double amount=std::min(o.max_lps,runtime.requested_lps)*dt_s+runtime.fraction_litres;
            require(std::isfinite(amount)&&amount>=0&&amount<1.0e12,
                    "invalid computed discharge");
            credit.remaining=std::min(available,static_cast<Litres>(std::floor(amount)));
            credit.remainder=amount-std::floor(amount);
            credit.viable=true;
            runtime.state=OutletState::Ready;
            credits.push_back(credit);
        }
        // Sub-litre deterministic residual at viable openings only.
        for(auto& credit:credits){
            if(!credit.viable)continue;
            auto& runtime=outlets_.at(credit.id);
            if(credit.remaining==0)runtime.fraction_litres=credit.remainder;
        }
        std::size_t spawned=0;
        bool progress=true;
        while(progress&&spawned<max_spawn_per_step_&&
              (parcels_.size()<max_parcels_||stream_grow)){
            progress=false;
            for(auto& credit:credits){
                if(!credit.viable||credit.remaining==0)continue;
                if(spawned==max_spawn_per_step_)break;
                auto& runtime=outlets_.at(credit.id);
                const auto& o=runtime.geometry;
                const bool full=parcels_.size()==max_parcels_;
                if(full&&(!stream_grow||o.kind!=OpeningKind::Overflow))continue;
                auto& source=reservoirs_.at(o.source);
                const double effective_head=std::max(o.sill_m,o.downstream_head_m);
                const double delta=std::max(0.0,source.head()-effective_head);
                const Litres available=source.kind==ReservoirKind::FixedHead?
                    credit.remaining:std::max<Litres>(0,source.litres-
                    source.capacity.volume_at(effective_head));
                const auto& birth=credit.shallow?*credit.shallow:o;
                // Another mouth may already have lowered the head. Never
                // spend a credit below the level of its geometric witness.
                if(source.head()+1e-9<(credit.shallow?credit.proof_head:o.throat.y)){
                    credit.remaining=0;continue;
                }
                const Litres want=std::min({credit.remaining,available,
                                            o.target_parcel_litres});
                if(want==0){credit.remaining=0;continue;}
                Litres amount=want;
                std::optional<Parcel> proposed;
                GeometryState verdict=GeometryState::Solid;
                while(amount>=1){
                    auto candidate=make_parcel(birth,source.material,amount,delta,
                                               source.head(),terrain_revision);
                    verdict=check_birth(birth,candidate,terrain_revision,sample);
                    if(verdict==GeometryState::Free){
                        proposed=std::move(candidate);break;
                    }
                    if(verdict==GeometryState::Unknown)break;
                    amount/=2;
                }
                if(!proposed){
                    runtime.state=verdict==GeometryState::Unknown?
                        OutletState::Unknown:(credit.shallow?OutletState::NoHead:OutletState::Sealed);
                    active_.erase(credit.id);
                    credit.viable=false;
                    continue;
                }
                // RPL3 continuous jet: if a new birth overlaps only a
                // compatible parcel of the SAME outlet, the motion layer may
                // certify a larger, SDF-free ellipsoid at their mass-weighted
                // centroid. This adds the new litres to that EXISTING owner;
                // no duplicate parcel, hidden debt or fictitious receiver.
                std::optional<std::pair<std::size_t,Parcel>> grown;
                // At the entity cap never reserve a phantom new birth.
                // A real overflow may grow an existing same-mouth stream
                // even when no new parcel slot is available.
                if(full || (birth_guard && !birth_guard(*proposed))){
                    if(stream_grow)grown=stream_grow(*proposed);
                    if(!grown){
                        runtime.state=OutletState::Budget;
                        credit.remaining=0;
                        continue;
                    }
                }
                const Litres injection=source.kind==ReservoirKind::FixedHead?
                    add_exact(ledger_.at(source.material).injected,amount):0;
                const Litres owned=add_exact(
                    owned_parcels_.at(source.material),amount);
                const Litres reported=add_exact(out.emitted_litres,amount);
                // Atomically either increase an SDF-certified same-source
                // moving owner or insert a distinct new owner. The exact
                // debit is identical in both cases.
                if(grown){
                    const auto index=grown->first;
                    require(index<parcels_.size(),
                            "stream growth target index is stale");
                    const auto& old=parcels_[index];
                    const auto& new_owner=grown->second;
                    require(old.id==new_owner.id &&
                            old.source_opening==o.id &&
                            new_owner.source_opening==o.id &&
                            old.material==source.material &&
                            new_owner.material==source.material &&
                            new_owner.litres==add_exact(old.litres,amount) &&
                            new_owner.position_m.finite() &&
                            new_owner.velocity_mps.finite(),
                            "stream growth must preserve unique owner");
                    parcels_[index]=new_owner;
                    out.stream_grown_litres=add_exact(
                        out.stream_grown_litres,amount);
                }else{
                    proposed->id=next_parcel_id_;
                    parcels_.push_back(std::move(*proposed));
                    ++next_parcel_id_;
                    ++runtime.emitted_parcels;
                    ++out.parcels_spawned;
                    ++spawned;
                }
                if(source.kind==ReservoirKind::Finite)source.litres-=amount;
                else ledger_.at(source.material).injected=injection;
                owned_parcels_.at(source.material)=owned;
                out.emitted_litres=reported;
                runtime.emitted_litres=add_exact(runtime.emitted_litres,amount);
                runtime.accepted_step_litres=add_exact(runtime.accepted_step_litres,amount);
                progress=true;
                credit.remaining-=amount;
                runtime.fraction_litres=credit.remainder;
                if(source.kind==ReservoirKind::Finite&&
                   source.head()<=effective_head+1e-9){
                    runtime.state=OutletState::NoHead;
                    active_.erase(credit.id);
                    credit.remaining=0;
                }
            }
        }
        for(const auto& credit:credits){
            if(credit.viable&&credit.remaining>0&&
               (parcels_.size()==max_parcels_||spawned==max_spawn_per_step_)){
                auto& runtime=outlets_.at(credit.id);
                runtime.state=OutletState::Budget;
                if(parcels_.size()==max_parcels_&&
                   (!stream_grow||runtime.geometry.kind!=OpeningKind::Overflow))
                    active_.erase(credit.id);
            }
        }
        // Parallel mouths share the same finite litres. One may drain
        // the final available litre after another has already been checked.
        // Retire every serviced mouth that now lacks head/volume, without
        // a new SDF query or scanning cold reservoirs.
        for(const auto& id:ids){
            auto& runtime=outlets_.at(id);
            if(!active_.contains(id))continue;
            const auto& o=runtime.geometry;
            const auto& source=reservoirs_.at(o.source);
            if(source.kind!=ReservoirKind::Finite)continue;
            const double threshold=std::max(o.sill_m,o.downstream_head_m);
            if(source.head()<=threshold+1e-9 ||
               source.litres<=source.capacity.volume_at(threshold)){
                runtime.state=source.head()<=threshold+1e-9?
                    OutletState::NoHead:OutletState::OutOfWater;
                runtime.fraction_litres=0;
                active_.erase(id);
            }
        }
        out.outstanding_parcels=parcels_.size();
        return out;
    }
    std::uint64_t flow_step()const{return flow_step_;}
    double flow_dt()const{return flow_dt_;}
    const Reservoir& reservoir(const Id& id)const{return reservoirs_.at(id);}
    const OutletRuntime& opening(const Id& id)const{return outlets_.at(id);}
    const std::map<Id,OutletRuntime>& openings()const{return outlets_;}
    const std::vector<Parcel>& parcels()const{return parcels_;}
    std::size_t active_openings()const{return active_.size();}
    Ledger audit(const Id& material)const{
        Ledger result=ledger_.at(material);
        for(const auto& [_,r]:reservoirs_)
            if(r.material==material&&r.kind==ReservoirKind::Finite)
                result.finite=add_exact(result.finite,r.litres);
        for(const auto& p:parcels_)
            if(p.material==material)
                result.parcels=add_exact(result.parcels,p.litres);
        require(result.parcels==owned_parcels_.at(material),
                "parcel owner mismatch");
        require(result.exact(),"RPL0 ownership conservation violated");
        return result;
    }
    // Read-only compatibility witness, not a discharge or ledger action.
    // One litre is the smallest exact representable parcel. The production
    // step still checks the actual chosen volume and available head.
    template<class Sampler>
    static GeometryState minimum_birth_geometry(const Opening& o,
            std::uint64_t revision,Sampler&& sample){
        const auto entrance=check_entrance(o,revision,sample);
        if(entrance!=GeometryState::Free)return entrance;
        return check_birth(o,make_parcel(o,Id{},1,0.0,o.throat.y,revision),
                           revision,sample);
    }
private:
    // Resolve the same short, measured spill control at shallow head.
    // No ray or parcel is permitted to skip UNKNOWN, rock, or a remote
    // receiving basin. The control is a flux boundary, not a mass owner.
    template<class Sampler>
    static std::pair<GeometryState,Opening> shallow_mouth(const Opening& o,
            double wet_y,std::uint64_t rev,Sampler&& sample){
        const auto& route=o.shallow_profile;
        if(route.size()<3||route.size()>16)return {GeometryState::Solid,{}};
        double length=0;
        for(std::size_t i=1;i<route.size();++i){
            Vec3 d=route[i]-route[i-1];d.y=0;
            length+=d.norm();
        }
        if(length>2.5||route.back().y>o.sill_m-0.12)
            return {GeometryState::Solid,{}};
        // Discharge uses only a cross-section actually open at this wet
        // elevation; full high-head width is not assumed at a shallow crest.
        for(double fraction:{1.0,0.5,0.25,0.125}){
            const double width=o.weir_width_m*fraction;
            bool clear=true;
            for(std::size_t i=1;i<route.size()&&clear;++i){
                Vec3 a=route[i-1],b=route[i];a.y=b.y=wet_y;
                const Vec3 d=b-a;
                if(d.norm()<1e-8)continue;
                const Vec3 side=unit(Vec3{-d.z,0,d.x});
                const int n=std::max(1,static_cast<int>(std::ceil(d.norm()/0.025)));
                for(int j=0;j<=n&&clear;++j){
                    const auto at=a+d*(static_cast<double>(j)/n);
                    for(double offset:{-0.5,0.0,0.5}){
                        const auto q=known_clear(at+side*(offset*width),0.0001,rev,sample);
                        if(q==GeometryState::Unknown)return {q,{}};
                        if(q!=GeometryState::Free){clear=false;break;}
                    }
                }
            }
            if(!clear)continue;
            Opening birth=o;
            birth.shallow_profile.clear();
            Vec3 at=route.back();at.y=wet_y;
            Vec3 direction=route.back()-route[route.size()-2];direction.y=0;
            if(direction.norm()<1e-8)continue;
            birth.outward=unit(direction);birth.throat=at;birth.exit=at;
            birth.weir_width_m=width;
            const auto proof=minimum_birth_geometry(birth,rev,sample);
            if(proof==GeometryState::Free)return {proof,std::move(birth)};
            if(proof==GeometryState::Unknown)return {proof,{}};
        }
        return {GeometryState::Solid,{}};
    }
    template<class Sampler>
    static GeometryState check_entrance(const Opening& o,
            std::uint64_t revision,Sampler&& sample){
        const double reach=(o.exit-o.throat).norm();
        const int crossings=std::max(1,static_cast<int>(std::ceil(reach/0.1)));
        for(int k=0;k<=crossings;++k){
            const auto p=o.throat+(o.exit-o.throat)*
                (static_cast<double>(k)/crossings);
            const auto state=known_clear(p,0.01+reach/(2.0*crossings),revision,sample);
            if(state!=GeometryState::Free)return state;
        }
        return GeometryState::Free;
    }
    void validate_opening(const Opening& o)const{
        require(!o.id.empty()&&!o.source.empty()&&o.throat.finite()&&
                o.exit.finite()&&o.outward.finite()&&o.outward.norm()>1e-9&&
                std::isfinite(o.area_m2)&&o.area_m2>0&&o.area_m2<=1000&&
                std::isfinite(o.sill_m)&&std::isfinite(o.coefficient)&&
                o.coefficient>0&&o.coefficient<=1&&
                std::isfinite(o.max_lps)&&o.max_lps>0&&o.max_lps<=1.0e9&&
                std::isfinite(o.weir_width_m)&&o.weir_width_m>0&&
                std::isfinite(o.downstream_head_m)&&
                o.target_parcel_litres>0&&o.target_parcel_litres<=1000000&&
                o.wet_connection_certified,"invalid opening geometry");
        const auto path=o.exit-o.throat;
        require(path.norm()<=5&&
                path.x*o.outward.x+path.y*o.outward.y+
                path.z*o.outward.z>=-1e-9,
                "opening cannot bridge distant geometry or face back into source");
    }
    static Parcel make_parcel(const Opening& o,const Id& material,
                              Litres litres,double delta,double source_head,
                              std::uint64_t revision){
        const Vec3 n=unit(o.outward);
        const double radius=std::cbrt(3.0*static_cast<double>(litres)/
                                      (4000.0*pi));
        const double transverse=std::min(radius,
            0.70*std::sqrt(o.area_m2/pi));
        const double longitudinal=3.0*static_cast<double>(litres)/
            (4000.0*pi*transverse*transverse);
        Parcel p;
        p.source_opening=o.id;p.material=material;p.litres=litres;
        p.forward=n;
        p.half_axes_m={longitudinal,transverse,transverse};
        p.position_m=o.exit+n*(longitudinal+0.04);
        p.velocity_mps=n*(o.coefficient*
            std::sqrt(2*gravity_mps2*delta));
        p.terrain_revision=revision;
        p.hydraulic_supply_head_m=source_head;
        p.energy_head_m=std::max(source_head,p.position_m.y+
            p.velocity_mps.norm()*p.velocity_mps.norm()/(2*gravity_mps2));
        return p;
    }
    template<class Sampler>
    static GeometryState check_birth(const Opening& o,const Parcel& p,
                                     std::uint64_t revision,Sampler&& sample){
        const double longitudinal=p.half_axes_m.x;
        const double transverse=p.half_axes_m.y;
        if(!std::isfinite(longitudinal)||longitudinal>2.0||
           transverse<0.03)return GeometryState::Solid;
        const Vec3 n=p.forward;
        const double travel=(p.position_m-o.exit).norm()+longitudinal;
        const int intervals=std::max(2,static_cast<int>(std::ceil(travel/0.1)));
        for(int i=0;i<=intervals;++i){
            const double t=static_cast<double>(i)/intervals;
            const Vec3 at=o.exit+n*(travel*t);
            const double clearance=i==0?0.01:
                transverse+travel/(2.0*intervals)+0.01;
            const auto s=known_clear(at,clearance,revision,sample);
            if(s!=GeometryState::Free)return s;
        }
        const std::array<double,3> distances={0.0,longitudinal,-longitudinal};
        for(double along:distances){
            const auto s=known_clear(p.position_m+n*along,
                                     transverse+0.01,revision,sample);
            if(s!=GeometryState::Free)return s;
        }
        return GeometryState::Free;
    }
    void wake_budget(){
        if(parcels_.size()==max_parcels_)return;
        for(auto& [id,o]:outlets_)
            if(o.state==OutletState::Budget){
                o.state=OutletState::Ready;active_.emplace(id);
            }
    }
    std::map<Id,Material> materials_;
    std::map<Id,Reservoir> reservoirs_;
    std::map<Id,OutletRuntime> outlets_;
    std::map<Id,Ledger> ledger_;
    std::map<Id,Litres> owned_parcels_;
    std::set<Id> active_; // no periodic reservoir scan
    std::vector<Parcel> parcels_;
    std::size_t max_parcels_,max_spawn_per_step_;
    std::uint64_t next_parcel_id_=1,tick_=0,flow_step_=0;
    double flow_dt_=0;
};
} // namespace sandbox::rpl
