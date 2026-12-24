#pragma once
#include "capacity.hpp"
#include "discovery.hpp"
#include "demand.hpp"
#include <optional>
namespace sandbox::clean_hydraulics {
using BoundaryPoint=std::array<std::int64_t,3>;
enum class BoundaryKind { Solid, Mixed, Unknown, SearchLimit, FreeExterior };
enum class BoundaryState { Pending, Complete, Unknown, Stale, ResourceLimit };
struct BoundaryTile {
    BoundaryPoint inside; int axis, direction; BoundaryKind kind;
    bool operator==(const BoundaryTile&) const = default;
};
// Snapshot of certified, disjoint FREE leaves. Each tile has area 1/256 m2.
// FreeExterior is adjacency only, never an outlet proof.
class BoundaryScan {
    std::vector<CellKey> cells_;
    std::set<std::pair<BoundaryPoint,int>> index_;
    Envelope envelope_; std::uint64_t revision_; std::size_t limit_;
    std::size_t cell_=0, face_=0,tile_=0;
    std::vector<BoundaryTile> result_;
    const DemandDiscovery* borrowed_=nullptr;
    using BorrowedIterator=decltype(std::declval<const DemandDiscovery&>().admitted().begin());
    std::optional<BorrowedIterator> borrowed_cursor_;
    bool has_cell()const{
        return borrowed_?*borrowed_cursor_!=borrowed_->admitted().end():cell_<cells_.size();
    }
    const CellKey& current_cell()const{
        return borrowed_?(*borrowed_cursor_)->second:cells_[cell_];
    }
    void next_cell(){if(borrowed_)++*borrowed_cursor_;else ++cell_;}
    BoundaryState state_=BoundaryState::Pending;
    static std::int64_t floor_div(std::int64_t x,int s){return x/s-(x%s<0?1:0);}
    bool member(const BoundaryPoint& p)const{
        if(borrowed_)return borrowed_->observed_member(p,revision_);
        for(int s=1;s<=16;s*=2){BoundaryPoint lo{};for(int i=0;i<3;++i)lo[i]=floor_div(p[i],s)*s;if(index_.count({lo,s}))return true;}return false;
    }
public:
    BoundaryScan(std::vector<CellKey> cells,Envelope e,std::uint64_t revision,std::size_t limit=262144):cells_(std::move(cells)),envelope_(e),revision_(revision),limit_(limit){
        if(!limit||limit>1048576)throw std::invalid_argument("boundary limit");
        for(int i=0;i<3;++i)if(e.lo[i]>e.hi[i])throw std::invalid_argument("envelope");
        const CapacityCurve validation(cells_,revision);(void)validation;
        for(const auto& k:cells_){if(!e.contains(k.root))throw std::invalid_argument("outside envelope");index_.emplace(global_lo(k),edge(k));}
        std::sort(cells_.begin(),cells_.end(),[](const CellKey& a,const CellKey& b){return global_lo(a)<global_lo(b);});
    }
    // Trusted retained discovery supplies the same disjoint, completed FREE
    // leaves in global-lo order. No copied capacity curve, second index, or
    // larger external-tile limit. Owner guards lifetime and mutation.
    BoundaryScan(const DemandDiscovery& discovery,Envelope e,std::uint64_t revision,std::size_t limit=262144):
        envelope_(e),revision_(revision),limit_(limit),borrowed_(&discovery),borrowed_cursor_(discovery.admitted().begin()){
        if(!limit||limit>1048576||!discovery.observed_ceiling(revision)||discovery.admitted().empty())
            throw std::invalid_argument("borrowed boundary");
        for(int i=0;i<3;++i)if(e.lo[i]>e.hi[i])throw std::invalid_argument("envelope");
    }
    template<class Provider> BoundaryState advance(Provider&& provider,std::uint64_t current,std::size_t budget){
        if(current!=revision_||state_==BoundaryState::Stale||(borrowed_&&!borrowed_->observed_ceiling(current)))return state_=BoundaryState::Stale;
        if(state_==BoundaryState::ResourceLimit||(borrowed_&&state_!=BoundaryState::Pending))return state_;
        // Cache only within this synchronous advance; owned scan validates
        // generation before and after the call. Never cache unavailable data.
        Root cached_root{}; FieldCell cached_field{}; bool cached=false;
        while(budget&&has_cell()){
            --budget;const auto& k=current_cell();const int axis=static_cast<int>(face_/2),dir=face_%2?1:-1,u=(axis+1)%3,v=(axis+2)%3;
            const int su=extent(k,u),sv=extent(k,v);
            const auto lo=global_lo(k);
            auto p=lo;p[axis]+=dir>0?extent(k,axis)-1:0;p[u]+=static_cast<std::int64_t>(tile_/static_cast<std::size_t>(sv));p[v]+=static_cast<std::int64_t>(tile_%static_cast<std::size_t>(sv));auto q=p;q[axis]+=dir;
            std::size_t skip=1;
            const auto* neighbor=borrowed_&&borrowed_->compact_lab()?borrowed_->observed_leaf(q,revision_):nullptr;
            if(neighbor){
                const auto nlo=global_lo(*neighbor);
                // Internal faces need no individual tiles. Skip covered
                // runs, or the entire remaining face when one neighbor covers it.
                if(nlo[u]<=lo[u]&&nlo[u]+extent(*neighbor,u)>=lo[u]+su&&nlo[v]<=lo[v]&&nlo[v]+extent(*neighbor,v)>=lo[v]+sv)
                    skip=std::size_t(su*sv)-tile_;
                else skip=std::size_t(std::min(lo[v]+sv,nlo[v]+extent(*neighbor,v))-q[v]);
            }else if((borrowed_&&borrowed_->compact_lab())||!member(q)){
                BoundaryKind kind=BoundaryKind::SearchLimit;Root r{};bool inside=true;Box box;
                for(int i=0;i<3;++i){const auto root=floor_div(q[i],16);if(root<envelope_.lo[i]||root>envelope_.hi[i]){inside=false;break;}r[i]=static_cast<std::int32_t>(root);box.lo[i]=static_cast<int>(q[i]-root*16);box.hi[i]=box.lo[i]+1;}
                if(inside){
                    if(!cached||cached_root!=r){
                        cached_field=provider(r);cached_root=r;
                        cached=cached_field.available&&cached_field.revision==revision_;
                    }
                    const auto& field=cached_field;
                    // A strict positive/negative corner bound proves every
                    // subbox under the same interpolation guard. Keep mixed
                    // and invalid data on the original classification path.
                    Geometry g=Geometry::Unknown;
                    if(field.available&&field.revision==revision_&&
                        std::all_of(field.corners.begin(),field.corners.end(),[](float x){return std::isfinite(x)&&std::abs(x)<=501.0f;})){
                        const auto [lo,hi]=std::minmax_element(field.corners.begin(),field.corners.end());
                        if(*lo>0.001001f)g=Geometry::Free;
                        else if(*hi< -0.001001f)g=Geometry::Solid;
                    }
                    if(g==Geometry::Unknown)g=classify(field,box,revision_).state;
                    if(g==Geometry::Unknown)return state_=BoundaryState::Unknown;
                    kind=g==Geometry::Free?BoundaryKind::FreeExterior:g==Geometry::Solid?BoundaryKind::Solid:BoundaryKind::Mixed;
                }
                if(result_.size()==limit_)return state_=BoundaryState::ResourceLimit;
                result_.push_back({p,axis,dir,kind});
            }
            tile_+=skip;if(tile_==static_cast<std::size_t>(su*sv)){tile_=0;if(++face_==6){face_=0;next_cell();}}
        }
        return state_=!has_cell()?BoundaryState::Complete:BoundaryState::Pending;
    }
    const std::vector<BoundaryTile>* result()const{return state_==BoundaryState::Complete?&result_:nullptr;}
    std::size_t processed_external()const{return result_.size();}
    std::uint64_t revision()const{return revision_;}
};
}
