#pragma once
// RPL3-R14 isolated adaptive SDF certificates.  This module is geometry
// metadata, never a fluid grid or a replacement for the RPL parcel solver.
#include "rpl3_r14_domain.hpp"
#include "rpl3_r14_incremental.hpp"
#include "rpl0_core.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace sandbox::rpl::r14 {
using sandbox::fluids::DomainCertificate;

struct BedProof {
    bool known=false;
    bool downward_open=false;
    double bottom_m=0.0;
    std::size_t probes=0;
    std::string reason="unexamined";
};
struct SillProof {
    std::size_t candidate=0;
    bool accepted=false;
    bool pending=false;
    double sill_m=0, drop_m=0,profile_length_m=0;
    // G20.2 independently sampled hydraulic mouth; zero for legacy proof.
    double flow_y=0, flow_width_m=0, flow_area_m2=0;
    bool minimum_birth_certified=false,birth_redirected=false;
    // Optional revisioned destination of a physical owner-facing mouth.
    // This is not the soleira and does not authorize reverse flow.
    Id receiving_owner;
    std::uint64_t receiving_generation=0,receiving_revision=0;
    double receiving_head_m=0;
    double departure_x=0,departure_z=0,exit_x=0,exit_z=0;
    std::vector<double> bed_m;
    std::vector<double> clearance_m;
    std::string reason="unexamined";
};
struct SurveyResult {
    DomainCertificate domain;
    BedProof bed;
    std::vector<SillProof> candidates;
    std::string status="PENDING";
    std::size_t pending_fronts=0,rectangle_radius=0;
    std::size_t queries=0,cache_hits=0;
    double spacing_m=0.75;
    std::uint64_t revision=0;
    bool certified()const{return status=="CLOSED"||status=="SPILL_CERTIFIED";}
    // Safe lower closed slices may own water while a higher exterior sill
    // remains undecided. This never grants permission to emit overflow.
    bool retained_certified()const{
        return domain.state=="r14_retained_pending" &&
               domain.capacity.size()>=2 && !domain.slices.empty() &&
               (!domain.open_boundary || domain.virtual_partition) && !domain.physical_sill;
    }
};
// Each certified candidate belongs to one exact revisioned rectangle.
// A completed exterior proof is reused across ticks. Even a *single* long
// SDF crossing is resumed at its precise chain segment / sample point.
struct ExteriorCursor {
    std::size_t candidate=std::numeric_limits<std::size_t>::max();
    std::uint64_t revision=std::numeric_limits<std::uint64_t>::max();
    double sill_m=0.0,crest_bed=0.0;
    std::size_t path_segment=1,profile_index=0;
    int path_sample=0;
    bool crest_ready=false,path_ready=false;
    SillProof proof;
    void prepare(std::size_t i,std::uint64_t rev,double sill){
        if(candidate==i && revision==rev &&
           std::abs(sill_m-sill)<1e-6)return;
        *this=ExteriorCursor{};
        candidate=i;revision=rev;sill_m=sill;
        proof.candidate=i;proof.sill_m=sill;
    }
};
struct ExteriorProgress {
    std::uint64_t revision=std::numeric_limits<std::uint64_t>::max();
    int radius=0;
    double bottom=0,top=0,spacing=0;
    std::size_t next_candidate=0;
    std::vector<SillProof> finished;
    ExteriorCursor unfinished;
    void prepare(std::uint64_t rev,int r,double b,double t,double step){
        if(revision==rev && radius==r &&
           std::abs(bottom-b)<1e-6 && std::abs(top-t)<1e-6 &&
           std::abs(spacing-step)<1e-6)return;
        *this=ExteriorProgress{};
        revision=rev;radius=r;bottom=b;top=t;spacing=step;
    }
};
struct IncrementalCertificate {
    sandbox::fluids::R14IncrementalDomain coarse;
    sandbox::fluids::R14IncrementalDomain fine;
    ExteriorProgress coarse_external;
    ExteriorProgress fine_external;
};

