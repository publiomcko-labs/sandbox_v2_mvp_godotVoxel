#pragma once
#include "implicit_basin_geometry.hpp"
#include "implicit_limits.hpp"
#include <chrono>
#include <queue>
#include <tuple>

namespace sandbox::clean_hydraulics {
// All connected-volume producers publish one nearest-integer mL curve.
// Convex volumes are double-precision; MSVC long double is also double.
// At a half-mL boundary, accumulation order can put an analytically
// identical volume on either side. Canonicalize only that roundoff band,
// never accept a +/-1 mL discrepancy between published curves. The band
// is below one millionth of a mL for volumes under ~70 m3.
inline std::int64_t implicit_volume_ml(long double cubic_metres){
    const long double ml=cubic_metres*1000000.0L;
    const long double half=std::floor(ml)+0.5L;
    const long double band=std::max(1e-7L,64.0L*std::numeric_limits<double>::epsilon()*std::abs(ml));
    return std::llround(std::abs(ml-half)<=band?half:ml);
}

// Provisional CSG subtraction on a conforming native-root affine SDF.
// Empty/solid native roots do not produce a microvoxel grid. Mixed roots
// contain at most six convex clipped tetrahedra. No production authority.
class ImplicitBasin {
public:
    using Point=implicit_geometry::Point;
    using Root=DependencyRoot;
    using Face=std::array<Root,3>;
    enum class State { Pending, Ready, CaptureRequired, Unknown, Stale, Invalid, SeedBlocked, ResourceLimit, Cancelled };
    struct Limits {
        std::size_t samples=implicit_root_limit,roots=implicit_root_limit,parts=1048576,events=4194304;
    };
    struct Metrics {
        std::size_t root_reads=0,solid_roots=0,free_roots=0,mixed_roots=0,non_affine_roots=0,
            generated_parts=0,settled_parts=0,queue_pops=0,queue_peak=0,expansions=0,cut_left=0,cut_right=0;
    };
    // Experimental source control volume: two opposite X-plane outlets.
    // The untouched SDF stays authoritative; only the stated boundary
    // portals may be exported. Unknown/unlisted openings remain unknown.
    struct OutletCuts {
        int x_min=0,x_max=0,z_min=0,z_max=0;
        std::int64_t lowest_ticks=0;
    };
    // A finite observed mouth. The plane partitions convex geometry
    // for integration but blocks connectivity ONLY at its measured wet
    // aperture. The rest of the plane is an ordinary traversable seam.
    struct SectionCut {
        double x=0,z=0,nx=0,nz=0,left=0,right=0,bottom=0;
        bool local_face=false; // integer native face: no global side-mask changes
        // Only an internally proved piecewise ownership boundary may
        // have a wet endpoint shared with another native face segment.
        // The ordinary externally measured mouth still needs dry banks.
        bool joined_face=false;
        double eval(const Point& world)const{return -(world[0]-x)*nx-(world[2]-z)*nz;}
        double across(const Point& world)const{return -(world[0]-x)*nz+(world[2]-z)*nx;}
    };
    struct Portal {
        Face key{};
        Root target{};
        double level=0;
        std::uint32_t side_mask=0; // on original triangular face, excluding coplanar planes
        int direct_part=-2; // local artificial seam; otherwise original face
    };
    struct Piece {
        Root root{};
        int part=-1; // -1 means one full native cube
        bool full=false;
        std::uint32_t side_mask=0;
        int tetra_part()const{return part<0?part:part%6;}
        implicit_geometry::Affine sdf{};
        implicit_geometry::Polyhedron solid_cut; // positive SDF region
        std::vector<Portal> portals;
        std::vector<SectionCut> section_cuts; // only clipped roots need membership checks
        double min_y=0,max_y=1,full_volume=0;
        double activation=std::numeric_limits<double>::infinity();
        // Cached cross-sections at the existing hydraulic 1/16m level
        // quantum. They are scalar volumes, not geometric microcells.
        std::array<double,17> volume_at_tick{};
        double below(double world_height)const{
            using namespace implicit_geometry;
            const double h=world_height-root[1];
            if(h<=min_y)return 0;
            if(h>=max_y)return full_volume;
            if(full)return std::clamp(h,0.0,1.0);
            return volume(clip_polyhedron(solid_cut,[h](const Point& p){return h-p[1];}));
        }
        void prepare_curve(){
            for(int i=0;i<=16;++i){
                const double v=below(double(root[1])+double(i)/16.0);
                // Guard only roundoff in the convex integration; no geometric
                // interpolation or coercion of the connectivity result.
                volume_at_tick[std::size_t(i)]=std::clamp(v,i?volume_at_tick[std::size_t(i-1)]:0.0,full_volume);
            }
        }
        double below_tick(std::int64_t h)const{
            return volume_at_tick[std::size_t(std::clamp(h-std::int64_t(root[1])*16,std::int64_t(0),std::int64_t(16)))];
        }
    };
    struct Boundary {
        Root target{};
        Face face{};
        double activation=0;
    };
    struct Failure {
        const char* reason="INVALID_INPUT";
        int cut=-1;
        Root root{};
        Point point{};
        double u=0,activation=0;
        int part=-2;
        double left=0,right=0,bottom=0;
        Face face{};
    };
    struct Profile {
        std::int64_t floor_ticks=0,ceiling_ticks=0;
        std::vector<std::int64_t> ml;
        // All preceding samples remain on the 1/16 m grid. Only the
        // terminal sample may end at a measured sub-band elevation.
        double terminal_m=std::numeric_limits<double>::quiet_NaN();
        double ceiling()const{return std::isnan(terminal_m)?double(ceiling_ticks)/16.0:terminal_m;}
        bool fractional()const{return ceiling()!=double(ceiling_ticks)/16.0;}
    };
private:
    friend class ImplicitStorageRevision;
    // Geometry-only worker for bounded retained patches. No retained field,
    // search queue, or new basin discovery is constructed.
    ImplicitBasin(const std::vector<SectionCut>& cuts,std::int64_t ceiling,double terminal)
        :section_cuts_(cuts),cut_areas_(cuts.size(),0.0),cut_faces_(cuts.size()),
         ceiling_ticks_(ceiling),terminal_m_(terminal){}
    struct RootData { std::vector<Piece> pieces; };
    struct Event {
        double activation=0;
        Root target{};
        Face face{};
        int seed_part=-2; // -2 is a shared-face event
        double portal_level=std::numeric_limits<double>::infinity();
        std::uint32_t side_mask=0;
        // Deterministic ordering across work budgets and capture extension.
        bool operator>(const Event& b)const{
            return std::tie(activation,target,seed_part,face,side_mask)>std::tie(b.activation,b.target,b.seed_part,b.face,b.side_mask);
        }
    };
    Limits limits_;
    std::optional<OutletCuts> cuts_;
    std::vector<SectionCut> section_cuts_;
    std::vector<double> cut_areas_;
    // Flat records per cut: three (transverse coordinate, world Y) pairs
    // and the source-connected activation elevation of the owning piece.
    std::vector<std::vector<double>> cut_faces_;
    Root origin_{},size_{};
    Point seed_{};
    std::vector<std::uint8_t> bytes_;
    std::uint64_t revision_=0,generation_=0;
    std::int64_t ceiling_ticks_=0;
    double terminal_m_=std::numeric_limits<double>::quiet_NaN();
    State state_=State::Invalid;
    Metrics metrics_{};
    Failure failure_{};
    std::map<Root,RootData> roots_;
    std::priority_queue<Event,std::vector<Event>,std::greater<Event>> queue_;
    std::vector<std::pair<Root,int>> settled_;
    std::optional<Boundary> boundary_;
    double settled_level_=-std::numeric_limits<double>::infinity();

