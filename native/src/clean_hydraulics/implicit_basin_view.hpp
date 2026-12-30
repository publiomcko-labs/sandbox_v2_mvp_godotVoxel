#pragma once
#include "implicit_basin.hpp"

namespace sandbox::clean_hydraulics::implicit_view {
using namespace implicit_geometry;
// Only external SDF contact polygons and the horizontal top section are
// visualized. No interior face, cube grid or physics/ownership assertion.
struct Page {
    std::size_t cursor=0,total=0;
    std::vector<Point> shell,top;
};
inline void triangles(const Polygon& polygon,const ImplicitBasin::Root& root,std::vector<Point>& out){
    const Point offset{double(root[0]),double(root[1]),double(root[2])};
    for(std::size_t i=2;i<polygon.size();++i){
        if(norm2(cross(sub(polygon[i-1],polygon[0]),sub(polygon[i],polygon[0])))<=epsilon*epsilon)continue;
        out.push_back(add(polygon[0],offset));
        out.push_back(add(polygon[i-1],offset));
        out.push_back(add(polygon[i],offset));
    }
}
inline Polygon section(const ImplicitBasin::Piece& p,double height){
    const double h=height-double(p.root[1]);
    // Half-open in the vertical direction: at a shared horizontal root
    // face only the piece below contributes a section.
    if(h<=p.min_y||h>p.max_y||p.activation>=height)return {};
    if(p.full)return {{0,h,0},{1,h,0},{1,h,1},{0,h,1}};
    Polygon points;
    for(const auto& f:p.solid_cut){
        for(std::size_t i=0;i<f.size();++i){
            const auto& a=f[i];const auto& b=f[(i+1)%f.size()];
            if(a[1]==h)unique_push(points,a);
            if((a[1]<h&&b[1]>h)||(a[1]>h&&b[1]<h)){
                auto v=add(a,mul(sub(b,a),(h-a[1])/(b[1]-a[1])));v[1]=h;unique_push(points,v);
            }
        }
    }
    if(std::none_of(points.begin(),points.end(),[&](const Point& v){return p.sdf(v)>epsilon;}))return {};
    return sort_cap(std::move(points));
}
inline std::optional<Page> page(const ImplicitBasin& basin,std::size_t cursor,std::size_t budget){
    using S=ImplicitBasin::State;
    if((basin.state()!=S::Pending&&basin.state()!=S::Ready&&basin.state()!=S::CaptureRequired)||!budget||budget>512||cursor>basin.settled().size())return {};
    Page out;out.cursor=cursor;out.total=basin.settled().size();
    const double ceiling=basin.ceiling_m();
    const auto end=std::min(out.total,cursor+budget);
    for(;out.cursor<end;++out.cursor){
        const auto& id=basin.settled()[out.cursor];
        const auto* p=basin.piece(id.first,id.second);
        if(!p)return {};
        if(!p->full){
            for(const auto& f:p->solid_cut){
                if(!std::all_of(f.begin(),f.end(),[&](const Point& v){return std::abs(p->sdf(v))<=epsilon;}))continue;
                // Display the actual visited terrain interface, bounded
                // by the trial ceiling; no fictitious sides or covers.
                auto cut=clip_polygon(f,[&](const Point& v){return ceiling-double(p->root[1])-v[1];});
                triangles(cut,p->root,out.shell);
            }
        }
        triangles(section(*p,ceiling),p->root,out.top);
    }
    return out;
}
// A retired, read-only shape for rendering and provisional stock. It owns
// neither the frontier nor a terrain capture. Store only settled geometry.
class WaterModel {
    std::vector<ImplicitBasin::Piece> pieces_;
    ImplicitBasin::Profile profile_;
    // Index only roots that intersect the top section. Repeated upstream
    // contact queries must not scan every fragment of a large merged basin.
    std::map<std::pair<int,int>,std::vector<std::size_t>> top_columns_;
public:
    explicit WaterModel(const ImplicitBasin& basin,ImplicitBasin::Profile p):profile_(std::move(p)){
        pieces_.reserve(basin.settled().size());
        for(const auto& id:basin.settled()){
            const auto* piece=basin.piece(id.first,id.second);
            if(!piece)throw std::invalid_argument("missing settled piece");
            append(*piece);
        }
    }
    template<class Retained> WaterModel(const Retained& retained,ImplicitBasin::Profile p,int):profile_(std::move(p)){
        pieces_.reserve(retained.parts());
        for(const auto& entry:retained.retained_pieces())for(const auto& piece:entry.second)append(piece);
    }
private:
    void append(const ImplicitBasin::Piece& piece){
        ImplicitBasin::Piece copy;
        copy.root=piece.root;copy.part=piece.part;copy.full=piece.full;copy.section_cuts=piece.section_cuts;
        copy.sdf=piece.sdf;copy.solid_cut=piece.solid_cut;
        copy.min_y=piece.min_y;copy.max_y=piece.max_y;
        copy.activation=piece.activation;copy.full_volume=piece.full_volume;
        const double h=ceiling()-double(copy.root[1]);
        if(h>copy.min_y&&h<=copy.max_y&&copy.activation<ceiling())
            top_columns_[{copy.root[0],copy.root[2]}].push_back(pieces_.size());
        pieces_.push_back(std::move(copy));
    }
public:
    const ImplicitBasin::Profile& profile()const{return profile_;}
    std::size_t parts()const{return pieces_.size();}
    double ceiling()const{return profile_.ceiling();}
    std::optional<std::vector<Point>> water(double h)const{
        if(!std::isfinite(h)||h<double(profile_.floor_ticks)/16.0||h>ceiling()+epsilon)return {};
        std::vector<Point> out;
        for(const auto& p:pieces_)triangles(section(p,h),p.root,out);
        return out;
    }
    // Test a horizontal point against the connected top section, not the
    // capture box. Boundary points of positive-area polygons are included.
    bool covers(double x,double z)const{
        if(!std::isfinite(x)||!std::isfinite(z)||x<double(INT32_MIN)||z<double(INT32_MIN)||x>double(INT32_MAX)+1||z>double(INT32_MAX)+1)return false;
        const auto gx=std::int64_t(std::floor(x)),gz=std::int64_t(std::floor(z));
        // Inclusive root boundaries: query the neighbouring column only
        // when exactly on its integer edge.
        const auto lo_x=x==double(gx)?gx-1:gx,lo_z=z==double(gz)?gz-1:gz;
        for(auto ix=lo_x;ix<=gx;++ix)for(auto iz=lo_z;iz<=gz;++iz){
            if(ix<INT32_MIN||ix>INT32_MAX||iz<INT32_MIN||iz>INT32_MAX)continue;
            const auto found=top_columns_.find({int(ix),int(iz)});
            if(found==top_columns_.end())continue;
            for(const auto index:found->second){
                const auto& p=pieces_[index];
                const auto poly=section(p,ceiling());
                if(poly.size()<3)continue;
                const Point q{x-double(p.root[0]),ceiling()-double(p.root[1]),z-double(p.root[2])};
                bool pos=false,neg=false;
                for(std::size_t i=0;i<poly.size();++i){
                    const double d=cross(sub(poly[(i+1)%poly.size()],poly[i]),sub(q,poly[i]))[1];
                    pos=pos||d>epsilon;neg=neg||d< -epsilon;
                }
                if(!(pos&&neg))return true;
            }
        }
        return false;
    }
    // Exact provisional 3D membership for an observed Scout rest.
    // A horizontal projection alone would alias a cave below the reservoir.
    bool contains(const Point& world)const{
        for(const auto v:world)if(!std::isfinite(v))return false;
        if(world[1]>=ceiling())return false;
        for(const auto& p:pieces_){
            const Point local{world[0]-p.root[0],world[1]-p.root[1],world[2]-p.root[2]};
            if(local[0]<0||local[0]>1||local[1]<0||local[1]>1||local[2]<0||local[2]>1)continue;
            if((p.full||(contains_tetra(local,p.tetra_part())&&p.sdf(local)>epsilon))&&std::all_of(p.section_cuts.begin(),p.section_cuts.end(),[&](const auto& cut){return cut.eval(world)>=0;}))return true;
        }
        return false;
    }
    // A single-seed expanded component must reach BOTH previously disjoint
    // shapes through positive-area portals no later than immediately above
    // the shared saddle's upper tick. An exactly quantized crest has zero
    // opening at the tick itself; require a strictly higher observed profile
    // in that case. Preserve their separate low-level activations in the merged
    // curve: they were already full, not newly discovered empty hollows.
    std::optional<WaterModel> coalesce(const WaterModel& a,const WaterModel& b,std::int64_t upper)const{
        if(profile_.fractional()||a.profile_.fractional()||b.profile_.fractional()||
           a.profile_.ceiling_ticks!=b.profile_.ceiling_ticks||
           upper!=a.profile_.ceiling_ticks+1||profile_.ceiling_ticks<upper||a.overlaps(b))return {};
        using Key=std::pair<ImplicitBasin::Root,int>;
        std::map<Key,const ImplicitBasin::Piece*> prior;
        for(const auto* model:{&a,&b})for(const auto& p:model->pieces_)
            if(!prior.emplace(Key{p.root,p.part},&p).second)return {};
        auto result=*this;
        const double crossing=double(upper)/16.0,old_level=a.ceiling();
        for(auto& p:result.pieces_){
            const auto it=prior.find(Key{p.root,p.part});
            if(it==prior.end()){
                // No unaccounted low-level region may become wet during the
                // atomic topology change.
                if(p.activation<old_level)return {};
                continue;
            }
            const auto& old=*it->second;
            // Discovery settles only activations strictly below its actual
            // ceiling. Equality with the nominated crossing is valid only
            // when that higher real component has observed the opening.
            // Do not admit a barrier whose activation is even slightly higher.
            if(p.activation>crossing||(p.activation==crossing&&profile_.ceiling_ticks<=upper)||p.full!=old.full||p.sdf.c!=old.sdf.c||
               p.sdf.gradient!=old.sdf.gradient||p.solid_cut!=old.solid_cut)return {};
            p.activation=old.activation;
            prior.erase(it);
        }
        if(!prior.empty())return {};
        const auto floor=std::min({profile_.floor_ticks,a.profile_.floor_ticks,b.profile_.floor_ticks});
        if(profile_.ceiling_ticks-floor>=512||floor>=profile_.ceiling_ticks)return {};
        const auto count=std::size_t(profile_.ceiling_ticks-floor+1);
        std::vector<long double> delta(count,0);
        for(const auto& p:result.pieces_){
            const auto begin=std::max(floor+1,std::int64_t(std::floor(p.activation*16))+1);
            if(begin>profile_.ceiling_ticks)continue;
            const auto end=std::min(profile_.ceiling_ticks,std::max(begin,std::int64_t(std::ceil((p.root[1]+p.max_y)*16))));
            long double previous=0;
            for(auto h=begin;h<=end;++h){
                const long double v=p.below(double(h)/16.0);
                delta[std::size_t(h-floor)]+=v-previous;previous=v;
            }
        }
        result.profile_.floor_ticks=floor;
        result.profile_.ml.clear();
        long double total=0;
        for(auto d:delta){
            total+=d;
            if(!std::isfinite(total)||total<0||total>static_cast<long double>(implicit_root_limit))return {};
            const auto ml=std::llround(total*1000000.0L);
            if(!result.profile_.ml.empty()&&ml<result.profile_.ml.back())return {};
            result.profile_.ml.push_back(ml);
        }
        const auto stock=a.profile_.ml.back()+b.profile_.ml.back();
        const auto junction=std::size_t(upper-1-floor);
        if(junction>=result.profile_.ml.size()||std::abs(result.profile_.ml[junction]-stock)>1||
           result.profile_.ml.back()<=stock)return {};
        // Two independent rounding operations may differ by a single mL.
        // Anchor the already-filled level exactly, without counting twice.
        result.profile_.ml[junction]=stock;
        if(!std::is_sorted(result.profile_.ml.begin(),result.profile_.ml.end()))return {};
        return result;
    }
    // Intersection in a common conforming tetra (or a full native root).
    // Used for split ownership and for edit reconciliation of clipped pieces.
    static double common_volume(const ImplicitBasin::Piece& a,const ImplicitBasin::Piece& b,double h){
        if(a.root!=b.root||(!a.full&&!b.full&&a.tetra_part()!=b.tetra_part()))return 0;
        if(a.full&&b.full)return a.below(h);
        const auto& clipped=a.full?b:a;
        const auto& remaining=a.full?a:b;
        const Point offset{double(a.root[0]),double(a.root[1]),double(a.root[2])};
        auto poly=clip_polyhedron(clipped.solid_cut,[&](const Point& v){return h-offset[1]-v[1];});
        if(!remaining.full)poly=clip_polyhedron(poly,remaining.sdf);
        for(const auto& cut:remaining.section_cuts)
            poly=clip_polyhedron(poly,[&](const Point& v){return cut.eval(add(v,offset));});
        return volume(poly);
    }
    // Conservative guard for a bounded control-volume reobservation after
    // a mouth edit. Every formerly wet piece must have a surviving counterpart;
    // don't silently pour a trapped old pocket into the source. A missing piece
    // may be solid deposition or a split: leave that case pending.
    bool retains_wet_connection(const WaterModel& old,double old_head,double new_head)const{
        if(!std::isfinite(old_head)||!std::isfinite(new_head)||old_head>old.ceiling()+epsilon||new_head>ceiling()+epsilon)return false;
        std::map<ImplicitBasin::Root,std::vector<const ImplicitBasin::Piece*>> by_root;
        for(const auto& p:pieces_)by_root[p.root].push_back(&p);
        for(const auto& prior:old.pieces_){
            if(prior.activation>=old_head||prior.below(old_head)<=epsilon)continue;
            const auto it=by_root.find(prior.root);if(it==by_root.end())return false;
            bool found=false;
            for(const auto* next:it->second){
                if(!prior.full&&!next->full&&prior.tetra_part()!=next->tetra_part())continue;
                const bool split=!prior.section_cuts.empty()||!next->section_cuts.empty();
                if(split&&common_volume(prior,*next,old_head)<=epsilon)continue;
                found=true;
                if(next->activation<new_head-epsilon)continue;
                // At a lowered common head, surviving old wet material
                // below its new drainage saddle cannot be assigned elsewhere.
                const double h=std::min(old_head,next->activation);
                if(split?common_volume(prior,*next,h)>epsilon:prior.below(h)>epsilon&&next->below(h)>epsilon)return false;
            }
            if(!found)return false;
        }
        return true;
    }
    bool overlaps(const WaterModel& other)const{
        // Same epoch/conforming SDF. A finite seam can divide ONE tetra
        // between two independent reservoirs. Part IDs alone would alias
        // them. Test positive shared wet volume for split pieces; preserve
        // the fast root/tetra test for ordinary unsplit pieces.
        std::map<ImplicitBasin::Root,std::vector<const ImplicitBasin::Piece*>> by_root;
        for(const auto& p:pieces_)by_root[p.root].push_back(&p);
        const double h=std::min(ceiling(),other.ceiling());
        for(const auto& p:other.pieces_){
            const auto found=by_root.find(p.root);if(found==by_root.end())continue;
            for(const auto* q:found->second){
                if(!q->full&&!p.full&&q->tetra_part()!=p.tetra_part())continue;
                if(q->section_cuts.empty()&&p.section_cuts.empty())return true;
                if(common_volume(p,*q,h)>epsilon)return true;
            }
        }
        return false;
    }
};
}