// Samples are keyed by the exact millimetre position + revision; UNKNOWN,
// work budget and known SOLID remain different states.  Cache belongs to one
// physical patch/revision, not to a global or mass-owning world grid.
class RevisionCache {
public:
    explicit RevisionCache(std::uint64_t revision=0):revision_(revision){}
    void reset_if_revision(std::uint64_t rev){
        if(revision_==rev)return;
        known_.clear();fifo_.clear();revision_=rev;
        total_queries_=0;total_hits_=0;evictions_=0;
    }
    void next_frame(std::size_t budget=1600){
        budget_=budget;frame_queries_=0;budget_hit_=false;unknown_=false;
    }
    template<class Sampler>
    std::optional<double> at(Vec3 point,std::uint64_t rev,Sampler&& sdf){
        reset_if_revision(rev);
        if(!point.finite())return std::nullopt;
        const auto key=std::make_tuple(
            static_cast<std::int64_t>(std::llround(point.x*1000)),
            static_cast<std::int64_t>(std::llround(point.y*1000)),
            static_cast<std::int64_t>(std::llround(point.z*1000)));
        if(auto i=known_.find(key);i!=known_.end()){
            ++total_hits_;return i->second;
        }
        if(frame_queries_>=budget_){
            budget_hit_=true;return std::nullopt;
        }
        ++frame_queries_;++total_queries_;
        auto v=sdf(point,rev);
        if(!v || !std::isfinite(*v)){unknown_=true;return std::nullopt;}
        // Known samples are immutable for a revision, but cached storage is
        // NOT an unbounded memory obligation. FIFO eviction merely causes a
        // later authoritative re-probe: no missing value becomes SOLID.
        constexpr std::size_t max_known=240000;
        if(known_.size()>=max_known && !fifo_.empty()){
            known_.erase(fifo_.front());fifo_.pop_front();++evictions_;
        }
        known_.emplace(key,*v);fifo_.push_back(key);return v;
    }
    bool pending_budget()const{return budget_hit_;}
    bool pending_unknown()const{return unknown_;}
    std::size_t queries()const{return total_queries_;}
    std::size_t cache_hits()const{return total_hits_;}
    std::size_t evictions()const{return evictions_;}
    std::size_t cached_samples()const{return known_.size();}
    std::size_t frame_queries()const{return frame_queries_;}
private:
    using Key=std::tuple<std::int64_t,std::int64_t,std::int64_t>;
    std::uint64_t revision_=0;
    std::map<Key,double> known_;
    std::deque<Key> fifo_;
    std::size_t total_queries_=0,total_hits_=0,evictions_=0;
    std::size_t frame_queries_=0,budget_=1600;
    bool budget_hit_=false,unknown_=false;
};

