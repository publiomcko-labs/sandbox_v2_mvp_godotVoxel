#pragma once
#include "spill_level.hpp"
#include "scout_path.hpp"
#include "scout_sink.hpp"
#include "scout_arbitration.hpp"
#include "scout_dependencies.hpp"

namespace sandbox::clean_hydraulics {
// Native observation of a piecewise-linear proposal in terrain-local metres.
// A Godot trace is NOT this proof: the runtime must independently establish
// the actual swept path (including contact) before submitting its segments.
// No source identity, containment, drain authority or spill elevation inferred.
using SpillPosition=std::array<double,3>;
struct SpillTraceEpoch {
    std::uint64_t revision=0,generation=0,declarations=0;
    bool available=false;
    bool operator==(const SpillTraceEpoch&)const=default;
};
enum class SpillTraceState {
    Pending, Clear, SinkCandidate, RestCandidate, PossibleStorage,
    ComponentOverlap, Unknown, Inconclusive, Stale
};
struct SpillTraceResult {
    SpillTraceState state=SpillTraceState::Pending;
    std::uint64_t sink=0;
    std::size_t clear_segments=0;
    bool authorized=false, certified=false;
};
class SpillContinuousTrace {
    const SpillLevel& level_;
    DomainPublication& dom_;
    const std::uint64_t version_, material_;
    const SpillTraceEpoch epoch_;
    const std::vector<ScoutSinkDeclaration> sinks_;
    const std::vector<SpillPosition> points_;
    const bool rest_;
    ScoutDependencies deps_;
    std::optional<ScoutEnvelopeProof> proof_;
    std::optional<ScoutArbitration> arbitration_;
    bool verifying_=false;
    std::size_t cursor_=0;
    SpillTraceState unresolved_=SpillTraceState::Inconclusive;
    SpillTraceResult result_,candidate_;
    static constexpr double pad_=0.0001; // ticks, including bounded double interpolation error
    static ScoutEnvelopeProof envelope(const SpillPosition& a,const SpillPosition& b,std::uint64_t rev){
        constexpr double low=-34359738367.0,high=34359738367.0;
        TickPoint lo{},hi{};
        for(std::size_t i=0;i<3;++i){
            const double l=16*std::min(a[i],b[i])-pad_,h=16*std::max(a[i],b[i])+pad_;
            if(!std::isfinite(a[i])||!std::isfinite(b[i])||l<low||h>high)
                throw std::invalid_argument("spill continuous coordinates");
            lo[i]=static_cast<std::int64_t>(std::floor(l));
            hi[i]=static_cast<std::int64_t>(std::ceil(h));
        }
        return ScoutEnvelopeProof(lo,hi,rev);
    }
    SpillPosition at(double t)const{
        SpillPosition p{};
        for(std::size_t i=0;i<3;++i)p[i]=std::lerp(points_[cursor_][i],points_[cursor_+1][i],t);
        return p;
    }
    bool valid(const SpillTraceEpoch& now){
        return now==epoch_&&epoch_.available&&level_.matches(now.revision,now.generation)&&
            dom_.observe(now.revision)&&dom_.version()==version_&&!dom_.publication_pending();
    }
    // All earlier intervals must be clear. AABB overlap is never a hit.
    // Subdivision permits an earlier unique sink even if later storage or
    // other declarations occupy the same original segment.
    ScoutEncounterResult probe(double lo,double hi){
        const auto a=at(lo),b=at(hi);
        SpillPosition lower{},upper{};
        for(std::size_t i=0;i<3;++i){
            lower[i]=std::min(a[i],b[i])-pad_/16;
            upper[i]=std::max(a[i],b[i])+pad_/16;
        }
        unresolved_=SpillTraceState::Inconclusive;
        if(level_.may_cross_admitted(lower,upper)){
            unresolved_=SpillTraceState::ComponentOverlap;return {ScoutEncounter::Ambiguous,0};
        }
        if(dom_.may_intersect_other(lower,upper,0)){
            unresolved_=SpillTraceState::PossibleStorage;return {ScoutEncounter::Ambiguous,0};
        }
        std::uint64_t possible=0;
        bool multiple=false,unknown=false;
        for(const auto& d:sinks_){
            if(!d.authorized||d.material!=material_)continue;
            const auto p=global_lo(d.cell);const auto e=edge(d.cell);
            bool overlap=true;
            for(std::size_t i=0;i<3;++i)
                if(upper[i]*16<double(p[i])||lower[i]*16>=double(p[i]+e))overlap=false;
            if(!overlap)continue;
            if(!d.available||d.revision!=epoch_.revision||d.generation!=epoch_.generation){unknown=true;continue;}
            if(possible&&possible!=d.id)multiple=true;
            possible=d.id;
        }
        if(unknown){unresolved_=SpillTraceState::Unknown;return {ScoutEncounter::Ambiguous,0};}
        if(multiple)return {ScoutEncounter::Ambiguous,0};
        if(!possible)return {};
        for(double t:{lo,(lo+hi)*0.5,hi}){
            ScoutMotion motion{};motion.position=at(t);
            const auto hit=scout_sink(motion,material_,epoch_.revision,epoch_.generation,sinks_);
            if(hit.state==ScoutSinkState::Candidate&&hit.id==possible)return {ScoutEncounter::Sink,possible};
            if(hit.state!=ScoutSinkState::None){unresolved_=SpillTraceState::Unknown;return {ScoutEncounter::Ambiguous,0};}
        }
        return {ScoutEncounter::Ambiguous,0};
    }
    SpillTraceResult stop(SpillTraceState s){return result_={s,0,cursor_,false,false};}
    SpillTraceResult seal(SpillTraceState s,std::uint64_t sink=0){
        if(!deps_.seal())return stop(SpillTraceState::Unknown);
        candidate_={s,sink,cursor_,false,false};verifying_=true;
        return result_;
    }
public:
    // Snapshot serial must change whenever the external declaration set
    // changes. Provider is the caller's retained GEO7 reader; current()
    // supplies live identity before/after each cooperative operation.
    SpillContinuousTrace(const SpillLevel& level,DomainPublication& dom,const BoundaryTile& tile,
        SpillTraceEpoch epoch,std::uint64_t material,std::vector<ScoutSinkDeclaration> sinks,
        std::vector<SpillPosition> points,bool rest=false):
        level_(level),dom_(dom),version_(dom.version()),material_(material),epoch_(epoch),
        sinks_(std::move(sinks)),points_(std::move(points)),rest_(rest),deps_(epoch.revision){
        if(!version_||!material_||!epoch_.generation||!epoch_.declarations||!valid(epoch_)||
           points_.size()<2||points_.size()>4096||sinks_.size()>256)
            throw std::invalid_argument("spill continuous trace identity");
        const auto* tiles=level_.boundary()->result();
        if(tile.kind!=BoundaryKind::FreeExterior||tile.inside[1]+1>level_.ceiling()||
            std::find(tiles->begin(),tiles->end(),tile)==tiles->end())
            throw std::invalid_argument("spill continuous trace mouth");
        auto outside=tile.inside;outside[tile.axis]+=tile.direction;
        for(std::size_t i=0;i<3;++i)
            if(points_[0][i]!=(double(outside[i])+0.5)/16)
                throw std::invalid_argument("spill continuous trace origin");
        for(std::size_t i=1;i<points_.size();++i)
            (void)envelope(points_[i-1],points_[i],epoch_.revision);
        for(const auto& d:sinks_)if(d.authorized&&d.material==material_){
            if(!d.id)throw std::invalid_argument("spill sink identity");
            (void)global_lo(d.cell);
        }
    }
    template<class Provider,class Current>
    SpillTraceResult advance(Provider&& provider,Current&& current,std::size_t budget){
        if(result_.state==SpillTraceState::Stale||!valid(current()))return stop(SpillTraceState::Stale);
        if(result_.state!=SpillTraceState::Pending||!budget||budget>4096)return result_;
        auto get=[&](const DependencyRoot& root)->FieldCell{
            if(!valid(current()))return {};
            const auto f=provider(root);
            return valid(current())?f:FieldCell{};
        };
        if(verifying_){
            const auto state=deps_.revalidate(get,epoch_.revision,budget);
            if(!valid(current()))return stop(SpillTraceState::Stale);
            if(state==DependencyState::Ready&&deps_.usable())return result_=candidate_;
            if(state!=DependencyState::Pending)return stop(SpillTraceState::Unknown);
            return result_;
        }
        if(!arbitration_){
            if(!proof_)proof_.emplace(envelope(points_[cursor_],points_[cursor_+1],epoch_.revision));
            auto recording=deps_.recording(get);
            const auto s=proof_->advance(recording,epoch_.revision,budget);
            if(!valid(current()))return stop(SpillTraceState::Stale);
            if(s==PathState::Pending)return result_;
            if(s!=PathState::Free)return stop(s==PathState::Unknown?SpillTraceState::Unknown:SpillTraceState::Inconclusive);
            proof_.reset();arbitration_.emplace(1.0,epoch_.revision,epoch_.generation);return result_;
        }
        const auto state=arbitration_->advance([&](double lo,double hi){return probe(lo,hi);},
            epoch_.revision,epoch_.generation,budget);
        if(!valid(current()))return stop(SpillTraceState::Stale);
        if(state==ScoutArbitrationState::Pending)return result_;
        if(state==ScoutArbitrationState::Candidate){
            const auto encounter=arbitration_->result();
            if(encounter.kind==ScoutEncounter::Sink)return seal(SpillTraceState::SinkCandidate,encounter.id);
            return stop(SpillTraceState::Inconclusive);
        }
        if(state!=ScoutArbitrationState::Clear)return stop(unresolved_);
        arbitration_.reset();++cursor_;
        if(cursor_+1==points_.size())return seal(rest_?SpillTraceState::RestCandidate:SpillTraceState::Clear);
        return result_;
    }
};
}
