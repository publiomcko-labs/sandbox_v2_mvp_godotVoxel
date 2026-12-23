#pragma once
#include "spill_level.hpp"
#include "scout_path.hpp"
#include "scout_sink.hpp"
#include "scout_arbitration.hpp"
#include "scout_dependencies.hpp"
#include <memory>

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
// Derive a separate continuous geometric route through the retained
// predecessor chain. The seed leaf is a positive origin witness, not an
// ownership claim or an exclusion mask over the expanded component.
class SpillComponentPath {
    std::vector<SpillPosition> points_;
    std::vector<CellKey> segment_cells_;
    CellKey anchor_;
    std::uint64_t revision_;
    std::int64_t ceiling_;
    static SpillPosition center(const CellKey& cell){
        const auto p=global_lo(cell);const auto e=edge(cell);
        SpillPosition out{};
        for(int i=0;i<3;++i)out[i]=(double(p[i])+double(e)*0.5)/16;
        return out;
    }
public:
    SpillComponentPath(const SpillLevel& level,const DemandDiscovery& discovery,const TickPoint& target,std::uint64_t revision,std::uint64_t generation):
        revision_(revision),ceiling_(0){
        if(!level.authenticates(discovery,revision,generation))throw std::invalid_argument("spill component source");
        const auto chain=discovery.observed_chain(target,revision,2048);
        const auto ceiling=discovery.observed_ceiling(revision);
        if(chain.empty()||!ceiling)throw std::invalid_argument("spill component path");
        anchor_=chain.front();ceiling_=*ceiling;
        points_.reserve(chain.size()*2);
        points_.push_back(center(anchor_));
        for(std::size_t n=1;n<chain.size();++n){
            const auto a=global_lo(chain[n-1]),b=global_lo(chain[n]);
            const auto ae=edge(chain[n-1]),be=edge(chain[n]);
            SpillPosition face{};int touches=0;
            for(int i=0;i<3;++i){
                const auto lo=std::max(a[i],b[i]),hi=std::min(a[i]+ae,b[i]+be);
                if(lo>hi)throw std::invalid_argument("spill component discontinuity");
                if(lo==hi)++touches;
                face[i]=(double(lo)+double(hi-lo)*0.5)/16;
            }
            if(touches!=1||b[1]+be>ceiling_)throw std::invalid_argument("spill component face");
            points_.push_back(face);segment_cells_.push_back(chain[n-1]);
            points_.push_back(center(chain[n]));segment_cells_.push_back(chain[n]);
        }
        SpillPosition end{};
        for(int i=0;i<3;++i)end[i]=(double(target[i])+0.5)/16;
        if(points_.back()!=end){points_.push_back(end);segment_cells_.push_back(chain.back());}
        if(points_.size()>4096||global_lo(anchor_)[1]+edge(anchor_)>ceiling_)
            throw std::invalid_argument("spill component limit");
    }
    void append_exterior(const SpillLevel& level,const BoundaryTile& tile,const std::vector<SpillPosition>& trace){
        const auto* tiles=level.boundary()?level.boundary()->result():nullptr;
        if(!tiles||tile.kind!=BoundaryKind::FreeExterior||tile.inside[1]+1>level.ceiling()||
           std::find(tiles->begin(),tiles->end(),tile)==tiles->end()||trace.size()<2)
            throw std::invalid_argument("spill linked tile");
        auto outside=tile.inside;outside[tile.axis]+=tile.direction;
        for(int i=0;i<3;++i)
            if(trace.front()[i]!=(double(outside[i])+0.5)/16||
               points_.back()[i]!=(double(tile.inside[i])+0.5)/16)
                throw std::invalid_argument("spill linked origin");
        if(points_.size()+trace.size()>4096)throw std::invalid_argument("spill linked limit");
        points_.insert(points_.end(),trace.begin(),trace.end());
    }
    const std::vector<SpillPosition>& points()const{return points_;}
    const std::vector<CellKey>& segment_cells()const{return segment_cells_;}
    const CellKey& anchor()const{return anchor_;}
    std::uint64_t revision()const{return revision_;}
    std::int64_t ceiling()const{return ceiling_;}
};
struct SpillTraceResult {
    SpillTraceState state=SpillTraceState::Pending;
    std::uint64_t sink=0;
    std::size_t clear_segments=0;
    bool authorized=false, certified=false;
    // This bound is only source-seed connectivity to an explicit declaration:
    // not minimum spill elevation or proof of natural-storage exclusion.
    std::optional<std::int64_t> connectivity_upper_ticks;
};
class SpillContinuousTrace {
    const SpillLevel& level_;
    DomainPublication& dom_;
    const std::uint64_t version_, material_;
    const SpillTraceEpoch epoch_;
    const std::vector<ScoutSinkDeclaration> sinks_;
    const std::vector<SpillPosition> points_;
    const std::vector<CellKey> component_cells_;
    const bool rest_;
    const std::optional<CellKey> anchor_;
    const std::size_t exterior_begin_;
    const double clearance_;
    std::int64_t route_upper_=0;
    // Optional retained natural-storage broad phase; positive overlap blocks
    // later destinations, absence is not a certificate of exclusion.
    std::vector<Envelope> natural_storage_;
    ScoutDependencies deps_;
    std::optional<ScoutEnvelopeProof> proof_;
    std::optional<ScoutArbitration> arbitration_;
    bool verifying_=false;
    std::size_t cursor_=0;
    SpillTraceState unresolved_=SpillTraceState::Inconclusive;
    SpillTraceResult result_,candidate_;
    static constexpr double pad_=0.0001; // ticks, including bounded double interpolation error
    static ScoutEnvelopeProof envelope(const SpillPosition& a,const SpillPosition& b,std::uint64_t rev,double clearance=0){
        constexpr double low=-34359738367.0,high=34359738367.0;
        TickPoint lo{},hi{};
        for(std::size_t i=0;i<3;++i){
            const double l=16*(std::min(a[i],b[i])-clearance)-pad_,h=16*(std::max(a[i],b[i])+clearance)+pad_;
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
            const double radius=cursor_>=exterior_begin_?clearance_:0;
            lower[i]=std::min(a[i],b[i])-pad_/16-radius;
            upper[i]=std::max(a[i],b[i])+pad_/16+radius;
        }
        unresolved_=SpillTraceState::Inconclusive;
        if((!anchor_||cursor_>=exterior_begin_)&&level_.may_cross_admitted(lower,upper)){
            unresolved_=SpillTraceState::ComponentOverlap;return {ScoutEncounter::Ambiguous,0};
        }
        for(const auto& e:natural_storage_){
            bool overlap=true;
            for(std::size_t i=0;i<3;++i)
                if(upper[i]<double(e.lo[i])||lower[i]>double(std::int64_t(e.hi[i])+1))overlap=false;
            if(overlap){unresolved_=SpillTraceState::PossibleStorage;return {ScoutEncounter::Ambiguous,0};}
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
            if(anchor_){
                const auto src=global_lo(*anchor_);const auto size=edge(*anchor_);
                bool at_source=true;
                for(int i=0;i<3;++i)if(p[i]+e<=src[i]||p[i]>=src[i]+size)at_source=false;
                if(at_source){unknown=true;continue;}
            }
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
    SpillTraceResult stop(SpillTraceState s){return result_={s,0,cursor_,false,false,{}};}
    SpillTraceResult seal(SpillTraceState s,std::uint64_t sink=0){
        if(!deps_.seal())return stop(SpillTraceState::Unknown);
        candidate_={s,sink,cursor_,false,false,{}};
        if(anchor_&&s==SpillTraceState::SinkCandidate)candidate_.connectivity_upper_ticks=route_upper_;
        verifying_=true;
        return result_;
    }
    void validate_inputs(){
        if(!version_||!material_||!epoch_.generation||!epoch_.declarations||!valid(epoch_)||
           points_.size()<2||points_.size()>4096||sinks_.size()>256||!std::isfinite(clearance_)||clearance_<0||clearance_>1)
            throw std::invalid_argument("spill continuous trace identity");
        for(std::size_t i=1;i<points_.size();++i)
            (void)envelope(points_[i-1],points_[i],epoch_.revision,i-1>=exterior_begin_?clearance_:0);
        for(const auto& d:sinks_)if(d.authorized&&d.material==material_){
            if(!d.id)throw std::invalid_argument("spill sink identity");
            (void)global_lo(d.cell);
        }
    }
public:
    // Snapshot serial must change whenever the external declaration set
    // changes. Provider is the caller's retained GEO7 reader; current()
    // supplies live identity before/after each cooperative operation.
    SpillContinuousTrace(const SpillLevel& level,DomainPublication& dom,const BoundaryTile& tile,
        SpillTraceEpoch epoch,std::uint64_t material,std::vector<ScoutSinkDeclaration> sinks,
        std::vector<SpillPosition> points,bool rest=false,double clearance=0):
        level_(level),dom_(dom),version_(dom.version()),material_(material),epoch_(epoch),
        sinks_(std::move(sinks)),points_(std::move(points)),rest_(rest),anchor_(),exterior_begin_(0),clearance_(clearance),route_upper_(level.ceiling()),deps_(epoch.revision){
        validate_inputs();
        const auto* tiles=level_.boundary()->result();
        if(tile.kind!=BoundaryKind::FreeExterior||tile.inside[1]+1>level_.ceiling()||
            std::find(tiles->begin(),tiles->end(),tile)==tiles->end())
            throw std::invalid_argument("spill continuous trace mouth");
        auto outside=tile.inside;outside[tile.axis]+=tile.direction;
        for(std::size_t i=0;i<3;++i)
            if(points_[0][i]!=(double(outside[i])+0.5)/16)
                throw std::invalid_argument("spill continuous trace origin");

    }
    SpillContinuousTrace(const SpillLevel& level,DomainPublication& dom,const DemandDiscovery& discovery,
        const TickPoint& target,SpillTraceEpoch epoch,std::uint64_t material,std::vector<ScoutSinkDeclaration> sinks):
        SpillContinuousTrace(level,dom,SpillComponentPath(level,discovery,target,epoch.revision,epoch.generation),epoch,material,std::move(sinks),4096,0){}
    // The seed→mouth path is a separately derived geometric witness; the
    // submitted exterior line is independently proven, not rounded or
    // asserted to be the actual Godot collision sweep.
    static std::unique_ptr<SpillContinuousTrace> linked(const SpillLevel& level,DomainPublication& dom,
        const DemandDiscovery& discovery,const BoundaryTile& tile,SpillTraceEpoch epoch,
        std::uint64_t material,std::vector<ScoutSinkDeclaration> sinks,const std::vector<SpillPosition>& trace,double clearance=0){
        SpillComponentPath path(level,discovery,tile.inside,epoch.revision,epoch.generation);
        const auto exterior=path.points().size(); // first exterior endpoint index
        path.append_exterior(level,tile,trace);
        return std::unique_ptr<SpillContinuousTrace>(new SpillContinuousTrace(level,dom,path,epoch,material,std::move(sinks),exterior,clearance));
    }
private:
    SpillContinuousTrace(const SpillLevel& level,DomainPublication& dom,const SpillComponentPath& route,
        SpillTraceEpoch epoch,std::uint64_t material,std::vector<ScoutSinkDeclaration> sinks,std::size_t exterior_begin,double clearance):
        level_(level),dom_(dom),version_(dom.version()),material_(material),epoch_(epoch),
        sinks_(std::move(sinks)),points_(route.points()),component_cells_(route.segment_cells()),rest_(false),anchor_(route.anchor()),exterior_begin_(exterior_begin),clearance_(clearance),route_upper_(level.ceiling()),deps_(epoch.revision){
        validate_inputs();
        if(route.revision()!=epoch_.revision||route.ceiling()!=level_.ceiling())
            throw std::invalid_argument("spill component epoch");
    }
public:
    // Only the retained assessment owner may nominate possible storage
    // envelopes before advancement. A positive independent basin or an
    // inconclusive contact nomination may both block a route; the envelope
    // itself never proves ownership, storage, or complete exclusion.
    bool nominate_natural_storage(const Envelope& e,const SpillTraceEpoch& now){
        if(now!=epoch_||!valid(now)||cursor_||proof_||arbitration_||verifying_||
           result_.state!=SpillTraceState::Pending||natural_storage_.size()>=16)return false;
        for(std::size_t i=0;i<3;++i)
            if(e.lo[i]>e.hi[i]||std::int64_t(e.hi[i])-e.lo[i]>30)return false;
        natural_storage_.push_back(e);return true;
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
            auto recording=deps_.recording(get);
            PathState s=PathState::Pending;
            if(cursor_<component_cells_.size()){
                // Centre/shared-face segments lie entirely inside one exact
                // closed dyadic FREE leaf. Re-prove the whole leaf with the
                // live GEO read and the retained source's exact field. The
                // independent exterior sphere-envelope proof is unchanged.
                const auto& cell=component_cells_[cursor_];
                const auto expected=level_.retained_field(cell.root);
                const auto actual=recording(cell.root);
                if(!expected.available||!actual.available||actual.revision!=expected.revision||actual.corners!=expected.corners)
                    s=PathState::Unknown;
                else {
                    const auto g=classify(actual,box_of(cell),epoch_.revision).state;
                    s=g==Geometry::Free?PathState::Free:g==Geometry::Unknown?PathState::Unknown:PathState::Inconclusive;
                }
            }else{
                if(!proof_)proof_.emplace(envelope(points_[cursor_],points_[cursor_+1],epoch_.revision,cursor_>=exterior_begin_?clearance_:0));
                s=proof_->advance(recording,epoch_.revision,budget);
            }
            if(!valid(current()))return stop(SpillTraceState::Stale);
            if(s==PathState::Pending)return result_;
            if(s!=PathState::Free)return stop(s==PathState::Unknown?SpillTraceState::Unknown:SpillTraceState::Inconclusive);
            // The completed source ceiling remains part of every bound.
            // Whole-segment maximum is conservative even if the observed sink
            // is encountered before the final endpoint.
            route_upper_=std::max(route_upper_,static_cast<std::int64_t>(std::ceil(16*std::max(points_[cursor_][1],points_[cursor_+1][1]))));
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