template<class Sampler>
BedProof real_bed(Vec3 witness,std::uint64_t rev,Sampler&& sdf,
                  RevisionCache& cache,double max_descent_m=14.0){
    BedProof answer;
    if(!witness.finite()){answer.reason="INVALID_WITNESS";return answer;}
    constexpr double step=0.25;
    constexpr double clear=0.08;
    // The incoming parcel centre is not the floor.  Descend through SDF-
    // known air, refine the actual air/rock crossing with binary search.
    auto descent=[&](Vec3 origin)->std::optional<double>{
        auto a=cache.at(origin,rev,sdf);
        if(!a || *a<=clear)return std::nullopt;
        Vec3 high=origin;
        for(int n=0;n<static_cast<int>(max_descent_m/step);++n){
            Vec3 low=high;low.y-=step;
            const auto v=cache.at(low,rev,sdf);
            if(!v)return std::nullopt;
            if(*v<=0.0){
                for(int k=0;k<7;++k){
                    Vec3 middle=(low+high)*0.5;
                    const auto mid=cache.at(middle,rev,sdf);
                    if(!mid)return std::nullopt;
                    if(*mid>0.0)high=middle;else low=middle;
                }
                return (high.y+low.y)*0.5;
            }
            high=low;
        }
        return std::nullopt;
    };
    Vec3 current=witness;
    if(auto v=cache.at(current,rev,sdf);!v || *v<=clear){
        current.y+=0.375;
        if(auto raised=cache.at(current,rev,sdf);!raised||*raised<=clear){
            answer.reason=cache.pending_budget()?"BUDGET":
                cache.pending_unknown()?"UNKNOWN":"WITNESS_NOT_FREE";
            return answer;
        }
    }
    auto first=descent(current);
    if(!first){
        answer.reason=cache.pending_budget()?"BUDGET":
            cache.pending_unknown()?"UNKNOWN":"DESCENT_OPEN";
        answer.downward_open=!cache.pending_budget()&&!cache.pending_unknown();
        return answer;
    }
    answer.bottom_m=*first;
    // Search laterally for *connected* descending space, not unrelated
    // deeper terrain at the same XZ.  Every link is checked in free SDF.
    const std::array<Vec3,8> dirs={Vec3{1,0,0},Vec3{-1,0,0},
        Vec3{0,0,1},Vec3{0,0,-1},Vec3{1,0,1},Vec3{1,0,-1},
        Vec3{-1,0,1},Vec3{-1,0,-1}};
    std::set<std::pair<int,int>> visited;
    std::vector<std::pair<Vec3,double>> frontier{{current,*first}};
    visited.insert({0,0});
    for(std::size_t idx=0;idx<frontier.size() && idx<80;++idx){
        const auto [pos,base]=frontier[idx];
        for(const auto& delta:dirs){
            Vec3 at=pos+delta*0.75;
            const int gx=static_cast<int>(std::llround((at.x-witness.x)/0.75));
            const int gz=static_cast<int>(std::llround((at.z-witness.z)/0.75));
            if(std::abs(gx)>6 || std::abs(gz)>6 ||
               !visited.insert({gx,gz}).second)continue;
            at.y=base+0.48;
            const Vec3 halfway=(at+Vec3{pos.x,base+0.48,pos.z})*0.5;
            const auto mid=cache.at(halfway,rev,sdf);
            const auto free=cache.at(at,rev,sdf);
            if(!mid || !free){
                answer.reason=cache.pending_budget()?"BUDGET":"UNKNOWN";
                return answer;
            }
            if(*mid<=clear || *free<=clear)continue;
            const auto floor=descent(at);
            if(!floor){
                if(cache.pending_budget()||cache.pending_unknown()){
                    answer.reason=cache.pending_budget()?"BUDGET":"UNKNOWN";
                    return answer;
                }
                answer.downward_open=true;continue;
            }
            // Ignore steep drops without a real connected open segment.
            if(*floor<base-1.5 || *floor>base+1.5)continue;
            answer.bottom_m=std::min(answer.bottom_m,*floor);
            frontier.push_back({at,*floor});
        }
    }
    answer.known=true;answer.reason="SDF_BED_CERTIFIED";
    answer.probes=cache.queries();
    return answer;
}

template<class Sampler>
std::optional<double> local_bed(Vec3 at,double sill,std::uint64_t rev,
                                 Sampler&& sdf,RevisionCache& cache){
    // Profile spans 4 m below the crest, never assumes a heightmap can
    // connect distinct vertical components: the horizontal path is separately
    // required to be known free at waterline and at midpoints.
    Vec3 high=at;high.y=sill+0.28;
    auto sample=cache.at(high,rev,sdf);
    if(!sample || *sample<=0.09)return std::nullopt;
    for(int i=0;i<16;++i){
        Vec3 low=high;low.y-=0.25;
        auto v=cache.at(low,rev,sdf);
        if(!v)return std::nullopt;
        if(*v<=0.0){
            for(int k=0;k<6;++k){
                Vec3 middle=(low+high)*0.5;
                auto vm=cache.at(middle,rev,sdf);
                if(!vm)return std::nullopt;
                if(*vm>0)high=middle;else low=middle;
            }
            return (high.y+low.y)*0.5;
        }
        high=low;
    }
    return std::nullopt;
}

