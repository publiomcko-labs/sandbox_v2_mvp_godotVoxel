#pragma once
// R9-G2d-1: opt-in Core-only reuse of positively certified swept AABBs.
// Does NOT cache a trajectory, a particle state, UNKNOWN, or SOLID.
// VoxelTool/streamer integration is deliberately outside this increment.
#include "rpl1_motion.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>

namespace sandbox::rpl {

class R9G2dFreeCorridorCache {
public:
    struct Box { Vec3 lower{}, upper{}; };
    struct Context {
        // Authority must guarantee these change on any relevant geometry,
        // edit, streaming/residency, interpolation/proof contract transition.
        std::uint64_t world=0, revision=0, edit_epoch=0;
        std::uint64_t stream_epoch=0, proof_schema=0;
        bool operator==(const Context&)const=default;
    };
    struct Proof {
        GeometryState state=GeometryState::Unknown;
        // Only a Free proof of this ENTIRE axis-aligned box is reusable.
        // The authority must certify every point, including its boundaries.
        Box certified{};
    };
    struct Counters {
        std::size_t lookups=0,hits=0,misses=0,proofs=0,proved=0;
        std::size_t fallbacks=0,invalidations=0,evictions=0;
        std::size_t residency_checks=0,stale_rejections=0;
        std::uint64_t residency_check_ns=0;
    };
    using Prover=std::function<Proof(const Box&,const Context&)>;
    using Residency=std::function<bool(const Box&,const Context&)>;
    static constexpr std::size_t kMaximumEntries=64;

    explicit R9G2dFreeCorridorCache(std::size_t capacity=32):
        capacity_(capacity) {
        require(capacity>0&&capacity<=kMaximumEntries,
                "G2d fixed certificate capacity must be in [1,64]");
    }
    static bool valid(Box b){
        return b.lower.finite()&&b.upper.finite()&&
            b.lower.x<=b.upper.x&&b.lower.y<=b.upper.y&&
            b.lower.z<=b.upper.z;
    }
    static bool contains(Box outer,Box inner){
        return valid(outer)&&valid(inner)&&
            outer.lower.x<=inner.lower.x&&inner.upper.x<=outer.upper.x&&
            outer.lower.y<=inner.lower.y&&inner.upper.y<=outer.upper.y&&
            outer.lower.z<=inner.lower.z&&inner.upper.z<=outer.upper.z;
    }
    static bool overlaps(Box a,Box b){
        return valid(a)&&valid(b)&&
            a.lower.x<=b.upper.x&&b.lower.x<=a.upper.x&&
            a.lower.y<=b.upper.y&&b.lower.y<=a.upper.y&&
            a.lower.z<=b.upper.z&&b.lower.z<=a.upper.z;
    }
    static std::optional<Box> swept_box(const Parcel& p,Vec3 from,Vec3 to,
                                         double margin){
        const auto a=p.half_axes_m;
        if(!from.finite()||!to.finite()||!a.finite()||
           a.x<=0||a.y<=0||a.z<=0||
           !std::isfinite(margin)||margin<0)return std::nullopt;
        const Vec3 r={a.x+margin,a.y+margin,a.z+margin};
        const Box b{
            {std::min(from.x,to.x)-r.x,std::min(from.y,to.y)-r.y,
             std::min(from.z,to.z)-r.z},
            {std::max(from.x,to.x)+r.x,std::max(from.y,to.y)+r.y,
             std::max(from.z,to.z)+r.z}
        };
        return valid(b)?std::optional<Box>{b}:std::nullopt;
    }
    static std::optional<Box> expand(Box b,double halo){
        if(!valid(b)||!std::isfinite(halo)||halo<0)return std::nullopt;
        const Box e{{b.lower.x-halo,b.lower.y-halo,b.lower.z-halo},
                    {b.upper.x+halo,b.upper.y+halo,b.upper.z+halo}};
        return valid(e)?std::optional<Box>{e}:std::nullopt;
    }
    void bind(Context c){
        const bool ok=c.world&&c.revision&&c.edit_epoch&&
                      c.stream_epoch&&c.proof_schema;
        if(!ok){invalidate_all();bound_=false;return;}
        if(!bound_||!(c==current_)){
            invalidate_all();
            current_=c;bound_=true;
        }
    }
    // Explicit per-edit invalidation; caller includes interpolation/LOD halo.
    // An invalid edit bound fails closed by invalidating ALL certificates.
    void invalidate_region(Box edited,double halo){
        const auto expanded=expand(edited,halo);
        if(!expanded){invalidate_all();return;}
        for(std::size_t i=0;i<capacity_;++i){
            if(entries_[i].live&&overlaps(entries_[i].box,*expanded)){
                entries_[i].live=false;
                --active_;
                ++totals_.invalidations;
            }
        }
    }
    void invalidate_all(){
        if(active_)totals_.invalidations+=active_;
        for(auto& entry:entries_)entry.live=false;
        active_=0;next_=0;
    }
    // Caller MUST supply a proof authority that certifies every point of
    // Proof.certified with clearance/error included in requested swept_box.
    // A bare ellipsoid-only or center-sample G2a callback is NOT a box proof.
    // Residency must revalidate the WHOLE cached region on EVERY hit.
    // No authority/verifier/context means Unknown -> original MotionCore sweep.
    GeometryState certify(const Parcel& p,Vec3 from,Vec3 to,double margin,
                          std::uint64_t revision,
                          const Prover& prove,const Residency& resident){
        ++totals_.lookups;
        const auto request=swept_box(p,from,to,margin);
        if(!bound_||revision!=current_.revision||!request||
           !prove||!resident){
            ++totals_.fallbacks;
            return GeometryState::Unknown;
        }
        for(std::size_t i=0;i<capacity_;++i){
            auto& entry=entries_[i];
            // A larger later sweep margin is not covered solely because
            // its spatial AABB is inside a box proved at lower clearance.
            if(!entry.live||entry.certified_margin<margin||
               !contains(entry.box,*request))continue;
            if(check_residency(resident,entry.box)){
                ++totals_.hits;
                return GeometryState::Free;
            }
            // A changed tile/UNKNOWN must never be served from stale memory.
            entry.live=false;--active_;
            ++totals_.stale_rejections;++totals_.invalidations;
        }
        ++totals_.misses;
        ++totals_.proofs;
        const auto result=prove(*request,current_);
        if(result.state!=GeometryState::Free){
            ++totals_.fallbacks;
            return result.state;
        }
        // Refuse a positive claim unless the authority supplied a full
        // enclosing certificate and currently resident interpolation halo.
        if(!contains(result.certified,*request)||
           !check_residency(resident,result.certified)){
            ++totals_.fallbacks;
            return GeometryState::Unknown;
        }
        ++totals_.proved;
        auto& place=entries_[next_];
        if(place.live){--active_;++totals_.evictions;}
        place={true,result.certified,margin};
        ++active_;
        next_=(next_+1)%capacity_;
        return GeometryState::Free;
    }

