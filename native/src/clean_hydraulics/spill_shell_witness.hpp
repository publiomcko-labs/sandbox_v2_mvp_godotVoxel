#pragma once
#include "spill_continuous_trace.hpp"
#include "containment.hpp"
namespace sandbox::clean_hydraulics {
// Strong sufficient lower-exclusion witness. A solid side/bottom shell
// forces any route from the FREE interior seed to leave above its ceiling.
// All applicable explicitly declared sinks below H must be outside the shell.
// A missing/mixed shell, incomplete declaration snapshot or interior sink
// never supplies a lower bound. This is not a containment publication.
enum class SpillShellState { Pending, Excluded, Inconclusive, Unknown, Stale };
struct SpillShellResult {
    SpillShellState state=SpillShellState::Pending;
    std::optional<std::int64_t> lower_ticks;
    bool authorized=false;
};
class SpillShellWitness {
    const SpillTraceEpoch epoch_;
    const TickPoint seed_;
    const std::int64_t ceiling_;
    SolidShellProof shell_;
    ScoutDependencies deps_;
    bool checked_=false,verifying_=false;
    SpillShellResult result_;
    SpillShellResult stop(SpillShellState s){return result_={s,{},false};}
public:
    SpillShellWitness(Envelope env,TickPoint seed,std::int64_t ceiling,SpillTraceEpoch epoch,
        std::uint64_t material,const std::vector<ScoutSinkDeclaration>& sinks,bool complete_snapshot):
        epoch_(epoch),seed_(seed),ceiling_(ceiling),shell_(env,epoch.revision,ceiling),deps_(epoch.revision){
        if(!epoch.generation||!epoch.declarations||!epoch.available||!material||!complete_snapshot||
           sinks.size()>256||!shell_.interior_seed(seed)) {stop(SpillShellState::Inconclusive);return;}
        for(const auto& d:sinks){
            if(!d.authorized||d.material!=material)continue;
            try{
                if(!d.id||!d.available||d.revision!=epoch.revision||d.generation!=epoch.generation){
                    stop(SpillShellState::Unknown);return;
                }
                const auto p=global_lo(d.cell);const auto e=edge(d.cell);
                bool overlap=p[1]<ceiling;
                for(int i=0;i<3;++i)
                    if(p[i]+e<=std::int64_t(env.lo[i])*16||p[i]>=(std::int64_t(env.hi[i])+1)*16)overlap=false;
                if(overlap){stop(SpillShellState::Inconclusive);return;}
            }catch(const std::invalid_argument&){stop(SpillShellState::Unknown);return;}
        }
    }
    template<class Provider,class Current>
    SpillShellResult advance(Provider&& provider,Current&& current,std::size_t budget){
        if(result_.state==SpillShellState::Stale||current()!=epoch_)return stop(SpillShellState::Stale);
        if(result_.state!=SpillShellState::Pending||!budget||budget>4096)return result_;
        auto get=[&](const DependencyRoot& root)->FieldCell{
            if(current()!=epoch_)return {};
            auto f=provider(root);
            return current()==epoch_?f:FieldCell{};
        };
        if(verifying_){
            const auto s=deps_.revalidate(get,epoch_.revision,budget);
            if(current()!=epoch_)return stop(SpillShellState::Stale);
            if(s==DependencyState::Ready&&deps_.usable())return result_={SpillShellState::Excluded,ceiling_,false};
            if(s!=DependencyState::Pending)return stop(SpillShellState::Unknown);
            return result_;
        }
        auto recording=deps_.recording(get);
        if(!checked_){
            Root root{};Box box;
            for(int i=0;i<3;++i){
                const auto r=floor_root(seed_[i]);
                if(r<INT32_MIN||r>INT32_MAX)return stop(SpillShellState::Inconclusive);
                root[i]=static_cast<int32_t>(r);
                box.lo[i]=static_cast<int>(seed_[i]-r*16);
                box.hi[i]=box.lo[i]+1;
            }
            const auto g=classify(recording(root),box,epoch_.revision).state;
            if(current()!=epoch_)return stop(SpillShellState::Stale);
            if(g!=Geometry::Free)return stop(g==Geometry::Unknown?SpillShellState::Unknown:SpillShellState::Inconclusive);
            checked_=true;return result_;
        }
        const auto s=shell_.advance(recording,epoch_.revision,budget);
        if(current()!=epoch_)return stop(SpillShellState::Stale);
        if(s==ContainmentState::Contained){
            if(!deps_.seal())return stop(SpillShellState::Unknown);
            verifying_=true;
        }else if(s!=ContainmentState::Pending)return stop(SpillShellState::Inconclusive);
        return result_;
    }
};
// Reduce mathematical connectivity evidence at completed fixed levels.
// Do not label these values as a hydraulic spill interval. Bounds have
// different evidence types and are retained only within the exact epoch.
struct SpillConnectivityBounds {
    std::optional<std::int64_t> lower_ticks,upper_ticks;
    std::uint64_t destination=0;
    bool authorized=false;
    bool consistent=true;
};
class SpillConnectivityReducer {
    SpillTraceEpoch epoch_;
    SpillConnectivityBounds bounds_;
public:
    explicit SpillConnectivityReducer(SpillTraceEpoch epoch):epoch_(epoch){}
    SpillConnectivityBounds observe(const SpillTraceEpoch& now,const SpillTraceResult& upper,const SpillShellResult& lower){
        if(now!=epoch_||!now.available||upper.state==SpillTraceState::Stale||lower.state==SpillShellState::Stale||
           upper.authorized||upper.certified||lower.authorized||
           (upper.connectivity_upper_ticks&&(upper.state!=SpillTraceState::SinkCandidate||!upper.sink))||
           (lower.lower_ticks&&lower.state!=SpillShellState::Excluded)){
            bounds_={};bounds_.consistent=false;return bounds_;
        }
        if(!bounds_.consistent)return bounds_;
        if(upper.connectivity_upper_ticks&&(!bounds_.upper_ticks||*upper.connectivity_upper_ticks<*bounds_.upper_ticks)){
            bounds_.upper_ticks=upper.connectivity_upper_ticks;bounds_.destination=upper.sink;
        }
        if(lower.lower_ticks&&(!bounds_.lower_ticks||*lower.lower_ticks>*bounds_.lower_ticks))
            bounds_.lower_ticks=lower.lower_ticks;
        if(bounds_.lower_ticks&&bounds_.upper_ticks&&*bounds_.lower_ticks>*bounds_.upper_ticks){
            bounds_={};bounds_.consistent=false;
        }
        return bounds_;
    }
};
}
