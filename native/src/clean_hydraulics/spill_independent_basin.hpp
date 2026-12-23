#pragma once
#include "spill_continuous_trace.hpp"
#include <chrono>
#include <map>
#include <optional>

namespace sandbox::clean_hydraulics {

// Independent, bounded, read-only natural-basin witness. A second probe
// cannot inherit the admitted component's claimed ownership. The positive
// result proves only a locally enclosed FREE basin and retained capacity.
// It never proves a global source owner, a drain or complete route coverage.
enum class SpillBasinState { Pending, LocalStorage, Inconclusive, Unknown, Stale };
class SpillIndependentBasin {
    const SpillTraceEpoch epoch_;
    const TickPoint seed_;
    const Envelope envelope_;
    const std::int64_t level_;
    // Own the immutable bytes until the existing positive probe takes over.
    // A shell rejection never allocates the volumetric discovery.
    std::vector<std::uint8_t> preflight_bytes_;
    Sdf16Capture preflight_capture_;
    SolidShellProof preflight_;
    bool shell_rejected_=false;
    std::optional<IncrementalProbe> probe_;
    std::optional<IncrementalProbe::Export> exported_;
    std::map<DependencyRoot,FieldCell>::const_iterator read_{};
    bool verifying_=false;
    SpillBasinState state_=SpillBasinState::Pending;
    std::int64_t capacity_ml_=0;

    bool live(const SpillTraceEpoch& now)const {
        return now==epoch_&&epoch_.available&&epoch_.generation!=0;
    }
public:
    SpillIndependentBasin(const Sdf16Capture& capture,TickPoint seed,
        Envelope envelope,std::int64_t level,SpillTraceEpoch epoch):
        epoch_(epoch),seed_(seed),envelope_(envelope),level_(level),
        preflight_bytes_(capture.bytes.begin(),capture.bytes.end()),
        preflight_capture_(capture),preflight_(envelope,epoch.revision,level) {
        preflight_capture_.bytes=preflight_bytes_;
        if(!live(epoch)||capture.revision!=epoch.revision||!capture.available)
            state_=SpillBasinState::Inconclusive;
        else if(!preflight_.interior_seed(seed)){
            shell_rejected_=true;
            state_=SpillBasinState::Inconclusive;
        }
    }
    SpillBasinState state()const{return state_;}
    bool shell_rejected()const{return shell_rejected_;}
    const char* phase()const{
        if(state_!=SpillBasinState::Pending)return "TERMINAL";
        if(!probe_)return "SHELL_PREFLIGHT";
        if(!exported_)return "DISCOVERY";
        return verifying_?"LIVE_VERIFY":"EXPORT";
    }
    std::int64_t capacity_ml()const {
        return state_==SpillBasinState::LocalStorage?capacity_ml_:0;
    }
    const TickPoint& seed()const{return seed_;}
    const Envelope& envelope()const{return envelope_;}
    bool retained(const SpillTraceEpoch& now)const {
        return state_==SpillBasinState::LocalStorage&&live(now)&&probe_&&probe_->export_ready();
    }
    // Borrow only until the exact retained assessment is retired.
    const std::vector<CellKey>* preview_cells(const SpillTraceEpoch& now)const{
        return retained(now)&&exported_?&exported_->cells:nullptr;
    }
    std::int64_t preview_ceiling()const{return level_;}
    // A positive point belongs to the independently discovered local FREE
    // component enclosed by this witness. Absence is never an exclusion.
    bool local_member(const TickPoint& p,const SpillTraceEpoch& now)const {
        if(!retained(now)||!exported_)return false;
        for(const auto& cell:exported_->cells){
            const auto lo=global_lo(cell);const auto size=edge(cell);
            bool inside=true;
            for(int i=0;i<3;++i)
                if(p[i]<lo[i]||p[i]>=lo[i]+size)inside=false;
            if(inside)return true;
        }
        return false;
    }
    template<class Provider,class Current>
    SpillBasinState advance(Provider&& provider,Current&& current,
                            std::size_t budget,std::size_t max_live_reads=4096){
        if(!live(current()))return state_=SpillBasinState::Stale;
        if(state_!=SpillBasinState::Pending||!budget||budget>4096||!max_live_reads||max_live_reads>4096)return state_;
        if(!probe_){
            // The positive contract already requires this exact side/bottom
            // shell. An open or mixed shell can only yield INCONCLUSIVE,
            // so do not flood the volume merely to discover that fact later.
            // This preflight uses the identical SolidShellProof, on owned
            // immutable bytes. A passing shell is NOT positive evidence:
            // the existing full probe, shell, export and live byte checks
            // still run without any relaxation.
            using Clock=std::chrono::steady_clock;
            const auto started=Clock::now();
            bool unknown=false;
            auto read=[&](const Root& root){
                const auto field=preflight_capture_.read(root,epoch_.revision);
                if(!field.available||field.revision!=epoch_.revision)unknown=true;
                return field;
            };
            for(std::size_t n=0;n<budget&&
                std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-started).count()<1000;++n){
                const auto shell=preflight_.advance(read,epoch_.revision,1);
                if(shell==ContainmentState::Pending)continue;
                if(!live(current())||shell==ContainmentState::Stale)return state_=SpillBasinState::Stale;
                if(unknown)return state_=SpillBasinState::Unknown;
                if(shell==ContainmentState::Unproven){
                    shell_rejected_=true;
                    return state_=SpillBasinState::Inconclusive;
                }
                probe_.emplace(preflight_capture_,seed_,envelope_,level_,true);
                // The positive IncrementalProbe owns and exports its own
                // exact copy. No second retained capture is needed.
                preflight_capture_.bytes={};
                std::vector<std::uint8_t>().swap(preflight_bytes_);
                return state_;
            }
            if(!live(current()))return state_=SpillBasinState::Stale;
            return state_;
        }
        if(!exported_){
            const auto step=probe_->advance(epoch_.revision,true,budget,1000);
            if(!live(current()))return state_=SpillBasinState::Stale;
            if(step.result.state==DemandState::Pending)return state_;
            if(step.result.state!=DemandState::LevelReached||
               !step.result.solid_shell_proven||step.result.boundary_at_level||
               step.result.capacity_ml<=0||!step.result.leaves)
                return state_=step.result.state==DemandState::Unknown?
                    SpillBasinState::Unknown:SpillBasinState::Inconclusive;
            capacity_ml_=step.result.capacity_ml;
            exported_.emplace(*probe_);
            return state_;
        }
        if(!verifying_){
            const auto s=exported_->advance(epoch_.revision,budget);
            if(!live(current()))return state_=SpillBasinState::Stale;
            if(s==DependencyState::Pending)return state_;
            if(s!=DependencyState::Ready||exported_->reads.empty()||
               exported_->cells.empty())return state_=SpillBasinState::Unknown;
            read_=exported_->reads.cbegin();verifying_=true;
            // Do not spend a second budget in the export-to-live transition.
            return state_;
        }
        // Snapshot discovery/export is cheap and bounded; live GEO reads may
        // dispatch engine work. The runtime uses one live read per slice.
        auto live_budget=std::min(budget,max_live_reads);
        while(live_budget--&&read_!=exported_->reads.cend()){
            const auto actual=provider(read_->first);
            if(!live(current()))return state_=SpillBasinState::Stale;
            const auto& expected=read_->second;
            if(!expected.available||!actual.available||
               expected.revision!=actual.revision||
               expected.corners!=actual.corners)
                return state_=SpillBasinState::Unknown;
            ++read_;
        }
        if(read_==exported_->reads.cend()){
            bool seed_found=false;
            for(const auto& cell:exported_->cells){
                const auto lo=global_lo(cell);const auto size=edge(cell);
                bool inside=true;
                for(int i=0;i<3;++i)
                    if(seed_[i]<lo[i]||seed_[i]>=lo[i]+size)inside=false;
                if(inside){seed_found=true;break;}
            }
            state_=seed_found?SpillBasinState::LocalStorage:SpillBasinState::Unknown;
        }
        return state_;
    }
};

