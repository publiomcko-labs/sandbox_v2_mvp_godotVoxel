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
    const double ceiling=double(basin.ceiling_ticks())/16.0;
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
}
