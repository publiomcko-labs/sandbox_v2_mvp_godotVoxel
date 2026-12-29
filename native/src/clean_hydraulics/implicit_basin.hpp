#pragma once
#include "implicit_basin_geometry.hpp"
#include "implicit_limits.hpp"
#include <chrono>
#include <queue>
#include <tuple>

namespace sandbox::clean_hydraulics {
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
    // Vertical observation cut at a measured transverse mouth. A closed
    // half-space clips actual affine SDF pieces; it is not a terrain wall.
    struct SectionCut {
        double x=0,z=0,nx=0,nz=0,left=0,right=0,bottom=0;
        double eval(const Point& world)const{return -(world[0]-x)*nx-(world[2]-z)*nz;}
        double across(const Point& world)const{return -(world[0]-x)*nz+(world[2]-z)*nx;}
    };
    struct Portal {
        Face key{};
        Root target{};
        double level=0;
    };
    struct Piece {
        Root root{};
        int part=-1; // -1 means one full native cube
        bool full=false;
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
    };
private:
    struct RootData { std::vector<Piece> pieces; };
    struct Event {
        double activation=0;
        Root target{};
        Face face{};
        int seed_part=-2; // -2 is a shared-face event
        double portal_level=std::numeric_limits<double>::infinity();
        // Deterministic ordering across work budgets and capture extension.
        bool operator>(const Event& b)const{
            return std::tie(activation,target,seed_part,face)>std::tie(b.activation,b.target,b.seed_part,b.face);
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
    // Recompute all portal polygons after clipping. Keep original triangular
    // keys for reciprocal matching; a facet lying ON an outlet is exported,
    // never traversed into an unowned downstream component.
    std::vector<Piece> section_pieces(const Root& r,const FieldCell& field)const{
        using namespace implicit_geometry;
        if(section_cuts_.empty())return pieces_for_field(r,field);
        const Point offset{double(r[0]),double(r[1]),double(r[2])};
        std::vector<SectionCut> active;
        for(const auto& cut:section_cuts_){
            double lo=std::numeric_limits<double>::infinity(),hi=-lo;
            for(int x:{0,1})for(int z:{0,1}){
                const double h=cut.eval({offset[0]+x,offset[1],offset[2]+z});lo=std::min(lo,h);hi=std::max(hi,h);
            }
            if(hi<=0)return {};
            // Equality matters: a shared root face may be the outlet itself.
            if(lo<=epsilon)active.push_back(cut);
        }
        auto pieces=pieces_for_field(r,field,!active.empty());
        if(active.empty())return pieces;
        std::vector<Piece> out;
        for(auto& p:pieces){
            for(const auto& cut:active)p.solid_cut=clip_polyhedron(p.solid_cut,[&](const Point& v){return cut.eval(add(v,offset));});
            p.full_volume=volume(p.solid_cut);if(p.full_volume<=epsilon)continue;
            p.section_cuts=active;
            p.min_y=1;p.max_y=0;
            for(const auto& f:p.solid_cut)for(const auto& v:f){p.min_y=std::min(p.min_y,v[1]);p.max_y=std::max(p.max_y,v[1]);}
            p.portals.clear();const auto t=tetra(p.part);
            for(const auto& f:faces){
                const Polygon tri{t[f[0]],t[f[1]],t[f[2]]};
                auto portal=make_portal(r,tri,p.sdf,false);if(!portal)continue;
                auto poly=clip_polygon(tri,p.sdf);
                for(const auto& cut:active)poly=clip_polygon(poly,[&](const Point& v){return cut.eval(add(v,offset));});
                if(poly.empty()||area(poly)<=epsilon||std::none_of(poly.begin(),poly.end(),[&](const Point& v){return p.sdf(v)>epsilon;}))continue;
                bool on_cut=false;
                for(const auto& cut:active)if(std::all_of(poly.begin(),poly.end(),[&](const Point& v){return std::abs(cut.eval(add(v,offset)))<=epsilon;})){on_cut=true;break;}
                if(on_cut)continue;
                portal->level=offset[1]+minimum_y(poly);p.portals.push_back(*portal);
            }
            out.push_back(std::move(p));
        }
        return out;
    }
    bool observe_section_cuts(const Piece& p,double activation){
        using namespace implicit_geometry;
        const Point offset{double(p.root[0]),double(p.root[1]),double(p.root[2])};
        const double ceiling=double(ceiling_ticks_)/16;
        for(std::size_t i=0;i<section_cuts_.size();++i){
            const auto& cut=section_cuts_[i];
            for(const auto& f:p.solid_cut){
                if(!std::all_of(f.begin(),f.end(),[&](const Point& v){return std::abs(cut.eval(add(v,offset)))<=epsilon;}))continue;
                const auto wet=clip_polygon(f,[&](const Point& v){return ceiling-offset[1]-v[1];});
                if(wet.empty()||std::none_of(wet.begin(),wet.end(),[&](const Point& v){return p.sdf(v)>epsilon;}))continue;
                // A wet cut outside the measured dry banks or below the
                // measured mouth is an unapproved opening, not a wall.
                for(const auto& v:wet){const auto w=add(v,offset);const auto u=cut.across(w);
                    const char* why=u< -cut.left-0.125?"CUT_OUTSIDE_LEFT_BANK":u>cut.right+0.125?"CUT_OUTSIDE_RIGHT_BANK":w[1]<cut.bottom-0.125?"CUT_BELOW_BOTTOM":nullptr;
                    if(why){failure_={why,int(i),p.root,w,u,activation,p.part,cut.left,cut.right,cut.bottom};return false;}
                }
                cut_areas_[i]+=area(wet);
                for(std::size_t j=2;j<wet.size();++j){
                    if(norm2(cross(sub(wet[j-1],wet[0]),sub(wet[j],wet[0])))<=epsilon*epsilon)continue;
                    auto& record=cut_faces_[i];
                    if(record.size()>=7*65536){failure_={"CUT_FACE_LIMIT",int(i),p.root,{},0,activation,p.part,cut.left,cut.right,cut.bottom};return false;}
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
    ImplicitBasin(const Sdf16Capture& c,std::uint64_t generation,Point seed,std::int64_t ceiling_ticks,Limits limits,std::optional<OutletCuts> cuts=std::nullopt,std::vector<SectionCut> section_cuts={})
        :limits_(limits),cuts_(cuts),section_cuts_(std::move(section_cuts)),origin_(c.origin),size_(c.size),seed_(seed),revision_(c.revision),generation_(generation),ceiling_ticks_(ceiling_ticks){
        using namespace implicit_geometry;
        if(!c.available){state_=State::Unknown;return;}
        if(!generation||!valid_ceiling(ceiling_ticks)||!limits_.roots||!limits_.parts||!limits_.events||
           limits_.samples>implicit_root_limit||limits_.roots>implicit_root_limit||limits_.parts>1048576||limits_.events>4194304||!shape(c,limits_.samples))return;
        if(cuts_&&(cuts_->x_min!=origin_[0]||std::int64_t(cuts_->x_max)!=std::int64_t(origin_[0])+size_[0]-1||
            cuts_->z_min>=cuts_->z_max||cuts_->z_min<origin_[2]||std::int64_t(cuts_->z_max)>=std::int64_t(origin_[2])+size_[2]||
            !valid_ceiling(cuts_->lowest_ticks)||cuts_->lowest_ticks>=ceiling_ticks_))return;
        if(section_cuts_.size()>16||(!section_cuts_.empty()&&cuts_))return;
        for(const auto& cut:section_cuts_){
            if(!std::isfinite(cut.x)||!std::isfinite(cut.z)||!std::isfinite(cut.nx)||!std::isfinite(cut.nz)||!std::isfinite(cut.left)||!std::isfinite(cut.right)||!std::isfinite(cut.bottom)||
               std::abs(cut.nx*cut.nx+cut.nz*cut.nz-1)>1e-5||cut.left<=0||cut.right<=0||cut.eval(seed)<=epsilon)return;
            // Wider measured banks must be contained in the actual SDF
            // observation, not accepted merely by raising a numeric cap.
            for(const double u:{-cut.left,cut.right}){
                if(std::abs(u)<=32)continue;
                const Point bank{cut.x-u*cut.nz,0,cut.z+u*cut.nx};
                if(bank[0]<origin_[0]||bank[0]>double(origin_[0])+size_[0]-1||
                   bank[2]<origin_[2]||bank[2]>double(origin_[2])+size_[2]-1){
                    failure_={"CUT_EXTENT_UNOBSERVED",int(&cut-section_cuts_.data()),{},bank,u};return;
                }
            }
        }
        // Coincident outward planes would count the same facet twice.
        for(std::size_t i=0;i<section_cuts_.size();++i)for(std::size_t j=0;j<i;++j){
            const auto& a=section_cuts_[i];const auto& b=section_cuts_[j];
            if(std::abs(a.nx-b.nx)<epsilon&&std::abs(a.nz-b.nz)<epsilon&&
               std::abs(a.eval({b.x,0,b.z}))<epsilon)return;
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
            if(!p.full&&(!contains_tetra(local,p.part)||p.sdf(local)<=0))continue;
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
    const std::vector<double>& section_cut_areas()const{return cut_areas_;}
    const std::vector<std::vector<double>>& section_cut_faces()const{return cut_faces_;}
    std::uint64_t generation()const{return generation_;}
    const Metrics& metrics()const{return metrics_;}
    std::int64_t ceiling_ticks()const{return ceiling_ticks_;}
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
            if(queue_.empty()||queue_.top().activation>=double(ceiling_ticks_)/16){state_=State::Ready;break;}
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
                   std::any_of(p.portals.begin(),p.portals.end(),[&](const Portal& q){return q.key==e.face;})){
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
                for(const auto& p:hit->portals)if(!push(Event{std::max(e.activation,p.level),p.target,p.key,-2,p.level}))break;
            }else{
                // A positive shared face must have a reciprocal free piece.
                bool matched=false;
                for(const auto& p:data->pieces)if(e.seed_part!=-2?p.part==e.seed_part:
                    std::any_of(p.portals.begin(),p.portals.end(),[&](const Portal& q){return q.key==e.face;})){matched=true;break;}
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
        if(partitioned()||!live(c.revision,generation,c.available)||state_!=State::CaptureRequired||!boundary_||!shape(c,limits_.samples))return false;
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
                const long double v=p->below_tick(h);
                delta[std::size_t(h-floor)]+=v-prior;prior=v;
            }
        }
        Profile out;out.floor_ticks=floor;out.ceiling_ticks=ceiling_ticks_;
        long double total=0;
        for(auto d:delta){
            total+=d;
            if(!std::isfinite(total)||total<0||total>static_cast<long double>(implicit_root_limit))return fail("PROFILE_VOLUME_INVALID_OR_ROOT_LIMIT");
            const auto ml=std::llround(total*1000000.0L);
            if(!out.ml.empty()&&ml<out.ml.back())return fail("PROFILE_NOT_MONOTONE");
            out.ml.push_back(ml);
        }
        if(out.ml.back()<=0)return fail("PROFILE_ZERO_VOLUME");
        return out;
    }
};
}