// The independent local basin is linked to the source ONLY where both
// positive connectivity witnesses agree. Other geometrically connected
// regions remain unclassified; this is not an entire-reservoir owner ID.
inline bool spill_local_source_member(const SpillLevel& source,
    const SpillIndependentBasin& basin,const TickPoint& source_seed,
    const TickPoint& point,const SpillTraceEpoch& now){
    return source.matches(now.revision,now.generation)&&
        basin.local_member(source_seed,now)&&
        basin.local_member(point,now)&&
        source.contains_source(source_seed)&&source.contains_source(point);
}

enum class SpillNaturalOrder { PossibleIntermediateStorage, Unknown };
struct SpillNaturalOrderResult {
    SpillNaturalOrder state=SpillNaturalOrder::Unknown;
    std::size_t segment=0;
    std::int64_t capacity_ml=0;
    bool authorized=false;
};

// Positive, chronological exclusion of a later sink: a certified local
// basin with a possibly intersecting earlier swept segment must block it.
// Closed AABB overlap deliberately permits false positives, never clearance.
// An absent witness CANNOT prove absence of intermediate natural storage.
inline SpillNaturalOrderResult spill_natural_before_destination(
    const std::vector<SpillPosition>& route,
    const std::vector<const SpillIndependentBasin*>& basins,
    const SpillIndependentBasin* origin,const SpillTraceEpoch& now){
    if(route.size()<2||route.size()>4096)return {};
    for(std::size_t n=1;n<route.size();++n){
        for(const auto* basin:basins){
            if(!basin||basin==origin||!basin->retained(now))continue;
            const auto& e=basin->envelope();
            bool overlap=true;
            for(int i=0;i<3;++i){
                const double lo=std::min(route[n-1][i],route[n][i])*16-0.0001;
                const double hi=std::max(route[n-1][i],route[n][i])*16+0.0001;
                if(!std::isfinite(lo)||!std::isfinite(hi)||
                   hi<double(e.lo[i])*16||
                   lo>double(std::int64_t(e.hi[i])+1)*16){
                    overlap=false;break;
                }
            }
            if(overlap)return {SpillNaturalOrder::PossibleIntermediateStorage,
                               n-1,basin->capacity_ml(),false};
        }
    }
    return {};
}
}
