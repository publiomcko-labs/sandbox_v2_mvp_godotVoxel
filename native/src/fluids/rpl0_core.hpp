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
#include "rfc123_trace.hpp"

namespace sandbox::rpl {
using Litres = std::int64_t;
using Id = std::string;
constexpr double gravity_mps2=9.81;
// G20 hydraulic equilibrium deadband; never a geometric/SDF tolerance.
constexpr double g20_head_equalization_m=.002;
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
        require(points_.size()>=2&&points_.size()<=256&&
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
// Compact immutable geometric departure witness. A new pose never
// changes the witness attached to already moving liquid.
struct EmissionWitness {
    std::uint64_t version=0,revision=0;
    Vec3 throat{},outward{},end{},direction{},tangent{};
    bool adaptive=false;
};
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
    // Optional physical receiving owner, never a synthetic head boundary.
    Id downstream_owner;
    // A positive submerged-route proof can certify a hydraulic control
    // without certifying particle clearance. Only full path revalidation
    // may clear this particle-specific guard.
    bool particle_route_certified=true;
    EmissionWitness emission_witness{};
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
    Id relay_origin_opening{}; // first physical source, source_opening is last leg
    Id relay_origin_owner{}; // static interface/remap origin, never a virtual outlet
    std::uint64_t relay_hops=0;
    EmissionWitness emission_witness{};
};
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
    Litres relay_litres=0; // incoming displacement, not autonomous discharge
    Litres topology_remap_litres=0; // pre-existing wet ownership displaced by a new sill
    std::uint64_t relayed_parcels=0,topology_remap_parcels=0;
    std::string seal_reason{};
};
struct StepReport {
    Litres emitted_litres=0,stream_grown_litres=0;
    std::size_t parcels_spawned=0,openings_checked=0;
    std::size_t reservoir_ticks=0;
    std::size_t outstanding_parcels=0;
    // RF-FIX-1: a physically clear birth replaced by a certified micro-grow.
    // These are actual committed conversions, not rejected birth attempts.
    Litres preferred_growth_litres=0;
    std::size_t preferred_growths=0;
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
        {rf::Tx tx("OWNER_ADD");tx.r('A',reservoirs_.at(id));}
    }
    void add_opening(Opening o){
        validate_opening(o);
        require(reservoirs_.contains(o.source),"unknown opening source");
        const Id id=o.id;
        require(outlets_.emplace(id,OutletRuntime{std::move(o)}).second,
                "duplicate opening");
        const auto& installed=outlets_.at(id).geometry;
        if(!installed.downstream_owner.empty())downstream_outlets_[installed.downstream_owner].insert(id);
        active_.emplace(id);
    }
    void recertify_opening(Opening o){
        validate_opening(o);
        auto& state=outlets_.at(o.id);
        require(state.geometry.source==o.source,"cannot reparent opening");
        if(state.geometry.terrain_revision!=o.terrain_revision||
           state.geometry.emission_witness.version!=o.emission_witness.version)
            state.fraction_litres=0;
        if(state.geometry.downstream_owner!=o.downstream_owner){
            if(!state.geometry.downstream_owner.empty()){
                auto& links=downstream_outlets_.at(state.geometry.downstream_owner);
                links.erase(o.id);
                if(links.empty())downstream_outlets_.erase(state.geometry.downstream_owner);
            }
            if(!o.downstream_owner.empty())downstream_outlets_[o.downstream_owner].insert(o.id);
        }
        state.geometry=std::move(o);
        state.seal_reason.clear();
        state.state=OutletState::Ready;
        active_.emplace(state.geometry.id);
    }
    void close_opening(const Id& id,const char* reason="EXPLICIT_OR_TOPOLOGY_CLOSE"){
        auto& o=outlets_.at(id);
        o.state=OutletState::Sealed;o.seal_reason=reason;
        active_.erase(id);
    }
    // Read-only exact minimum-birth proof: no parcel, credit or head mutation.
    template<class Sampler>
    GeometryState probe_minimum_birth(const Opening& o,std::uint64_t rev,Sampler&& sample)const{
        if(o.terrain_revision!=rev||!o.wet_connection_certified)return GeometryState::Unknown;
        const auto source=reservoirs_.find(o.source);
        if(source==reservoirs_.end()||source->second.terrain_revision>rev)return GeometryState::Unknown;
        const auto entrance=check_entrance(o,rev,sample);
        if(entrance!=GeometryState::Free)return entrance;
        const auto parcel=make_parcel(o,source->second.material,1,0.,source->second.head(),rev);
        return check_birth(o,parcel,rev,sample);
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
        wake_downstream(id);
    }
    // A receiving pool can rise after a directional mouth was certified.
    // Consult its live head; a retired/invalid receiver is not empty space.
    double live_downstream_head(const Opening& o)const{
        if(o.downstream_owner.empty())return o.downstream_head_m;
        const auto it=reservoirs_.find(o.downstream_owner);
        if(it==reservoirs_.end()||retired_receivers_.contains(o.downstream_owner)||
           o.source==o.downstream_owner||
           it->second.material!=reservoirs_.at(o.source).material||
           it->second.terrain_revision>o.terrain_revision)
            return std::numeric_limits<double>::max();
        // A named physical owner is a live boundary, not a historical
        // head sample. Anonymous boundary heads retain their old semantics.
        return it->second.head();
    }
    // A directional overflow into a certified receiving owner is not
    // a free fall once its control is submerged. Direct wet-section flow
    // is a separate geometry-layer transaction, never parcel birth here.
    bool downstream_drowns(const Opening& o)const{
        return o.kind==OpeningKind::Overflow&&!o.downstream_owner.empty()&&
            live_downstream_head(o)>=o.sill_m-1e-9;
    }
    bool downstream_level_blocks(const Opening& o,double source_head)const{
        return o.kind==OpeningKind::Overflow&&!o.downstream_owner.empty()&&
            (!std::isfinite(source_head)||
             source_head-live_downstream_head(o)<=g20_head_equalization_m+1e-9);
    }
    bool downstream_particle_blocks(const Opening& o,double source_head)const{
        return !o.particle_route_certified||downstream_drowns(o)||downstream_level_blocks(o,source_head);
    }
    // Only the discharge availability uses this threshold. The actual
    // sill, capacity curve and hydrostatic head are not changed.
    double particle_debit_floor(const Opening& o)const{
        return std::max(o.sill_m,live_downstream_head(o)+
            (o.kind==OpeningKind::Overflow&&!o.downstream_owner.empty()?g20_head_equalization_m:0.0));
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
        rf::Tx rf_tx(remain==0?"ABSORB_FULL":"ABSORB_PARTIAL");
        rf_tx.args(max_litres,accepted);rf_tx.p('B',p);rf_tx.r('B',r);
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
        if(remain!=0)rf_tx.p('A',parcels_[index]);
        rf_tx.r('A',r);rf_tx.commit();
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
                                  std::uint64_t revision,
                                  Litres destination_limit=std::numeric_limits<Litres>::max()){
        if(from==to||requested<=0)return 0;
        auto& a=reservoirs_.at(from);auto& b=reservoirs_.at(to);
        if(a.kind!=ReservoirKind::Finite||b.kind!=ReservoirKind::Finite||
           a.material!=b.material||a.terrain_revision>revision||
           b.terrain_revision>revision)return 0;
        const Litres moved=std::min({requested,a.litres,
            std::max<Litres>(0,std::min(b.capacity.maximum(),destination_limit)-b.litres)});
        if(moved<=0)return 0;
        const auto destination=add_exact(b.litres,moved);
        rf::Tx rf_tx("DIRECT_TRANSFER");rf_tx.args(requested,moved);rf_tx.r('B',a);rf_tx.r('B',b);
        a.litres-=moved;b.litres=destination;
        rf_tx.r('A',a);rf_tx.r('A',b);rf_tx.commit();
        wake_source(from);wake_source(to);
        return moved;
    }
    // Two certified wet owners may transfer exactly their integer litres.
    // Donor remains as a zero-litre historical source: already emitted
    // parcels can still resolve their provenance and source energy ceiling.
    void merge_finite_owners(const Id& survivor,const Id& donor,
                             Capacity joined_capacity,
                             std::uint64_t revision,
                             std::set<Id> preserve_donor_openings={}){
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
        // Validate every retained mouth before changing either owner. The
        // geometry layer may pass a previously suspended opening only after
        // it rechecks its revisioned entrance and exterior path against SDF.
        for(const auto& outlet_id:preserve_donor_openings){
            const auto found=outlets_.find(outlet_id);
            require(found!=outlets_.end(),"preserved merge outlet is missing");
            const auto& outlet=found->second;
            require(outlet.geometry.source==donor&&
                    outlet.geometry.terrain_revision==revision&&
                    outlet.geometry.wet_connection_certified&&
                    outlet.geometry.downstream_owner!=donor&&
                    outlet.geometry.downstream_owner!=survivor,
                    "preserved merge outlet is not an external certified mouth");
            auto reparented=outlet.geometry;
            reparented.source=survivor;
            validate_opening(reparented);
        }
        rf::Tx rf_tx("OWNER_MERGE");rf_tx.r('B',a);rf_tx.r('B',b);
        a.capacity=std::move(joined_capacity);
        a.litres=combined;
        a.terrain_revision=revision;
        b.litres=0;
        b.terrain_revision=revision;
        rf_tx.r('A',a);rf_tx.r('A',b);rf_tx.commit();
        retired_receivers_.insert(donor);
        wake_downstream(donor);
        for(auto& [outlet_id,outlet]:outlets_){
            if(outlet.geometry.source!=donor)continue;
            if(preserve_donor_openings.contains(outlet_id)){
                outlet.geometry.source=survivor;
                outlet.state=OutletState::Ready;
                active_.insert(outlet_id);
                continue;
            }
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
        rf::Tx rf_tx("OWNER_REPARTITION");rf_tx.r('B',a);rf_tx.r('B',b);
        a.capacity=std::move(source_capacity);
        a.litres=remaining;a.terrain_revision=revision;
        b.capacity=std::move(recipient_capacity);
        b.litres=recipient_litres;b.terrain_revision=revision;
        rf_tx.r('A',a);rf_tx.r('A',b);rf_tx.commit();
        retired_receivers_.erase(recipient);
        wake_source(source);wake_downstream(recipient);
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
        rf::Tx rf_tx("OWNER_COMPONENTS");
        for(std::size_t i=0;i<capacities.size();++i){
            const auto& [id,capacity]=capacities[i];auto& target=reservoirs_.at(id);
            rf_tx.r('B',target);
            target.capacity=capacity;target.litres=volumes[i];target.terrain_revision=revision;
            rf_tx.r('A',target);
            retired_receivers_.erase(id);
            wake_source(id);
        }
    }
    // Atomic re-labeling of an already wet, connected pair at a common
    // head. Geometry caller proves the complete two-domain partition and
    // its remeasured capacities; no transport, injection or ledger edit.
    bool repartition_live_pair(const Id& first,const Id& second,
            Capacity first_capacity,Capacity second_capacity,
            Litres first_litres,Litres second_litres,std::uint64_t revision){
        if(first==second||!reservoirs_.contains(first)||!reservoirs_.contains(second))return false;
        auto& a=reservoirs_.at(first);auto& b=reservoirs_.at(second);
        if(a.kind!=ReservoirKind::Finite||b.kind!=ReservoirKind::Finite||
           a.material!=b.material||a.terrain_revision!=revision||b.terrain_revision!=revision||
           retired_receivers_.contains(first)||retired_receivers_.contains(second)||
           first_litres<=0||second_litres<=0||
           first_litres>first_capacity.maximum()||second_litres>second_capacity.maximum()||
           add_exact(first_litres,second_litres)!=add_exact(a.litres,b.litres))return false;
        // This is topology, not a hydraulic shortcut between unequal heads.
        if(std::abs(a.head()-b.head())>1e-7||
           std::abs(first_capacity.head(first_litres)-a.head())>1e-7||
           std::abs(second_capacity.head(second_litres)-b.head())>1e-7)return false;
        rf::Tx rf_tx("OWNER_PAIR");rf_tx.r('B',a);rf_tx.r('B',b);
        a.capacity=std::move(first_capacity);a.litres=first_litres;
        b.capacity=std::move(second_capacity);b.litres=second_litres;
        rf_tx.r('A',a);rf_tx.r('A',b);rf_tx.commit();
        wake_source(first);wake_source(second);
        return true;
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
                        const Parcel&)>& stream_grow={},
                    const std::function<void(const Parcel&)>& birth_reserve={},
                    bool prefer_micro_growth=false){
        require(!prefer_micro_growth||(birth_guard&&birth_reserve),
                "preferred growth requires a read-only birth guard and separate reservation");
        require(std::isfinite(dt_s)&&dt_s>0&&dt_s<=0.25,
                "invalid RPL0 fixed step");
        rf::Scope rf_emission(rf::Emission);
        StepReport out;
        if(active_.empty()){
            out.outstanding_parcels=parcels_.size();return out;
        }
        std::vector<Id> ids(active_.begin(),active_.end());
        std::rotate(ids.begin(),ids.begin()+
                    static_cast<std::ptrdiff_t>(tick_%ids.size()),ids.end());
        ++tick_;
        struct Credit {Id id;Litres remaining=0;double remainder=0;bool viable=false;};
        std::vector<Credit> credits;
        credits.reserve(ids.size());
        for(const auto& id:ids){
            ++out.openings_checked;
            auto& runtime=outlets_.at(id);
            const auto& o=runtime.geometry;
            const auto& source=reservoirs_.at(o.source);
            Credit credit{id};
            if(scout_managed_.count(id)){credits.push_back(credit);continue;} // scout link owns this mouth
            if(o.terrain_revision!=terrain_revision||
               source.terrain_revision>terrain_revision){
                runtime.state=OutletState::Unknown;active_.erase(id);
                credits.push_back(credit);continue;
            }
            const double head=source.head();
            if(o.throat.y>head+1e-9||downstream_particle_blocks(o,head)){
                if(downstream_particle_blocks(o,head))runtime.fraction_litres=0;
                runtime.state=OutletState::NoHead;active_.erase(id);
                credits.push_back(credit);continue;
            }
            const double effective_head=std::max(o.sill_m,live_downstream_head(o));
            const double delta=std::max(0.0,head-effective_head);
            if(delta<=1e-9){
                runtime.state=OutletState::NoHead;active_.erase(id);
                credits.push_back(credit);continue;
            }
            const Litres available=source.kind==ReservoirKind::FixedHead?
                std::numeric_limits<Litres>::max():
                std::max<Litres>(0,source.litres-
                    source.capacity.volume_at(particle_debit_floor(o)));
            if(available==0){
                runtime.state=OutletState::OutOfWater;active_.erase(id);
                credits.push_back(credit);continue;
            }
            // Shared with G20 certification: the exact birth/entrance
            // proof must not disagree with the mouth's physical direction.
            const auto entrance=check_entrance(o,terrain_revision,sample);
            if(entrance!=GeometryState::Free){
                runtime.state=entrance==GeometryState::Unknown?
                    OutletState::Unknown:OutletState::Sealed;
                if(runtime.state==OutletState::Sealed)runtime.seal_reason="CORE_ENTRANCE_SOLID";
                active_.erase(id);credits.push_back(credit);continue;
            }
            const double cubic_mps=o.kind==OpeningKind::Orifice?
                o.coefficient*o.area_m2*std::sqrt(2*gravity_mps2*delta):
                o.coefficient*1.7*o.weir_width_m*std::pow(delta,1.5);
            const double amount=std::min(o.max_lps,cubic_mps*1000.0)*dt_s+
                                runtime.fraction_litres;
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
              parcels_.size()<max_parcels_){
            progress=false;
            for(auto& credit:credits){
                if(!credit.viable||credit.remaining==0)continue;
                if(spawned==max_spawn_per_step_||parcels_.size()==max_parcels_)
                    break;
                auto& runtime=outlets_.at(credit.id);
                const auto& o=runtime.geometry;
                auto& source=reservoirs_.at(o.source);
                if(downstream_particle_blocks(o,source.head())||
                   (o.emission_witness.adaptive&&std::max(o.throat.y,o.exit.y)>source.head()+1e-9)){
                    credit.remaining=0;credit.viable=false;
                    runtime.fraction_litres=0;runtime.state=OutletState::NoHead;
                    active_.erase(credit.id);continue;}
                const double effective_head=std::max(o.sill_m,live_downstream_head(o));
                const double delta=std::max(0.0,source.head()-effective_head);
                const double debit_floor=o.emission_witness.adaptive?
                    std::max({particle_debit_floor(o),o.throat.y,o.exit.y}):particle_debit_floor(o);
                const Litres available=source.kind==ReservoirKind::FixedHead?
                    credit.remaining:std::max<Litres>(0,source.litres-
                    source.capacity.volume_at(debit_floor));
                const Litres want=std::min({credit.remaining,available,
                                            o.target_parcel_litres});
                if(want==0){credit.remaining=0;continue;}
                Litres amount=want;
                std::optional<Parcel> proposed;
                GeometryState verdict=GeometryState::Solid;
                while(amount>=1){
                    auto candidate=make_parcel(o,source.material,amount,delta,
                                               source.head(),terrain_revision);
                    verdict=check_birth(o,candidate,terrain_revision,sample);
                    if(verdict==GeometryState::Free){
                        proposed=std::move(candidate);break;
                    }
                    if(verdict==GeometryState::Unknown)break;
                    amount/=2;
                }
                if(!proposed){
                    if(rf::active()){
                        Parcel rejected;rejected.source_opening=o.id;rejected.material=source.material;
                        rejected.litres=want;rejected.terrain_revision=terrain_revision;rejected.emission_witness=o.emission_witness;rejected.position_m=o.exit;
                        rf::gate(rejected,o.id,rf::BirthRefused+static_cast<unsigned>(verdict),available,0,source.head());
                    }
                    runtime.state=verdict==GeometryState::Unknown?
                        OutletState::Unknown:OutletState::Sealed;
                    if(runtime.state==OutletState::Sealed)runtime.seal_reason="CORE_BIRTH_SOLID";
                    active_.erase(credit.id);
                    credit.viable=false;
                    continue;
                }
                // RF-FIX-1: Motion supplies a non-reserving admission probe.
                // A physically clear <=5 L birth may instead grow an existing
                // certified same-mouth jet. The old obstructed-birth growth
                // path remains unchanged. Other callers keep the old contract.
                const bool can_birth=!birth_guard||birth_guard(*proposed);
                const bool prefer=prefer_micro_growth&&amount<=5&&can_birth;
                std::optional<std::pair<std::size_t,Parcel>> grown;
                if(stream_grow&&(!can_birth||prefer))grown=stream_grow(*proposed);
                if(!can_birth&&!grown){
                    if(rf::active())rf::gate(*proposed,o.id,rf::BirthRefused+8,available,0,source.head());
                    runtime.state=OutletState::Budget;
                    credit.remaining=0;
                    continue;
                }
                const Litres injection=source.kind==ReservoirKind::FixedHead?
                    add_exact(ledger_.at(source.material).injected,amount):0;
                const Litres owned=add_exact(
                    owned_parcels_.at(source.material),amount);
                const Litres reported=add_exact(out.emitted_litres,amount);
                // Atomically either increase an SDF-certified same-source
                // moving owner or insert a distinct new owner. The exact
                // debit is identical in both cases.
                rf::Tx rf_tx(grown?"EMIT_GROW":"EMIT_NEW");
                rf_tx.args(credit.remaining,available,o.target_parcel_litres,want,amount);
                rf_tx.r('B',source);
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
                    rf_tx.p('B',old);
                    parcels_[index]=new_owner;
                    rf_tx.p('A',parcels_[index]);
                    out.stream_grown_litres=add_exact(
                        out.stream_grown_litres,amount);
                    if(prefer){
                        out.preferred_growth_litres=add_exact(out.preferred_growth_litres,amount);
                        ++out.preferred_growths;
                        // Charge the same per-step birth opportunity as before.
                        // Do not increase the scheduling/spawn budget merely
                        // because the committed operation used no new ID.
                        ++spawned;
                    }
                }else{
                    if(birth_reserve)birth_reserve(*proposed);
                    proposed->id=next_parcel_id_;
                    parcels_.push_back(std::move(*proposed));
                    rf_tx.p('A',parcels_.back());
                    ++next_parcel_id_;
                    ++runtime.emitted_parcels;
                    ++out.parcels_spawned;
                    ++spawned;
                }
                if(source.kind==ReservoirKind::Finite){
                    source.litres-=amount;
                    wake_downstream(source.id);
                }
                else ledger_.at(source.material).injected=injection;
                owned_parcels_.at(source.material)=owned;
                rf_tx.r('A',source);rf_tx.commit();
                out.emitted_litres=reported;
                runtime.emitted_litres=add_exact(runtime.emitted_litres,amount);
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
                if(parcels_.size()==max_parcels_)active_.erase(credit.id);
            }
        }
        out.outstanding_parcels=parcels_.size();
        return out;
    }
    // ---- SCOUT substitute hooks (R1, experimental, inert unless an opening is marked) ----
    // A scout-managed opening never emits or relays parcels; its transfer is done by the
    // scout link graph, which moves litres with scout_debit / scout_credit. The RPL ledger
    // stays exact: litres leaving to the link count as `drained`, litres arriving as `injected`.
    void set_scout_managed(const Id& opening,bool on){
        if(!outlets_.count(opening))return;
        if(on)scout_managed_.insert(opening);
        else{scout_managed_.erase(opening);active_.insert(opening);}
    }
    bool scout_managed(const Id& opening)const{return scout_managed_.count(opening)!=0;}
    // True if any scout-managed opening drains this reservoir.
    bool scout_source_managed(const Id& reservoir)const{
        for(const auto& id:scout_managed_){
            const auto it=outlets_.find(id);
            if(it!=outlets_.end()&&it->second.geometry.source==reservoir)return true;
        }
        return false;
    }
    // A parcel (or its remainder) that reaches a full scout-managed basin is handed to the
    // scout world: it leaves the RPL as `drained` and is reported through scout_take_inbox.
    Litres scout_absorb_rest(std::size_t index,const Id& basin){
        if(index>=parcels_.size())return 0;
        const Parcel& p=parcels_[index];
        const Litres n=p.litres;
        if(n<=0)return 0;
        owned_parcels_.at(p.material)=add_exact(owned_parcels_.at(p.material),-n);
        auto& l=ledger_.at(p.material);
        l.drained=add_exact(l.drained,n);
        if(index+1<parcels_.size())parcels_[index]=std::move(parcels_.back());
        parcels_.pop_back();
        scout_inbox_[basin]=add_exact(scout_inbox_[basin],n);
        return n;
    }
    std::map<Id,Litres> scout_take_inbox(){
        std::map<Id,Litres> out;
        out.swap(scout_inbox_);
        return out;
    }
    std::size_t scout_managed_count()const{return scout_managed_.size();}
    Litres scout_debit(const Id& reservoir_id,Litres want,double floor_head_m){
        if(want<=0)return 0;
        auto it=reservoirs_.find(reservoir_id);
        if(it==reservoirs_.end()||it->second.kind!=ReservoirKind::Finite)return 0;
        auto& r=it->second;
        const Litres available=std::max<Litres>(0,r.litres-r.capacity.volume_at(floor_head_m));
        const Litres taken=std::min(want,available);
        if(taken<=0)return 0;
        r.litres-=taken;
        auto& l=ledger_.at(r.material);
        l.drained=add_exact(l.drained,taken);
        wake_downstream(r.id);
        return taken;
    }
    // A fixed-head reservoir never depletes; the litres that leave to a link are external
    // injection, exactly like a parcel birth at that opening.
    Litres scout_debit_fixed(const Id& reservoir_id,Litres n){
        if(n<=0)return 0;
        auto it=reservoirs_.find(reservoir_id);
        if(it==reservoirs_.end()||it->second.kind!=ReservoirKind::FixedHead)return 0;
        auto& l=ledger_.at(it->second.material);
        l.injected=add_exact(l.injected,n);
        return n;
    }
    Litres scout_credit(const Id& reservoir_id,Litres n){
        if(n<=0)return 0;
        auto it=reservoirs_.find(reservoir_id);
        if(it==reservoirs_.end()||it->second.kind!=ReservoirKind::Finite)return 0;
        auto& r=it->second;
        const Litres room=std::max<Litres>(0,r.capacity.maximum()-r.litres);
        const Litres accepted=std::min(n,room);
        if(accepted<=0)return 0;
        r.litres=add_exact(r.litres,accepted);
        auto& l=ledger_.at(r.material);
        l.injected=add_exact(l.injected,accepted);
        return accepted;
    }
    const Reservoir& reservoir(const Id& id)const{return reservoirs_.at(id);}
    const Material& material(const Id& id)const{return materials_.at(id);}
    const OutletRuntime& opening(const Id& id)const{return outlets_.at(id);}
    const std::map<Id,OutletRuntime>& openings()const{return outlets_;}
    const std::vector<Parcel>& parcels()const{return parcels_;}
    // Read-only independent census, not a new ownership API.
    void rf_census(bool detailed)const noexcept {
        auto* t=rf::trace();if(!t||!t->live())return;
        const auto started=rf::Clock::now();
        try{
            std::ostringstream s;s<<std::setprecision(17)<<parcels_.size()<<'|'<<next_parcel_id_<<'|'<<detailed;
            for(const auto& [id,l]:ledger_){
                (void)l;const auto a=audit(id);
                s<<"|L,"<<rf::token(id)<<','<<a.initial<<','<<a.injected<<','<<a.drained<<','<<a.finite<<','<<a.parcels;
            }
            // Check every owner independently each tick; positions are sampled separately.
            for(const auto& [id,r]:reservoirs_){(void)id;rf::owner(s,'C',r);}
            std::uint64_t x=0,y=0;
            for(const auto& p:parcels_){
                const auto v=p.id*11400714819323198485ull^static_cast<std::uint64_t>(p.litres)*14029467366897019727ull;
                x^=v;y+=v;
            }
            s<<"|X,"<<x<<','<<y;t->emit("T",s.str());
            if(detailed){
                for(const auto& p:parcels_){std::ostringstream row;row<<std::setprecision(17);rf::parcel(row,'C',p);t->emit("C",row.str());}
            }
        }catch(...){t->failed=true;}
        t->overhead_ns+=rf::ns(started);
    }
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
    // Preview the same actual body placement used by Core; no debit.
    static Parcel preview_birth(const Opening& o,Litres litres,double head,std::uint64_t revision){
        return make_parcel(o,Id{},litres,std::max(0.0,head-o.sill_m),head,revision);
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
    void wake_downstream(const Id& receiver){
        if(const auto links=downstream_outlets_.find(receiver);links!=downstream_outlets_.end())
            for(const auto& id:links->second){
                const auto state=outlets_.at(id).state;
                if(state!=OutletState::Sealed&&state!=OutletState::Unknown)active_.insert(id);
            }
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
        p.emission_witness=o.emission_witness;
        // The physical crest still controls Q. A raised birth cannot
        // convert the same head twice into elevation and kinetic energy.
        const double velocity_head=o.emission_witness.adaptive?
            std::min(delta,std::max(0.0,source_head-p.position_m.y)):delta;
        p.velocity_mps=n*(o.coefficient*
            std::sqrt(2*gravity_mps2*velocity_head));
        p.terrain_revision=revision;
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
    std::map<Id,std::set<Id>> downstream_outlets_;
    std::set<Id> retired_receivers_;
    std::set<Id> active_; // no periodic reservoir scan
    std::map<Id,Litres> scout_inbox_; // litres handed to the scout world, per receiving basin
    std::set<Id> scout_managed_; // openings whose transfer belongs to the scout link graph
    std::vector<Parcel> parcels_;
    std::size_t max_parcels_,max_spawn_per_step_;
    std::uint64_t next_parcel_id_=1,tick_=0;
};
} // namespace sandbox::rpl