    // G2d-2 Native adapter: zero speculative SDF proofs. The trusted
    // producer first calls try_reuse_positive() and, on miss, runs the
    // QUALIFIED original G2a proof exactly once. Only after that original
    // proof says Free may the adapter call remember_positive() with the
    // precise original proven swept AABB and clearance margin.
    bool try_reuse_positive(Box requested,double clearance,
                            std::uint64_t revision,const Residency& resident){
        ++totals_.lookups;
        if(!bound_||revision!=current_.revision||!valid(requested)||
           !std::isfinite(clearance)||clearance<0||!resident){
            ++totals_.fallbacks;
            return false;
        }
        for(std::size_t i=0;i<capacity_;++i){
            auto& entry=entries_[i];
            if(!entry.live||entry.certified_margin<clearance||
               !contains(entry.box,requested))continue;
            if(check_residency(resident,entry.box)){
                ++totals_.hits;
                return true;
            }
            entry.live=false;--active_;
            ++totals_.stale_rejections;++totals_.invalidations;
        }
        ++totals_.misses;
        return false;
    }
    // CRITICAL contract: only call after an authoritative, positive FULL
    // BOX proof for exactly 'certified' and this clearance/epoch. This
    // method never invents/extends the proof and never changes physics.
    void remember_positive(Box certified,double clearance,
                           std::uint64_t revision,const Residency& resident){
        if(!bound_||revision!=current_.revision||!valid(certified)||
           !std::isfinite(clearance)||clearance<0||!resident||
           !check_residency(resident,certified)){
            ++totals_.fallbacks;
            return;
        }
        ++totals_.proved;
        auto& place=entries_[next_];
        if(place.live){--active_;++totals_.evictions;}
        place={true,certified,clearance};
        ++active_;
        next_=(next_+1)%capacity_;
    }
    Counters counters()const{return totals_;}
    std::size_t active_entries()const{return active_;}
    std::size_t capacity()const{return capacity_;}
private:
    struct Entry {bool live=false;Box box{};double certified_margin=0;};
    bool check_residency(const Residency& resident,Box box){
        const auto start=std::chrono::steady_clock::now();
        const bool ok=resident(box,current_);
        const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now()-start).count();
        ++totals_.residency_checks;
        if(ns>0)totals_.residency_check_ns+=static_cast<std::uint64_t>(ns);
        return ok;
    }
    std::array<Entry,kMaximumEntries> entries_{};
    const std::size_t capacity_;
    std::size_t active_=0,next_=0;
    Context current_{};
    bool bound_=false;
    Counters totals_{};
};

} // namespace sandbox::rpl
