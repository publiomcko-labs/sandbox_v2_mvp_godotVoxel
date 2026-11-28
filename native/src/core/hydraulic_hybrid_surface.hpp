#pragma once
#include "hydraulic_domain.hpp"
#include "hydraulic_surface.hpp"
#include <future>
#include <chrono>
#include <memory>
namespace sandbox::hydraulic::hybrid {
// Experimental renderer input: immutable terrain revision + read-only
// wet state. Material batches own disjoint footprints; no new physics.
struct Wet {
    Id local{},id{};
    std::size_t type{};
    double physical{},visual{};
    auto operator<=>(const Wet&) const=default;
};
// Independent variable-head surface samples. Vertices are shared at
// certified wet edges; the worker sees no mutable solver object.
struct Cell {
    int x{},z{},floor_mm{},ceiling_mm{};
    std::size_t type{};
    double head{};
    std::array<double,4> corners{};
    auto operator<=>(const Cell&)const=default;
};
struct Input {
    core::Region tile;
    std::shared_ptr<const tp::Result> geometry;
    std::vector<Wet> wet;
    int exposed_top{};
    std::vector<Cell> cells{},neighbors{};
    bool layered=false;
    std::set<core::Region> adjacent_geometry{};
    bool same(const Input& o)const{return geometry==o.geometry&&exposed_top==o.exposed_top&&wet==o.wet&&cells==o.cells&&neighbors==o.neighbors&&layered==o.layered&&adjacent_geometry==o.adjacent_geometry;}
};
struct Vertex {double x{},y{},z{},floor{},ceiling{}; bool operator==(const Vertex&) const=default;};
using MaterialVertices=std::map<std::size_t,std::vector<Vertex>>;
using Edge=std::array<Vertex,2>;
using EdgeKey=std::tuple<int,double,std::size_t>;
using BoundaryEdges=std::map<EdgeKey,std::vector<Edge>>;
using TileEdges=std::array<BoundaryEdges,4>;
struct Batch {
    Input input;
    std::map<std::size_t,std::vector<Vertex>> materials;
    std::uint64_t build_us{};
    std::size_t fallback_columns{};
    TileEdges edges{};
};
inline Vertex lerp_vertex(const Vertex& a,const Vertex& b,double f) {
    return {a.x+(b.x-a.x)*f,a.y+(b.y-a.y)*f,a.z+(b.z-a.z)*f,a.floor+(b.floor-a.floor)*f,a.ceiling+(b.ceiling-a.ceiling)*f};
}
// Piecewise linear contour within a certified wet footprint. The center
// remains positive even for the smallest nonzero physical occupancy.
inline void clip_front_triangle(std::vector<Vertex>& dst,const std::array<Vertex,3>& tri,const std::array<double,3>& field) {
    std::array<Vertex,4> poly{};std::size_t n=0;
    for(std::size_t i=0;i<3;++i){
        const auto k=(i+1)%3;
        if(field[i]>0)poly[n++]=tri[i];
        if((field[i]>0)!=(field[k]>0))poly[n++]=lerp_vertex(tri[i],tri[k],field[i]/(field[i]-field[k]));
    }
    for(std::size_t i=1;i+1<n;++i)dst.insert(dst.end(),{poly[0],poly[i],poly[i+1]});
}
// B2 control: reuse the certified H14 geometric support and terrain depth
// intersection rather than erode the water to fully open cells. Build
// one material batch per render tile; never weld distinct heads/layers.
// Static support is cached by immutable geometry identity on the worker.
struct CachedTile {
    std::shared_ptr<const tp::Result> geometry;
    int exposed_top{};
    std::map<Id,std::vector<surface::Patch>> patches;
};
inline Batch build(Input input,CachedTile* cached=nullptr) {
    const auto start=std::chrono::steady_clock::now();
    Batch out{std::move(input),{},0,0};
    const auto &g=*out.input.geometry;
    if(out.input.layered||!out.input.cells.empty()) {
        constexpr std::array<std::pair<int,int>,4> offsets{{{0,0},{1,0},{1,1},{0,1}}};
        std::map<std::pair<int,int>,std::vector<const Cell*>> columns;
        for(const auto &c:out.input.cells)columns[{c.x,c.z}].push_back(&c);
        for(const auto &c:out.input.neighbors)columns[{c.x,c.z}].push_back(&c);
        auto connected=[](const Cell& a,const Cell& b) {
            return a.type==b.type&&std::abs(a.x-b.x)+std::abs(a.z-b.z)==1&&
                std::min(a.head,b.head)>std::max(a.floor_mm,b.floor_mm)*0.001&&
                std::max(a.head,b.head)<std::min(a.ceiling_mm,b.ceiling_mm)*0.001-0.001;
        };
        // Canonical connected component at each world-space corner. A
        // cell on the opposite tile boundary computes identical values.
        using CornerKey=std::tuple<int,int,int,int,int,int,std::size_t>;
        std::map<CornerKey,double> corner_cache;
        auto corner_key=[](const Cell& c,int x,int z){return CornerKey{x,z,c.x,c.z,c.floor_mm,c.ceiling_mm,c.type};};
        auto corner=[&](const Cell& cell,int x,int z) {
            const auto key=corner_key(cell,x,z);
            if(auto it=corner_cache.find(key);it!=corner_cache.end())return it->second;
            std::vector<const Cell*> candidates;
            for(int a=x-1;a<=x;++a)for(int b=z-1;b<=z;++b) {
                auto it=columns.find({a,b});if(it==columns.end())continue;
                for(auto c:it->second)if(c->type==cell.type)candidates.push_back(c);
            }
            std::sort(candidates.begin(),candidates.end(),[](const auto *a,const auto *b){
                return std::tie(a->x,a->z,a->floor_mm,a->ceiling_mm)<std::tie(b->x,b->z,b->floor_mm,b->ceiling_mm);
            });
            std::set<std::size_t> members;
            for(std::size_t i=0;i<candidates.size();++i)if(candidates[i]==&cell)members.insert(i);
            bool changed=true;
            while(changed){changed=false;for(std::size_t i=0;i<candidates.size();++i)if(!members.contains(i))for(auto j:members)
                if(connected(*candidates[i],*candidates[j])){members.insert(i);changed=true;break;}}
            double sum=0,lo=-1e9,hi=1e9;
            for(auto i:members){const auto &c=*candidates[i];sum+=c.head;lo=std::max(lo,c.floor_mm*0.001+0.0001);hi=std::min(hi,c.ceiling_mm*0.001-0.002);}
            if(members.empty()||lo>hi){corner_cache.emplace(key,cell.head);return cell.head;}
            const double y=std::clamp(sum/double(members.size()),lo,hi);
            for(auto i:members)corner_cache.emplace(corner_key(*candidates[i],x,z),y);
            return y;
        };
        // Bank patches are disjoint footprints. Resolve each shared
        // vertex against the same wet component, including the second
        // wet halo column needed by the outer corners of bank cells.
        auto touches=[](const Cell& c,int x,int z){
            return x>=c.x&&x<=c.x+1&&z>=c.z&&z<=c.z+1;
        };
        auto bank_corner=[&](const Cell& donor,int x,int z){
            if(touches(donor,x,z))return corner(donor,x,z);
            std::vector<const Cell*> candidates;
            for(int a=x-2;a<=x+1;++a)for(int b=z-2;b<=z+1;++b){
                auto it=columns.find({a,b});if(it==columns.end())continue;
                for(auto c:it->second)if(c->type==donor.type&&c->ceiling_mm==donor.ceiling_mm)candidates.push_back(c);
            }
            std::vector<const Cell*> reach{&donor};
            for(std::size_t i=0;i<reach.size();++i)for(auto c:candidates)
                if(connected(*reach[i],*c)&&std::find(reach.begin(),reach.end(),c)==reach.end())reach.push_back(c);
            auto rank=[&](const Cell* c){
                return std::tuple{!touches(*c,x,z),std::abs(x-std::clamp(x,c->x,c->x+1))+std::abs(z-std::clamp(z,c->z,c->z+1)),c->x,c->z,c->floor_mm,c->ceiling_mm};
            };
            const auto *anchor=*std::min_element(reach.begin(),reach.end(),[&](auto a,auto b){return rank(a)<rank(b);});
            return corner(*anchor,std::clamp(x,anchor->x,anchor->x+1),std::clamp(z,anchor->z,anchor->z+1));
        };
        auto floor_at=[&](int x,int z,double fallback) {
            const int lx=x-g.origin.x,lz=z-g.origin.z;
            if(!g.halo_floor.empty()&&lx>=-1&&lx<=g.nx+1&&lz>=-1&&lz<=g.nz+1)
                return double(g.halo_floor.at(static_cast<std::size_t>((lz+1)*(g.nx+3)+lx+1)));
            if(!g.surface_floor.empty()&&lx>=0&&lx<=g.nx&&lz>=0&&lz<=g.nz)
                return double(g.surface_floor.at(static_cast<std::size_t>(lz*(g.nx+1)+lx)));
            return fallback;
        };
        const int exposed_ceiling=(g.origin.y+out.input.exposed_top)*1000;
        // SDF slice at the actual free-surface head, not the highest
        // solid-to-air crossing (which may be an unrelated cave roof).
        auto sdf_at=[&](int x,int z,double y) {
            const int p=g.render_pad,w=g.nx+1+2*p;
            const int lx=x-g.origin.x+p,lz=z-g.origin.z+p;
            const double ly=(y-g.origin.y)/g.step;
            if(lx<0||lx>=w||lz<0||lz>=g.nz+1+2*p||ly<0||ly>g.render_ny)return -4.0;
            const int a=static_cast<int>(std::floor(ly)),b=std::min(a+1,g.render_ny);
            const auto idx=static_cast<std::size_t>((lz*w+lx)*(g.render_ny+1));
            return (g.render_sdf[idx+a]*(1-(ly-a))+g.render_sdf[idx+b]*(ly-a))/1024.0;
        };
        // The signed front field uses only certified open, physically dry
        // neighbors. A solid or unknown neighbor retains the I11b bank
        // overlap and opaque terrain intersection. The field is a local
        // presentation reconstruction, not a change to mass or topology.
        auto dry_open=[&](int x,int z,double head) {
            const int lx=x-g.origin.x,lz=z-g.origin.z;
            const bool inside=lx>=0&&lx<g.nx&&lz>=0&&lz<g.nz;
            if(!inside&&(g.halo_runs.empty()||lx< -1||lx>g.nx||lz< -1||lz>g.nz))return false;
            const auto &runs=inside?g.column_runs.at(static_cast<std::size_t>(lz*g.nx+lx)):
                g.halo_runs.at(static_cast<std::size_t>((lz+1)*(g.nx+2)+lx+1));
            return std::any_of(runs.begin(),runs.end(),[&](const auto &run){
                const double low=inside?tp::span_floor_mm(g,run)*0.001:double(g.origin.y+run.bottom*g.step);
                return head>low&&head<(g.origin.y+run.top*g.step)-0.001;
            });
        };
        auto front_sample=[&](const Cell& cell,double x,double z) {
            const int ix=static_cast<int>(std::floor(x)),iz=static_cast<int>(std::floor(z));
            const bool on_x=x==ix,on_z=z==iz;
            double sum=0,head_sum=0;int wet_count=0,dry_count=0;
            std::array<std::pair<int,int>,4> dry{};
            for(int a=ix-(on_x?1:0);a<=ix;++a)for(int b=iz-(on_z?1:0);b<=iz;++b){
                const Cell* wet=nullptr;
                auto it=columns.find({a,b});
                if(it!=columns.end())for(auto c:it->second)if(c->type==cell.type&&c->ceiling_mm==cell.ceiling_mm&&
                    std::max(c->floor_mm,cell.floor_mm)<std::min(c->ceiling_mm,cell.ceiling_mm)){
                    wet=c;break;
                }
                if(wet){sum+=std::clamp(wet->head-wet->floor_mm*0.001,0.0001,0.20);head_sum+=wet->head;++wet_count;}
                else dry[static_cast<std::size_t>(dry_count++)]={a,b};
            }
            if(!wet_count)return 1.0;
            const double mean_depth=sum/wet_count;
            if(!dry_count)return mean_depth;
            const double head=head_sum/wet_count;
            // Actual SDF slice must certify air at this contour sample.
            const double sx=x-ix,sz=z-iz;
            const double sdf0=sdf_at(ix,iz,head)*(1-sx)+(sx?sdf_at(ix+1,iz,head)*sx:0);
            const double sdf1=sz?sdf_at(ix,iz+1,head)*(1-sx)+(sx?sdf_at(ix+1,iz+1,head)*sx:0):0;
            if(sdf0*(1-sz)+sdf1*sz<=0.1)return mean_depth;
            int open=0;
            for(int i=0;i<dry_count;++i)if(dry_open(dry[i].first,dry[i].second,head))++open;
            if(!open)return mean_depth;
            // A 5 cm transition scale is geometric only; deep water
            // retains full support, shallow fronts acquire fractional edges.
            // Subcell contour support is confined to the certified
            // physically wet footprint. Use a bounded corner transition
            // even for a deep cell facing a verified open/dry recipient;
            // otherwise neighbouring 1m cells expose square steps.
            // A solid bank is still clipped by the actual terrain SDF.
            // Interpolate the wet/dry front at shared half-cell edges.
            // One dry neighbor must change the sign of the boundary
            // sample; otherwise a deep wet cell still draws the full
            // axis-aligned square and exposes stair-step shorelines.
            // Clip stays strictly inside its real wet 1m ownership.
            return (sum-0.24*open)/(wet_count+open);
        };
        for(const auto &cell:out.input.cells) {
            std::array<Vertex,4> vertices;
            for(std::size_t j=0;j<4;++j) {
                const auto [dx,dz]=offsets[j];
                const double floor=cell.floor_mm*0.001,ceiling=cell.ceiling_mm*0.001;
                const int x=cell.x+dx,z=cell.z+dz;
                const double clip=cell.ceiling_mm==exposed_ceiling?std::min(floor_at(x,z,floor)-1.35,floor-0.35):floor-0.35;
                vertices[j]={double(x),corner(cell,x,z),double(z),clip,ceiling};
            }
            auto &v=out.materials[cell.type];
            // Clip only a physically wet exposed cell: a shallow front,
            // or a deeper front whose adjacent dry side is certified
            // open. Interior/deep water keeps the two-triangle fast path.
            bool needs_front=cell.head-cell.floor_mm*0.001<=0.15;
            if(!needs_front&&cell.ceiling_mm==exposed_ceiling)for(const auto [dx,dz]:std::array<std::pair<int,int>,4>{{{-1,0},{1,0},{0,-1},{0,1}}}){
                const int xx=cell.x+dx,zz=cell.z+dz;
                auto it=columns.find({xx,zz});
                bool wet=false;
                if(it!=columns.end())for(const auto *candidate:it->second)if(candidate->type==cell.type&&candidate->ceiling_mm==cell.ceiling_mm&&
                    std::max(candidate->floor_mm,cell.floor_mm)<std::min(candidate->ceiling_mm,cell.ceiling_mm)){wet=true;break;}
                if(!wet&&dry_open(xx,zz,cell.head)){needs_front=true;break;}
            }
            if(cell.ceiling_mm==exposed_ceiling&&!g.render_sdf.empty()&&needs_front){
                std::array<Vertex,8> ring{};std::array<double,8> f{};
                bool clipped=false;
                for(std::size_t i=0;i<4;++i){
                    ring[2*i]=vertices[i];ring[2*i+1]=lerp_vertex(vertices[i],vertices[(i+1)%4],0.5);
                }
                for(std::size_t i=0;i<8;++i){f[i]=front_sample(cell,ring[i].x,ring[i].z);clipped=clipped||f[i]<=0;}
                if(clipped){
                    auto center=lerp_vertex(vertices[0],vertices[2],0.5);
                    center.y=cell.head;
                    const double depth=std::clamp(cell.head-cell.floor_mm*0.001,0.0001,0.20);
                    for(std::size_t i=0;i<8;++i){
                        const auto k=(i+1)%8;
                        clip_front_triangle(v,{center,ring[i],ring[k]},{depth,f[i],f[k]});
                    }
                    continue;
                }
            }
            v.insert(v.end(),{vertices[0],vertices[1],vertices[2],vertices[0],vertices[2],vertices[3]});
        }
        // A single canonical donor per known bank column, and only
        // below its first certified higher air interval. This restores
        // the H14 partial-cell shoreline without flooding dry passages.
        const int pad=g.halo_runs.empty()?0:1;
        if(!g.surface_floor.empty())for(int z=-pad;z<g.nz+pad;++z)for(int x=-pad;x<g.nx+pad;++x) {
            const int wx=g.origin.x+x,wz=g.origin.z+z;
            const bool inside=x>=0&&x<g.nx&&z>=0&&z<g.nz;
            const auto &runs=inside?g.column_runs.at(static_cast<std::size_t>(z*g.nx+x)):
                g.halo_runs.at(static_cast<std::size_t>((z+1)*(g.nx+2)+x+1));
            // The known target owns its bank, including a dry tile
            // beside water. A donor owns only a certified halo target
            // for which no separate target mesh exists.
            if(!inside){
                core::Region target=g.origin;
                if(x<0)target.x-=g.nx;else if(x>=g.nx)target.x+=g.nx;
                if(z<0)target.z-=g.nz;else if(z>=g.nz)target.z+=g.nz;
                if(out.input.adjacent_geometry.contains(target))continue;
            }
            const Cell* donor=nullptr;int cap=exposed_ceiling;
            bool slice_only=false,open_edge=false;
            for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx) {
                if(!dx&&!dz)continue;
                auto it=columns.find({wx+dx,wz+dz});if(it==columns.end())continue;
                for(auto c:it->second) {
                    if(c->ceiling_mm!=exposed_ceiling)continue;
                    const int coarse=static_cast<int>(std::ceil(c->floor_mm*0.001))*1000;
                    int candidate_cap=exposed_ceiling;bool open=false,head_open=false;
                    for(const auto &run:runs) {
                        const int low=(g.origin.y+run.bottom*g.step)*1000,high=(g.origin.y+run.top*g.step)*1000;
                        const int actual=inside?tp::span_floor_mm(g,run):low;
                        if(low<=coarse&&coarse<high)open=true;
                        if(low>coarse)candidate_cap=std::min(candidate_cap,low);
                        if(actual<=c->head*1000&&c->head*1000<high)head_open=true;
                    }
                    // A completely open dry cell never gets a bank
                    // patch. A mixed SDF crossing at the donor-connected
                    // head is different: allow only a narrow presentation
                    // intersection, not an entire dry cell or new mass.
                    const bool solid_bank=!head_open&&!open&&c->head<candidate_cap*0.001&&candidate_cap>coarse;
                    bool slice=false;
                    if(!solid_bank&&!g.render_sdf.empty()&&std::abs(dx)+std::abs(dz)==1){
                        std::array<double,4> q{};
                        for(std::size_t k=0;k<4;++k)q[k]=sdf_at(wx+offsets[k].first,wz+offsets[k].second,c->head);
                        const int e0=dx<0?0:dx>0?1:dz<0?0:3;
                        const int e1=dx<0?3:dx>0?2:dz<0?1:2;
                        // All positive corners must belong to the
                        // donor-connected component, not a diagonal cave.
                        bool reach[4]={};reach[e0]=q[e0]>0;reach[e1]=q[e1]>0;
                        for(int n=0;n<4;++n)for(int k=0;k<4;++k)
                            if(q[k]>0&&(reach[(k+1)%4]||reach[(k+3)%4]))reach[k]=true;
                        bool disconnected=false;for(int k=0;k<4;++k)if(q[k]>0&&!reach[k])disconnected=true;
                        slice=!disconnected&&std::max(q[e0],q[e1])>0&&*std::min_element(q.begin(),q.end())<0;
                        if(slice){
                            candidate_cap=exposed_ceiling;
                            for(const auto &run:runs){const int low=(g.origin.y+run.bottom*g.step)*1000;if(low>c->head*1000)candidate_cap=std::min(candidate_cap,low);}
                        }
                    }
                    if(head_open&&!slice)continue;
                    if(!solid_bank&&!slice)continue;
                    if(!donor||std::tuple{slice,c->floor_mm,c->x,c->z}<std::tuple{slice_only,donor->floor_mm,donor->x,donor->z}){
                        donor=c;cap=candidate_cap;slice_only=slice;open_edge=head_open;
                    }
                }
            }
            if(!donor)continue;
            if(!inside&&(donor->x<g.origin.x||donor->x>=g.origin.x+g.nx||donor->z<g.origin.z||donor->z>=g.origin.z+g.nz))continue;
            // Use the certified solid band as support, then let the
            // actual opaque terrain LOD clip it. Exact SDF contour clipping
            // at LOD0 is not equivalent to the rendered terrain boundary.
            std::array<Vertex,4> vertices;
            for(std::size_t k=0;k<4;++k){
                const auto [dx,dz]=offsets[k];const int xx=wx+dx,zz=wz+dz;
                const bool shared=xx>=donor->x&&xx<=donor->x+1&&zz>=donor->z&&zz<=donor->z+1;
                const double y=bank_corner(*donor,xx,zz);
                const double donor_floor=donor->floor_mm*0.001;
                double floor=floor_at(xx,zz,donor_floor)-1.35;
                if(shared)floor=std::min(floor,donor_floor-0.35);
                // No vertical offset along a shared edge: adjacent
                // triangles meet exactly, terrain depth clips the bank.
                vertices[k]={double(xx),y,double(zz),slice_only?std::min(floor,y-0.01):floor,cap*0.001};
            }
            // An SDF-mixed open recipient is physically dry. Only
            // extend the visual shoreline by 0.35 m from the shared
            // certified wet edge. Entirely open dry columns and covered
            // caves receive no presentation patch at all.
            if(slice_only&&open_edge){
                // Both endpoints must lie on the SAME certified donor-facing
                // edge. Follow the actual SDF crossing at the donor head,
                // instead of an arbitrary 35 cm rectangular apron. Extend
                // only inside this previously certified mixed-solid bank.
                // A completely open/dry recipient was rejected above.
                auto boundary=[&](const Vertex& edge,const Vertex& outer){
                    const double a=sdf_at(static_cast<int>(edge.x),static_cast<int>(edge.z),donor->head);
                    const double d=sdf_at(static_cast<int>(outer.x),static_cast<int>(outer.z),donor->head);
                    // If an endpoint does not bracket solid, keep the
                    // conservative old apron rather than painting a
                    // whole physically dry column.
                    if(a<=0||d>=0||a-d<=0.0001)return 0.35;
                    return std::clamp((a+0.08)/(a-d),0.08,0.92);
                };
                if(donor->x==wx-1&&donor->z==wz){
                    vertices[1]=lerp_vertex(vertices[0],vertices[1],boundary(vertices[0],vertices[1]));
                    vertices[2]=lerp_vertex(vertices[3],vertices[2],boundary(vertices[3],vertices[2]));
                }else if(donor->x==wx+1&&donor->z==wz){
                    vertices[0]=lerp_vertex(vertices[1],vertices[0],boundary(vertices[1],vertices[0]));
                    vertices[3]=lerp_vertex(vertices[2],vertices[3],boundary(vertices[2],vertices[3]));
                }else if(donor->z==wz-1&&donor->x==wx){
                    vertices[2]=lerp_vertex(vertices[1],vertices[2],boundary(vertices[1],vertices[2]));
                    vertices[3]=lerp_vertex(vertices[0],vertices[3],boundary(vertices[0],vertices[3]));
                }else if(donor->z==wz+1&&donor->x==wx){
                    vertices[0]=lerp_vertex(vertices[3],vertices[0],boundary(vertices[3],vertices[0]));
                    vertices[1]=lerp_vertex(vertices[2],vertices[1],boundary(vertices[2],vertices[1]));
                }else continue;
            }
            auto &v=out.materials[donor->type];
            // The old rectangular apron was visually stair-stepped where
            // the rendered terrain SDF crossed a certified solid bank.
            // March its subcell free-space contour instead: exactly the
            // subset of the already-authorized bank, with 8 cm hidden
            // overlap to meet the opaque Voxel Tools surface. This does
            // not grow a dry recipient or alter the physical wet mask.
            if(!g.render_sdf.empty()){
                auto sample=[&](double x,double z,double head){
                    const int ix=static_cast<int>(std::floor(x)),iz=static_cast<int>(std::floor(z));
                    const double fx=x-ix,fz=z-iz;
                    const double low=sdf_at(ix,iz,head)*(1-fx)+sdf_at(ix+1,iz,head)*fx;
                    const double high=sdf_at(ix,iz+1,head)*(1-fx)+sdf_at(ix+1,iz+1,head)*fx;
                    return low*(1-fz)+high*fz+0.08;
                };
                std::array<double,4> air{};
                for(std::size_t k=0;k<4;++k)air[k]=sample(vertices[k].x,vertices[k].z,vertices[k].y);
                if(*std::min_element(air.begin(),air.end())<0&&*std::max_element(air.begin(),air.end())>0){
                    clip_front_triangle(v,{vertices[0],vertices[1],vertices[2]},{air[0],air[1],air[2]});
                    clip_front_triangle(v,{vertices[0],vertices[2],vertices[3]},{air[0],air[2],air[3]});
                    continue;
                }
            }
            v.insert(v.end(),{vertices[0],vertices[1],vertices[2],vertices[0],vertices[2],vertices[3]});
        }
        out.build_us=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count());
        return out;
    }
    CachedTile temporary;
    auto &cache=cached?*cached:temporary;
    if(cache.geometry!=out.input.geometry||cache.exposed_top!=out.input.exposed_top) {
        cache={out.input.geometry,out.input.exposed_top,{}};
    }
    std::map<Id,Wet> wet;
    for(const auto &w:out.input.wet)wet.emplace(w.local,w);
    for(const auto &c:g.compartments) {
        const auto found=wet.find(c.id);if(found==wet.end())continue;
        const auto &w=found->second;
        const bool exposed=std::any_of(c.spans.begin(),c.spans.end(),[&](const auto &span){return span.top==out.input.exposed_top;});
        if(!cache.patches.contains(c.id))cache.patches.emplace(c.id,surface::build(g,c,out.input.exposed_top));
        auto &dst=out.materials[w.type];
        for(const auto &patch:cache.patches.at(c.id)) {
            for(std::size_t i=0;i+2<patch.vertices.size();i+=3) {
                std::array<Vertex,3> tri{};
                bool below=true,above=true;
                for(std::size_t j=0;j<3;++j) {
                    const auto &p=patch.vertices[i+j];
                    // Exact H14 attributes, including bounded bank overlap
                    // and roof cap. All vertices are in world coordinates.
                    const double y=w.visual+p.offset;
                    const double floor=p.floor-(exposed?1.35:0.35);
                    tri[j]={g.origin.x+p.x*g.step,y,g.origin.z+p.z*g.step,floor,double(patch.ceiling)};
                    below=below&&y<floor-0.0001;
                    above=above&&y>double(patch.ceiling)+0.0001;
                }
                // Discard only triangles guaranteed invisible under the
                // existing shader; leave mixed triangles to its exact clip.
                if(!below&&!above)dst.insert(dst.end(),tri.begin(),tri.end());
            }
        }
    }
    out.build_us=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count());
    return out;
}
inline std::map<core::Region,Input> snapshot(const Domain& domain,int exposed_top) {
    std::set<Id> exposed;
    const auto &graph=domain.graph();
    for(const auto &[k,t]:domain.tiles())if(t.renderable()) {
        (void)k;
        for(const auto &c:t.geometry->compartments) {
            const auto id=t.ids.at(c.id);
            if(graph.volumes().at(id).litres&&std::any_of(c.spans.begin(),c.spans.end(),[&](const auto &s){return s.top==exposed_top;}))exposed.insert(id);
        }
    }
    const auto heads=graph.presentation_heads(exposed,0.15,true);
    std::map<core::Region,Input> inputs;
    for(const auto &[k,t]:domain.tiles())if(t.renderable()) {
        Input in{k,t.geometry,{},exposed_top};
        for(const auto &[local,id]:t.ids) {
            const auto &v=graph.volumes().at(id);if(!v.litres)continue;
            // Head signature at 1mm; retain exact physical head at
            // shallow/dry transitions instead of quantizing away water.
            const double h=v.level(),visual=heads.contains(id)?heads.at(id):h;
            in.wet.push_back({local,id,v.type,h,visual});
        }
        if(!in.wet.empty())inputs.emplace(k,std::move(in));
    }
    return inputs;
}
// Bounded read-only background work. A result from an older terrain
// geometry is never published, even if it finished after an edit.
// Dry target ownership is needed only within one column of an exposed
// donor. Covered layers cannot create bank aprons.
inline bool bank_has_donor(const Input& wet,const core::Region& target) {
    const auto &g=*wet.geometry;
    const int ceiling=(g.origin.y+wet.exposed_top)*1000;
    return std::any_of(wet.cells.begin(),wet.cells.end(),[&](const Cell& c){
        return c.ceiling_mm==ceiling&&c.x>=target.x-1&&c.x<=target.x+g.nx&&
            c.z>=target.z-1&&c.z<=target.z+g.nz;
    });
}
// Incremental presentation input cache. A changed primary may create or
// remove a bank in the first ring; that membership changes halo ownership
// in the second ring. Recompute membership before any halo is assembled.
class LayeredInputCache {
    std::map<core::Region,Input> primary_,wanted_;
    std::uint64_t primary_rebuilds_{},input_rebuilds_{};
public:
    template<class Primary,class Geometry>
    const auto& update(const std::set<core::Region>& changed,int side,int height,Primary primary,Geometry geometry) {
        if(changed.empty())return wanted_;
        auto ring=[&](const std::set<core::Region>& source){
            std::set<core::Region> out;
            for(auto k:source)for(int dx=-1;dx<=1;++dx)for(int dz=-1;dz<=1;++dz)
                out.insert({k.x+dx*side,k.y,k.z+dz*side});
            return out;
        };
        std::set<core::Region> effective;
        for(auto k:changed){
            ++primary_rebuilds_;
            if(auto in=primary(k)){
                const auto old=primary_.find(k);
                // An aggregate or local tick can change exact litres
                // without changing the centi-metre visual head, layer or
                // immutable geometry. Skip the entire dependent halo in
                // this case: the displayed Input is byte-equivalent.
                if(old!=primary_.end()&&old->second.same(*in))continue;
                primary_.insert_or_assign(k,std::move(*in));
            }else primary_.erase(k);
            // Dry geometry-only changes still invalidate bank support.
            effective.insert(k);
        }
        if(effective.empty())return wanted_;
        const auto membership=ring(effective);
        for(auto k:membership) {
            if(primary_.contains(k)){wanted_.try_emplace(k,primary_.at(k));continue;}
            auto g=geometry(k);
            bool bank=false;
            if(g)for(int dx=-1;dx<=1&&!bank;++dx)for(int dz=-1;dz<=1;++dz){
                auto p=primary_.find({k.x+dx*side,k.y,k.z+dz*side});
                if(p!=primary_.end()&&bank_has_donor(p->second,k)){bank=true;break;}
            }
            if(bank){Input in{k,g,{},height,{}};in.layered=true;wanted_.try_emplace(k,std::move(in));}
            else wanted_.erase(k);
        }
        for(auto k:ring(membership)){
            auto at=wanted_.find(k);if(at==wanted_.end())continue;
            ++input_rebuilds_;
            auto p=primary_.find(k);
            Input in=p!=primary_.end()?p->second:Input{k,geometry(k),{},height,{}};
            in.layered=true;
            for(int dx=-1;dx<=1;++dx)for(int dz=-1;dz<=1;++dz){
                if(!dx&&!dz)continue;
                core::Region q{k.x+dx*side,k.y,k.z+dz*side};
                if(!wanted_.contains(q))continue;
                in.adjacent_geometry.insert(q);
                auto neighbor=primary_.find(q);if(neighbor==primary_.end())continue;
                for(const auto &cell:neighbor->second.cells){
                    const int pad=cell.ceiling_mm==(k.y+height)*1000?2:1;
                    if(cell.x>=k.x-pad&&cell.x<k.x+side+pad&&cell.z>=k.z-pad&&cell.z<k.z+side+pad)
                        in.neighbors.push_back(cell);
                }
            }
            at->second=std::move(in);
        }
        return wanted_;
    }
    std::uint64_t primary_rebuilds()const{return primary_rebuilds_;}
    std::uint64_t input_rebuilds()const{return input_rebuilds_;}
};
// Conservative dependency groups: all dirty tiles sharing a cardinal
// edge or corner in either accepted or requested ownership are atomic.
// Unchanged inputs need no rebuild; disjoint groups cannot share a halo.
inline std::map<core::Region,core::Region> dirty_groups(
    const std::vector<Input>& jobs,const std::map<core::Region,Input>& previous) {
    std::map<core::Region,std::set<core::Region>> links;
    for(const auto &in:jobs)links.try_emplace(in.tile);
    for(const auto &in:jobs) {
        auto connect=[&](const std::set<core::Region>& neighbors){
            for(const auto &q:neighbors)if(links.contains(q)){
                links.at(in.tile).insert(q);links.at(q).insert(in.tile);
            }
        };
        connect(in.adjacent_geometry);
        auto old=previous.find(in.tile);
        if(old!=previous.end())connect(old->second.adjacent_geometry);
    }
    std::map<core::Region,core::Region> groups;
    for(const auto &[k,neighbors]:links){
        (void)neighbors;
        if(groups.contains(k))continue;
        std::vector<core::Region> queue{k};groups.emplace(k,k);
        for(std::size_t i=0;i<queue.size();++i)
            for(const auto &q:links.at(queue[i]))if(groups.emplace(q,k).second)queue.push_back(q);
    }
    return groups;
}
// Reconcile actual accepted neighboring patches at their common tile
// edge. The original quad footprints and material/roof ownership remain
// unchanged. One canonical owner emits only a vertical seam face, never
// a horizontal apron or a new physical wet cell.
inline BoundaryEdges collect_tile_edges(const MaterialVertices& src,bool x_axis,int boundary,bool lower_side) {
    BoundaryEdges edges;
    auto fixed=[&](const Vertex& v){return x_axis?v.x:v.z;};
    auto along=[&](const Vertex& v){return x_axis?v.z:v.x;};
        for(const auto &[slot,verts]:src)for(std::size_t i=0;i+2<verts.size();i+=3){
            const std::array<Vertex,3> q{verts[i],verts[i+1],verts[i+2]};
            for(std::size_t n=0;n<3;++n){
                auto u=q[n],v=q[(n+1)%3];const auto& interior=q[(n+2)%3];
                if(fixed(u)!=boundary||fixed(v)!=boundary||u.ceiling!=v.ceiling)continue;
                if(lower_side?fixed(interior)>=boundary:fixed(interior)<=boundary)continue;
                if(along(u)>along(v))std::swap(u,v);
                if(along(v)-along(u)<=1e-9)continue;
                edges[{static_cast<int>(std::floor((along(u)+along(v))*0.5)),u.ceiling,slot}].push_back({u,v});
            }
        }
    return edges;
}
inline void stitch_edges(MaterialVertices& dst,const BoundaryEdges& left,const BoundaryEdges& right,bool x_axis) {
    auto along=[&](const Vertex& v){return x_axis?v.z:v.x;};
    for(const auto &[key,edges]:left){
        const auto other=right.find(key);if(other==right.end())continue;
        std::vector<double> breaks;
        for(const auto* list:{&edges,&other->second})for(const auto &e:*list){breaks.push_back(along(e[0]));breaks.push_back(along(e[1]));}
        std::sort(breaks.begin(),breaks.end());breaks.erase(std::unique(breaks.begin(),breaks.end()),breaks.end());
        auto at=[&](const Edge& e,double pos){return lerp_vertex(e[0],e[1],(pos-along(e[0]))/(along(e[1])-along(e[0])));};
        for(std::size_t interval=1;interval<breaks.size();++interval){
        const double lo=breaks[interval-1],hi=breaks[interval],mid=(lo+hi)*0.5;
        if(hi-lo<=1e-9)continue;
        auto unique=[&](const std::vector<Edge>& list)->const Edge*{
            const Edge* match=nullptr;
            for(const auto &e:list)if(along(e[0])<mid&&along(e[1])>mid){if(match)return nullptr;match=&e;}
            return match;
        };
        const auto* l=unique(edges);const auto* rr=unique(other->second);
        if(!l||!rr)continue;
        Edge u{at(*l,lo),at(*l,hi)},v{at(*rr,lo),at(*rr,hi)};
        bool valid=true;
        for(std::size_t n=0;n<2;++n){
            const double floor=std::max(u[n].floor,v[n].floor);
            const double cap=u[n].ceiling;
            if(std::min(u[n].y,v[n].y)<floor||std::max(u[n].y,v[n].y)>=cap-0.001){valid=false;break;}
            u[n].floor=v[n].floor=floor;
        }
        if(!valid)continue;
        const double d0=u[0].y-v[0].y,d1=u[1].y-v[1].y;
        if(std::abs(d0)<1e-7&&std::abs(d1)<1e-7)continue;
        auto &out=dst[std::get<2>(key)];
        if(d0*d1<0){
            const double f=d0/(d0-d1);
            Vertex crossing{u[0].x+(u[1].x-u[0].x)*f,u[0].y+(u[1].y-u[0].y)*f,u[0].z+(u[1].z-u[0].z)*f,u[0].floor+(u[1].floor-u[0].floor)*f,u[0].ceiling};
            out.insert(out.end(),{u[0],v[0],crossing,crossing,v[1],u[1]});
        }else out.insert(out.end(),{u[0],v[0],v[1],u[0],v[1],u[1]});
        }
    }
}
inline void stitch_tile_edge(MaterialVertices& dst,const MaterialVertices& a,const MaterialVertices& b,bool x_axis,int boundary) {
    stitch_edges(dst,collect_tile_edges(a,x_axis,boundary,true),collect_tile_edges(b,x_axis,boundary,false),x_axis);
}
class Renderer {
    std::map<core::Region,Input> presented_;
    // Exact accepted output cache; never cache a rejected revision as published.
    std::map<core::Region,MaterialVertices> published_meshes_,published_seams_;
    std::map<core::Region,TileEdges> accepted_edges_;
    std::optional<core::Region> cursor_;
    std::optional<std::future<std::vector<Batch>>> running_;
    std::map<core::Region,core::Region> running_groups_;
    // The async task is sole writer; shared lifetime survives destruction.
    std::shared_ptr<std::map<core::Region,CachedTile>> cache_=std::make_shared<std::map<core::Region,CachedTile>>();
public:
    std::vector<Batch> poll(const std::map<core::Region,Input>& wanted) {
        std::vector<Batch> done;
        std::set<core::Region> stitch_dirty,base_changed;
        std::map<core::Region,std::pair<std::uint64_t,std::size_t>> stitch_metrics;
        auto mark_stitch=[&](core::Region k,const Input& in){
            stitch_dirty.insert(k);
            stitch_dirty.insert({k.x-in.geometry->nx,k.y,k.z});
            stitch_dirty.insert({k.x,k.y,k.z-in.geometry->nz});
        };
        if(running_&&running_->wait_for(std::chrono::seconds(0))==std::future_status::ready) {
            auto results=running_->get();running_.reset();
            const bool coherent=!results.empty()&&results.front().input.layered;
            std::set<core::Region> rejected_groups;
            std::vector<Batch> accepted;
            for(auto &result:results) {
                const auto it=wanted.find(result.input.tile);
                auto reject=[&]{if(coherent)rejected_groups.insert(running_groups_.at(result.input.tile));};
                if(it==wanted.end()||it->second.geometry!=result.input.geometry){reject();continue;}
                // Drop obsolete wet membership, not merely the changing
                // head: a dry column cannot be resurrected by a worker.
                if(it->second.wet.size()!=result.input.wet.size()){reject();continue;}
                bool same_members=true;
                for(std::size_t i=0;i<it->second.wet.size();++i) {
                    const auto &a=it->second.wet[i],&b=result.input.wet[i];
                    if(a.id!=b.id||a.type!=b.type){same_members=false;break;}
                }
                if(!same_members){reject();continue;}
                auto membership=[](const Cell& a){return std::tuple{a.x,a.z,a.floor_mm,a.ceiling_mm,a.type};};
                std::set<std::tuple<int,int,int,int,std::size_t>> current;
                for(const auto &cell:it->second.cells)current.insert(membership(cell));
                for(const auto &cell:result.input.cells)if(!current.contains(membership(cell))){same_members=false;break;}
                if(!same_members){reject();continue;}
                if(coherent) {
                    // A stale dry donor in the halo can resurrect an apron
                    // even if all primary cells are still wet.
                    current.clear();
                    for(const auto &cell:it->second.neighbors)current.insert(membership(cell));
                    for(const auto &cell:result.input.neighbors)
                        if(!current.contains(membership(cell))){same_members=false;break;}
                    if(!same_members||it->second.adjacent_geometry!=result.input.adjacent_geometry){
                        reject();continue;
                    }
                }
                accepted.push_back(std::move(result));
            }
            for(auto &result:accepted){
                const auto k=result.input.tile;
                if(coherent&&rejected_groups.contains(running_groups_.at(k)))continue;
                presented_.insert_or_assign(k,result.input);
                // Empty bank tiles and quantized inputs may produce identical
                // geometry. Advance the accepted input but avoid Godot churn.
                auto old=published_meshes_.find(k);
                if(coherent&&old!=published_meshes_.end()&&old->second==result.materials)continue;
                if(coherent){
                    published_meshes_.insert_or_assign(k,std::move(result.materials));
                    base_changed.insert(k);stitch_dirty.insert(k);
                    auto previous=accepted_edges_.find(k);
                    if(previous==accepted_edges_.end()||previous->second[0]!=result.edges[0])
                        stitch_dirty.insert({k.x-result.input.geometry->nx,k.y,k.z});
                    if(previous==accepted_edges_.end()||previous->second[2]!=result.edges[2])
                        stitch_dirty.insert({k.x,k.y,k.z-result.input.geometry->nz});
                    accepted_edges_.insert_or_assign(k,std::move(result.edges));
                    stitch_metrics[k]={result.build_us,result.fallback_columns};
                }else done.push_back(std::move(result));
            }
            running_groups_.clear();
        }
        for(auto it=presented_.begin();it!=presented_.end();) {
            if(!wanted.contains(it->first)){
                if(published_meshes_.contains(it->first))mark_stitch(it->first,it->second);
                published_meshes_.erase(it->first);published_seams_.erase(it->first);accepted_edges_.erase(it->first);it=presented_.erase(it);
            }else ++it;
        }
        for(auto k:stitch_dirty){
            auto own=published_meshes_.find(k);if(own==published_meshes_.end())continue;
            const auto &in=presented_.at(k);
            const auto &g=*in.geometry;
            MaterialVertices seams;
            const auto &edges=accepted_edges_.at(k);
            auto east=accepted_edges_.find({k.x+g.nx,k.y,k.z});
            if(east!=accepted_edges_.end())stitch_edges(seams,edges[1],east->second[0],true);
            auto south=accepted_edges_.find({k.x,k.y,k.z+g.nz});
            if(south!=accepted_edges_.end())stitch_edges(seams,edges[3],south->second[2],false);
            auto old=published_seams_.find(k);
            if(!base_changed.contains(k)&&old!=published_seams_.end()&&old->second==seams)continue;
            published_seams_.insert_or_assign(k,seams);
            MaterialVertices combined=own->second;
            for(const auto &[slot,verts]:seams){auto &dst=combined[slot];dst.insert(dst.end(),verts.begin(),verts.end());}
            const auto m=stitch_metrics[k];
            done.push_back({in,std::move(combined),m.first,m.second});
        }
        if(!running_) {
            std::vector<Input> jobs;
            // First missing/revised tiles, then changed heads.
            std::vector<core::Region> order;
            auto first=cursor_?wanted.upper_bound(*cursor_):wanted.begin();
            for(auto it=first;it!=wanted.end();++it)order.push_back(it->first);
            for(auto it=wanted.begin();it!=first;++it)order.push_back(it->first);
            const bool layered=!wanted.empty()&&wanted.begin()->second.layered;
            // The integrated model bounds known tiles; never split a dirty
            // dependency group at an arbitrary batch-size threshold.
            const std::size_t limit=layered?wanted.size():4;
            for(int pass=0;pass<2&&jobs.size()<limit;++pass)for(const auto &k:order) {
                const auto &in=wanted.at(k);
                auto old=presented_.find(k);
                const bool new_geometry=old==presented_.end()||old->second.geometry!=in.geometry;
                if((pass==0&&!new_geometry)||(pass==1&&new_geometry))continue;
                if(old!=presented_.end()&&old->second.same(in))continue;
                jobs.push_back(in);cursor_=k;if(jobs.size()==limit)break;
            }
            // No concurrent task owns the cache here. Evict tiles no
            // longer in the presentation working set, including dry tiles.
            for(auto it=cache_->begin();it!=cache_->end();) {
                if(!wanted.contains(it->first))it=cache_->erase(it);else ++it;
            }
            if(layered)running_groups_=dirty_groups(jobs,presented_);
            if(!jobs.empty())running_.emplace(std::async(std::launch::async,[items=std::move(jobs),cache=cache_]() mutable {
                std::vector<Batch> out;
                for(auto &in:items) {
                    const auto k=in.tile;
                    auto batch=build(std::move(in),&(*cache)[k]);
                    if(batch.input.layered){
                        const auto start=std::chrono::steady_clock::now();
                        const auto &g=*batch.input.geometry;
                        batch.edges={collect_tile_edges(batch.materials,true,k.x,false),
                            collect_tile_edges(batch.materials,true,k.x+g.nx,true),
                            collect_tile_edges(batch.materials,false,k.z,false),
                            collect_tile_edges(batch.materials,false,k.z+g.nz,true)};
                        batch.build_us+=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count());
                    }
                    out.push_back(std::move(batch));
                }
                return out;
            }));
        }
        return done;
    }
    bool current(const Input& in)const {
        auto it=presented_.find(in.tile);return it!=presented_.end()&&it->second.same(in);
    }
};
}