template<class Sampler>
SillProof prove_exterior(const DomainCertificate& cert,std::size_t i,
                        std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,
                        double spacing,double candidate_sill=
                            std::numeric_limits<double>::quiet_NaN(),
                        ExteriorCursor* resumable=nullptr){
    const double sill=std::isfinite(candidate_sill)?candidate_sill:
        cert.spill_head_m;
    ExteriorCursor local;
    ExteriorCursor& cursor=resumable?*resumable:local;
    cursor.prepare(i,rev,sill);
    SillProof p=cursor.proof;
    p.pending=false;
    if(i>=cert.spill_edges.size() || i>=cert.spill_exits.size() ||
       i>=cert.spill_paths.size()){
        p.reason="NO_SECTION";return p;
    }
    const auto& crossing=cert.spill_edges[i];
    const auto& mouth=cert.spill_exits[i];
    Vec3 from{crossing[0],crossing[1],crossing[2]};
    Vec3 a{mouth[0],mouth[1],mouth[2]};
    Vec3 b{mouth[3],mouth[4],mouth[5]};
    Vec3 dir=b-a;dir.y=0.0;
    if(dir.norm()<0.1){p.reason="NO_OUTWARD_DIRECTION";return p;}
    dir=unit(dir);
    p.departure_x=from.x;p.departure_z=from.z;
    p.exit_x=b.x;p.exit_z=b.z;
    const double y=sill+std::max(0.12,spacing*0.20);
    const auto& path=cert.spill_paths[i];
    const auto pending=[&](const char* reason)->SillProof{
        p.pending=true;p.reason=reason;
        cursor.proof=p;
        return p;
    };
    // The full physical SDF route is required, but revisiting thousands
    // of already proved rock-free path samples each 1800-probe tick made
    // long certified saddles impossible to resolve on a busy GPU.
    if(!cursor.path_ready){
        for(std::size_t k=cursor.path_segment;k<path.size();++k){
            Vec3 origin{path[k-1][0],y,path[k-1][2]};
            Vec3 finish{path[k][0],y,path[k][2]};
            const int n=std::max(1,static_cast<int>(
                std::ceil((finish-origin).norm()/0.13)));
            const int start=k==cursor.path_segment?
                cursor.path_sample:0;
            for(int j=start;j<=n;++j){
                Vec3 at=origin+(finish-origin)*
                    (static_cast<double>(j)/n);
                auto v=cache.at(at,rev,sdf);
                if(!v){
                    cursor.path_segment=k;cursor.path_sample=j;
                    return pending(cache.pending_budget()?
                        "PENDING_BUDGET":"PENDING_UNKNOWN");
                }
                if(*v<=0.09){
                    p.reason="SDF_PATH_BLOCKED";return p;
                }
            }
            cursor.path_segment=k+1;cursor.path_sample=0;
        }
        cursor.path_ready=true;
    }
    if(!cursor.crest_ready){
        auto bed=local_bed(Vec3{from.x,y,from.z},y,rev,sdf,cache);
        if(!bed)return pending(cache.pending_budget()?
            "PENDING_BUDGET":"PENDING_CREST_BED");
        cursor.crest_bed=*bed;
        cursor.crest_ready=true;
    }
    constexpr std::array<double,6> lengths={
        0.0,0.75,1.5,2.5,3.5,5.0};
    // A partially surveyed external profile belongs to the same candidate,
    // so NEVER append the same bed height twice after budget/UNKNOWN return.
    for(std::size_t k=cursor.profile_index;k<lengths.size();++k){
        const double distance=lengths[k];
        Vec3 at=b+dir*distance;at.y=y;
        auto v=cache.at(at,rev,sdf);
        if(!v)return pending(cache.pending_budget()?
            "PENDING_BUDGET":"PENDING_UNKNOWN");
        if(*v<=0.09){p.reason="OUTER_SECTION_SOLID";return p;}
        if(distance>0){
            Vec3 mid=b+dir*(distance-0.35);mid.y=y;
            auto v2=cache.at(mid,rev,sdf);
            if(!v2)return pending(cache.pending_budget()?
                "PENDING_BUDGET":"PENDING_UNKNOWN");
            if(*v2<=0.09){
                p.reason="OUTER_CORRIDOR_BLOCKED";return p;
            }
        }
        auto bed=local_bed(at,y,rev,sdf,cache);
        if(!bed)return pending(cache.pending_budget()?
            "PENDING_BUDGET":cache.pending_unknown()?
            "PENDING_UNKNOWN":"PENDING_DEEP_EXTERNAL_BED");
        p.bed_m.push_back(*bed);
        p.clearance_m.push_back(y-*bed);
        p.profile_length_m=distance;
        cursor.profile_index=k+1;
        cursor.proof=p;
    }
    const double first=cursor.crest_bed;
    p.drop_m=first-p.bed_m.back();
    int drops=0;
    for(std::size_t k=0;k<lengths.size();++k)
        if(lengths[k]>=1.5 &&
           first-p.bed_m[k]>=std::max(0.22,spacing*0.28))
            ++drops;
    if(drops>=2){
        p.accepted=true;p.reason="SDF_EXTERNAL_DROP";
    }else p.reason="NO_DISTINCT_EXTERNAL_DROP";
    p.pending=false;
    cursor.proof=p;
    return p;
}
template<class Sampler>
SurveyResult certify_coarse(Vec3 witness,std::uint64_t revision,Sampler&& sdf,
                     RevisionCache& cache,double requested_upper=9.0,
                     double spacing=0.75,
                     sandbox::fluids::R14IncrementalDomain* progress=nullptr,
                     ExteriorProgress* exterior=nullptr){
    SurveyResult result;result.revision=revision;result.spacing_m=spacing;
    cache.reset_if_revision(revision);
    const auto status=[&](const std::string& reason){
        result.status=reason;result.queries=cache.queries();
        result.cache_hits=cache.cache_hits();
        // Incomplete work above a fully traversed, rock-bounded lower
        // layer does not revoke that layer's already measured C(h).
        // The current breached slice is NEVER included: it can contain
        // exterior air and would invent reservoir capacity.
        if(!result.certified() && progress &&
           progress->cert.capacity.size()>=2 &&
           !progress->cert.slices.empty() &&
           progress->layer>=1){
            auto retained=progress->cert;
            if(retained.open_boundary && retained.capacity.size()>1 &&
               !retained.slices.empty()){
                retained.capacity.pop_back();
                retained.slices.pop_back();
            }
            if(retained.capacity.size()>=2 && !retained.slices.empty()){
                retained.state="r14_retained_pending";
                retained.open_boundary=false;
                retained.physical_sill=false;
                retained.spill_edges.clear();
                retained.spill_exits.clear();
                retained.spill_paths.clear();
                retained.spill_frontier.clear();
                retained.top_m=retained.capacity.back().head_m;
                retained.spill_head_m=retained.top_m;
                retained.wet_connected_cells.clear();
                result.domain=std::move(retained);
            }
        }
        return result;
    };
    result.bed=real_bed(witness,revision,sdf,cache);
    if(!result.bed.known)
        return status(result.bed.reason=="BUDGET"?"PENDING_BUDGET":
                      result.bed.reason=="UNKNOWN"?"PENDING_UNKNOWN":
                      "PENDING_CONNECTED_BED");
    const double bottom=result.bed.bottom_m+0.055;
    auto sampler=[&](double x,double y,double z,double& v)->bool{
        auto sampled=cache.at(Vec3{x,y,z},revision,sdf);
        if(!sampled)return false;
        v=*sampled;return true;
    };
    const auto none=[](double,double,double){return false;};
    // Expand the same known connected SDF component only when its
    // previous rectangular frontier is physically unresolved. The 24-cell
    // work horizon is NOT a dam: downstream caves and the next basin may
    // lie 30-48m away, particularly in the human C rev36 valley.
    // Larger windows raise bounded cell limits but never waive UNKNOWN or
    // fabricate an exterior by reaching the selected radius.
    for(int radius:{12,18,24,32,48,64}){
        result.rectangle_radius=radius;
        // Candidate ordinal is relative to THIS rectangle's spill paths.
        // Mixing indices from previous smaller windows could accidentally
        // approve a physically different outlet with the same index and
        // recreate the exact artificial self-recirculation R14 must remove.
        // Historical pending fronts remain in aggregate counters, not in
        // the authoritative proof set of the final rectangle.
        result.candidates.clear();
        std::vector<double> crests;
        const std::size_t cells=radius<=24?8192u:
                                  radius<=32?16384u:32768u;
        sandbox::fluids::DomainCertificate cert;
        if(progress){
            progress->prepare(revision,witness.x,witness.z,bottom,
                              bottom+requested_upper,spacing,radius,
                              cells,bottom+1.5);
            if(!progress->advance(sampler,none,280)){
                // A work-cell cap is a revisable CPU bound, not proof of
                // rock. Promote the same persisted traversal to the next
                // larger bounded budget without clearing its queue.
                if(progress->pending=="PENDING_DOMAIN_BUDGET" &&
                   radius<64){
                    const int enlarged=radius<18?18:radius<24?24:
                                       radius<32?32:radius<48?48:64;
                    const std::size_t enlarged_cells=enlarged<=24?8192u:
                        enlarged<=32?16384u:32768u;
                    progress->expand(enlarged,enlarged_cells);
                }
                result.pending_fronts=progress->frontier.size();
                result.domain.state=progress->pending;
                if(cache.pending_budget())return status("PENDING_BUDGET");
                if(cache.pending_unknown())return status("PENDING_UNKNOWN");
                return status(progress->pending);
            }
            cert=progress->cert;
            crests=progress->candidate_sills;
        }else{
            cert=sandbox::fluids::survey_r14_domain(
                witness.x,witness.z,bottom,bottom+requested_upper,
                spacing,radius,cells,crests,sampler,none,bottom+1.5);
        }
        result.domain=std::move(cert);
        if(cache.pending_budget())return status("PENDING_BUDGET");
        if(result.domain.unknown)return status("PENDING_UNKNOWN");
        if(result.domain.state=="domain_work_budget")
            return status("PENDING_DOMAIN_BUDGET");
        if(result.domain.certified()&&!result.domain.open_boundary)
            return status("CLOSED");
        if(result.domain.physical_sill){
            // The previous horizon algorithm may nominate a rock crest
            // whose path flows straight BACK INTO the same lake. Its
            // exterior must be separately proven before any outlet exists.
            if(exterior){
                // Never reuse evidence from another physical candidate
                // numbering, revision or rectangle. A work horizon is not
                // an outlet; only the final directed path earns proof.
                const int actual_radius=progress?progress->radius:radius;
                exterior->prepare(revision,actual_radius,bottom,
                                  bottom+requested_upper,spacing);
                if(exterior->finished.size()>
                    result.domain.spill_edges.size())
                    exterior->prepare(revision,0,bottom,
                                      bottom+requested_upper,spacing);
                result.candidates=exterior->finished;
            }
            bool any=false;
            double minimum_accepted=std::numeric_limits<double>::infinity();
            const std::size_t first=exterior?
                exterior->next_candidate:std::size_t{0};
            for(std::size_t i=first;i<result.domain.spill_edges.size();++i){
                const double sill=i<crests.size()?crests[i]:
                    result.domain.spill_head_m;
                auto proof=prove_exterior(result.domain,i,revision,sdf,
                                          cache,spacing,sill,
                                          exterior?&exterior->unfinished:nullptr);
                if(proof.pending){
                    // Prior independently measured candidate profiles remain
                    // immutable; retry only the unfinished physical section.
                    return status(cache.pending_budget()? "PENDING_BUDGET":
                                  "PENDING_EXTERNAL");
                }
                result.candidates.push_back(proof);
                if(exterior){
                    exterior->finished.push_back(std::move(proof));
                    exterior->next_candidate=i+1;
                }
            }
            // Lower unresolved candidates cannot be silently skipped.
            for(const auto& proof:result.candidates){
                if(proof.accepted){
                    any=true;
                    minimum_accepted=std::min(minimum_accepted,
                                              proof.sill_m);
                }
            }
            if(cache.pending_budget())return status("PENDING_BUDGET");
            if(any){
                result.domain.spill_head_m=minimum_accepted;
                // The first breached slice contains *outside* air and is
                // never finite owner capacity. Retain only the last truly
                // bounded footprint, then integrate its SDF-known interior
                // vertically to a hydraulic mouth above the true crest.
                // Thus head may exceed the real lip without inventing
                // exterior volume, while C(h) remains monotone.
                if(result.domain.capacity.size()<3 ||
                   result.domain.slices.size()<2)
                    return status("PENDING_BELOW_FIRST_CLOSED_SLICE");
                result.domain.capacity.pop_back();
                result.domain.slices.pop_back();
                const auto retained=result.domain.slices.back().centers_xz;
                double last=result.domain.capacity.back().head_m;
                auto volume=result.domain.capacity.back().litres;
                const double upper=std::max(last+0.25,
                                            result.domain.spill_head_m+0.35);
                for(double h=last+0.20;h<upper+0.21;h+=0.20){
                    if(h>upper+0.0001)h=upper;
                    std::size_t wet=0;
                    sandbox::fluids::DomainFootprint footprint;
                    footprint.head=h;
                    for(const auto& [wx,wz]:retained){
                        auto interior=cache.at(Vec3{wx,h-spacing*0.08,wz},
                                               revision,sdf);
                        if(!interior)
                            return status(cache.pending_budget()?
                                          "PENDING_BUDGET":"PENDING_UNKNOWN");
                        if(*interior<=0.08)continue;
                        ++wet;
                        footprint.centers_xz.emplace_back(wx,wz);
                    }
                    if(wet==0)return status("PENDING_INTERIOR_AT_SPILL");
                    const double d=std::min(0.20,h-last);
                    const auto increment=static_cast<sandbox::fluids::Litres>(
                        std::llround(static_cast<double>(wet)*
                                      spacing*spacing*d*1000.0));
                    if(increment<=0)return status("PENDING_ZERO_SLICE");
                    volume=sandbox::fluids::checked_sum(volume,increment);
                    result.domain.capacity.push_back({h,volume});
                    footprint.connected_volume=volume;
                    result.domain.slices.push_back(std::move(footprint));
                    last=h;
                    if(h>=upper-0.0001)break;
                }
                result.domain.wet_connected_cells.clear();
                result.domain.top_m=result.domain.capacity.back().head_m;
                result.domain.state="r14_spill_bounded";
                return status("SPILL_CERTIFIED");
            }
        }
        // An opening or uncertain horizon at radius r is NOT a solid
        // physical wall. The window expands solely to resolve that front.
        ++result.pending_fronts;
    }
    return status("PENDING_OPEN_FRONTIER");
}