    static bool shape(const Sdf16Capture& c,std::size_t limit){
        if(!c.available||!limit)return false;
        std::size_t n=1;
        for(int i=0;i<3;++i){
            if(c.size[i]<2||c.origin[i]<-134217727||std::int64_t(c.origin[i])+c.size[i]>134217727||
                n>limit/std::size_t(c.size[i]))return false;
            n*=std::size_t(c.size[i]);
        }
        return c.bytes.size()==2*n;
    }
    static std::size_t offset(const Root& o,const Root& s,int x,int y,int z){
        return 2*(std::size_t(z-o[2])*std::size_t(s[0])*std::size_t(s[1])+std::size_t(x-o[0])*std::size_t(s[1])+std::size_t(y-o[1]));
    }
    bool inside(const Root& r)const{
        for(int i=0;i<3;++i)if(r[i]<origin_[i]||std::int64_t(r[i])>=std::int64_t(origin_[i])+size_[i]-1)return false;
        return true;
    }
    static std::optional<Portal> make_portal(const Root& r,const implicit_geometry::Polygon& tri,
            const implicit_geometry::Affine& sdf,bool external_only){
        using namespace implicit_geometry;
        Root target=r;bool external=false;
        for(int a=0;a<3;++a)for(int d:{0,1}){
            if(std::all_of(tri.begin(),tri.end(),[&](const Point& p){return p[a]==double(d);})){
                target[a]+=d?1:-1;external=true;
            }
        }
        if(external_only&&!external)return {};
        if(std::none_of(tri.begin(),tri.end(),[&](const Point& p){return sdf(p)>0;}))return {};
        const auto free=clip_polygon(tri,sdf);
        if(free.empty())return {}; // no point/edge-only passage
        Face key{};
        for(std::size_t i=0;i<3;++i)for(int a=0;a<3;++a)key[i][a]=r[a]+int(tri[i][a]);
        std::sort(key.begin(),key.end());
        return Portal{key,target,double(r[1])+minimum_y(free)};
    }
public:
    // One conforming native-root geometry producer shared by the initial
    // discovery and the opt-in local storage revision.
    static std::vector<Piece> pieces_for_field(const Root& r,const FieldCell& field,bool force_tetra=false){
        using namespace implicit_geometry;
        std::vector<Piece> pieces;
        const auto [lo,hi]=std::minmax_element(field.corners.begin(),field.corners.end());
        if(*hi<=0){}
        else if(*lo>0&&!force_tetra){
            Piece p;p.root=r;p.full=true;p.full_volume=1;
            for(int i=0;i<6;++i){
                const auto t=tetra(i);
                for(const auto& f:faces){
                    auto portal=make_portal(r,{t[f[0]],t[f[1]],t[f[2]]},Affine{1,{}},true);
                    if(portal)p.portals.push_back(*portal);
                }
            }
            pieces.push_back(std::move(p));
        }else{
            for(int i=0;i<6;++i){
                Piece p;p.root=r;p.part=i;p.sdf=affine(field,i);
                p.solid_cut=clip_polyhedron(tetrahedron(i),p.sdf);
                p.full_volume=volume(p.solid_cut);
                if(p.full_volume<=epsilon)continue;
                p.min_y=1;p.max_y=0;
                for(const auto& f:p.solid_cut)for(const auto& v:f){p.min_y=std::min(p.min_y,v[1]);p.max_y=std::max(p.max_y,v[1]);}
                const auto t=tetra(i);
                for(const auto& f:faces){
                    auto portal=make_portal(r,{t[f[0]],t[f[1]],t[f[2]]},p.sdf,false);
                    if(portal)p.portals.push_back(*portal);
                }
                pieces.push_back(std::move(p));
            }
        }
        return pieces;
    }
private:
    // Positive-area intersection of a native affine facet with the finite
    // measured aperture BELOW the observed ceiling. Outside this interval
    // the same plane is deliberately not a hydraulic wall.
    implicit_geometry::Polygon aperture(const implicit_geometry::Polygon& face,const SectionCut& cut,
            const implicit_geometry::Affine& sdf,const Point& offset)const{
        using namespace implicit_geometry;
        const double ceiling=ceiling_m();
        if(face.empty())return {};
        if(!std::all_of(face.begin(),face.end(),[&](const Point& v){return std::abs(cut.eval(add(v,offset)))<=epsilon;}))return {};
        auto wet=clip_polygon(face,[&](const Point& v){return ceiling-offset[1]-v[1];});
        if(wet.empty()||minimum_y(wet)+offset[1]>=ceiling-epsilon)return {};
        wet=clip_polygon(wet,[&](const Point& v){return cut.across(add(v,offset))+cut.left;});
        wet=clip_polygon(wet,[&](const Point& v){return cut.right-cut.across(add(v,offset));});
        if(std::none_of(wet.begin(),wet.end(),[&](const Point& v){return sdf(v)>epsilon;}))return {};
        return wet;
    }
    std::uint32_t coplanar_mask(const implicit_geometry::Polygon& face,const Point& offset)const{
        using namespace implicit_geometry;
        std::uint32_t bits=0;
        for(std::size_t i=0;i<section_cuts_.size();++i){
            const auto& cut=section_cuts_[i];
            if(cut.local_face)continue;
            if(std::all_of(face.begin(),face.end(),[&](const Point& v){return std::abs(cut.eval(add(v,offset)))<=epsilon;}))bits|=std::uint32_t(1)<<i;
        }
        return bits;
    }
    bool blocks(const implicit_geometry::Polygon& face,const implicit_geometry::Affine& sdf,const Point& offset,std::uint32_t planes)const{
        for(std::size_t i=0;i<section_cuts_.size();++i)if((planes&(std::uint32_t(1)<<i))&&!aperture(face,section_cuts_[i],sdf,offset).empty())return true;
        return false;
    }
    // Native faces are already conforming. Reuse the original triangle
    // identity and clip only its actual free polygon (including old cuts).
    static implicit_geometry::Polygon portal_polygon(const Piece& p,const Portal& port){
        using namespace implicit_geometry;
        Polygon face;
        for(const auto& v:port.key)face.push_back({double(v[0]-p.root[0]),double(v[1]-p.root[1]),double(v[2]-p.root[2])});
        if(!p.full)face=clip_polygon(face,p.sdf);
        for(const auto& c:p.section_cuts){
            const Point offset{double(p.root[0]),double(p.root[1]),double(p.root[2])};
            face=clip_polygon(face,[&](const Point& v){return c.eval(add(v,offset));});
        }
        return face;
    }
    static implicit_geometry::Affine face_sdf(const Piece& p){
        return p.full?implicit_geometry::Affine{1,{}}:p.sdf;
    }
    static implicit_geometry::Polyhedron cut_facets(const Piece& p){
        using namespace implicit_geometry;
        if(!p.full)return p.solid_cut;
        Polyhedron facets;
        // Full cube has no solid_cut mesh. Its six external native faces
        // consist of the same twelve conforming triangles as mixed cells.
        for(int i=0;i<6;++i){
            const auto t=tetra(i);
            for(const auto& f:faces){
                Polygon tri{t[f[0]],t[f[1]],t[f[2]]};
                bool external=false;
                for(int a=0;a<3;++a)for(int d:{0,1})
                    external|=std::all_of(tri.begin(),tri.end(),[&](const Point& v){return v[a]==double(d);});
                if(external)facets.push_back(std::move(tri));
            }
        }
        return facets;
    }
    void block_local_faces(std::vector<Piece>& parts,const Point& offset)const{
        using namespace implicit_geometry;
        for(const auto& c:section_cuts_)if(c.local_face){
            if(std::abs(c.eval(offset))>1+epsilon)continue;
            for(auto& p:parts)std::erase_if(p.portals,[&](const Portal& port){
                return port.direct_part==-2&&port.target!=p.root&&
                    !aperture(portal_polygon(p,port),c,face_sdf(p),offset).empty();
            });
        }
    }
    // Split intersecting roots conformingly on BOTH sides. Every fragment
    // has a deterministic sign vector, so original triangular portals match
    // only the geometrically same sub-face. Artificial seams outside real
    // apertures are traversed, including remote portions of a curved basin.
    std::vector<Piece> section_pieces(const Root& r,const FieldCell& field)const{
        using namespace implicit_geometry;
        if(section_cuts_.empty())return pieces_for_field(r,field);
        const Point offset{double(r[0]),double(r[1]),double(r[2])};
        std::vector<std::size_t> active;
        std::uint32_t fixed=0;
        for(std::size_t i=0;i<section_cuts_.size();++i){
            const auto& cut=section_cuts_[i];
            if(cut.local_face)continue;
            double lo=std::numeric_limits<double>::infinity(),hi=-lo;
            for(int x:{0,1})for(int z:{0,1}){
                const double h=cut.eval({offset[0]+x,offset[1],offset[2]+z});lo=std::min(lo,h);hi=std::max(hi,h);
            }
            if(hi< -epsilon)fixed|=std::uint32_t(1)<<i;
            else if(lo<=epsilon)active.push_back(i);
        }
        auto pieces=pieces_for_field(r,field,!active.empty());
        for(auto& p:pieces){p.side_mask=fixed;for(auto& portal:p.portals)portal.side_mask=fixed;}
        if(active.empty()){block_local_faces(pieces,offset);return pieces;}
        std::vector<Piece> out;
        for(auto& original:pieces){
            const auto base=original.part;
            std::vector<Piece> fragments;
            fragments.push_back(std::move(original));
            for(const auto i:active){
                const auto& cut=section_cuts_[i];
                const auto bit=std::uint32_t(1)<<i;
                std::vector<Piece> next;
                for(auto& p:fragments){
                    double lo=std::numeric_limits<double>::infinity(),hi=-lo;
                    for(const auto& f:p.solid_cut)for(const auto& v:f){
                        const double d=cut.eval(add(v,offset));lo=std::min(lo,d);hi=std::max(hi,d);
                    }
                    if(lo>=-epsilon){next.push_back(std::move(p));continue;}
                    if(hi<=epsilon){p.side_mask|=bit;next.push_back(std::move(p));continue;}
                    auto negative=p;
                    negative.solid_cut=clip_polyhedron(p.solid_cut,[&](const Point& v){return -cut.eval(add(v,offset));});
                    p.solid_cut=clip_polyhedron(p.solid_cut,[&](const Point& v){return cut.eval(add(v,offset));});
                    negative.side_mask|=bit;
                    auto reversed=cut;reversed.nx=-reversed.nx;reversed.nz=-reversed.nz;
                    negative.section_cuts.push_back(reversed);p.section_cuts.push_back(cut);
                    // Section planes can graze a lattice edge and leave a
                    // very thin positive-volume wedge with an ordinary
                    // positive-area shared face. Rejecting its volume using
                    // the face-area epsilon leaves a dangling portal on
                    // the adjacent tetra/root. Retain the actual clipped
                    // positive-volume geometry, not a synthetic portal.
                    // Zero-volume fragments, aperture/face-area thresholds,
                    // reciprocal matching and resource limits are unchanged.
                    if(volume(p.solid_cut)>0)next.push_back(std::move(p));
                    if(volume(negative.solid_cut)>0)next.push_back(std::move(negative));
                }
                fragments=std::move(next);
            }
            for(auto& p:fragments){
                p.part=base+6*int(p.side_mask);p.full_volume=volume(p.solid_cut);
                p.min_y=1;p.max_y=0;
                for(const auto& f:p.solid_cut)for(const auto& v:f){p.min_y=std::min(p.min_y,v[1]);p.max_y=std::max(p.max_y,v[1]);}
                p.portals.clear();const auto t=tetra(base);
                for(const auto& f:faces){
                    const Polygon tri{t[f[0]],t[f[1]],t[f[2]]};
                    auto portal=make_portal(r,tri,p.sdf,false);if(!portal)continue;
                    auto poly=clip_polygon(tri,p.sdf);
                    for(const auto i:active){
                        const auto& cut=section_cuts_[i];const bool negative=(p.side_mask&(std::uint32_t(1)<<i))!=0;
                        poly=clip_polygon(poly,[&](const Point& v){return (negative?-1:1)*cut.eval(add(v,offset));});
                    }
                    if(poly.empty()||std::none_of(poly.begin(),poly.end(),[&](const Point& v){return p.sdf(v)>epsilon;}))continue;
                    const auto planes=coplanar_mask(poly,offset);
                    if(blocks(poly,p.sdf,offset,planes))continue;
                    portal->level=offset[1]+minimum_y(poly);
                    portal->side_mask=p.side_mask&~planes;
                    p.portals.push_back(*portal);
                }
                // A splitting plane through the INTERIOR of this tetra
                // has a same-root sibling; a plane on a native face uses
                // the triangular portal above, not a synthetic duplicate.
                for(const auto& face:p.solid_cut){
                    const auto planes=coplanar_mask(face,offset);
                    if(!planes||blocks(face,p.sdf,offset,planes)||
                       std::none_of(face.begin(),face.end(),[&](const Point& v){return p.sdf(v)>epsilon;}))continue;
                    const auto target_mask=p.side_mask^planes;
                    const auto sibling=std::find_if(fragments.begin(),fragments.end(),[&](const Piece& q){return q.side_mask==target_mask;});
                    if(sibling==fragments.end())continue;
                    const int target=base+6*int(target_mask);
                    if(std::any_of(p.portals.begin(),p.portals.end(),[&](const Portal& q){return q.direct_part==target;}))continue;
                    p.portals.push_back(Portal{{},r,offset[1]+minimum_y(face),0,target});
                }
            }
            for(auto& p:fragments)out.push_back(std::move(p));
        }
        block_local_faces(out,offset);return out;
    }
    bool observe_section_cuts(const Piece& p,double activation){
        using namespace implicit_geometry;
        const Point offset{double(p.root[0]),double(p.root[1]),double(p.root[2])};
        const double ceiling=ceiling_m();
        for(std::size_t i=0;i<section_cuts_.size();++i){
            const auto& cut=section_cuts_[i];
            if(p.full&&!cut.local_face)continue;
            const auto sdf=face_sdf(p);
            for(const auto& f:cut_facets(p)){
                const auto wet=aperture(f,cut,sdf,offset);
                if(wet.empty())continue; // remote coplanar water is NOT an outlet
                const auto reject=[&](const char* why,const Point& v){
                    const auto w=add(v,offset);
                    failure_={why,int(i),p.root,w,cut.across(w),activation,p.part,cut.left,cut.right,cut.bottom};return false;
                };
                // A measured bank must actually be dry up to H. Check
                // the clipped endpoint itself, including a bank exactly
                // on a native face (not just the original face vertices).
                for(const auto& v:wet){
                    const auto w=add(v,offset);
                    if(w[1]<cut.bottom-0.125)return reject("CUT_BELOW_BOTTOM",v);
                }
                for(const double endpoint:{-cut.left,cut.right}){
                    if(cut.joined_face)continue;
                    Polygon edge;
                    for(const auto& v:wet)if(std::abs(cut.across(add(v,offset))-endpoint)<=epsilon)unique_push(edge,v);
                    // The endpoint can have only a dry bed vertex and
                    // a wet ceiling vertex. Its interior still carries
                    // positive free area; test the segment, not just vertices.
                    for(const auto& a:edge)for(const auto& b:edge){
                        const auto v=mul(add(a,b),0.5);
                        if(v[1]+offset[1]<ceiling-epsilon&&sdf(v)>epsilon)
                            return reject(endpoint<0?"CUT_OUTSIDE_LEFT_BANK":"CUT_OUTSIDE_RIGHT_BANK",v);
                    }
                }
                // Reachability from the reverse (downstream) side proves
                // a bypass/merge at this height; do not double-own water
                // or export through an internal seam.
                if(cut.local_face ? cut.eval(add(offset,{.5,.5,.5}))<0 : (p.side_mask&(std::uint32_t(1)<<i))!=0)
                    return reject("CUT_BYPASS_REACHED",wet.front());
                cut_areas_[i]+=area(wet);
                for(std::size_t j=2;j<wet.size();++j){
                    if(norm2(cross(sub(wet[j-1],wet[0]),sub(wet[j],wet[0])))<=epsilon*epsilon)continue;
                    auto& record=cut_faces_[i];
                    if(record.size()>=7*65536)return reject("CUT_FACE_LIMIT",wet.front());
                    for(const auto& v:{wet[0],wet[j-1],wet[j]}){
                        const auto w=add(v,offset);
                        record.push_back(cut.across(w));record.push_back(w[1]);
                    }
                    record.push_back(activation);
                }
            }
        }
        return true;
    }
    RootData* load(const Root& r){
        using namespace implicit_geometry;
        const auto found=roots_.find(r);
        if(found!=roots_.end())return &found->second;
        if(!inside(r))return nullptr;
        if(roots_.size()>=limits_.roots){state_=State::ResourceLimit;return nullptr;}
        const Sdf16Capture c{origin_,size_,revision_,true,bytes_};
        const auto field=c.read(r,revision_);++metrics_.root_reads;
        if(!field.available){state_=State::Unknown;return nullptr;}
        if(std::any_of(field.corners.begin(),field.corners.end(),[](float v){return !std::isfinite(v);})){
            failure_={"NONFINITE_FIELD",-1,r};state_=State::Invalid;return nullptr;
        }
        const auto [lo,hi]=std::minmax_element(field.corners.begin(),field.corners.end());
        if(*hi<=0)++metrics_.solid_roots;
        else if(*lo>0)++metrics_.free_roots;
        else {++metrics_.mixed_roots;if(non_affine(field))++metrics_.non_affine_roots;}
        RootData data{section_pieces(r,field)};
        if(data.pieces.size()>limits_.parts-metrics_.generated_parts){state_=State::ResourceLimit;return nullptr;}
        metrics_.generated_parts+=data.pieces.size();
        return &roots_.emplace(r,std::move(data)).first->second;
    }
    bool push(Event e){
        if(queue_.size()>=limits_.events){state_=State::ResourceLimit;return false;}
        queue_.push(std::move(e));metrics_.queue_peak=std::max(metrics_.queue_peak,queue_.size());return true;
    }
    bool live(std::uint64_t revision,std::uint64_t generation,bool available){
        if(state_==State::Cancelled||state_==State::Stale||state_==State::Invalid||state_==State::ResourceLimit||state_==State::SeedBlocked)return false;
        if(revision!=revision_||generation!=generation_){state_=State::Stale;return false;}
        if(!available){state_=State::Unknown;return false;}
        return state_!=State::Unknown;
    }
    bool approved_cut(const Event& e){
        if(!cuts_||e.seed_part!=-2||e.portal_level<double(cuts_->lowest_ticks)/16)return false;
        const bool left=e.target[0]==cuts_->x_min-1;
        if(!left&&e.target[0]!=cuts_->x_max)return false;
        const int plane=left?cuts_->x_min:cuts_->x_max;
        for(const auto& v:e.face)if(v[0]!=plane||v[2]<cuts_->z_min||v[2]>cuts_->z_max)return false;
        if(left)++metrics_.cut_left;else ++metrics_.cut_right;
        return true;
    }
    static bool valid_ceiling(std::int64_t h){return h>=INT32_MIN&&h<=INT32_MAX;}
public:
    ImplicitBasin(const Sdf16Capture& c,std::uint64_t generation,Point seed,std::int64_t ceiling_ticks)
        :ImplicitBasin(c,generation,seed,ceiling_ticks,Limits{}){}
    ImplicitBasin(const Sdf16Capture& c,std::uint64_t generation,Point seed,std::int64_t ceiling_ticks,Limits limits,std::optional<OutletCuts> cuts=std::nullopt,std::vector<SectionCut> section_cuts={},double terminal_m=std::numeric_limits<double>::quiet_NaN())
        :limits_(limits),cuts_(cuts),section_cuts_(std::move(section_cuts)),origin_(c.origin),size_(c.size),seed_(seed),revision_(c.revision),generation_(generation),ceiling_ticks_(ceiling_ticks),terminal_m_(terminal_m){
        using namespace implicit_geometry;
        if(!c.available){state_=State::Unknown;return;}
        if(!generation||!valid_ceiling(ceiling_ticks)||!limits_.roots||!limits_.parts||!limits_.events||
           limits_.samples>implicit_root_limit||limits_.roots>implicit_root_limit||limits_.parts>1048576||limits_.events>4194304||!shape(c,limits_.samples))return;
        if(cuts_&&(cuts_->x_min!=origin_[0]||std::int64_t(cuts_->x_max)!=std::int64_t(origin_[0])+size_[0]-1||
            cuts_->z_min>=cuts_->z_max||cuts_->z_min<origin_[2]||std::int64_t(cuts_->z_max)>=std::int64_t(origin_[2])+size_[2]||
            !valid_ceiling(cuts_->lowest_ticks)||cuts_->lowest_ticks>=ceiling_ticks_))return;
        if(section_cuts_.size()>16||(!section_cuts_.empty()&&cuts_))return;
        if(!std::isnan(terminal_m_)&&(section_cuts_.empty()||!std::isfinite(terminal_m_)||
            terminal_m_<=double(ceiling_ticks_-1)/16.0||terminal_m_>double(ceiling_ticks_)/16.0))return;
        for(const auto& cut:section_cuts_){
            if(cut.joined_face&&!cut.local_face)return;
            if(cut.local_face&&!((std::abs(cut.nx)==1&&cut.nz==0&&std::floor(cut.x)==cut.x)||(std::abs(cut.nz)==1&&cut.nx==0&&std::floor(cut.z)==cut.z)))return;
            if(!std::isfinite(cut.x)||!std::isfinite(cut.z)||!std::isfinite(cut.nx)||!std::isfinite(cut.nz)||!std::isfinite(cut.left)||!std::isfinite(cut.right)||!std::isfinite(cut.bottom)||
               std::abs(cut.nx*cut.nx+cut.nz*cut.nz-1)>1e-5||cut.left<=0||cut.right<=0)return;
            // Every measured bank must be contained in the actual SDF
            // observation, regardless of the width of the aperture.
            for(const double u:{-cut.left,cut.right}){
                const Point bank{cut.x-u*cut.nz,0,cut.z+u*cut.nx};
                if(bank[0]<origin_[0]||bank[0]>double(origin_[0])+size_[0]-1||
                   bank[2]<origin_[2]||bank[2]>double(origin_[2])+size_[2]-1){
                    failure_={"CUT_EXTENT_UNOBSERVED",int(&cut-section_cuts_.data()),{},bank,u};return;
                }
            }
        }
        // Two separate saddles may share a plane. Reject only overlapping
        // coplanar apertures (including opposite-facing duplicate cuts).
        for(std::size_t i=0;i<section_cuts_.size();++i)for(std::size_t j=0;j<i;++j){
            const auto& a=section_cuts_[i];const auto& b=section_cuts_[j];
            const bool parallel=(std::abs(a.nx-b.nx)<epsilon&&std::abs(a.nz-b.nz)<epsilon)||
                                (std::abs(a.nx+b.nx)<epsilon&&std::abs(a.nz+b.nz)<epsilon);
            if(!parallel||std::abs(a.eval({b.x,0,b.z}))>=epsilon)continue;
            const double l=a.across({b.x+b.left*b.nz,0,b.z-b.left*b.nx});
            const double r=a.across({b.x-b.right*b.nz,0,b.z+b.right*b.nx});
            const double overlap=std::min(a.right,std::max(l,r))-std::max(-a.left,std::min(l,r));
            if(a.joined_face&&b.joined_face?overlap>epsilon:overlap>=-epsilon)return;
        }
        cut_areas_.resize(section_cuts_.size(),0.0);
        cut_faces_.resize(section_cuts_.size());
        Root root{};Point local{};
        for(int i=0;i<3;++i){
            if(!std::isfinite(seed[i])||seed[i]<double(origin_[i])||seed[i]>=double(origin_[i])+size_[i]-1)return;
            root[i]=int(std::floor(seed[i]));local[i]=seed[i]-root[i];
        }
        bytes_.assign(c.bytes.begin(),c.bytes.end());state_=State::Pending;
        const auto* data=load(root);if(!data)return;
        for(const auto& p:data->pieces){
            if(!p.full&&(!contains_tetra(local,p.tetra_part())||p.sdf(local)<=0))continue;
            if(std::any_of(p.section_cuts.begin(),p.section_cuts.end(),[&](const auto& cut){return cut.eval(seed)<-epsilon;}))continue;
            // Descend within the initial convex free piece; do not nominate a
            // disconnected lower region as the seed.
            push(Event{double(root[1])+p.min_y,root,{},p.part});return;
        }
        state_=State::SeedBlocked;
    }
    State state()const{return state_;}
    const Failure& failure()const{return failure_;}
    Sdf16Capture retained_capture()const{return {origin_,size_,revision_,state_==State::Ready,bytes_};}
    const Point& seed_position()const{return seed_;}
    bool partitioned()const{return cuts_.has_value()||!section_cuts_.empty();}
    const auto& section_cuts()const{return section_cuts_;}
    bool legacy_cuts()const{return cuts_.has_value();}
    const std::vector<double>& section_cut_areas()const{return cut_areas_;}
    const std::vector<std::vector<double>>& section_cut_faces()const{return cut_faces_;}
    std::uint64_t generation()const{return generation_;}
    const Metrics& metrics()const{return metrics_;}
    std::int64_t ceiling_ticks()const{return ceiling_ticks_;}
    double ceiling_m()const{return std::isnan(terminal_m_)?double(ceiling_ticks_)/16.0:terminal_m_;}
    double settled_level()const{return settled_level_;}
    std::optional<Boundary> boundary()const{return state_==State::CaptureRequired?boundary_:std::nullopt;}
    const std::vector<std::pair<Root,int>>& settled()const{return settled_;}
    const Piece* piece(const Root& r,int part)const{
        const auto it=roots_.find(r);if(it==roots_.end())return nullptr;
        for(const auto& p:it->second.pieces)if(p.part==part)return &p;
        return nullptr;
    }
    double next_level()const{return queue_.empty()?std::numeric_limits<double>::infinity():queue_.top().activation;}
    void cancel(){state_=State::Cancelled;boundary_.reset();}
    // At most one settled convex piece per queue event, ordered by minimax elevation.
    // An exterior portal enters the same queue; it is never a discovered mouth.
    std::size_t advance(std::uint64_t revision,std::uint64_t generation,bool available,std::size_t budget,int time_us){
        if(!live(revision,generation,available)||state_!=State::Pending||!budget||time_us<=0)return 0;
        const auto start=std::chrono::steady_clock::now();
        std::size_t work=0;
        while(state_==State::Pending&&work<budget){
            if(queue_.empty()||queue_.top().activation>=ceiling_m()){state_=State::Ready;break;}
            const auto e=queue_.top();
            if(!inside(e.target)){
                if(approved_cut(e)){queue_.pop();++work;++metrics_.queue_pops;continue;}
                boundary_=Boundary{e.target,e.face,e.activation};state_=State::CaptureRequired;break;
            }
            queue_.pop();++work;++metrics_.queue_pops;
            auto* data=load(e.target);
            if(!data)break;
            Piece* hit=nullptr;
            for(auto& p:data->pieces){
                if(e.seed_part!=-2?p.part==e.seed_part:
                   std::any_of(p.portals.begin(),p.portals.end(),[&](const Portal& q){return q.direct_part==-2&&q.key==e.face&&q.side_mask==e.side_mask;})){
                    // An internal face is shared by exactly two pieces. The
                    // already-settled piece is the sender, not the recipient.
                    if(std::isfinite(p.activation))continue;
                    hit=&p;break;
                }
            }
            if(hit){
                if(!section_cuts_.empty()&&!observe_section_cuts(*hit,e.activation)){state_=State::Invalid;break;}
                hit->prepare_curve();
                hit->activation=e.activation;settled_level_=e.activation;
                settled_.emplace_back(hit->root,hit->part);++metrics_.settled_parts;
                for(const auto& p:hit->portals)if(!push(Event{std::max(e.activation,p.level),p.target,p.key,p.direct_part,p.level,p.side_mask}))break;
            }else{
                // A positive shared face must have a reciprocal free piece.
                bool matched=false;
                for(const auto& p:data->pieces)if(e.seed_part!=-2?p.part==e.seed_part:
                    std::any_of(p.portals.begin(),p.portals.end(),[&](const Portal& q){return q.direct_part==-2&&q.key==e.face&&q.side_mask==e.side_mask;})){matched=true;break;}
                if(!matched){failure_={"RECIPROCAL_PORTAL_MISSING",-1,e.target,{},0,e.activation,e.seed_part,0,0,0,e.face};state_=State::Invalid;break;}
            }
            if(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count()>=time_us)break;
        }
        return work;
    }
    // Raise only after the current sublevel has been exhausted. Previously
    // settled parts and deferred portals are retained, with no repeated SDF reads.
    bool raise(std::int64_t ceiling,std::uint64_t revision,std::uint64_t generation,bool available){
        if(!section_cuts_.empty()||!live(revision,generation,available)||state_!=State::Ready||!valid_ceiling(ceiling)||ceiling<=ceiling_ticks_)return false;
        ceiling_ticks_=ceiling;state_=State::Pending;return true;
    }
    // The caller captures a larger envelope. Compare ALL previously captured
    // sample bytes, not just consumed roots, before resuming the same frontier.
    bool extend(const Sdf16Capture& c,std::uint64_t generation){
        // Finite sections are world-space interfaces, independent of the capture box.
        // Their already sampled endpoints and all settled fragments remain identical.
        // The legacy box-defined outlet cuts cannot be extended.
        if(cuts_||!live(c.revision,generation,c.available)||state_!=State::CaptureRequired||!boundary_||!shape(c,limits_.samples))return false;
        for(int a=0;a<3;++a){
            if(c.origin[a]>origin_[a]||std::int64_t(c.origin[a])+c.size[a]<std::int64_t(origin_[a])+size_[a]||
                boundary_->target[a]<c.origin[a]||std::int64_t(boundary_->target[a])>=std::int64_t(c.origin[a])+c.size[a]-1)return false;
        }
        for(int z=origin_[2];z<origin_[2]+size_[2];++z)for(int x=origin_[0];x<origin_[0]+size_[0];++x){
            const auto a=offset(origin_,size_,x,origin_[1],z),b=offset(c.origin,c.size,x,origin_[1],z);
            if(!std::equal(bytes_.begin()+std::ptrdiff_t(a),bytes_.begin()+std::ptrdiff_t(a+2*std::size_t(size_[1])),c.bytes.begin()+std::ptrdiff_t(b))){
                state_=State::Stale;return false;
            }
        }
        bytes_.assign(c.bytes.begin(),c.bytes.end());origin_=c.origin;size_=c.size;boundary_.reset();++metrics_.expansions;state_=State::Pending;return true;
    }
    // Connected volume, not the sum of every empty region below H. Strict
    // activation avoids counting a second basin at a zero-area saddle.
    // Partial observations are deliberately not returned as a final profile.
    std::optional<Profile> profile(const char** reason=nullptr)const{
        const auto fail=[reason](const char* code)->std::optional<Profile>{if(reason)*reason=code;return {};};
        if(reason)*reason="OK";
        if(state_!=State::Ready||settled_.empty())return fail("PROFILE_NOT_READY_OR_EMPTY");
        const auto* first=piece(settled_.front().first,settled_.front().second);
        if(!first)return fail("PROFILE_MISSING_PIECE");
        const auto floor=std::int64_t(std::floor(first->activation*16));
        if(ceiling_ticks_<=floor||ceiling_ticks_-floor>=512)return fail("PROFILE_HEIGHT_RANGE");
        const auto count=std::size_t(ceiling_ticks_-floor+1);
        std::vector<long double> delta(count,0);
        for(const auto& id:settled_){
            const auto* p=piece(id.first,id.second);if(!p)return fail("PROFILE_MISSING_PIECE");
            const auto begin=std::max(floor+1,std::int64_t(std::floor(p->activation*16))+1);
            if(begin>ceiling_ticks_)continue;
            const auto end=std::min(ceiling_ticks_,std::max(begin,std::int64_t(std::ceil((p->root[1]+p->max_y)*16))));
            long double prior=0;
            for(auto h=begin;h<=end;++h){
                const long double v=(h==ceiling_ticks_&&ceiling_m()!=double(h)/16.0)?p->below(ceiling_m()):p->below_tick(h);
                delta[std::size_t(h-floor)]+=v-prior;prior=v;
            }
        }
        Profile out;out.floor_ticks=floor;out.ceiling_ticks=ceiling_ticks_;out.terminal_m=terminal_m_;
        long double total=0;
        for(auto d:delta){
            total+=d;
            if(!std::isfinite(total)||total<0||total>static_cast<long double>(implicit_root_limit))return fail("PROFILE_VOLUME_INVALID_OR_ROOT_LIMIT");
            const auto ml=implicit_volume_ml(total);
            if(!out.ml.empty()&&ml<out.ml.back())return fail("PROFILE_NOT_MONOTONE");
            out.ml.push_back(ml);
        }
        if(out.ml.back()<=0)return fail("PROFILE_ZERO_VOLUME");
        return out;
    }
};
}
