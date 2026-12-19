#pragma once
#include "mouth.hpp"
#include "path.hpp"
#include <optional>
namespace sandbox::clean_hydraulics {
// Snapshot proof of a face-connected extension. Old leaves remain unchanged.
// Each added leaf must attach to an earlier certified leaf; no sink semantics.
class DomainExtension {
    std::vector<CellKey> cells_, added_;
    std::uint64_t revision_;
    std::size_t cursor_=0, neighbor_=0;
    bool checked_=false;
    PathState state_=PathState::Pending;
public:
    DomainExtension(std::vector<CellKey> base,std::vector<CellKey> added,std::uint64_t rev):cells_(std::move(base)),added_(std::move(added)),revision_(rev){
        if(cells_.empty()||added_.size()>262144||cells_.size()>262144-added_.size())throw std::invalid_argument("extension size");
        auto all=cells_;all.insert(all.end(),added_.begin(),added_.end());const CapacityCurve validation(std::move(all),rev);(void)validation;
    }
    template<class Provider> PathState advance(Provider&& get,std::uint64_t current,std::size_t budget){
        if(current!=revision_||state_==PathState::Stale)return state_=PathState::Stale;
        if(state_==PathState::Blocked||state_==PathState::Inconclusive||state_==PathState::Free)return state_;
        while(budget&&cursor_<added_.size()){
            const auto& k=added_[cursor_];--budget;
            if(!checked_){const auto s=classify(get(k.root),box_of(k),revision_).state;
                if(s==Geometry::Unknown)return state_=PathState::Unknown;
                if(s!=Geometry::Free)return state_=s==Geometry::Solid?PathState::Blocked:PathState::Inconclusive;
                checked_=true;continue;}
            if(neighbor_==cells_.size())return state_=PathState::Inconclusive;
            const auto& a=cells_[neighbor_];const auto p=global_lo(a),q=global_lo(k);int touches=0;bool separated=false;
            for(int i=0;i<3;++i){const auto l=std::max(p[i],q[i]),h=std::min(p[i]+edge(a),q[i]+edge(k));if(h<l)separated=true;if(h==l)++touches;}
            if(!separated&&touches==1){const auto fa=get(a.root),fb=get(k.root);const auto s=face_connection(a,fa,k,fb,revision_);
                if(s==PathState::Unknown)return state_=s;
                if(s==PathState::Free){cells_.push_back(k);++cursor_;neighbor_=0;checked_=false;continue;}}
            ++neighbor_;
        }
        return state_=cursor_==added_.size()?PathState::Free:PathState::Pending;
    }
    const std::vector<CellKey>* result()const{return state_==PathState::Free?&cells_:nullptr;}
};
// Certify a route starting on a specific certified exterior tile, through
// a caller-selected exterior waypoint chain. Destination semantics deferred.
class ExteriorRoute {
    std::vector<TickPoint> points_;
    std::optional<SegmentProof> segment_;
    std::uint64_t revision_;
    std::size_t cursor_=0;
    PathState state_=PathState::Pending;
public:
    ExteriorRoute(const BoundaryScan& scan,const BoundaryTile& tile,std::vector<TickPoint> points):points_(std::move(points)),revision_(scan.revision()){
        const auto* tiles=scan.result();if(!tiles||tile.kind!=BoundaryKind::FreeExterior||std::find(tiles->begin(),tiles->end(),tile)==tiles->end()||points_.size()<2||points_.size()>4096)throw std::invalid_argument("route origin");
        auto p=tile.inside;p[tile.axis]+=tile.direction>0?1:0;auto q=p;q[tile.axis]+=tile.direction;
        if(points_[0]!=p||points_[1]!=q)throw std::invalid_argument("route must cross mouth");
        for(std::size_t i=1;i<points_.size();++i){if(points_[i]==points_[i-1])throw std::invalid_argument("zero route segment");const SegmentProof check(points_[i-1],points_[i],revision_);(void)check;}
    }
    template<class Provider> PathState advance(Provider&& get,std::uint64_t current,std::size_t budget){
        if(current!=revision_||state_==PathState::Stale)return state_=PathState::Stale;
        if(state_==PathState::Free||state_==PathState::Blocked||state_==PathState::Inconclusive)return state_;
        if(!budget)return state_=PathState::Pending;
        if(!segment_)segment_.emplace(points_[cursor_],points_[cursor_+1],revision_);
        const auto s=segment_->advance(get,current,budget);
        if(s!=PathState::Free)return state_=s;
        segment_.reset();++cursor_;return state_=cursor_+1==points_.size()?PathState::Free:PathState::Pending;
    }
};
}