// A 75cm lattice can skip a physically SDF-free ~45cm throat and report a
// fictitious high rock saddle. When the current rock bank is substantially
// above the real bottom and the region is locally bounded, recheck its lower
// horizontal slices at 37.5cm. Until fine geometry becomes known we must
// NOT mint a false high outlet. Large distant basins preserve the bounded
// coarse proof (fine regional expansion is separately deferred).
template<class Sampler>
SurveyResult certify(Vec3 witness,std::uint64_t revision,Sampler&& sdf,
                     RevisionCache& cache,double requested_upper=9.0,
                     double spacing=0.75,
                     IncrementalCertificate* progress=nullptr){
    auto coarse=certify_coarse(witness,revision,sdf,cache,
                               requested_upper,spacing,
                               progress?&progress->coarse:nullptr,
                               progress?&progress->coarse_external:nullptr);
    if(!coarse.certified()){
        if(!coarse.retained_certified() || spacing<=0.40)
            return coarse;
        // A coarse lattice can miss a sub-75cm through-channel. Verify the
        // retained prefix independently on the 37.5cm lattice before it
        // may absorb a single litre. A shorter review top is NOT proof
        // that the complete basin is closed or has a valid spill.
        // Coarse and fine start at the same certified bed +55mm. The
        // previous subtraction of the unadjusted rock level created a
        // fractional 55mm top cell. Every newly completed coarse slice
        // then reset the unfinished fine flood and discarded its queue.
        double verified_upper=std::min(requested_upper,std::max(
            spacing,coarse.domain.top_m-(coarse.bed.bottom_m+0.055)));
        if(progress && progress->fine.configured &&
           progress->fine.revision==revision &&
           !progress->fine.ready &&
           std::abs(progress->fine.spacing-spacing*0.5)<1e-9 &&
           std::abs(progress->fine.bottom-
                    (coarse.bed.bottom_m+0.055))<1e-6){
            // Let the prior fine segment finish; when READY, the same
            // fine grid can extend upward without discarding its layers.
            verified_upper=progress->fine.upper-progress->fine.bottom;
        }
        auto fine=certify_coarse(witness,revision,sdf,cache,
                                 verified_upper,spacing*0.5,
                                 progress?&progress->fine:nullptr,
                                 progress?&progress->fine_external:nullptr);
        if(fine.status=="SPILL_CERTIFIED")return fine;
        if(fine.status=="CLOSED" &&
           fine.domain.capacity.size()>=2 &&
           !fine.domain.slices.empty()){
            fine.status="PENDING_FINE_RETENTION";
            fine.domain.state="r14_retained_pending";
            fine.domain.physical_sill=false;
            fine.domain.spill_head_m=fine.domain.top_m;
        }
        if(fine.retained_certified())return fine;
        coarse.domain.state="PENDING_FINE_VERIFICATION";
        coarse.domain.capacity.clear();
        coarse.domain.slices.clear();
        return coarse;
    }
    if(spacing<=0.40 || coarse.rectangle_radius>24)return coarse;
    const double rise=coarse.domain.spill_head_m-coarse.bed.bottom_m;
    if(coarse.status=="SPILL_CERTIFIED" && rise<0.75)return coarse;
    // Only scan fine layers BELOW the coarse crest. Checking the entire
    // 9m column at twice the XZ resolution needlessly exceeds the bounded
    // regional cell budget in a valid medium-size closed ring. A verified
    // absence of a LOWER through-channel leaves the already-certified
    // coarse C(h), waterline and physical high mouth intact.
    const double review_upper=coarse.status=="SPILL_CERTIFIED"?
        std::min(requested_upper,std::max(0.75,rise-0.16)):
        std::min(requested_upper,3.0);
    auto fine=certify_coarse(witness,revision,sdf,cache,
                             review_upper,spacing*0.5,
                             progress?&progress->fine:nullptr,
                             progress?&progress->fine_external:nullptr);
    if(fine.certified()){
        if(fine.status=="SPILL_CERTIFIED" &&
           (coarse.status=="CLOSED" ||
            fine.domain.spill_head_m<coarse.domain.spill_head_m-0.05))
            return fine; // A real lower SDF saddle outranks the coarse one.
        return coarse; // Verified below lip; preserve full coarse C(h).
    }
    // Unknown, exhausted per-tick work, or an open fine through-channel is
    // NOT a solid wall: keep the parcel owned in RPL motion until the full
    // physical region is certified (or remains flowing in its real channel).
    if(fine.domain.state=="domain_unbounded_at_floor")
        fine.status="PENDING_OPEN_CHANNEL";
    return fine;
}
} // namespace sandbox::rpl::r14
