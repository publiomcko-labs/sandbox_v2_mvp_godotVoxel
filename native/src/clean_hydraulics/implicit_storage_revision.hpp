#pragma once
#include "implicit_basin_view.hpp"
#include "implicit_wet_partition.hpp"
#include <set>
#include <memory>
#include <string_view>

// Opt-in experimental retained storage. The patch is not a new basin
// discovery: preserve the fast equivalent-boundary proof. Otherwise solve
// the edited graph against retained exterior pieces, rooted in the actual
// seed. Rebuild only local geometry and update affected scalar contributions.
namespace sandbox::clean_hydraulics {
class ImplicitStorageRevision {
    using B=ImplicitBasin;
    using Root=B::Root;
    using Face=B::Face;
    using Piece=B::Piece;
    using Point=B::Point;
    using Pieces=std::map<Root,std::vector<Piece>>;
    using Delta=std::map<std::int64_t,long double>;
    static constexpr double inf=std::numeric_limits<double>::infinity();
    static constexpr std::size_t max_patch_roots=3072,max_terminals=1024,max_exterior_parts=32768;
    static constexpr int max_lower_growth=12;
    struct Edge {std::size_t target;double level;};
    struct Terminal {Face face;Root outside;std::size_t node;double level;std::uint32_t mask=0;};
    struct Graph {
        std::vector<Piece> pieces;
        std::vector<std::vector<Edge>> edges;
        std::vector<Terminal> terminals;
        std::optional<std::size_t> seed;
        double seed_level=inf;
        bool valid=false,seed_blocked=false,cut_aware=false;
        std::vector<double> distances(const std::vector<std::pair<std::size_t,double>>& sources,double cap)const{
            using Q=std::pair<double,std::size_t>;
            std::priority_queue<Q,std::vector<Q>,std::greater<Q>> q;
            std::vector<double> d(edges.size(),inf);
            for(const auto& [i,v]:sources)if(v<cap&&v<d[i]){d[i]=v;q.emplace(v,i);}
            while(!q.empty()){
                const auto [level,i]=q.top();q.pop();if(level!=d[i])continue;
                for(const auto& e:edges[i]){
                    const auto v=std::max(level,e.level);
                    if(v<cap&&v<d[e.target]){d[e.target]=v;q.emplace(v,e.target);}
                }
            }
            return d;
        }
        void connect(std::size_t a,std::size_t b,double h){edges[a].push_back({b,h});edges[b].push_back({a,h});}
        std::vector<std::size_t> boundary_nodes()const{
            std::vector<std::size_t> out;for(const auto& t:terminals)out.push_back(t.node);
            if(seed)out.push_back(*seed);
            return out;
        }
    };
    Root origin_{},size_{};
    Point seed_{};
    std::uint64_t revision_=0,generation_=0;
    std::int64_t ceiling_=0;
    double terminal_m_=std::numeric_limits<double>::quiet_NaN();
    std::vector<std::uint8_t> bytes_;
    Pieces pieces_;
    Delta delta_;
    B::Profile profile_;
    std::vector<B::SectionCut> retained_cuts_;
    // Keep the original cut-mask coordinate system in every child.
    // Only cuts with uniquely proven positive aperture are hydraulic
    // outlets of that child; the other planes remain geometric metadata.
    std::vector<std::size_t> owned_cuts_;
    bool inherited_cut_geometry_=false;
    // In-memory identity of the exact split transaction. Only all
    // original sibling controls, with current synchronized receipts,
    // may take part in the inverse operation. Never store the parent.
    struct SplitFamily {std::size_t count;};
    std::shared_ptr<const SplitFamily> split_family_;
    std::size_t split_slot_=0;
    struct CutRecord {
        std::vector<double> areas;
        std::vector<std::vector<double>> faces;
    };
    using CutRecords=std::map<Root,CutRecord>;
    CutRecords cut_records_;
    static bool plane_hits(const B::SectionCut& cut,const Root& o,const Root& s){
        double lo=inf,hi=-inf;
        for(int x:{o[0],o[0]+s[0]-1})for(int z:{o[2],o[2]+s[2]-1}){
            const auto v=cut.eval({double(x),0,double(z)});lo=std::min(lo,v);hi=std::max(hi,v);
        }
        return lo<=implicit_geometry::epsilon&&hi>=-implicit_geometry::epsilon;
    }
    // Exact triangles indexed by native root; only touched roots are replaced.
    static bool record_root(B& worker,const Root& root,const std::vector<Piece>& parts,CutRecords& out){
        bool hit=false;
        for(const auto& cut:worker.section_cuts_)hit|=plane_hits(cut,root,{2,2,2});
        if(!hit)return true;
        std::fill(worker.cut_areas_.begin(),worker.cut_areas_.end(),0.0);
        for(auto& f:worker.cut_faces_)f.clear();
        for(const auto& part:parts)if(!worker.observe_section_cuts(part,part.activation))return false;
        if(std::any_of(worker.cut_areas_.begin(),worker.cut_areas_.end(),[](double a){return a>0;}))
            out.emplace(root,CutRecord{worker.cut_areas_,worker.cut_faces_});
        return true;
    }
    // Reobserve only the narrow lateral strip swept by a bank near the
    // dirty patch. Unchanged vertical cells use the retained SDF; no
    // exterior terrain capture. Reject any new blocked facet outside the
    // patch, so the existing exterior graph is still authoritative.
    bool widen_banks(const Sdf16Capture& f,std::vector<B::SectionCut>& cuts,std::size_t& widened)const{
        using namespace implicit_geometry;
        const auto old=field();
        struct Interval {double lo,hi;bool local;};
        for(auto& cut:cuts)for(int side:{-1,1}){
            const double bank=side<0?cut.left:cut.right;
            const auto point=[&](double u){return Point{cut.x-side*u*cut.nz,0,cut.z+side*u*cut.nx};};
            const auto in_patch_xz=[&](const Point& p){
                return p[0]>=f.origin[0]&&p[0]<=f.origin[0]+f.size[0]-1&&
                       p[2]>=f.origin[2]&&p[2]<=f.origin[2]+f.size[2]-1;
            };
            if(!in_patch_xz(point(bank)))continue;
            // Limit the observation to this edit's local envelope; there
            // is no arbitrary extension of a cut into unobserved terrain.
            double end=bank;
            for(int step=1;step<=128;++step){
                const double u=bank+double(step)/16;
                if(!in_patch_xz(point(u)))break;
                end=u;
            }
            if(end<=bank+epsilon)continue;
            auto trial=cut;
            (side<0?trial.left:trial.right)=end;
            B worker({trial},ceiling_,terminal_m_);
            const auto a=point(std::max(0.0,bank-0.125)),b=point(end);
            Root lo{int(std::floor(std::min(a[0],b[0])))-1,origin_[1],int(std::floor(std::min(a[2],b[2])))-1};
            Root hi{int(std::ceil(std::max(a[0],b[0])))+1,int(std::ceil(cap())),int(std::ceil(std::max(a[2],b[2])))+1};
            for(int i=0;i<3;++i){lo[i]=std::max(lo[i],origin_[i]);hi[i]=std::min(hi[i],origin_[i]+size_[i]-1);}
            std::vector<Interval> intervals;
            std::size_t visits=0;
            for(int z=lo[2];z<hi[2];++z)for(int x=lo[0];x<hi[0];++x)for(int y=lo[1];y<hi[1];++y){
                const Root root{x,y,z};
                if(!plane_hits(cut,root,{2,2,2}))continue;
                if(++visits>max_patch_roots)return false;
                const bool local=inside(root,f.origin,f.size);
                const auto& capture=local?f:old;
                const auto cell=capture.read(root,capture.revision);
                if(!cell.available)return false;
                const Point offset{double(x),double(y),double(z)};
                for(const auto& part:worker.section_pieces(root,cell)){
                    for(const auto& face:B::cut_facets(part)){
                        auto wet=worker.aperture(face,trial,B::face_sdf(part),offset);
                        if(wet.empty())continue;
                        double low=inf,high=-inf;
                        for(const auto& v:wet){const auto u=side*cut.across(add(v,offset));low=std::min(low,u);high=std::max(high,u);}
                        if(high<=bank+epsilon||low>=end-epsilon)continue;
                        intervals.push_back({low,high,local});
                    }
                }
            }
            double wet_end=bank;
            // Include only the connected continuation of the existing
            // aperture, never a separate lower saddle across a dry gap.
            std::sort(intervals.begin(),intervals.end(),[](const auto& lhs,const auto& rhs){return lhs.lo<rhs.lo;});
            for(const auto& interval:intervals){
                if(interval.lo>wet_end+epsilon)break;
                wet_end=std::max(wet_end,interval.hi);
            }
            if(wet_end<=bank+epsilon)continue;
            // Require a positive dry strip after the exact affine wet end.
            // If no dry bank fits, keep the old geometry pending.
            const double next=wet_end+1.0/16;
            if(next>end-epsilon)return false;
            for(const auto& interval:intervals){
                if(interval.lo>wet_end+epsilon&&interval.lo<=next+epsilon)return false;
                if(!interval.local&&interval.lo<next-epsilon&&interval.hi>bank+epsilon)return false;
            }
            (side<0?cut.left:cut.right)=next;
            ++widened;
        }
        // A new extent cannot overlap another coplanar interface.
        for(std::size_t i=0;i<cuts.size();++i)for(std::size_t j=0;j<i;++j){
            const auto& a=cuts[i];const auto& b=cuts[j];
            if(std::abs(a.nx*b.nz-a.nz*b.nx)>epsilon||std::abs(a.eval({b.x,0,b.z}))>epsilon)continue;
            const auto l=a.across({b.x+b.left*b.nz,0,b.z-b.left*b.nx});
            const auto r=a.across({b.x-b.right*b.nz,0,b.z+b.right*b.nx});
            if(std::max(-a.left,std::min(l,r))<=std::min(a.right,std::max(l,r))+epsilon)return false;
        }
        return true;
    }
    std::optional<implicit_wet_partition::State> partition_;
    // Transaction-only candidates. The pre-edit parent is never published
    // as a valid profile at the new epoch when its cap component separates.
    std::vector<ImplicitStorageRevision> network_children_;
    std::vector<std::int64_t> network_child_stocks_;
    std::optional<double> network_wet_sill_;
    bool wet_saddle_child_=false; // finite interface: edits require a new joint proof
public:
    struct WetLink {std::size_t a,b,ca,cb;double sill;bool closed;};
private:
    using WetColumn=std::array<int,2>;
    using WetColumns=std::map<WetColumn,std::size_t>;
    static WetColumn wet_column(const Root& root){return {root[0],root[2]};}
    struct WetFamily {std::size_t count;std::vector<WetLink> links;std::size_t external_cuts;WetColumns columns;};
    std::shared_ptr<const WetFamily> wet_family_; // immutable topology identity
    std::vector<WetLink> network_wet_links_;
    static double cut_floor(const CutRecord& rec,std::size_t j){
        double floor=inf;
        const auto& f=rec.faces[j];
        for(std::size_t i=0;i<f.size();i+=7)floor=std::min(floor,std::max(std::min({f[i+1],f[i+3],f[i+5]}),f[i+6]));
        return floor;
    }
    static bool same_cut_definition(const B::SectionCut& a,const B::SectionCut& b){
        return std::tie(a.x,a.z,a.nx,a.nz,a.left,a.right,a.bottom,a.local_face,a.joined_face)==
               std::tie(b.x,b.z,b.nx,b.nz,b.left,b.right,b.bottom,b.local_face,b.joined_face);
    }
    using CutTriangle=std::array<double,6>;
    static std::vector<CutTriangle> cut_triangles(const std::vector<double>& packed){
            std::vector<CutTriangle> result;
            for(std::size_t j=0;j<packed.size();j+=7){
                std::array<std::array<double,2>,3> v{{{packed[j],packed[j+1]},{packed[j+2],packed[j+3]},{packed[j+4],packed[j+5]}}};
                std::sort(v.begin(),v.end());
                result.push_back({v[0][0],v[0][1],v[1][0],v[1][1],v[2][0],v[2][1]});
            }
            std::sort(result.begin(),result.end());return result;
    }
    // Joint union may reorder vertices/triangles without changing aperture.
    static bool same_cut_aperture(const CutRecord& a,const CutRecord& b,std::size_t j){
        if(std::abs(a.areas[j]-b.areas[j])>1e-8)return false;
        const auto x=cut_triangles(a.faces[j]),y=cut_triangles(b.faces[j]);
        if(x.size()!=y.size())return false;
        for(std::size_t k=0;k<x.size();++k)for(std::size_t v=0;v<6;++v)
            if(std::abs(x[k][v]-y[k][v])>1e-8)return false;
        return true;
    }
    static bool same_cut_geometry(const CutRecord& a,const CutRecord& b,std::size_t j){
        if(std::abs(a.areas[j]-b.areas[j])>1e-8||a.faces[j].size()!=b.faces[j].size())return false;
        for(std::size_t i=0;i<a.faces[j].size();++i)if(i%7!=6&&std::abs(a.faces[j][i]-b.faces[j][i])>1e-8)return false;
        return true;
    }
    int wet_slot_=-1;
    ImplicitStorageRevision()=default;
    std::size_t parts_=0;
    static bool inside(const Root& p,const Root& o,const Root& s,bool samples=false){
        for(int a=0;a<3;++a)if(p[a]<o[a]||std::int64_t(p[a])>=std::int64_t(o[a])+s[a]-(samples?0:1))return false;
        return true;
    }
    static std::size_t offset(const Root& p,const Root& o,const Root& s){
        return 2*(std::size_t(p[2]-o[2])*std::size_t(s[0])*std::size_t(s[1])+std::size_t(p[0]-o[0])*std::size_t(s[1])+std::size_t(p[1]-o[1]));
    }
    static bool same_level(double a,double b){
        if(a==b)return true;
        return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=1e-9&&std::floor(a*16)==std::floor(b*16);
    }
    double cap()const{return std::isnan(terminal_m_)?double(ceiling_)/16:terminal_m_;}
    Sdf16Capture field()const{return {origin_,size_,revision_,true,bytes_};}
    void contribution(Delta& d,const Piece& p,std::int64_t ceiling,int sign)const{
        const auto begin=std::int64_t(std::floor(p.activation*16))+1;
        if(begin>ceiling)return;
        const auto end=std::min(ceiling,std::max(begin,std::int64_t(std::ceil((p.root[1]+p.max_y)*16))));
        long double prior=0;
        for(auto h=begin;h<=end;++h){
            const long double v=h==ceiling&&!std::isnan(terminal_m_)?p.below(cap()):p.below_tick(h);
            d[h]+=sign*(v-prior);prior=v;
        }
    }
    // The editable profile is sized by the *observed* envelope, not by
    // the initial discovery's 512 height samples. Every row adds at most
    // 16 curve samples; the existing capture sample budget bounds memory.
    std::optional<B::Profile> curve(const Delta& d,std::int64_t floor,std::int64_t ceiling,
                                           const Root& origin,const Root& size,const char** reason=nullptr)const{
        auto fail=[reason](const char* code)->std::optional<B::Profile>{if(reason)*reason=code;return {};};
        std::size_t sample_count=1;
        for(int a=0;a<3;++a){
            if(size[a]<2||sample_count>implicit_root_limit/std::size_t(size[a]))return fail("PROFILE_ENVELOPE_BUDGET");
            sample_count*=std::size_t(size[a]);
        }
        const auto min_tick=std::int64_t(origin[1])*16;
        const auto max_tick=(std::int64_t(origin[1])+size[1]-1)*16;
        if(floor>=ceiling||floor<min_tick||ceiling>max_tick)return fail("PROFILE_HEIGHT_OUTSIDE_ENVELOPE");
        B::Profile p;p.floor_ticks=floor;p.ceiling_ticks=ceiling;p.terminal_m=terminal_m_;
        p.ml.reserve(std::size_t(ceiling-floor+1));
        long double total=0;
        auto it=d.begin();
        for(;it!=d.end()&&it->first<=floor;++it)total+=it->second;
        if(std::abs(total)>1e-7L)return fail("PROFILE_NONZERO_BELOW_FLOOR");
        // Sub-mL floating cancellation is not water; round once after sum.
        // Walk sorted deltas just once, including constant-volume gaps.
        total=0;
        for(auto h=floor;h<=ceiling;++h){
            if(it!=d.end()&&it->first==h){total+=it->second;++it;}
            if(!std::isfinite(total)||total< -1e-9L||total>static_cast<long double>(implicit_root_limit))return fail("PROFILE_VOLUME_INVALID");
            const auto ml=implicit_volume_ml(std::max(total,0.0L));
            if(!p.ml.empty()&&ml<p.ml.back())return fail("PROFILE_NOT_MONOTONE");
            p.ml.push_back(ml);
        }
        if(p.ml.back()<=0)return fail("PROFILE_ZERO_VOLUME");
        return p;
    }
    Graph graph(const Sdf16Capture& capture,const Root& o,const Root& s,bool allow_blocked=false,const B* cut_geometry=nullptr)const{
        Graph g;g.cut_aware=cut_geometry!=nullptr;
        for(int z=o[2];z<o[2]+s[2]-1;++z)for(int x=o[0];x<o[0]+s[0]-1;++x)for(int y=o[1];y<o[1]+s[1]-1;++y){
            const Root r{x,y,z};const auto cell=capture.read(r,capture.revision);if(!cell.available)return g;
            auto local=cut_geometry?cut_geometry->section_pieces(r,cell):B::pieces_for_field(r,cell);
            for(auto& p:local)g.pieces.push_back(std::move(p));
        }
        g.edges.resize(g.pieces.size());
        using Port=std::pair<std::size_t,B::Portal>;
        using Key=std::pair<Face,std::uint32_t>;
        std::map<Key,std::vector<Port>> ports;
        std::map<std::pair<Root,int>,std::size_t> by_piece;
        if(cut_geometry)for(std::size_t i=0;i<g.pieces.size();++i)by_piece.emplace(std::pair{g.pieces[i].root,g.pieces[i].part},i);
        for(std::size_t i=0;i<g.pieces.size();++i)for(const auto& p:g.pieces[i].portals){
            if(p.level>=cap())continue;
            if(p.direct_part==-2){ports[{p.key,p.side_mask}].push_back({i,p});continue;}
            const auto found=by_piece.find({p.target,p.direct_part});
            if(found==by_piece.end()||found->second==i)return g;
            const auto j=found->second;
            const auto& q=g.pieces[j];
            if(std::none_of(q.portals.begin(),q.portals.end(),[&](const B::Portal& a){
                return a.target==g.pieces[i].root&&a.direct_part==g.pieces[i].part&&same_level(a.level,p.level);
            }))return g;
            if(i<j)g.connect(i,j,p.level);
        }
        for(const auto& [key,port]:ports){
            const auto& [face,mask]=key;
            const auto& [i,a]=port.front();
            if(port.size()==2){
                const auto& [j,b]=port.back();
                if(i==j||g.pieces[i].root!=b.target||g.pieces[j].root!=a.target||!same_level(a.level,b.level))return g;
                g.connect(i,j,std::max(a.level,b.level));
            }else if(port.size()==1&&!inside(a.target,o,s)){
                if(g.terminals.size()>=max_terminals)return g;
                const auto n=g.edges.size();g.edges.emplace_back();
                g.terminals.push_back({face,a.target,n,a.level,mask});g.connect(i,n,a.level);
            }else return g;
        }
        Root sr{};Point local{};
        for(int a=0;a<3;++a){sr[a]=int(std::floor(seed_[a]));local[a]=seed_[a]-sr[a];}
        if(inside(sr,o,s)){
            using namespace implicit_geometry;
            for(std::size_t i=0;i<g.pieces.size();++i){
                const auto& p=g.pieces[i];if(p.root!=sr||(!p.full&&(!contains_tetra(local,p.tetra_part())||p.sdf(local)<=0)))continue;
                if(std::any_of(p.section_cuts.begin(),p.section_cuts.end(),[&](const auto& cut){return cut.eval(seed_)< -epsilon;}))continue;
                g.seed=g.edges.size();g.edges.emplace_back();g.seed_level=double(sr[1])+p.min_y;g.connect(i,*g.seed,g.seed_level);break;
            }
            if(!g.seed||g.seed_level>=cap()){g.seed_blocked=true;g.seed.reset();if(!allow_blocked)return g;}
        }
        g.valid=true;return g;
    }
    bool equivalent(const Graph& a,const Graph& b)const{
        if(!a.valid||!b.valid||a.terminals.size()!=b.terminals.size()||bool(a.seed)!=bool(b.seed))return false;
        for(std::size_t i=0;i<a.terminals.size();++i){
            const auto& x=a.terminals[i];const auto& y=b.terminals[i];
            if(x.face!=y.face||x.outside!=y.outside||x.mask!=y.mask||!same_level(x.level,y.level))return false;
        }
        const auto an=a.boundary_nodes(),bn=b.boundary_nodes();
        // Compare continuous minimax elevations, not merely connectivity at
        // the highest level. This also detects shortcuts at lower levels.
        for(std::size_t i=0;i<an.size();++i){
            const auto aa=a.distances({{an[i],-inf}},cap()),bb=b.distances({{bn[i],-inf}},cap());
            for(std::size_t j=i+1;j<an.size();++j)if(!same_level(aa[an[j]],bb[bn[j]]))return false;
        }
        return true;
    }
    // Discover only a newly opened native-face aperture inside the edit.
    // Existing cut masks/IDs and every exterior part remain unchanged.
    // The old slice must be solid over the proposed wet interval; both
    // banks must be dry and the entire opening must be inside the patch.
    std::vector<B::SectionCut> new_outlet_candidates(const Sdf16Capture& f,const Root& lo,const Root& hi)const{
        using namespace implicit_geometry;
        struct Span{double lo,hi;};
        const auto old=field();
        std::vector<B::SectionCut> result;
        if(retained_cuts_.size()>=16)return result;
        std::size_t visits=0;
        for(int axis:{0,2}){
            const int transverse=2-axis;
            for(int plane=std::max(lo[axis],f.origin[axis]+1);plane<=std::min(hi[axis],f.origin[axis]+f.size[axis]-2);++plane){
                const double middle=(double(f.origin[transverse])+double(f.origin[transverse]+f.size[transverse]-1))/2;
                const double span=double(f.size[transverse]-1)/2;
                B::SectionCut c{axis==0?double(plane):middle,axis==2?double(plane):middle,
                    axis==0?1.0:0.0,axis==2?1.0:0.0,span,span,double(origin_[1]),true};
                B worker({c},ceiling_,terminal_m_);
                std::vector<Span> prior,current;
                bool valid=true;
                for(int u=f.origin[transverse];u<f.origin[transverse]+f.size[transverse]-1&&valid;++u)
                    for(int y=origin_[1];y<std::min(origin_[1]+size_[1]-1,int(std::ceil(cap())));++y){
                        if(++visits>max_patch_roots*4)return {};
                        Root root{};root[axis]=plane-1;root[transverse]=u;root[1]=y;
                        const bool local=inside(root,f.origin,f.size);
                        const auto a=old.read(root,old.revision);
                        const auto b=local?f.read(root,f.revision):a;
                        if(!a.available||!b.available){valid=false;break;}
                        const Point offset{double(root[0]),double(y),double(root[2])};
                        auto collect=[&](const FieldCell& cell,std::vector<Span>& spans){
                            for(const auto& part:B::pieces_for_field(root,cell))
                                for(const auto& face:B::cut_facets(part)){
                                    const auto wet=worker.aperture(face,c,B::face_sdf(part),offset);
                                    if(wet.empty())continue;
                                    double low=inf,high=-inf;
                                    for(const auto& v:wet){const double d=c.across(add(v,offset));low=std::min(low,d);high=std::max(high,d);}
                                    if(high>low+epsilon)spans.push_back({low,high});
                                }
                        };
                        collect(a,prior);collect(b,current);
                    }
                if(!valid||current.empty())continue;
                std::sort(current.begin(),current.end(),[](const Span& a,const Span& b){return a.lo<b.lo;});
                std::vector<Span> merged;
                for(const auto& v:current){
                    if(merged.empty()||v.lo>merged.back().hi+epsilon)merged.push_back(v);
                    else merged.back().hi=std::max(merged.back().hi,v.hi);
                }
                for(const auto& v:merged){
                    constexpr double bank=1.0/16;
                    const double l=v.lo-bank,h=v.hi+bank;
                    if(l<=-span+epsilon||h>=span-epsilon)continue;
                    if(std::any_of(prior.begin(),prior.end(),[&](const Span& a){return a.lo<=h+epsilon&&a.hi>=l-epsilon;}))continue;
                    if(std::any_of(merged.begin(),merged.end(),[&](const Span& a){return &a!=&v&&a.lo<=h+epsilon&&a.hi>=l-epsilon;}))continue;
                    auto next=c;
                    const double center=(l+h)/2;
                    next.x-=center*c.nz;next.z+=center*c.nx;
                    next.left=next.right=(h-l)/2;
                    // A different existing cut cannot intersect or share
                    // the proposed finite section. Keep ambiguous junctions pending.
                    const Point a{next.x+next.left*next.nz,0,next.z-next.left*next.nx};
                    const Point b{next.x-next.right*next.nz,0,next.z+next.right*next.nx};
                    if(std::any_of(retained_cuts_.begin(),retained_cuts_.end(),[&](const auto& cut){
                        return cut.eval(a)*cut.eval(b)<=0&&
                        std::max(cut.across(a),cut.across(b))>=-cut.left-epsilon&&
                        std::min(cut.across(a),cut.across(b))<=cut.right+epsilon;
                    }))continue;
                    result.push_back(next);
                }
            }
        }
        return result;
    }
    std::vector<double> local_activation(const Graph& g)const{
        std::vector<std::pair<std::size_t,double>> sources;
        if(g.seed)sources.push_back({*g.seed,g.seed_level});
        for(const auto& t:g.terminals){
            const auto it=pieces_.find(t.outside);if(it==pieces_.end())continue;
            for(const auto& p:it->second)for(const auto& port:p.portals)if(port.direct_part==-2&&port.key==t.face&&(!g.cut_aware||port.side_mask==t.mask)){
                sources.push_back({t.node,std::max(p.activation,t.level)});break;
            }
        }
        return g.distances(sources,cap());
    }
    // Exact fallback on the retained geometry, NOT a fresh SDF basin
    // discovery. Only the local graph contains regenerated pieces. Outside
    // we walk the existing admitted portals, with no external water seeds.
    struct Exact {
        const char* reason="EXTERIOR_GRAPH_INCONSISTENT";
        std::vector<double> labels;
        std::vector<std::pair<const Piece*,std::size_t>> exterior;
        std::optional<Root> frontier;
        Point anchor{};
        double anchor_level=inf;
        bool anchor_changed=false;
        bool valid=false;
    };
    // Root the storage curve, not the Scout trajectory. A witness lies
    // strictly inside the convex free piece, even when its floor is solid.
    static Point piece_witness(const Piece& p){
        Point q{0.5,0.5,0.5};
        if(!p.full){
            q={0,0,0};std::size_t n=0;
            for(const auto& face:p.solid_cut)for(const auto& v:face){
                for(int a=0;a<3;++a)q[a]+=v[a];
                ++n;
            }
            for(int a=0;a<3;++a)q[a]/=double(n);
        }
        for(int a=0;a<3;++a)q[a]+=double(p.root[a]);
        return q;
    }
    double prior_head(const Piece& p,double activation,double fallback)const{
        if(partition_){
            const auto it=partition_->membership.find(implicit_wet_partition::id(p));
            return it==partition_->membership.end()?-inf:partition_->pools[it->second].level;
        }
        return activation<fallback?fallback:-inf;
    }
    Exact exact(Graph& g,const Root& o,const Root& s,bool lowest=false,std::int64_t stock_ml=-1)const{
        Exact out;
        struct Port {const Piece* piece;const B::Portal* portal;std::size_t node;};
        using Key=std::pair<Face,std::uint32_t>;
        const auto key=[](const B::Portal& p){return Key{p.key,p.side_mask};};
        const auto tkey=[](const Terminal& t){return Key{t.face,t.mask};};
        std::map<Key,std::vector<Port>> ports;
        std::map<Key,const Terminal*> terminals;
        std::set<Key> matched;
        std::map<std::pair<Root,int>,Port> by_piece;
        const Piece* exterior_seed=nullptr;
        std::size_t seed_node=0;
        Root sr{};Point point{};
        for(int a=0;a<3;++a){sr[a]=int(std::floor(seed_[a]));point[a]=seed_[a]-sr[a];}
        for(const auto& t:g.terminals)if(!terminals.emplace(tkey(t),&t).second)return out;
        for(const auto& [root,parts]:pieces_){
            if(inside(root,o,s))continue;
            for(const auto& p:parts){
                if(out.exterior.size()>=max_exterior_parts){out.reason="RECONCILE_EXTERIOR_BUDGET";return out;}
                const auto node=g.edges.size();g.edges.emplace_back();out.exterior.emplace_back(&p,node);
                if(!by_piece.emplace(std::pair{root,p.part},Port{&p,nullptr,node}).second)return out;
                if(root==sr&&(p.full||(implicit_geometry::contains_tetra(point,p.tetra_part())&&p.sdf(point)>0))&&
                    std::none_of(p.section_cuts.begin(),p.section_cuts.end(),[&](const auto& c){return c.eval(seed_)< -implicit_geometry::epsilon;})&&
                    (!exterior_seed||p.part<exterior_seed->part)){exterior_seed=&p;seed_node=node;}
            }
        }
        for(const auto& [piece,node]:out.exterior)for(const auto& port:piece->portals)if(port.level<cap()){
            const auto& root=piece->root;
            if(port.direct_part!=-2){
                // An artificial same-root seam must have its exact
                // reciprocal retained fragment, never a face-key alias.
                if(port.target!=root)return out;
                const auto it=by_piece.find({port.target,port.direct_part});
                if(it==by_piece.end()||it->second.node==node)return out;
                const auto& other=*it->second.piece;
                if(std::none_of(other.portals.begin(),other.portals.end(),[&](const auto& q){
                    return q.target==root&&q.direct_part==piece->part&&same_level(q.level,port.level);
                }))return out;
                if(node<it->second.node)g.connect(node,it->second.node,port.level);
            }else if(inside(port.target,o,s)){
                const auto it=terminals.find(key(port));
                if(it==terminals.end())return out;
                const auto& t=*it->second;
                if(t.outside!=root||!same_level(t.level,port.level)||g.edges[t.node].size()!=1||
                   g.pieces[g.edges[t.node][0].target].root!=port.target||!matched.insert(tkey(t)).second)return out;
                g.connect(node,t.node,port.level);
            }else ports[key(port)].push_back({piece,&port,node});
        }
        for(const auto& [face,links]:ports){
            (void)face;
            if(links.size()!=2)return out;
            const auto& a=links[0];const auto& b=links[1];
            if(a.node==b.node||a.piece->root!=b.portal->target||b.piece->root!=a.portal->target||
               !same_level(a.portal->level,b.portal->level))return out;
            g.connect(a.node,b.node,std::max(a.portal->level,b.portal->level));
        }
        out.anchor=seed_;
        if(g.seed){
            out.anchor_level=g.seed_level;
            out.labels=g.distances({{*g.seed,g.seed_level}},cap());
        }else if(exterior_seed){
            out.anchor_level=double(sr[1])+exterior_seed->min_y;
            out.labels=g.distances({{seed_node,out.anchor_level}},cap());
        }else if(lowest&&g.seed_blocked&&stock_ml>=0){
            // Deposition can bury a witness. Relocate only through
            // surviving prior water (or prior cap component if dry).
            // Do not choose an unrelated newly cut cavity as a seed.
            const double old_h=stock_ml>0?level_for(profile_,stock_ml):cap();
            const Piece* witness=nullptr;std::size_t node=0;
            auto choose=[&](const Piece& p,std::size_t n){
                if(!witness||std::tuple{double(p.root[1])+p.min_y,p.root,p.part}<
                    std::tuple{double(witness->root[1])+witness->min_y,witness->root,witness->part}){witness=&p;node=n;}
            };
            for(std::size_t i=0;i<g.pieces.size();++i){
                const auto& p=g.pieces[i];const auto it=pieces_.find(p.root);
                if(it==pieces_.end())continue;
                for(const auto& old:it->second)if(const double h=prior_head(old,old.activation,old_h);std::isfinite(h)&&overlap_volume(old,p,h)>implicit_geometry::epsilon){
                    choose(p,i);break;
                }
            }
            for(const auto& [p,n]:out.exterior)if(const double h=prior_head(*p,p->activation,old_h);std::isfinite(h)&&p->below(h)>implicit_geometry::epsilon)choose(*p,n);
            if(!witness){out.reason="SEED_BLOCKED_REQUIRES_RELOCATION";return out;}
            out.anchor=piece_witness(*witness);out.anchor_changed=true;
            out.anchor_level=double(witness->root[1])+witness->min_y;
            out.labels=g.distances({{node,out.anchor_level}},cap());
        }else {out.reason="RECONCILE_SEED_UNAVAILABLE";return out;}
        for(const auto& t:g.terminals){
            if(!matched.contains(tkey(t))&&std::isfinite(out.labels[t.node])){
                out.frontier=t.outside;
                out.reason=inside(t.outside,origin_,size_)?"RECONCILE_EXPAND":"NEW_OUTLET_OR_UNOBSERVED_ENVELOPE";
                return out;
            }
        }
        if(lowest){
            // Only consider the component already proved reachable below
            // cap. A lower disconnected cavity is not a new water source.
            const Piece* best=nullptr;std::size_t best_node=0;
            double best_level=out.anchor_level;
            auto consider=[&](const Piece& p,std::size_t node){
                if(!std::isfinite(out.labels[node]))return;
                const double level=double(p.root[1])+p.min_y;
                if(level<best_level-1e-9||(best&&level==best_level&&std::tie(p.root,p.part)<std::tie(best->root,best->part))){
                    best=&p;best_node=node;best_level=level;
                }
            };
            for(std::size_t i=0;i<g.pieces.size();++i)consider(g.pieces[i],i);
            for(const auto& [p,node]:out.exterior)consider(*p,node);
            if(best){
                out.anchor=piece_witness(*best);
                out.anchor_level=best_level;out.anchor_changed=true;
                out.labels=g.distances({{best_node,best_level}},cap());
            }
        }
        out.valid=true;out.reason="OK";return out;
    }
    // Check surviving free volume, not merely a changing tetrahedron ID.
    // This catches a disconnected wet pocket entirely within the patch;
    // deposition which replaces water space by solid is not a split.
    double overlap_volume(const Piece& a,const Piece& b,double height)const{
        using namespace implicit_geometry;
        if(a.root!=b.root||(!a.full&&!b.full&&a.part!=b.part))return 0;
        if(a.full)return b.below(height);
        if(b.full)return a.below(height);
        const auto h=height-a.root[1];
        return volume(clip_polyhedron(clip_polyhedron(b.solid_cut,a.sdf),[h](const Point& p){return h-p[1];}));
    }
    bool overlap(const Piece& a,const Piece& b)const{return overlap_volume(a,b,cap())>implicit_geometry::epsilon;}
    // Same inverse interpolation as the integer stock controller. The
    // head is computed before publication, never from a stale Scout Y.
    static double level_for(const B::Profile& p,std::int64_t stock){
        const auto v=std::min(stock,p.ml.back());
        const auto it=std::lower_bound(p.ml.begin(),p.ml.end(),v);
        const auto i=std::size_t(it-p.ml.begin());
        const auto high=i+1==p.ml.size()?p.ceiling():(double(p.floor_ticks)+double(i))/16;
        if(i==0||*it==v)return high;
        const auto low=(double(p.floor_ticks)+double(i)-1)/16;
        return low+(high-low)*double(v-p.ml[i-1])/double(*it-p.ml[i-1]);
    }

public:
    struct Receipt {
        const char* status="INCONCLUSIVE";
        const char* reason="UNKNOWN";
        std::size_t roots=0,terminals=0,removed=0,inserted=0,reused=0;
        std::int64_t old_ml=0,new_ml=0;
        std::size_t changed_samples=0,retained_boundary_samples=0;
        std::size_t exterior_checked=0,exterior_relabelled=0,newly_connected=0;
        bool frontier_known=false;
        Root frontier{};
        bool sample_known=false;
        Root sample{};
        int raw_before=0,raw_after=0;
        int axis=-1;
        Root capture_origin{},capture_size{},slab_origin{},slab_size{};
        int lower_added_m=0;
        std::size_t added_samples=0;
        bool anchor_changed=false;
        Point anchor_before{},anchor_after{};
        std::int64_t old_floor_ticks=0,new_floor_ticks=0;
        double old_head=0,new_head=0,split_sill=0;
        std::size_t partition_visits=0,pool_count=0;
        std::size_t cut_roots_rebuilt=0,cut_roots_reused=0,banks_widened=0,new_outlets=0;
    };
private:
    // Build all newly disconnected CAP components on the exact patched
    // graph. The old capture is retained, not observed again. A child
    // includes DRY reachable pieces as well as its wet overlap witness.
    // No cross-solid transfer, unobserved frontier or ambiguous stock is
    // authorized. This opt-in transaction is intentionally cut-free.
    Receipt cap_split(Receipt r,const Graph& before,const std::vector<double>& od,
                      const Graph& after,const std::vector<double>& nd,
                      const std::vector<std::pair<const Piece*,std::size_t>>& exterior,
                      const Sdf16Capture& f,std::int64_t stock) {
        r.reason="CAP_SPLIT_OWNERSHIP_UNPROVEN";
        if(stock<0||stock>profile_.ml.back()||partition_||!network_children_.empty())return r;
        using W=implicit_wet_partition::Id;
        std::set<W> verified;
        for(std::size_t i=0;i<before.pieces.size();++i){
            const auto& p=before.pieces[i];
            const auto at=pieces_.find(p.root);
            const Piece* old=nullptr;
            if(at!=pieces_.end())for(const auto& q:at->second)if(q.part==p.part){old=&q;break;}
            if(bool(old)!=std::isfinite(od[i])||(old&&!same_level(old->activation,od[i])))return r;
            if(old)verified.insert({old->root,old->part});
        }
        for(const auto& [root,parts]:pieces_)if(inside(root,f.origin,f.size))
            for(const auto& p:parts)if(!verified.contains({p.root,p.part}))return r;
        const double old_head=level_for(profile_,stock);
        r.old_head=old_head;
        std::vector<const Piece*> by_node(after.edges.size(),nullptr);
        std::vector<bool> supported(after.edges.size(),false);
        std::vector<long double> weights(after.edges.size(),0);
        for(std::size_t i=0;i<after.pieces.size();++i){
            const auto& p=after.pieces[i];by_node[i]=&p;
            const auto at=pieces_.find(p.root);
            if(at==pieces_.end())continue;
            for(const auto& old:at->second){
                if(overlap(old,p))supported[i]=true;
                if(old.activation<old_head)weights[i]+=overlap_volume(old,p,old_head);
            }
        }
        for(const auto& [p,n]:exterior){
            by_node[n]=p;supported[n]=true;
            if(p->activation<old_head)weights[n]=p->below(old_head);
        }
        const auto low=[](const Piece& p){return double(p.root[1])+p.min_y;};
        const auto earlier=[&](std::size_t a,std::size_t b){
            const auto& x=*by_node[a];const auto& y=*by_node[b];
            return std::tuple{low(x),x.root,x.part}<std::tuple{low(y),y.root,y.part};
        };
        const auto none=std::numeric_limits<std::size_t>::max();
        std::size_t first=none;
        // Preserve the component of the old (or witnessed relocated)
        // anchor as child zero, irrespective of enumeration order.
        for(std::size_t i=0;i<by_node.size();++i)if(by_node[i]&&std::isfinite(nd[i])&&(first==none||earlier(i,first)))first=i;
        if(first==none)return r;
        std::vector<std::size_t> seeds{first};
        for(std::size_t i=0;i<supported.size();++i)if(supported[i])seeds.push_back(i);
        std::vector<ImplicitStorageRevision> children;
        std::vector<std::vector<std::pair<std::size_t,double>>> child_nodes;
        std::vector<long double> child_weights;
        std::vector<bool> assigned(after.edges.size(),false);
        // Bound the aggregate copied sample envelope. Subdivision must
        // never force an unbounded materialization of a pathological edit.
        constexpr std::size_t max_children=8;
        const auto bytes_limit=std::size_t(2)*implicit_root_limit;
        std::vector<std::uint8_t> updated=bytes_;
        for(int z=f.origin[2];z<f.origin[2]+f.size[2];++z)
            for(int x=f.origin[0];x<f.origin[0]+f.size[0];++x){
                const Root k{x,f.origin[1],z};const auto src=offset(k,f.origin,f.size),dst=offset(k,origin_,size_);
                std::copy_n(f.bytes.begin()+std::ptrdiff_t(src),2*std::size_t(f.size[1]),updated.begin()+std::ptrdiff_t(dst));
            }
        for(const auto seed:seeds){
            if(assigned[seed])continue;
            if(!by_node[seed]||low(*by_node[seed])>=cap())return r;
            if(children.size()>=max_children||updated.size()>bytes_limit/(children.size()+1)){
                r.reason="CAP_SPLIT_CHILD_BUDGET";return r;
            }
            auto labels=after.distances({{seed,low(*by_node[seed])}},cap());
            auto lowest=seed;
            for(std::size_t i=0;i<labels.size();++i)if(by_node[i]&&std::isfinite(labels[i])&&earlier(i,lowest))lowest=i;
            if(lowest!=seed)labels=after.distances({{lowest,low(*by_node[lowest])}},cap());
            for(const auto& t:after.terminals)if(std::isfinite(labels[t.node])&&after.edges[t.node].size()!=2){
                r.reason=inside(t.outside,origin_,size_)?"RECONCILE_EXPAND":"NEW_OUTLET_OR_UNOBSERVED_ENVELOPE";
                r.frontier=t.outside;r.frontier_known=true;return r;
            }
            ImplicitStorageRevision child;
            child.origin_=origin_;child.size_=size_;child.revision_=f.revision;child.generation_=generation_;
            child.ceiling_=ceiling_;child.terminal_m_=terminal_m_;child.bytes_=updated;
            child.retained_cuts_=retained_cuts_;
            child.inherited_cut_geometry_=!retained_cuts_.empty();
            child.seed_=piece_witness(*by_node[lowest]);
            long double weight=0;
            std::vector<std::pair<std::size_t,double>> owned;
            for(std::size_t i=0;i<labels.size();++i){
                if(!std::isfinite(labels[i]))continue;
                if(assigned[i])return r;
                assigned[i]=true;
                if(!by_node[i])continue;
                auto p=*by_node[i];p.activation=labels[i];p.prepare_curve();
                child.contribution(child.delta_,p,ceiling_,1);
                child.pieces_[p.root].push_back(std::move(p));++child.parts_;
                weight+=weights[i];owned.emplace_back(i,labels[i]);
            }
            const auto floor=std::int64_t(std::floor(low(*by_node[lowest])*16));
            const auto curve=child.curve(child.delta_,floor,ceiling_,origin_,size_);
            if(!curve||child.parts_==0)return r;
            child.profile_=*curve;
            children.push_back(std::move(child));child_weights.push_back(weight);child_nodes.push_back(std::move(owned));
        }
        if(children.size()<2)return r;
        for(std::size_t i=0;i<supported.size();++i)if(supported[i]&&!assigned[i])return r;
        // No aperture is assigned on proximity. Reobserve the actual
        // retained native faces of every child using its exact labels.
        // R6B3 accepts only untouched physical cuts; their triangle
        // coordinates must match the previous receipt (activation may
        // change with the new child seed). Zero/ambiguous cuts stay held.
        if(!retained_cuts_.empty()){
            const auto previous=cut_receipts();
            std::vector<int> owners(retained_cuts_.size(),-1);
            for(std::size_t i=0;i<children.size();++i){
                auto& child=children[i];
                B worker(retained_cuts_,ceiling_,terminal_m_);
                for(const auto& [root,parts]:child.pieces_)
                    if(!record_root(worker,root,parts,child.cut_records_)){
                        r.reason=worker.failure_.reason;return r;
                    }
                const auto receipt=child.cut_receipts();
                for(std::size_t k=0;k<retained_cuts_.size();++k){
                    if(receipt.areas[k]<=implicit_geometry::epsilon)continue;
                    if(std::find(owned_cuts_.begin(),owned_cuts_.end(),k)==owned_cuts_.end()||
                       owners[k]>=0||previous.areas[k]<=implicit_geometry::epsilon||
                       std::abs(previous.areas[k]-receipt.areas[k])>1e-8||
                       previous.faces[k].size()!=receipt.faces[k].size()){
                        r.reason="CAP_SPLIT_CUT_OWNER_AMBIGUOUS";return r;
                    }
                    for(std::size_t j=0;j<receipt.faces[k].size();++j)
                        if(j%7!=6&&std::abs(previous.faces[k][j]-receipt.faces[k][j])>1e-8){
                            r.reason="CAP_SPLIT_CUT_GEOMETRY_CHANGED";return r;
                        }
                    owners[k]=int(i);child.owned_cuts_.push_back(k);
                }
            }
            for(const auto k:owned_cuts_)if(owners[k]<0){
                r.reason="CAP_SPLIT_CUT_OWNER_UNPROVEN";return r;
            }
        }
        const auto total=std::accumulate(child_weights.begin(),child_weights.end(),0.0L);
        if(stock>0&&total<=0){r.reason="CAP_SPLIT_NO_SURVIVING_WET_WITNESS";return r;}
        std::vector<std::int64_t> amounts;
        long double cumulative=0;
        std::int64_t allocated=0;
        r.new_ml=0;r.reused=0;r.inserted=0;r.new_head=inf;
        auto last_wet=children.size();
        for(std::size_t i=0;i<children.size();++i)if(child_weights[i]>0)last_wet=i;
        for(std::size_t i=0;i<children.size();++i){
            cumulative+=child_weights[i];
            const auto cumulative_ml=stock==0||child_weights[i]==0?allocated:
                i==last_wet?stock:std::clamp<std::int64_t>(std::llround(static_cast<long double>(stock)*cumulative/total),allocated,stock);
            const auto portion=cumulative_ml-allocated;allocated=cumulative_ml;
            auto& child=children[i];
            if(portion>child.profile_.ml.back()){r.reason="CAP_SPLIT_CHILD_CAPACITY_EXCEEDED";return r;}
            const auto head=level_for(child.profile_,portion);
            if(portion>0)for(const auto& [node,activation]:child_nodes[i])
                if(weights[node]>implicit_geometry::epsilon&&activation>=head-1e-9){
                    r.reason="CAP_SPLIT_CHILD_WET_PARTITION_REQUIRED";return r;
                }
            amounts.push_back(portion);r.new_ml+=child.profile_.ml.back();r.new_head=std::min(r.new_head,head);
            for(const auto& [node,activation]:child_nodes[i]){
                (void)activation;
                if(node<after.pieces.size())++r.inserted;else ++r.reused;
            }
        }
        if(allocated!=stock)return r;
        // Store only the completed candidate children. The old profile
        // is not an observation of this new disconnected geometry.
        const auto family=std::make_shared<const SplitFamily>(SplitFamily{children.size()});
        for(std::size_t i=0;i<children.size();++i){children[i].split_family_=family;children[i].split_slot_=i;}
        network_children_=std::move(children);network_child_stocks_=std::move(amounts);
        revision_=f.revision;r.pool_count=network_children_.size();r.removed=verified.size();
        r.new_floor_ticks=network_children_.front().profile_.floor_ticks;
        r.anchor_after=network_children_.front().anchor();
        r.anchor_changed=r.anchor_before!=r.anchor_after;
        r.status="PARTITIONED";r.reason="CAP_DISCONNECTED_CHILDREN";return r;
    }
    // Partition the complete retained cap graph into proven native-face
    // regions. Multiple independent cuts can meet at dry banks; no guessed
    // wet separator, disconnected dry fragment or unowned outlet is allowed.
    Receipt wet_split(Receipt r,const Graph& after,const std::vector<double>& nd,
                      const std::vector<std::pair<const Piece*,std::size_t>>& exterior,
                      const Sdf16Capture& f,std::int64_t stock) {
        r.reason="WET_SADDLE_OWNERSHIP_UNPROVEN";
        if(stock<=0||partition_||split_family_||wet_saddle_child_)return r;
        // In an uncut monotone affine tetrahedron the intersection is
        // exactly the smaller free set. Do not reclip coincident faces:
        // floating-point signs on an already clipped face can otherwise
        // count a cap twice. Mixed addition/excavation inside one tetra
        // is not sufficient proof of a uniquely displaced stock.
        bool mixed_compression=false;
        const auto wet_overlap=[&](const Piece& prior,const Piece& next,double h){
            if(&prior==&next)return prior.below(h);
            if(!retained_cuts_.empty()||prior.full||next.full||prior.part!=next.part)
                return overlap_volume(prior,next,h);
            bool up=false,down=false;
            for(const auto& vertex:implicit_geometry::tetra(prior.tetra_part())){
                const double diff=next.sdf(vertex)-prior.sdf(vertex);
                up|=diff>0;down|=diff<0;
            }
            if(!down)return prior.below(h);
            if(!up)return next.below(h);
            mixed_compression=true;
            return overlap_volume(prior,next,h);
        };
        std::vector<const Piece*> parts;
        std::vector<long double> weights;
        for(std::size_t i=0;i<after.pieces.size();++i)if(std::isfinite(nd[i])){
            const auto& piece=after.pieces[i];long double weight=0;
            const auto found=pieces_.find(piece.root);
            if(found!=pieces_.end())for(const auto& prior:found->second)
                if(prior.activation<r.old_head)weight+=wet_overlap(prior,piece,r.old_head);
            parts.push_back(&piece);weights.push_back(weight);
        }
        for(const auto& [piece,node]:exterior)if(std::isfinite(nd[node])){
            parts.push_back(piece);weights.push_back(piece->activation<r.old_head?piece->below(r.old_head):0);
        }
        if(parts.size()<2||parts.size()>max_exterior_parts)return r;
        long double prior_wet=0;
        for(const auto& [root,items]:pieces_){(void)root;for(const auto& piece:items)
            if(piece.activation<r.old_head)prior_wet+=piece.below(r.old_head);}
        const auto surviving=std::accumulate(weights.begin(),weights.end(),0.0L);
        const auto wet_tolerance=1e-8L*std::max(1.0L,prior_wet);
        if(prior_wet<=0||surviving<=0||surviving>prior_wet+wet_tolerance){
            r.reason="WET_SADDLE_DISPLACED_STOCK_UNPROVEN";return r;
        }
        const bool displaced=prior_wet-surviving>wet_tolerance;
        if(displaced){
            r.reason="WET_SADDLE_DISPLACED_STOCK_UNPROVEN";
            if(mixed_compression||!retained_cuts_.empty())return r;
        }
        // For a local compression, preserve the old wet ownership rather
        // than distributing only in proportion to the surviving pores.
        // A lost wet piece must retain one uniquely connected survivor
        // in the same interior lattice root, away from every separator.
        // No vanished root, severed wet fragment or seam displacement is
        // assigned by proximity or assumed equalization.
        struct Compression {const Piece* prior;std::size_t survivor;long double lost;};
        std::vector<Compression> compression;
        if(displaced){
            std::map<Root,std::vector<std::size_t>> by_root;
            for(std::size_t i=0;i<parts.size();++i)by_root[parts[i]->root].push_back(i);
            long double accounted=0;
            for(const auto& [root,items]:pieces_)for(const auto& prior:items){
                if(prior.activation>=r.old_head)continue;
                const long double old_wet=prior.below(r.old_head);
                if(old_wet<=implicit_geometry::epsilon)continue;
                const auto at=by_root.find(root);
                long double retained=0;std::size_t match=parts.size(),matches=0;
                if(at!=by_root.end())for(const auto i:at->second){
                    const auto overlap_wet=wet_overlap(prior,*parts[i],r.old_head);
                    retained+=overlap_wet;
                    if(overlap_wet>implicit_geometry::epsilon){match=i;++matches;}
                }
                const auto loss=old_wet-retained;
                if(loss < -wet_tolerance)return r;
                if(loss<=implicit_geometry::epsilon)continue;
                if(matches!=1||match>=parts.size()||retained<=implicit_geometry::epsilon)return r;
                compression.push_back({&prior,match,loss});accounted+=loss;
            }
            if(compression.empty()||std::abs(accounted-(prior_wet-surviving))>wet_tolerance)return r;
        }
        const auto allocation_weight=displaced?prior_wet:surviving;
        using Id=std::pair<Root,int>;
        using Port=std::pair<std::size_t,const B::Portal*>;
        std::map<std::pair<Face,std::uint32_t>,std::vector<Port>> portals;
        std::map<Id,std::size_t> ids;
        const auto low=[](const Piece& p){return double(p.root[1])+p.min_y;};
        for(std::size_t i=0;i<parts.size();++i)
            if(!ids.emplace(Id{parts[i]->root,parts[i]->part},i).second)return r;
        struct Cross {std::size_t a,b;double h;};
        std::vector<Cross> edges;
        using Plane=std::pair<int,int>;
        std::map<Plane,double> seams;
        for(std::size_t i=0;i<parts.size();++i)for(const auto& p:parts[i]->portals)if(p.level<cap()){
            if(p.direct_part==-2){portals[{p.key,p.side_mask}].emplace_back(i,&p);continue;}
            const auto it=ids.find({p.target,p.direct_part});
            if(it==ids.end()||it->second==i||p.target!=parts[i]->root)return r;
            const auto& other=*parts[it->second];
            if(std::none_of(other.portals.begin(),other.portals.end(),[&](const auto& q){
                return q.direct_part==parts[i]->part&&q.target==parts[i]->root&&same_level(q.level,p.level);
            }))return r;
            if(i<it->second)edges.push_back({i,it->second,p.level});
        }
        for(const auto& [face,pair]:portals){
            (void)face;
            if(pair.size()!=2)return r;
            const auto [a,pa]=pair[0];const auto [b,pb]=pair[1];
            if(a==b||parts[a]->root!=pb->target||parts[b]->root!=pa->target||!same_level(pa->level,pb->level))return r;
            edges.push_back({a,b,pa->level});
            for(int axis:{0,2})if(parts[a]->root[axis]!=parts[b]->root[axis]){
                const Plane key{axis,std::max(parts[a]->root[axis],parts[b]->root[axis])};
                const auto at=seams.find(key);
                if(at==seams.end())seams.emplace(key,pa->level);else at->second=std::min(at->second,pa->level);
            }
        }
        std::vector<std::uint8_t> updated=bytes_;
        if(updated.size()>implicit_root_limit)return r;
        for(int z=f.origin[2];z<f.origin[2]+f.size[2];++z)for(int x=f.origin[0];x<f.origin[0]+f.size[0];++x){
            const Root k{x,f.origin[1],z};const auto src=offset(k,f.origin,f.size),dst=offset(k,origin_,size_);
            std::copy_n(f.bytes.begin()+std::ptrdiff_t(src),2*std::size_t(f.size[1]),updated.begin()+std::ptrdiff_t(dst));
        }
        const auto old_cuts=cut_receipts();
        struct Proposal {
            std::vector<ImplicitStorageRevision> children;
            std::vector<std::int64_t> stocks;
            std::vector<WetLink> links;
            double head=inf;
            WetColumns columns;
        };
        // Construct a private candidate; regions are grid-aligned, with
        // exact native banks and reciprocal triangle receipts at every seam.
        const auto build=[&](const std::vector<Plane>& planes,const WetColumns* boundary=nullptr)->std::optional<Proposal>{
            using Region=std::array<int,2>;
            auto region=[&](const Root& root){
                Region key{};
                for(const auto& [axis,plane]:planes)if(root[axis]>=plane)++key[std::size_t(axis/2)];
                return key;
            };
            std::vector<std::size_t> owner;owner.reserve(parts.size());
            std::vector<Region> keys;
            std::size_t n=0;
            if(boundary){
                for(const auto* p:parts){
                    const auto at=boundary->find(wet_column(p->root));
                    if(at==boundary->end())return {};
                    owner.push_back(at->second);n=std::max(n,at->second+1);
                }
            }else{
                std::map<Region,std::size_t> regions;
                const Root sr{int(std::floor(seed_[0])),int(std::floor(seed_[1])),int(std::floor(seed_[2]))};
                regions.emplace(region(sr),0);
                for(const auto* p:parts){const auto key=region(p->root);const auto at=regions.emplace(key,regions.size());owner.push_back(at.first->second);}
                n=regions.size();keys.resize(n);
                for(const auto& [key,i]:regions)keys[i]=key;
            }
            if(n<2||n>8)return {};
            std::vector<std::size_t> seeds(n,parts.size()),counts(n,0);
            std::vector<long double> wet(n,0);
            for(std::size_t i=0;i<parts.size();++i){
                const auto k=owner[i];++counts[k];wet[k]+=weights[i];
                if(seeds[k]==parts.size()||std::tuple{low(*parts[i]),parts[i]->root,parts[i]->part}<
                    std::tuple{low(*parts[seeds[k]]),parts[seeds[k]]->root,parts[seeds[k]]->part})seeds[k]=i;
            }
            // Separators may not intersect compression roots or their
            // immediate faces. Both the lost and surviving wet geometry
            // are therefore attributed to the very same child.
            for(const auto& c:compression){
                if(boundary){
                    const auto col=wet_column(c.prior->root);
                    const auto at=boundary->find(col);
                    if(at==boundary->end()||at->second!=owner[c.survivor])return {};
                    for(const auto& offset:std::array<WetColumn,4>{{{-1,0},{1,0},{0,-1},{0,1}}}){
                        const auto neighbor=boundary->find({col[0]+offset[0],col[1]+offset[1]});
                        if(neighbor!=boundary->end()&&neighbor->second!=at->second)return {};
                    }
                }
                for(const auto& [axis,plane]:planes)
                    if(c.prior->root[axis]>=plane-1&&c.prior->root[axis]<=plane)return {};
                wet[owner[c.survivor]]+=c.lost;
            }
            Graph graph_local;graph_local.edges.resize(parts.size());
            for(const auto& edge:edges)if(owner[edge.a]==owner[edge.b])graph_local.connect(edge.a,edge.b,edge.h);
            std::vector<double> labels(parts.size(),inf);
            for(std::size_t k=0;k<n;++k){
                if(seeds[k]==parts.size()||wet[k]<=0)return {};
                const auto distances=graph_local.distances({{seeds[k],low(*parts[seeds[k]])}},cap());
                for(std::size_t i=0;i<parts.size();++i)if(owner[i]==k){
                    if(!std::isfinite(distances[i]))return {};
                    labels[i]=distances[i];
                }
            }
            Proposal result;result.children.reserve(n);
            for(std::size_t k=0;k<n;++k)result.children.push_back(ImplicitStorageRevision{});
            std::vector<std::vector<B::SectionCut>> cuts(n,retained_cuts_);
            std::vector<std::vector<std::size_t>> local_cuts(n);
            if(boundary){
                // Every cross-owner portal lies on a full vertical lattice
                // face. Group contiguous column faces by physical plane,
                // orientation and peer; even a wet corner is represented by
                // the two exact non-overlapping reciprocal segments.
                using Segment=std::tuple<std::size_t,std::size_t,int,int,int>;
                std::map<Segment,std::map<int,double>> crossings;
                for(const auto& edge:edges)if(owner[edge.a]!=owner[edge.b]){
                    const auto ia=owner[edge.a]<owner[edge.b]?edge.a:edge.b;
                    const auto ib=ia==edge.a?edge.b:edge.a;
                    const auto& ra=parts[ia]->root;const auto& rb=parts[ib]->root;
                    const int axis=ra[0]!=rb[0]?0:ra[2]!=rb[2]?2:-1;
                    if(axis<0||std::abs(ra[axis]-rb[axis])!=1||ra[2-axis]!=rb[2-axis]||ra[1]!=rb[1])return {};
                    const int plane=std::max(ra[axis],rb[axis]),dir=ra[axis]<rb[axis]?1:-1;
                    const double h=std::max({edge.h,labels[ia],labels[ib]});
                    auto& strip=crossings[{owner[ia],owner[ib],axis,plane,dir}];
                    const int along=ra[2-axis];
                    const auto at=strip.find(along);
                    if(at==strip.end())strip.emplace(along,h);else at->second=std::min(at->second,h);
                }
                for(const auto& [segment,strip]:crossings){
                    const auto [a,b,axis,plane,dir]=segment;
                    for(auto it=strip.begin();it!=strip.end();){
                        const int left=it->first;int right=left+1;double sill=it->second;++it;
                        while(it!=strip.end()&&it->first==right){sill=std::min(sill,it->second);++right;++it;}
                        if(sill<=r.new_head+1e-9||sill>=cap())return {};
                        const double center=(double(left)+right)/2,width=(double(right)-left)/2;
                        const auto ca=cuts[a].size(),cb=cuts[b].size();
                        for(const auto k:{a,b}){
                            const double sign=k==a?double(dir):-double(dir);
                            local_cuts[k].push_back(cuts[k].size());
                            cuts[k].push_back({axis==0?double(plane):center,axis==2?double(plane):center,
                                axis==0?sign:0.0,axis==2?sign:0.0,width,width,sill,true,true});
                            if(cuts[k].size()>16)return {};
                        }
                        result.links.push_back({a,b,ca,cb,sill,false});
                        if(result.links.size()>24)return {};
                    }
                }
                if(result.links.size()<n-1)return {};
                result.columns=*boundary;
            }else{
            std::map<std::pair<std::size_t,std::size_t>,double> cross;
            for(const auto& edge:edges)if(owner[edge.a]!=owner[edge.b]){
                const auto pair=std::minmax(owner[edge.a],owner[edge.b]);
                const double h=std::max({edge.h,labels[edge.a],labels[edge.b]});
                const auto at=cross.find(pair);
                if(at==cross.end())cross.emplace(pair,h);else at->second=std::min(at->second,h);
            }
            if(cross.size()<n-1||cross.size()>16)return {};
            std::array<std::vector<int>,2> grid;
            for(int axis:{0,2}){
                grid[axis/2].push_back(origin_[axis]);
                for(const auto& p:planes)if(p.first==axis)grid[axis/2].push_back(p.second);
                grid[axis/2].push_back(origin_[axis]+size_[axis]-1);
                std::sort(grid[axis/2].begin(),grid[axis/2].end());
            }
            for(const auto& [pair,sill]:cross){
                const auto [a,b]=pair;
                int axis=-1;
                for(int d=0;d<2;++d)if(keys[a][d]!=keys[b][d]){
                    if(axis>=0||std::abs(keys[a][d]-keys[b][d])!=1)return {};
                    axis=2*d;
                }
                if(axis<0||sill<=r.new_head+1e-9||sill>=cap())return {};
                const int plane=grid[axis/2][std::size_t(std::max(keys[a][axis/2],keys[b][axis/2]))];
                const int other=axis==0?2:0,band=keys[a][other/2];
                const double left=grid[other/2][std::size_t(band)],right=grid[other/2][std::size_t(band+1)];
                const double center=(left+right)/2,width=(right-left)/2;
                if(width<=0)return {};
                const auto ia=cuts[a].size(),ib=cuts[b].size();
                for(const auto k:{a,b}){
                    const auto j=k==a?b:a;
                    const double dir=keys[k][axis/2]<keys[j][axis/2]?1.0:-1.0;
                    local_cuts[k].push_back(cuts[k].size());
                    cuts[k].push_back({axis==0?double(plane):center,axis==2?double(plane):center,
                        axis==0?dir:0.0,axis==2?dir:0.0,width,width,sill,true});
                    if(cuts[k].size()>16)return {};
                }
                result.links.push_back({a,b,ia,ib,sill,false});
            }
            }
            std::vector<int> old_owners(retained_cuts_.size(),-1);
            std::vector<double> heads(n,inf);
            std::int64_t allocated=0;long double cumulative=0;
            for(std::size_t k=0;k<n;++k){
                auto& child=result.children[k];child=ImplicitStorageRevision{};
                child.origin_=origin_;child.size_=size_;child.revision_=f.revision;child.generation_=generation_;
                child.ceiling_=ceiling_;child.terminal_m_=terminal_m_;child.bytes_=updated;
                child.seed_=piece_witness(*parts[seeds[k]]);child.wet_saddle_child_=true;child.wet_slot_=int(k);
                child.retained_cuts_=cuts[k];child.inherited_cut_geometry_=!retained_cuts_.empty();
                if(boundary){
                    // The retained-graph worker has no public constructor
                    // validation. Reject coincident positive-area cuts (and
                    // even endpoint contact with an ordinary mouth) before
                    // any receipt is assembled.
                    for(std::size_t i=0;i<cuts[k].size();++i)for(std::size_t j=i+1;j<cuts[k].size();++j){
                        const auto& a=cuts[k][i];const auto& b=cuts[k][j];
                        if(std::abs(a.nx*b.nz-a.nz*b.nx)>implicit_geometry::epsilon||
                           std::abs(a.eval({b.x,0,b.z}))>=implicit_geometry::epsilon)continue;
                        const double l=a.across({b.x+b.left*b.nz,0,b.z-b.left*b.nx});
                        const double right=a.across({b.x-b.right*b.nz,0,b.z+b.right*b.nx});
                        const double overlap=std::min(a.right,std::max(l,right))-std::max(-a.left,std::min(l,right));
                        if(a.joined_face&&b.joined_face?overlap>implicit_geometry::epsilon:overlap>=-implicit_geometry::epsilon)return {};
                    }
                }
                B worker(cuts[k],ceiling_,terminal_m_);
                for(std::size_t i=0;i<parts.size();++i)if(owner[i]==k){
                    auto piece=*parts[i];piece.activation=labels[i];piece.prepare_curve();
                    child.contribution(child.delta_,piece,ceiling_,1);
                    child.pieces_[piece.root].push_back(std::move(piece));++child.parts_;
                }
                for(auto& [root,items]:child.pieces_){
                    worker.block_local_faces(items,{double(root[0]),double(root[1]),double(root[2])});
                    if(!record_root(worker,root,items,child.cut_records_))return {};
                    for(const auto& piece:items)for(const auto& portal:piece.portals)if(portal.level<cap()){
                        if(boundary){
                            const auto at=boundary->find(wet_column(portal.target));
                            if(at==boundary->end()||at->second!=k)return {};
                        }else if(region(portal.target)!=keys[k])return {};
                    }
                }
                const auto c=child.curve(child.delta_,std::int64_t(std::floor(low(*parts[seeds[k]])*16)),ceiling_,origin_,size_);
                if(!c||child.parts_!=counts[k])return {};
                child.profile_=*c;cumulative+=wet[k];
                const auto end=k+1==n?stock:std::clamp<std::int64_t>(std::llround(static_cast<long double>(stock)*cumulative/allocation_weight),allocated,stock);
                const auto portion=end-allocated;allocated=end;
                if(portion<=0||portion>c->ml.back())return {};
                result.stocks.push_back(portion);heads[k]=level_for(*c,portion);
                result.head=std::min(result.head,heads[k]);
                const auto observed=child.cut_receipts();
                for(std::size_t j=0;j<retained_cuts_.size();++j){
                    if(observed.areas[j]<=implicit_geometry::epsilon)continue;
                    if(std::find(owned_cuts_.begin(),owned_cuts_.end(),j)==owned_cuts_.end()||old_owners[j]>=0||
                       !same_cut_geometry(old_cuts,observed,j))return {};
                    old_owners[j]=int(k);child.owned_cuts_.push_back(j);
                }
                for(const auto j:local_cuts[k]){
                    if(observed.areas[j]<=implicit_geometry::epsilon)return {};
                    child.owned_cuts_.push_back(j);
                }
                for(std::size_t i=0;i<parts.size();++i)if(owner[i]==k&&weights[i]>implicit_geometry::epsilon&&
                    labels[i]>=heads[k]-1e-9&&parts[i]->below(std::min(r.old_head,labels[i]))>implicit_geometry::epsilon)return {};
            }
            for(const auto& c:compression){
                const auto k=owner[c.survivor];
                const double h=std::min(r.old_head,heads[k]);
                // Positive intersection must remain wet and reachable
                // at the resulting independent head, not just at the old
                // common surface. This is the local squeeze witness.
                if(labels[c.survivor]>=h-1e-9||c.prior->activation>=h-1e-9||
                   wet_overlap(*c.prior,*parts[c.survivor],h)<=implicit_geometry::epsilon)return {};
            }
            for(const auto j:owned_cuts_)if(old_owners[j]<0)return {};
            for(const auto& link:result.links){
                const auto a=result.children[link.a].cut_receipts(),b=result.children[link.b].cut_receipts();
                if(std::abs(a.areas[link.ca]-b.areas[link.cb])>1e-8||
                   !same_level(cut_floor(a,link.ca),link.sill)||!same_level(cut_floor(b,link.cb),link.sill)||
                   std::min(heads[link.a],heads[link.b])>=link.sill-1e-9)return {};
            }
            return result;
        };
        // Try the bounded set together first: a two-way split can leave
        // a third wet compartment stranded, so do not require that each
        // individual plane alone passes. Then try axis strips and single
        // cuts to retain the already qualified binary case.
        std::vector<Plane> candidates;
        // A monotone side slope is not a saddle. Require a witnessed
        // ridge between lower neighboring portal sections on both sides.
        // For a level ridge, select one deterministic middle native face.
        for(auto it=seams.begin();it!=seams.end();){
            const auto first=it;
            const int axis=it->first.first;
            const double base=it->second;
            auto last=it++;
            while(it!=seams.end()&&it->first.first==axis&&it->first.second==last->first.second+1&&same_level(it->second,base)){last=it++;}
            const auto prev=first==seams.begin()?seams.end():std::prev(first);
            if(prev==seams.end()||it==seams.end()||prev->first.first!=axis||it->first.first!=axis||
               prev->first.second+1!=first->first.second||last->first.second+1!=it->first.second||
               prev->second>=base-1e-9||it->second>=base-1e-9||base<=r.new_head+1e-9||base>=cap())continue;
            candidates.emplace_back(axis,first->first.second+(last->first.second-first->first.second)/2);
        }
        if(candidates.size()>16)candidates.clear(); // bounded graph fallback
        std::optional<Proposal> best;
        auto attempt=[&](const std::vector<Plane>& v){
            if(v.empty()||v.size()>7)return;
            auto next=build(v);
            if(next&&(!best||next->children.size()>best->children.size()))best=std::move(next);
        };
        attempt(candidates);
        for(int axis:{0,2}){
            std::vector<Plane> selected;
            for(const auto& p:candidates)if(p.first==axis)selected.push_back(p);
            attempt(selected);
        }
        // Bounded subsets; favor complete partitions, no exponential
        // search or arbitrary choice of a fragment's dry ownership.
        for(const auto& p:candidates)attempt({p});
        if(!best){
            // A ridge may turn through a wet corner or surround a pocket.
            // Derive ownership from witnessed low sublevel components,
            // not axial plane minima. The column graph only proposes a
            // boundary: the full affine fragment graph and exact face
            // receipts in build() must still prove every part and portal.
            struct ColumnData {double floor=inf;long double wet=0;std::map<std::size_t,double> edges;};
            std::map<WetColumn,std::size_t> inventory;
            std::vector<WetColumn> columns;
            std::vector<ColumnData> data;
            std::vector<std::size_t> part_column;part_column.reserve(parts.size());
            for(std::size_t i=0;i<parts.size();++i){
                const auto key=wet_column(parts[i]->root);
                const auto [at,inserted]=inventory.emplace(key,inventory.size());
                if(inserted){columns.push_back(key);data.push_back({});}
                const auto j=at->second;part_column.push_back(j);
                data[j].floor=std::min(data[j].floor,low(*parts[i]));data[j].wet+=weights[i];
            }
            for(const auto& edge:edges){
                const auto a=part_column[edge.a],b=part_column[edge.b];
                if(a==b)continue;
                auto set=[&](std::size_t u,std::size_t v){
                    auto [at,inserted]=data[u].edges.emplace(v,edge.h);
                    if(!inserted)at->second=std::min(at->second,edge.h);
                };
                set(a,b);set(b,a);
            }
            std::set<double,std::greater<double>> heights;
            for(const auto& d:data)for(const auto& [peer,h]:d.edges){
                (void)peer;
                if(h>r.new_head+1e-9&&h<=r.old_head+1e-9&&h<cap())heights.insert(h);
            }
            // Bound both the number of proposals and the column graph.
            // Unknown/stacked geometry never gets an arbitrary owner.
            if(data.size()<=4096){
                std::size_t attempts=0;
                for(const auto threshold:heights){
                    if(++attempts>32)break;
                    const auto none=data.size();
                    std::vector<bool> visited(data.size(),false);
                    std::vector<std::vector<std::size_t>> components;
                    for(std::size_t i=0;i<data.size();++i){
                        if(visited[i]||data[i].floor>=threshold-1e-9)continue;
                        std::vector<std::size_t> queue{i};visited[i]=true;
                        long double weight=0;
                        for(std::size_t q=0;q<queue.size();++q){
                            const auto j=queue[q];weight+=data[j].wet;
                            for(const auto& [peer,h]:data[j].edges)
                                if(!visited[peer]&&h<threshold-1e-9&&data[peer].floor<threshold-1e-9){
                                    visited[peer]=true;queue.push_back(peer);
                                }
                        }
                        if(weight>implicit_geometry::epsilon)components.push_back(std::move(queue));
                    }
                    if(components.size()<2||components.size()>8)continue;
                    using Label=std::tuple<double,std::size_t,std::size_t>;
                    using Entry=std::tuple<double,std::size_t,std::size_t,std::size_t>;
                    std::vector<Label> label(data.size(),Label{inf,none,none});
                    std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> open;
                    for(std::size_t k=0;k<components.size();++k)for(const auto j:components[k]){
                        label[j]={threshold,0,k};open.emplace(threshold,0,k,j);
                    }
                    while(!open.empty()){
                        const auto [h,steps,k,j]=open.top();open.pop();
                        if(label[j]!=Label{h,steps,k})continue;
                        for(const auto& [peer,opening]:data[j].edges){
                            const Label next{std::max(h,opening),steps+1,k};
                            if(next<label[peer]){
                                label[peer]=next;open.emplace(std::get<0>(next),steps+1,k,peer);
                            }
                        }
                    }
                    WetColumns proposed;bool valid=true;
                    const WetColumn old_column{int(std::floor(seed_[0])),int(std::floor(seed_[2]))};
                    const auto old=inventory.find(old_column);
                    if(old==inventory.end()||std::get<2>(label[old->second])==none)continue;
                    const auto primary=std::get<2>(label[old->second]);
                    for(std::size_t j=0;j<columns.size();++j){
                        auto k=std::get<2>(label[j]);
                        if(k==none){valid=false;break;}
                        if(k==primary)k=0;else if(k==0)k=primary;
                        proposed.emplace(columns[j],k);
                    }
                    if(!valid)continue;
                    auto candidate=build({},&proposed);
                    if(candidate){best=std::move(candidate);break;}
                }
            }
        }
        if(!best)return r;
        auto family=std::make_shared<const WetFamily>(WetFamily{best->children.size(),best->links,retained_cuts_.size(),std::move(best->columns)});
        for(auto& child:best->children)child.wet_family_=family;
        network_children_=std::move(best->children);network_child_stocks_=std::move(best->stocks);
        network_wet_links_=std::move(best->links);
        network_wet_sill_=network_wet_links_.front().sill;revision_=f.revision;
        r.pool_count=network_children_.size();r.split_sill=*network_wet_sill_;r.new_head=best->head;r.new_ml=0;
        for(const auto& child:network_children_)r.new_ml+=child.profile_.ml.back();
        r.reused=exterior.size();r.inserted=parts.size()-r.reused;
        r.new_floor_ticks=network_children_.front().profile_.floor_ticks;r.anchor_after=network_children_.front().seed_;
        r.anchor_changed=r.anchor_before!=r.anchor_after;r.status="PARTITIONED";r.reason="WET_SADDLE_CHILDREN";return r;
    }

public:
    const auto& network_children()const{return network_children_;}
    const auto& network_child_stocks()const{return network_child_stocks_;}
    const auto& network_wet_sill()const{return network_wet_sill_;}
    const auto& network_wet_links()const{return network_wet_links_;}
    explicit ImplicitStorageRevision(const B& b,bool network=false):seed_(b.seed_position()),generation_(b.generation()),ceiling_(b.ceiling_ticks()){
        const auto f=b.retained_capture();const auto p=b.profile();
        if(!f.available||!p||(b.partitioned()&&(!network||b.legacy_cuts())))throw std::invalid_argument("storage requires ready unpartitioned observation");
        retained_cuts_=b.section_cuts();terminal_m_=p->terminal_m;
        for(std::size_t i=0;i<retained_cuts_.size();++i)owned_cuts_.push_back(i);
        origin_=f.origin;size_=f.size;revision_=f.revision;bytes_.assign(f.bytes.begin(),f.bytes.end());
        for(const auto& id:b.settled()){
            const auto* part=b.piece(id.first,id.second);if(!part)throw std::invalid_argument("missing settled piece");
            pieces_[id.first].push_back(*part);contribution(delta_,*part,ceiling_,1);++parts_;
        }
        const auto c=curve(delta_,p->floor_ticks,ceiling_,origin_,size_);
        if(!c||c->ml!=p->ml)throw std::invalid_argument("retained capacity mismatch");
        profile_=*p;
        if(!retained_cuts_.empty()){
            B worker(retained_cuts_,ceiling_,terminal_m_);
            for(const auto& [root,parts]:pieces_)if(!record_root(worker,root,parts,cut_records_))
                throw std::invalid_argument("retained native cut receipt mismatch");
        }
    }
    const auto& cuts()const{return retained_cuts_;}
    const auto& owned_cuts()const{return owned_cuts_;}
    CutRecord cut_receipts()const{
        CutRecord all{std::vector<double>(retained_cuts_.size(),0.0),std::vector<std::vector<double>>(retained_cuts_.size())};
        for(const auto& [root,rec]:cut_records_){
            (void)root;
            for(std::size_t i=0;i<rec.areas.size();++i){
                all.areas[i]+=rec.areas[i];
                all.faces[i].insert(all.faces[i].end(),rec.faces[i].begin(),rec.faces[i].end());
            }
        }
        return all;
    }
    const B::Profile& profile()const{return profile_;}
    const auto& retained_pieces()const{return pieces_;}
    const auto& partition()const{return partition_;}
    const Point& anchor()const{return seed_;}
    const Root& origin()const{return origin_;}
    const Root& size()const{return size_;}
    std::uint64_t revision()const{return revision_;}
    std::uint64_t generation()const{return generation_;}
    std::size_t parts()const{return parts_;}
    // Rejoin only an entire actual cap-disconnected split family, with
    // a single bounded excavation observation. Reconstruct the graph
    // from each CURRENT retained child, not from the discarded parent.
    // All failure exits leave every input model unchanged.
    std::unique_ptr<ImplicitStorageRevision> rejoin(
        const std::vector<const ImplicitStorageRevision*>& children,
        const std::vector<std::int64_t>& stocks,const Sdf16Capture& f,std::uint64_t gen,
        const Root& lo,const Root& hi,Receipt& r)const{
        return rejoin_impl(children,stocks,f,gen,lo,hi,r,false);
    }
private:
    std::unique_ptr<ImplicitStorageRevision> rejoin_impl(
        const std::vector<const ImplicitStorageRevision*>& children,
        const std::vector<std::int64_t>& stocks,const Sdf16Capture& f,std::uint64_t gen,
        const Root& lo,const Root& hi,Receipt& r,bool subset)const{
        r=Receipt{};r.reason="REJOIN_FAMILY_UNPROVEN";
        if(!split_family_||(!subset&&split_slot_!=0)||children.empty()||children.front()!=this||
           (!subset&&children.size()!=split_family_->count)||children.size()>split_family_->count||children.size()!=stocks.size()||children.size()<2||
           gen!=generation_||f.revision!=revision_+1||!f.available)return {};
        auto out=std::make_unique<ImplicitStorageRevision>(*this);
        out->pieces_.clear();out->cut_records_.clear();out->delta_.clear();out->owned_cuts_.clear();out->parts_=0;
        using Id=std::pair<Root,int>;
        std::map<Id,std::size_t> owners;
        std::set<std::size_t> slots,cuts;
        std::vector<double> heads;
        std::int64_t total=0;
        std::vector<double> cut_areas(retained_cuts_.size(),0.0);
        std::vector<std::vector<CutTriangle>> cut_geometry(retained_cuts_.size());
        for(std::size_t i=0;i<children.size();++i){
            const auto* c=children[i];
            if(!c||c->split_family_!=split_family_||!slots.insert(c->split_slot_).second||
               c->revision_!=revision_||c->generation_!=gen||c->origin_!=origin_||c->size_!=size_||
               c->ceiling_!=ceiling_||c->cap()!=cap()||c->bytes_!=bytes_||c->partition_||!c->network_children_.empty()||
               c->retained_cuts_.size()!=retained_cuts_.size()||stocks[i]<0||stocks[i]>c->profile_.ml.back()||
               total>std::numeric_limits<std::int64_t>::max()-stocks[i])return {};
            for(std::size_t j=0;j<retained_cuts_.size();++j)if(!same_cut_definition(c->retained_cuts_[j],retained_cuts_[j]))return {};
            total+=stocks[i];r.old_ml+=c->profile_.ml.back();heads.push_back(level_for(c->profile_,stocks[i]));
            const auto faces=c->cut_receipts();
            for(const auto j:c->owned_cuts_){
                if(j>=retained_cuts_.size()||!cuts.insert(j).second||faces.areas[j]<=implicit_geometry::epsilon)return {};
                cut_areas[j]=faces.areas[j];cut_geometry[j]=cut_triangles(faces.faces[j]);
            }
            for(const auto& [root,parts]:c->pieces_)for(const auto& p:parts){
                if(!owners.emplace(Id{root,p.part},i).second||++out->parts_>max_exterior_parts){r.reason="REJOIN_DUPLICATE_OR_BUDGET";return {};}
                out->pieces_[root].push_back(p);
            }
        }
        if(!subset&&cuts.size()!=retained_cuts_.size())return {};
        out->owned_cuts_.assign(cuts.begin(),cuts.end());
        // No envelope growth, new cut, changed halo, or deposition in
        // this transaction. Ordinary child patches remain a fallback.
        r.reason="REJOIN_PATCH_BOUNDS";
        std::size_t count=1,roots=1;
        for(int a=0;a<3;++a){
            if(f.size[a]<3||f.size[a]>64||f.origin[a]<origin_[a]||
               std::int64_t(f.origin[a])+f.size[a]>std::int64_t(origin_[a])+size_[a]||
               lo[a]>hi[a]||lo[a]<=f.origin[a]||hi[a]>=std::int64_t(f.origin[a])+f.size[a]-1)return {};
            count*=std::size_t(f.size[a]);roots*=std::size_t(f.size[a]-1);
        }
        if(roots>max_patch_roots||f.bytes.size()!=count*2||f.bytes.size()>=bytes_.size())return {};
        for(const auto& c:retained_cuts_)if(plane_hits(c,{f.origin[0]-1,f.origin[1],f.origin[2]-1},{f.size[0]+2,f.size[1],f.size[2]+2})){
            r.reason="REJOIN_CUT_TOUCHED";return {};
        }
        auto raw=[](std::uint8_t l,std::uint8_t h){const int v=int(l)+256*int(h);return v>=32768?v-65536:v;};
        for(int z=f.origin[2];z<f.origin[2]+f.size[2];++z)for(int x=f.origin[0];x<f.origin[0]+f.size[0];++x)for(int y=f.origin[1];y<f.origin[1]+f.size[1];++y){
            const Root k{x,y,z};const auto a=offset(k,f.origin,f.size),b=offset(k,origin_,size_);
            const auto old=raw(bytes_[b],bytes_[b+1]),now=raw(f.bytes[a],f.bytes[a+1]);
            if(now==old)continue;
            if(now<old){r.reason="REJOIN_NOT_EXCAVATION";return {};}
            for(int j=0;j<3;++j)if(k[j]<lo[j]||k[j]>hi[j]||k[j]==origin_[j]||k[j]==origin_[j]+size_[j]-1){
                r.reason="REJOIN_CHANGED_HALO";return {};
            }
            ++r.changed_samples;
        }
        if(!r.changed_samples){r.reason="REJOIN_NO_CHANGE";return {};}
        std::optional<B> worker;
        if(!retained_cuts_.empty())worker=B(retained_cuts_,ceiling_,terminal_m_);
        const B* geometry=worker?&*worker:nullptr;
        auto before=out->graph(field(),f.origin,f.size,false,geometry);
        if(!before.valid){r.reason="REJOIN_OLD_GRAPH";return {};}
        auto old=out->exact(before,f.origin,f.size);
        if(!old.valid){r.reason="REJOIN_OLD_EXTERIOR";return {};}
        auto node_map=[](const Graph& g,const Exact& proof){
            std::vector<const Piece*> v(g.edges.size(),nullptr);
            for(std::size_t j=0;j<g.pieces.size();++j)v[j]=&g.pieces[j];
            for(const auto& [p,j]:proof.exterior)v[j]=p;
            return v;
        };
        auto locate=[](const std::vector<const Piece*>& nodes,const Point& seed){
            Root root{};Point local{};
            for(int a=0;a<3;++a){root[a]=int(std::floor(seed[a]));local[a]=seed[a]-root[a];}
            auto slot=nodes.size();
            for(std::size_t j=0;j<nodes.size();++j)if(nodes[j]){
                const auto& p=*nodes[j];
                if(p.root==root&&(p.full||(implicit_geometry::contains_tetra(local,p.tetra_part())&&p.sdf(local)>0))&&
                   std::none_of(p.section_cuts.begin(),p.section_cuts.end(),[&](const auto& c){return c.eval(seed)<-implicit_geometry::epsilon;})&&
                   (slot==nodes.size()||p.part<nodes[slot]->part))slot=j;
            }
            return slot;
        };
        const auto old_nodes=node_map(before,old);
        std::map<Id,std::size_t> observed;
        for(std::size_t j=0;j<old_nodes.size();++j)if(old_nodes[j])
            observed.emplace(Id{old_nodes[j]->root,old_nodes[j]->part},j);
        // Verify each old component independently including dry geometry.
        r.reason="REJOIN_OLD_OWNERSHIP";
        for(std::size_t i=0;i<children.size();++i){
            const auto seed=locate(old_nodes,children[i]->seed_);
            if(seed==old_nodes.size())return {};
            const auto labels=before.distances({{seed,double(old_nodes[seed]->root[1])+old_nodes[seed]->min_y}},cap());
            for(const auto& [key,j]:observed){
                const auto it=owners.find(key);const bool owned=it!=owners.end()&&it->second==i;
                if(owned!=std::isfinite(labels[j]))return {};
                if(owned){
                    const auto& ps=children[i]->pieces_.at(key.first);
                    const auto p=std::find_if(ps.begin(),ps.end(),[&](const auto& q){return q.part==key.second;});
                    if(p==ps.end()||!same_level(p->activation,labels[j]))return {};
                }
            }
            for(const auto& t:before.terminals)if(std::isfinite(labels[t.node])&&before.edges[t.node].size()!=2)return {};
        }
        for(const auto& [key,i]:owners){(void)i;if(!observed.contains(key))return {};}
        auto after=out->graph(f,f.origin,f.size,false,geometry);
        if(!after.valid){r.reason="REJOIN_NEW_GRAPH";return {};}
        auto next=out->exact(after,f.origin,f.size,true,0);
        if(!next.valid){r.reason=next.reason;return {};}
        const auto new_nodes=node_map(after,next);
        // Entire prior family must be connected below cap. If it is not,
        // let ordinary independent patches handle this non-rejoin edit.
        r.reason="REJOIN_NOT_CONNECTED";
        double saddle=-inf;
        for(const auto* c:children){
            const auto j=locate(new_nodes,c->seed_);
            if(j==new_nodes.size()||!std::isfinite(next.labels[j]))return {};
            saddle=std::max(saddle,next.labels[j]);
        }
        std::map<Root,std::vector<std::size_t>> new_by_root;
        for(std::size_t j=0;j<new_nodes.size();++j)if(new_nodes[j]&&std::isfinite(next.labels[j]))new_by_root[new_nodes[j]->root].push_back(j);
        // Monotone excavation cannot remove old convex free space.
        // Require a single reachable current fragment to contain each
        // prior fragment (all vertices against its tetrahedron/SDF/cut
        // halfspaces). Exterior pieces are reused exactly. This avoids
        // double-counting coplanar triangles in a numerical intersection.
        const auto contains_piece=[](const Piece& prior,const Piece& current){
            if(prior.root!=current.root)return false;
            if(current.full)return true;
            if(prior.full||prior.tetra_part()!=current.tetra_part())return false;
            for(const auto& face:prior.solid_cut)for(const auto& v:face){
                if(current.sdf(v)<-implicit_geometry::epsilon)return false;
                Point world=v;
                for(int a=0;a<3;++a)world[a]+=double(prior.root[a]);
                for(const auto& cut:current.section_cuts)if(cut.eval(world)<-implicit_geometry::epsilon)return false;
            }
            return true;
        };
        r.reason="REJOIN_SURVIVING_GEOMETRY_UNPROVEN";
        std::map<Id,std::size_t> surviving_nodes;
        for(const auto& [key,i]:owners){
            const auto j=observed.at(key);const auto* p=old_nodes[j];
            const auto found=new_by_root.find(key.first);
            if(found==new_by_root.end())return {};
            for(const auto k:found->second)if(contains_piece(*p,*new_nodes[k])){
                if(!surviving_nodes.emplace(key,k).second)return {};
            }
            if(!surviving_nodes.contains(key))return {};
            (void)i;
        }
        // Build the exact merged curve and retained cut records. Only
        // edited roots were regenerated from the terrain observation.
        Pieces merged;
        out->parts_=0;out->delta_.clear();
        for(std::size_t j=0;j<new_nodes.size();++j)if(new_nodes[j]&&std::isfinite(next.labels[j])){
            auto p=*new_nodes[j];p.activation=next.labels[j];p.prepare_curve();
            out->contribution(out->delta_,p,ceiling_,1);merged[p.root].push_back(std::move(p));++out->parts_;
            if(j<after.pieces.size())++r.inserted;else ++r.reused;
        }
        if(out->parts_==0||out->parts_>max_exterior_parts)return {};
        const auto floor=std::int64_t(std::floor(next.anchor_level*16));
        const auto curve=out->curve(out->delta_,floor,ceiling_,origin_,size_);
        if(!curve||total>curve->ml.back()){r.reason="REJOIN_CAPACITY_UNPROVEN";return {};}
        r.new_head=level_for(*curve,total);r.split_sill=saddle;
        // A cap connection alone cannot teleport water across a dry
        // saddle. Even if the new head reaches the common saddle, keep
        // any previously wet pocket that is not connected at that head.
        if(total>0&&r.new_head<=saddle+1e-9){r.reason="REJOIN_WET_SADDLE_PENDING";return {};}
        for(const auto& [key,i]:owners){
            if(stocks[i]==0)continue;
            const auto* p=old_nodes[observed.at(key)];
            const auto& ps=children[i]->pieces_.at(key.first);
            const auto original=std::find_if(ps.begin(),ps.end(),[&](const auto& q){return q.part==key.second;});
            if(original->activation>=heads[i])continue;
            const auto activation=next.labels[surviving_nodes.at(key)];
            if(activation>=r.new_head-1e-9&&p->below(std::min(heads[i],activation))>implicit_geometry::epsilon){
                r.reason="REJOIN_WET_SADDLE_PENDING";return {};
            }
        }
        out->pieces_=std::move(merged);
        for(auto& [root,parts]:out->pieces_){
            std::sort(parts.begin(),parts.end(),[](const auto& a,const auto& b){return a.part<b.part;});
            if(worker&&!record_root(*worker,root,parts,out->cut_records_)){r.reason="REJOIN_CUT_RECEIPT";return {};}
        }
        if(worker){
            const auto actual=out->cut_receipts();
            for(std::size_t j=0;j<retained_cuts_.size();++j){
                const auto faces=cut_triangles(actual.faces[j]);
                if(std::abs(actual.areas[j]-cut_areas[j])>1e-8||faces.size()!=cut_geometry[j].size()){r.reason="REJOIN_CUT_CHANGED";return {};}
                for(std::size_t k=0;k<faces.size();++k)for(std::size_t a=0;a<6;++a)
                    if(std::abs(faces[k][a]-cut_geometry[j][k][a])>1e-8){r.reason="REJOIN_CUT_CHANGED";return {};}
            }
        }
        for(int z=f.origin[2];z<f.origin[2]+f.size[2];++z)for(int x=f.origin[0];x<f.origin[0]+f.size[0];++x){
            const Root k{x,f.origin[1],z};const auto src=offset(k,f.origin,f.size),dst=offset(k,origin_,size_);
            std::copy_n(f.bytes.begin()+std::ptrdiff_t(src),2*std::size_t(f.size[1]),out->bytes_.begin()+std::ptrdiff_t(dst));
        }
        out->seed_=next.anchor;out->profile_=*curve;out->revision_=f.revision;
        out->split_family_.reset();out->split_slot_=0;
        // Preserve native mask IDs after rejoin; speculative extension
        // stays guarded until the separate extension proof is supplied.
        r.status="REJOINED";r.reason="CAP_FAMILY_REJOIN";r.pool_count=children.size();r.new_ml=curve->ml.back();
        r.new_floor_ticks=floor;r.anchor_before=seed_;r.anchor_after=out->seed_;r.anchor_changed=r.anchor_before!=r.anchor_after;
        r.roots=roots;r.capture_origin=f.origin;r.capture_size=f.size;r.exterior_checked=next.exterior.size();
        return out;
    }
public:
    // Atomically reconcile all live members of a CAP family, including unchanged inherited external cuts.
    // A subset candidate is never exposed alone: every other physical owner
    // must independently reconcile the same edit, then exact piece ownership
    // and all current integer stocks are checked before issuing new lineage.
    struct CapFamilyResult {
        std::vector<ImplicitStorageRevision> models;
        std::vector<std::int64_t> stocks;
        std::vector<std::vector<std::size_t>> parents;
    };
    CapFamilyResult reconcile_cap_family(
        const std::vector<const ImplicitStorageRevision*>& siblings,
        const std::vector<std::int64_t>& stocks,const Sdf16Capture& f,std::uint64_t gen,
        const Root& lo,const Root& hi,Receipt& r,const Sdf16Capture* slab=nullptr)const{
        r=Receipt{};r.reason="CAP_FAMILY_IDENTITY_UNPROVEN";
        const auto n=siblings.size();
        if(!split_family_||split_slot_!=0||n<2||n>8||n!=split_family_->count||n!=stocks.size()||
           siblings.front()!=this||gen!=generation_||f.revision!=revision_+1||!f.available||
           (f.origin==origin_&&f.size==size_))return {};
        using Id=std::pair<Root,int>;
        std::set<Id> old_owned;
        std::set<std::size_t> original_slots;
        // Every original plane is retained by every child; every actual
        // aperture is owned by exactly one current child. Unowned planes
        // are metadata only and must have no positive geometry.
        const auto cut_count=retained_cuts_.size();
        std::vector<std::size_t> prior_cut_owner(cut_count,n);
        std::vector<CutRecord> prior_cut_receipts;
        if(cut_count!=0){
            if(slab||f.origin[1]<origin_[1]){r.reason="CAP_FAMILY_CUT_EXTENSION_UNPROVEN";return {};}
            for(const auto& cut:retained_cuts_)if(plane_hits(cut,{f.origin[0]-1,f.origin[1],f.origin[2]-1},{f.size[0]+2,f.size[1],f.size[2]+2})){
                r.reason="CAP_FAMILY_CUT_TOUCHED";return {};
            }
        }
        std::int64_t total=0;
        for(std::size_t i=0;i<n;++i){
            const auto* c=siblings[i];
            if(!c||c->split_family_!=split_family_||c->split_slot_>=n||!original_slots.insert(c->split_slot_).second||c->partition_||c->wet_saddle_child_||
               !c->network_children_.empty()||c->retained_cuts_.size()!=cut_count||c->cap()!=cap()||c->origin_!=origin_||c->size_!=size_||
               c->bytes_!=bytes_||c->revision_!=revision_||c->generation_!=gen||c->ceiling_!=ceiling_||
               stocks[i]<0||stocks[i]>c->profile_.ml.back()||total>std::numeric_limits<std::int64_t>::max()-stocks[i])return {};
            total+=stocks[i];
            for(std::size_t j=0;j<cut_count;++j)if(!same_cut_definition(c->retained_cuts_[j],retained_cuts_[j]))return {};
            if(cut_count){
                const auto faces=c->cut_receipts();
                std::set<std::size_t> local;
                for(const auto j:c->owned_cuts_){
                    if(j>=cut_count||prior_cut_owner[j]!=n||!local.insert(j).second||faces.areas[j]<=implicit_geometry::epsilon)return {};
                    prior_cut_owner[j]=i;
                }
                for(std::size_t j=0;j<cut_count;++j)if(!local.contains(j)&&(faces.areas[j]>implicit_geometry::epsilon||!faces.faces[j].empty()))return {};
                prior_cut_receipts.push_back(faces);
            }
            for(const auto& [root,parts]:c->pieces_)for(const auto& p:parts)
                if(!old_owned.emplace(root,p.part).second)return {};
        }
        if(std::find(prior_cut_owner.begin(),prior_cut_owner.end(),n)!=prior_cut_owner.end())return {};
        // Each option has exact current parents and all of their resulting
        // children. Singletons may stay independent or split again.
        struct Option { unsigned mask=0; CapFamilyResult value; Receipt proof; };
        std::vector<Option> options;
        std::size_t option_parts=0,option_bytes=0;
        const auto store_option=[&](Option opt){
            std::size_t parts=0,bytes=0;
            for(const auto& c:opt.value.models){parts+=c.parts_;bytes+=c.bytes_.size();}
            if(parts>4*max_exterior_parts-option_parts||bytes>8*implicit_root_limit-option_bytes)return false;
            option_parts+=parts;option_bytes+=bytes;options.push_back(std::move(opt));return true;
        };
        Receipt pending;pending.reason="CAP_FAMILY_COMPONENT_UNPROVEN";
        auto note=[&](const Receipt& q){
            if(q.frontier_known||std::string_view(q.reason)=="LOWER_ENVELOPE_SLAB_REQUIRED")pending=q;
            else if(!pending.frontier_known&&std::string_view(pending.reason)!="LOWER_ENVELOPE_SLAB_REQUIRED")pending=q;
        };
        for(std::size_t i=0;i<n;++i){
            auto child=*siblings[i];
            auto q=child.patch_impl(f,gen,lo,hi,slab,stocks[i],true,true,false,false,true,false,true);
            Option opt;opt.mask=1u<<i;opt.proof=q;
            if(std::string_view(q.status)=="PATCHED"&&!child.partition_){
                if(stocks[i]>child.profile_.ml.back())continue;
                // A cut-preserving rooted patch may relabel retained exterior
                // activations. Refresh only native cut receipts from owned
                // pieces, as in the existing wet-family transaction.
                if(cut_count){
                    B worker(child.retained_cuts_,child.ceiling_,child.terminal_m_);
                    CutRecords records;bool valid=true;
                    for(const auto& [root,parts]:child.pieces_)if(!record_root(worker,root,parts,records)){valid=false;break;}
                    if(!valid)continue;
                    child.cut_records_=std::move(records);
                }
                opt.value.models.push_back(std::move(child));opt.value.stocks.push_back(stocks[i]);opt.value.parents.push_back({i});
            }else if(std::string_view(q.status)=="PARTITIONED"&&std::string_view(q.reason)=="CAP_DISCONNECTED_CHILDREN"){
                opt.value.models=std::move(child.network_children_);
                opt.value.stocks=std::move(child.network_child_stocks_);
                opt.value.parents.assign(opt.value.models.size(),std::vector<std::size_t>{i});
            }else{note(q);continue;}
            if(!store_option(std::move(opt))){r.reason="CAP_FAMILY_PROPOSAL_BUDGET";return {};}
        }
        const unsigned all=(1u<<n)-1;
        // Search exact covers using singletons first; no manufactured
        // union solely because two observation AABBs overlap.
        auto cover=[&]()->CapFamilyResult{
            std::vector<const Option*> chosen;
            std::set<Id> owned;
            std::size_t output_count=0,visits=0;
            auto walk=[&](auto&& self,unsigned done)->bool{
                if(done==all)return true;
                if(++visits>256)return false;
                unsigned first=1;while(done&first)first<<=1;
                for(const auto& opt:options){
                    if(!(opt.mask&first)||(done&opt.mask)||output_count+opt.value.models.size()>8)continue;
                    std::vector<Id> added;bool valid=true;
                    for(const auto& c:opt.value.models)for(const auto& [root,parts]:c.pieces_)for(const auto& p:parts){
                        Id id{root,p.part};
                        if(!owned.insert(id).second)valid=false;else added.push_back(id);
                    }
                    if(valid){
                        chosen.push_back(&opt);output_count+=opt.value.models.size();
                        if(self(self,done|opt.mask))return true;
                        output_count-=opt.value.models.size();chosen.pop_back();
                    }
                    for(const auto& id:added)owned.erase(id);
                }
                return false;
            };
            if(!walk(walk,0))return {};
            CapFamilyResult result;Receipt proof;std::int64_t assigned=0;
            std::set<std::size_t> current_cuts;
            for(const auto* opt:chosen){
                proof.roots+=opt->proof.roots;proof.reused+=opt->proof.reused;proof.inserted+=opt->proof.inserted;
                proof.removed+=opt->proof.removed;proof.changed_samples=std::max(proof.changed_samples,opt->proof.changed_samples);
                proof.exterior_checked+=opt->proof.exterior_checked;proof.exterior_relabelled+=opt->proof.exterior_relabelled;
                proof.lower_added_m=std::max(proof.lower_added_m,opt->proof.lower_added_m);proof.added_samples=std::max(proof.added_samples,opt->proof.added_samples);
                for(std::size_t k=0;k<opt->value.models.size();++k){
                    const auto& c=opt->value.models[k];const auto v=opt->value.stocks[k];
                    if(c.revision_!=f.revision||c.generation_!=gen||c.partition_||c.wet_saddle_child_||
                       v<0||v>c.profile_.ml.back()||assigned>total-v)return {};
                    if(!result.models.empty()&&(c.origin_!=result.models.front().origin_||c.size_!=result.models.front().size_||c.bytes_!=result.models.front().bytes_))return {};
                    if(c.retained_cuts_.size()!=cut_count)return {};
                    for(std::size_t j=0;j<cut_count;++j)if(!same_cut_definition(c.retained_cuts_[j],retained_cuts_[j]))return {};
                    if(cut_count){
                        const auto faces=c.cut_receipts();
                        std::set<std::size_t> local;
                        for(const auto j:c.owned_cuts_){
                            if(j>=cut_count||!local.insert(j).second||!current_cuts.insert(j).second||
                               !(opt->mask&(1u<<prior_cut_owner[j]))||faces.areas[j]<=implicit_geometry::epsilon||
                               !same_cut_aperture(prior_cut_receipts[prior_cut_owner[j]],faces,j))return {};
                        }
                        for(std::size_t j=0;j<cut_count;++j)if(!local.contains(j)&&(faces.areas[j]>implicit_geometry::epsilon||!faces.faces[j].empty()))return {};
                    }
                    assigned+=v;result.models.push_back(c);result.stocks.push_back(v);result.parents.push_back(opt->value.parents[k]);
                }
            }
            if(assigned!=total||current_cuts.size()!=cut_count||result.models.empty()||result.models.size()>8)return {};
            const auto family=result.models.size()>1?std::make_shared<const SplitFamily>(SplitFamily{result.models.size()}):nullptr;
            for(std::size_t i=0;i<result.models.size();++i){
                auto& c=result.models[i];c.split_family_=family;c.split_slot_=i;proof.new_ml+=c.profile_.ml.back();
            }
            for(const auto* c:siblings)proof.old_ml+=c->profile_.ml.back();
            proof.status="CAP_FAMILY_RECONCILED";proof.reason="CAP_FAMILY_CURRENT_OWNERSHIP_PROVEN";
            proof.pool_count=result.models.size();proof.capture_origin=f.origin;proof.capture_size=f.size;r=proof;
            return result;
        };
        auto result=cover();if(!result.models.empty())return result;
        // A lower extension cannot be a simultaneous geometric rejoin.
        // Keep the existing lower-slab protocol and all of its guards.
        if(f.origin[1]<origin_[1]){r=pending;r.status="INCONCLUSIVE";return {};}
        // Try larger true unions first, then smaller groups, with a fixed
        // proposal budget. Every candidate uses the existing monotone
        // excavation, wet-saddle and surviving-piece proofs.
        std::size_t attempts=0;
        for(std::size_t count=n;count>=2;--count){
            for(unsigned mask=1;mask<=all;++mask){
                std::size_t bits=0;for(unsigned m=mask;m;m>>=1)bits+=m&1u;
                if(bits!=count)continue;
                if(++attempts>32){r=pending;r.status="INCONCLUSIVE";return {};}
                std::vector<const ImplicitStorageRevision*> group;std::vector<std::int64_t> amounts;
                std::vector<std::size_t> parents;
                for(std::size_t i=0;i<n;++i)if(mask&(1u<<i)){group.push_back(siblings[i]);amounts.push_back(stocks[i]);parents.push_back(i);}
                Receipt q;auto merged=group[0]->rejoin_impl(group,amounts,f,gen,lo,hi,q,true);
                if(!merged){note(q);continue;}
                Option opt;opt.mask=mask;opt.proof=q;
                opt.value.models.push_back(std::move(*merged));opt.value.stocks.push_back(std::accumulate(amounts.begin(),amounts.end(),std::int64_t{0}));
                opt.value.parents.push_back(std::move(parents));if(!store_option(std::move(opt))){r.reason="CAP_FAMILY_PROPOSAL_BUDGET";return {};}
                result=cover();if(!result.models.empty())return result;
            }
        }
        r=pending;r.status="INCONCLUSIVE";return {};
    }
    // A committed edit completely disjoint from retained sample bounds
    // cannot change any retained interpolation cell. Bounds are inclusive.
    Receipt disjoint(const Root& lo,const Root& hi,std::uint64_t rev,std::uint64_t gen){
        Receipt r;r.old_ml=r.new_ml=profile_.ml.back();
        if(!network_children_.empty()){r.reason="PARTITION_TRANSACTION_ALREADY_MATERIALIZED";return r;}
        r.old_floor_ticks=r.new_floor_ticks=profile_.floor_ticks;r.anchor_before=r.anchor_after=seed_;
        if(gen!=generation_||rev!=revision_+1){r.reason="EPOCH_GAP";return r;}
        bool apart=false;
        for(int a=0;a<3;++a){
            if(lo[a]>hi[a]){r.reason="INVALID_BOUNDS";return r;}
            apart|=hi[a]<origin_[a]||lo[a]>=std::int64_t(origin_[a])+size_[a];
        }
        if(!apart){r.reason="EDIT_INTERSECTS_CAPTURE";return r;}
        revision_=rev;r.status="PATCHED";r.reason="DISJOINT_REUSED";r.reused=parts_;return r;
    }
    Receipt patch(const Sdf16Capture& f,std::uint64_t gen,const Root& dirty_lo,const Root& dirty_hi,const Sdf16Capture* slab=nullptr,std::int64_t stock_ml=-1,bool resolve_partition=false,bool reconcile_cuts=false,bool reconcile_banks=false,bool reconcile_outlets=false,bool network_partition=false){
        return patch_impl(f,gen,dirty_lo,dirty_hi,slab,stock_ml,resolve_partition,reconcile_cuts,reconcile_banks,reconcile_outlets,network_partition,false);
    }
private:
    Receipt patch_impl(const Sdf16Capture& f,std::uint64_t gen,const Root& dirty_lo,const Root& dirty_hi,const Sdf16Capture* slab,std::int64_t stock_ml,bool resolve_partition,bool reconcile_cuts,bool reconcile_banks,bool reconcile_outlets,bool network_partition,bool joint_wet,bool joint_cap=false){
        Receipt r;r.old_ml=r.new_ml=profile_.ml.back();
        r.old_floor_ticks=r.new_floor_ticks=profile_.floor_ticks;
        r.anchor_before=r.anchor_after=seed_;
        if(!network_children_.empty()){r.reason="PARTITION_TRANSACTION_ALREADY_MATERIALIZED";return r;}
        if(wet_saddle_child_&&!joint_wet){r.reason="WET_SADDLE_JOINT_EDIT_REQUIRED";return r;}
        if(partition_&&(!resolve_partition||stock_ml!=partition_->stock_ml)){r.reason="PARTITION_STOCK_MISMATCH";return r;}
        if(stock_ml< -1){r.reason="INVALID_STOCK";return r;}
        if(gen!=generation_||f.revision!=revision_+1){r.reason="EPOCH_GAP";return r;}
        if(!f.available){r.reason="UNKNOWN_CAPTURE";return r;}
        r.capture_origin=f.origin;r.capture_size=f.size;
        // Only the lower observation face may grow in this delivery.
        // A lateral or upper escape remains a potential outlet. A lower
        // extension must include the old seam, then prove rooted closure.
        const bool growing=f.origin[1]<origin_[1];
        Root envelope_o=origin_,envelope_s=size_,old_o=f.origin,old_s=f.size;
        if(growing){
            const auto depth=std::int64_t(origin_[1])-f.origin[1];
            if(depth>max_lower_growth||std::int64_t(f.origin[1])+f.size[1]<=std::int64_t(origin_[1])+1){r.reason="LOWER_ENVELOPE_LIMIT";return r;}
            envelope_o[1]=f.origin[1];envelope_s[1]+=int(depth);
            old_o[1]=origin_[1];old_s[1]-=int(depth);
            r.slab_origin={origin_[0],f.origin[1],origin_[2]};
            r.slab_size={size_[0],int(depth)+1,size_[2]};
            r.lower_added_m=int(depth);
            r.added_samples=std::size_t(size_[0])*std::size_t(size_[2])*std::size_t(depth);
            if(std::size_t(envelope_s[0])*std::size_t(envelope_s[1])*std::size_t(envelope_s[2])>implicit_root_limit){r.reason="LOWER_ENVELOPE_BUDGET";return r;}
        }else if(slab){r.reason="UNEXPECTED_EXTENSION_SLAB";return r;}
        std::size_t count=1,roots=1;
        for(int a=0;a<3;++a){
            if(f.size[a]<3||f.size[a]>64||f.origin[a]<envelope_o[a]||std::int64_t(f.origin[a])+f.size[a]>std::int64_t(envelope_o[a])+envelope_s[a]||
               dirty_lo[a]>dirty_hi[a]||
               (dirty_lo[a]<=f.origin[a]&&f.origin[a]!=envelope_o[a])||
               (dirty_hi[a]>=std::int64_t(f.origin[a])+f.size[a]-1&&std::int64_t(f.origin[a])+f.size[a]!=std::int64_t(envelope_o[a])+envelope_s[a])){r.reason="PATCH_HALO_OR_ENVELOPE";return r;}
            count*=std::size_t(f.size[a]);roots*=std::size_t(f.size[a]-1);
        }
        if(roots>max_patch_roots||f.bytes.size()!=2*count){r.reason="PATCH_BUDGET";return r;}
        // Compare only genuinely observed old samples. Unobserved new
        // lower samples are not given fabricated pre-edit field values.
        std::array<bool,6> touched{};
        for(int z=f.origin[2];z<f.origin[2]+f.size[2];++z)for(int x=f.origin[0];x<f.origin[0]+f.size[0];++x)for(int y=f.origin[1];y<f.origin[1]+f.size[1];++y){
            const Root k{x,y,z};
            if(!inside(k,origin_,size_,true))continue;
            const auto i=offset(k,f.origin,f.size),j=offset(k,origin_,size_);
            if(f.bytes[i]==bytes_[j]&&f.bytes[i+1]==bytes_[j+1])continue;
            ++r.changed_samples;
            auto witness=[&](int axis){
                r.sample_known=true;r.sample=k;r.axis=axis;
                auto raw=[](std::uint8_t l,std::uint8_t h){const int v=int(l)+256*int(h);return v>=32768?v-65536:v;};
                r.raw_before=raw(bytes_[j],bytes_[j+1]);r.raw_after=raw(f.bytes[i],f.bytes[i+1]);
            };
            bool outer=false;
            for(int a=0;a<3;++a){
                if(k[a]==f.origin[a]){
                    if(k[a]!=origin_[a]){witness(a);r.reason="INTERNAL_HALO_CHANGED";return r;}
                    touched[2*a]=true;outer=true;
                }
                if(k[a]==f.origin[a]+f.size[a]-1){
                    if(k[a]!=origin_[a]+size_[a]-1){witness(a);r.reason="INTERNAL_HALO_CHANGED";return r;}
                    touched[2*a+1]=true;outer=true;
                }
            }
            for(int a=0;a<3;++a)if(k[a]<dirty_lo[a]||k[a]>dirty_hi[a]){
                witness(a);r.reason="OUTSIDE_DECLARED_EDIT_BOUNDS";return r;
            }
            if(growing&&k[1]==origin_[1]){touched[2]=true;outer=true;}
            if(outer){++r.retained_boundary_samples;witness(-1);}
        }
        if(!r.changed_samples){
            if(growing){r.reason="EXTENSION_WITHOUT_RETAINED_CHANGE";return r;}
            revision_=f.revision;r.status="PATCHED";r.reason="SAMPLES_UNCHANGED";r.reused=parts_;return r;}
        bool cut_patch=false;
        if(!retained_cuts_.empty()){
            if(growing||std::any_of(touched.begin(),touched.end(),[](bool v){return v;})){r.reason="CUT_CONTROL_BOUNDARY_EDIT";return r;}
            for(const auto& cut:retained_cuts_){
                double lo=inf,hi=-inf;
                for(int x:{f.origin[0]-1,f.origin[0]+f.size[0]})
                    for(int z:{f.origin[2]-1,f.origin[2]+f.size[2]}){
                        const auto v=cut.eval({double(x),0,double(z)});lo=std::min(lo,v);hi=std::max(hi,v);
                    }
                if(lo<=implicit_geometry::epsilon&&hi>=-implicit_geometry::epsilon){
                    if(!reconcile_cuts){r.reason="CUT_SECTION_RECONCILE_REQUIRED";return r;}
                    cut_patch=true;
                }
            }
        }
        // Keep the published plane and finite dry-bank bounds. Only the
        // terrain within it changes the wet aperture. A new route/plane or
        // an opening beyond the banks requires a different topology gate.
        std::optional<B> cut_geometry,after_geometry;
        auto revised_cuts=retained_cuts_;
        const bool cut_partition=network_partition&&!retained_cuts_.empty()&&!cut_patch&&!growing;
        if(cut_patch||cut_partition||joint_wet){
            B worker(retained_cuts_,ceiling_,terminal_m_);
            cut_geometry=std::move(worker);
            if(cut_patch&&reconcile_banks&&!inherited_cut_geometry_&&!widen_banks(f,revised_cuts,r.banks_widened)){r.reason="CUT_LOCAL_BANK_UNPROVEN";return r;}
            if(r.banks_widened)after_geometry=B(revised_cuts,ceiling_,terminal_m_);
        }
        const B* geometry=cut_geometry?&*cut_geometry:nullptr;
        auto before=graph(field(),old_o,old_s,false,geometry),after=graph(f,f.origin,f.size,stock_ml>=0,after_geometry?&*after_geometry:geometry);
        r.roots=roots;r.terminals=before.terminals.size();
        if(!before.valid||!after.valid){r.reason=after.seed_blocked?"SEED_BLOCKED_REQUIRES_RELOCATION":"LOCAL_GRAPH_UNAVAILABLE";return r;}
        // A touched face with any portal is not necessarily a reachable
        // escape. Require the exact rooted proof, not an all-portals veto.
        bool possible_external=false;
        for(const auto* g:{&before,&after})for(const auto& t:g->terminals)for(int a=0;a<3;++a){
            if((touched[2*a]&&t.outside[a]<origin_[a])||
               (touched[2*a+1]&&t.outside[a]>=origin_[a]+size_[a]-1))possible_external=true;
        }
        // With a live stock we also need the retained connectivity at
        // the proposed head. Reuse the existing exterior pieces, but
        // traverse their portals; no new whole-basin SDF observation.
        bool same=!joint_wet&&!cut_partition&&(stock_ml<0||!retained_cuts_.empty())&&!growing&&!possible_external&&before.terminals.size()<=256&&equivalent(before,after);
        if(!joint_wet&&!retained_cuts_.empty()&&!same&&!cut_partition&&!inherited_cut_geometry_&&reconcile_cuts&&reconcile_outlets&&!growing&&!possible_external&&before.terminals.size()<=256){
            // Only exact equivalent-boundary recovery may introduce the
            // cut. The before graph is regenerated with all old masks;
            // an added native-face cut never assigns a new global mask.
            if(!geometry){
                cut_geometry=B(retained_cuts_,ceiling_,terminal_m_);
                geometry=&*cut_geometry;before=graph(field(),old_o,old_s,false,geometry);
            }
            for(auto c:new_outlet_candidates(f,dirty_lo,dirty_hi)){
                auto trial=revised_cuts;trial.push_back(c);
                B worker(trial,ceiling_,terminal_m_);
                auto candidate=graph(f,f.origin,f.size,stock_ml>=0,&worker);
                if(!equivalent(before,candidate))continue;
                const auto labels=local_activation(candidate);
                bool accepted=false;
                for(int dir:{1,-1}){
                    trial.back()=c;trial.back().nx*=dir;trial.back().nz*=dir;
                    B proof(trial,ceiling_,terminal_m_);
                    bool valid=true;
                    for(std::size_t i=0;i<candidate.pieces.size()&&valid;++i)
                        if(std::isfinite(labels[i]))valid=proof.observe_section_cuts(candidate.pieces[i],labels[i]);
                    if(valid&&proof.cut_areas_.back()>implicit_geometry::epsilon){accepted=true;break;}
                }
                if(!accepted)continue;
                revised_cuts=std::move(trial);after_geometry=B(revised_cuts,ceiling_,terminal_m_);
                after=std::move(candidate);cut_patch=true;same=true;r.new_outlets=1;break;
            }
        }
        if(!joint_wet&&!retained_cuts_.empty()&&!same&&!cut_partition){r.reason="CUT_CONTROL_LOCAL_TOPOLOGY_CHANGED";return r;}
        Point next_anchor=seed_;
        double anchor_level=inf;
        std::vector<std::pair<const Piece*,std::size_t>> next_exterior;
        auto od=local_activation(before),nd=local_activation(after);
        std::vector<std::pair<const Piece*,double>> relabel;
        if(!same){
            // Exact mutates the temporary adjacency, never the retained
            // state. Reproduce the old global labels as well as the new.
            auto original=exact(before,old_o,old_s);
            if(!original.valid){
                r.exterior_checked=original.exterior.size();
                r.reason=std::string_view(original.reason)=="RECONCILE_EXTERIOR_BUDGET"?original.reason:"OLD_EXTERIOR_PROOF_FAILED";
                return r;
            }
            for(const auto& [p,node]:original.exterior)
                if(!same_level(p->activation,original.labels[node])){r.reason="OLD_EXTERIOR_ACTIVATION_MISMATCH";return r;}
            od=std::move(original.labels);
            auto current=exact(after,f.origin,f.size,stock_ml>=0,stock_ml);
            r.exterior_checked=current.exterior.size();
            if(!current.valid){
                r.reason=current.reason;
                if(current.frontier){r.frontier_known=true;r.frontier=*current.frontier;}
                return r;
            }
            nd=std::move(current.labels);
            next_anchor=current.anchor;anchor_level=current.anchor_level;
            r.anchor_changed=current.anchor_changed;r.anchor_after=next_anchor;
            next_exterior=std::move(current.exterior);
            // Opt in only on an uncut, non-growing physical domain.
            // Prove disconnected ownership for *all* old surviving parts,
            // not just the component attached to the original seed.
            bool cap_disconnected=false;
            if(network_partition&&stock_ml>=0&&!growing&&(retained_cuts_.empty()||cut_partition)&&!partition_){
                for(const auto& [p,node]:next_exterior){
                    (void)p;if(!std::isfinite(nd[node]))cap_disconnected=true;
                }
                for(std::size_t i=0;i<after.pieces.size()&&!cap_disconnected;++i){
                    if(std::isfinite(nd[i]))continue;
                    const auto& p=after.pieces[i];const auto found=pieces_.find(p.root);
                    if(found==pieces_.end())continue;
                    for(const auto& old:found->second)if(overlap(old,p)){cap_disconnected=true;break;}
                }
                if(cap_disconnected)return cap_split(r,before,od,after,nd,next_exterior,f,stock_ml);
                // Not a cap split: preserve the qualified ordinary cut
                // path and its existing local/wet-partition criteria.

            }
            for(const auto& [p,node]:next_exterior){
                if(!std::isfinite(nd[node])){r.reason="SPLIT_REQUIRES_STOCK_PARTITION";return r;}
                if(!same_level(p->activation,nd[node]))relabel.emplace_back(p,nd[node]);
            }
        }
        // Detect disconnected surviving formerly admitted local space even
        // when every boundary pair was unchanged. Also record newly
        // connected formerly free space (this lab owns only one stock).
        std::map<Root,std::vector<std::size_t>> old_indices;
        for(std::size_t i=0;i<before.pieces.size();++i)old_indices[before.pieces[i].root].push_back(i);
        for(std::size_t i=0;i<after.pieces.size();++i){
            const auto& p=after.pieces[i];const auto found=old_indices.find(p.root);
            if(found==old_indices.end())continue;
            bool added=false;
            for(const auto j:found->second){
                if(!overlap(before.pieces[j],p))continue;
                if(std::isfinite(od[j])&&!std::isfinite(nd[i])){r.reason="SPLIT_REQUIRES_STOCK_PARTITION";return r;}
                added|=!std::isfinite(od[j])&&std::isfinite(nd[i]);
            }
            if(added)++r.newly_connected;
        }
        Delta next_delta=delta_;
        Pieces replacement;
        // Confirm the original local graph reproduces every admitted piece,
        // not just the final volume. No unsupported exterior seed.
        std::set<std::pair<Root,int>> seen;
        for(std::size_t i=0;i<before.pieces.size();++i){
            const auto& p=before.pieces[i];const auto it=pieces_.find(p.root);
            const Piece* old=nullptr;
            if(it!=pieces_.end())for(const auto& q:it->second)if(q.part==p.part){old=&q;break;}
            if(bool(old)!=std::isfinite(od[i])||(old&&!same_level(old->activation,od[i]))){r.reason="OLD_ACTIVATION_MISMATCH";return r;}
            if(old){seen.emplace(p.root,p.part);contribution(next_delta,*old,ceiling_,-1);++r.removed;}
        }
        // Exact root-indexed removal only within the patch.
        for(int z=f.origin[2];z<f.origin[2]+f.size[2]-1;++z)for(int x=f.origin[0];x<f.origin[0]+f.size[0]-1;++x)for(int y=f.origin[1];y<f.origin[1]+f.size[1]-1;++y){
            const Root k{x,y,z};const auto it=pieces_.find(k);
            if(it!=pieces_.end())for(const auto& p:it->second)if(!seen.contains({k,p.part})){r.reason="OLD_PART_MISSING";return r;}
        }
        for(std::size_t i=0;i<after.pieces.size();++i)if(std::isfinite(nd[i])){
            auto p=after.pieces[i];p.activation=nd[i];p.prepare_curve();contribution(next_delta,p,ceiling_,1);
            replacement[p.root].push_back(std::move(p));++r.inserted;
        }
        for(const auto& [old,level]:relabel){
            contribution(next_delta,*old,ceiling_,-1);
            auto revised=*old;revised.activation=level;
            contribution(next_delta,revised,ceiling_,1);
        }
        CutRecords next_cut_records;
        if(cut_patch){
            // Bottom is a witness guard, not a wall. An edited local SDF
            // may lower the wet bed inside the same dry-bank aperture.
            auto cuts=revised_cuts;
            for(auto& cut:cuts)if(plane_hits(cut,f.origin,f.size))cut.bottom=std::min(cut.bottom,double(f.origin[1]));
            B worker(cuts,ceiling_,terminal_m_);
            for(const auto& [root,parts]:replacement)if(!record_root(worker,root,parts,next_cut_records)){
                r.reason=worker.failure_.reason;return r;
            }
            std::vector<std::size_t> sizes(revised_cuts.size(),0);
            for(const auto& [root,rec]:cut_records_)if(!inside(root,f.origin,f.size)){
                ++r.cut_roots_reused;
                for(std::size_t i=0;i<rec.faces.size();++i)sizes[i]+=rec.faces[i].size();
            }
            for(const auto& [root,rec]:next_cut_records){
                (void)root;++r.cut_roots_rebuilt;
                for(std::size_t i=0;i<rec.faces.size();++i)sizes[i]+=rec.faces[i].size();
            }
            if(inherited_cut_geometry_)
                for(std::size_t i=0;i<sizes.size();++i)
                    if(sizes[i]>0&&std::find(owned_cuts_.begin(),owned_cuts_.end(),i)==owned_cuts_.end()){
                        r.reason="CAP_CHILD_FOREIGN_CUT_REACHED";return r;
                    }
            if(std::any_of(sizes.begin(),sizes.end(),[](std::size_t n){return n>7*65536;})){
                r.reason="CUT_FACE_LIMIT";return r;
            }
        }
        r.exterior_relabelled=relabel.size();
        const auto floor=stock_ml>=0&&!same?std::int64_t(std::floor(anchor_level*16)):
            after.seed?std::int64_t(std::floor(after.seed_level*16)):profile_.floor_ticks;
        r.new_floor_ticks=floor;
        const char* curve_failure="PROFILE_EMPTY_ADMITTED_REGION";
        auto next=curve(next_delta,floor,ceiling_,envelope_o,envelope_s,&curve_failure);
        if(!next||parts_-r.removed+r.inserted==0){r.reason=curve_failure;return r;}
        std::optional<implicit_wet_partition::State> next_partition;
        if(stock_ml>=0){
            r.old_head=partition_?partition_->primary_level:level_for(profile_,stock_ml);r.new_head=level_for(*next,stock_ml);
            bool split=false;
            auto trapped=[&](const Piece& old,const Piece& p,double old_activation,double activation){
                if(old_activation>=r.old_head||activation<r.new_head-1e-9)return;
                const double h=std::min(r.old_head,activation);
                if(overlap_volume(old,p,h)<=implicit_geometry::epsilon)return;
                r.split_sill=activation;split=true;
            };
            if(!retained_cuts_.empty()&&!joint_wet&&!cut_partition){
                // Local boundary minimax proof preserves the exterior labels.
                // A lower water level can nonetheless strand existing wet
                // pieces even outside the edit; reject rather than reassign.
                for(const auto& [root,parts]:pieces_)if(!inside(root,f.origin,f.size))
                    for(const auto& p:parts)if(p.activation<r.old_head&&p.activation>=r.new_head-1e-9&&p.below(r.old_head)>implicit_geometry::epsilon){
                        r.reason="CUT_CONTROL_WET_PARTITION_REQUIRED";return r;
                    }
            }
            if(!partition_){
                for(const auto& [p,node]:next_exterior)trapped(*p,*p,p->activation,nd[node]);
                for(std::size_t i=0;i<after.pieces.size();++i){
                    const auto& p=after.pieces[i];const auto it=old_indices.find(p.root);
                    if(it==old_indices.end())continue;
                    for(const auto j:it->second)trapped(before.pieces[j],p,od[j],nd[i]);
                }
            }
            if(split&&network_partition&&!growing&&!same&&!partition_&&(retained_cuts_.empty()||cut_partition))
                return wet_split(r,after,nd,next_exterior,f,stock_ml);
            if(cut_partition&&!joint_cap)return patch(f,gen,dirty_lo,dirty_hi,slab,stock_ml,resolve_partition,reconcile_cuts,reconcile_banks,reconcile_outlets,false);
            if(split&&(!resolve_partition||!retained_cuts_.empty())){r.reason="WET_SPLIT_REQUIRES_STOCK_PARTITION";return r;}
            if(split||partition_){
                namespace W=implicit_wet_partition;
                std::vector<W::Input> input;
                const auto pool_count=partition_?partition_->pools.size():std::size_t(1);
                std::vector<std::map<std::size_t,long double>> weights(pool_count);
                std::vector<long double> totals(pool_count,0);
                auto weigh=[&](std::size_t i,const Piece& old,const Piece& p,double activation){
                    const auto h=prior_head(old,activation,r.old_head);
                    if(!std::isfinite(h))return;
                    std::size_t pool=0;
                    if(partition_)pool=partition_->membership.at(W::id(old));
                    const auto w=overlap_volume(old,p,h);
                    if(w>implicit_geometry::epsilon){weights[pool][i]+=w;totals[pool]+=w;}
                };
                for(const auto& [p,node]:next_exterior){
                    if(!std::isfinite(nd[node]))continue;
                    const auto i=input.size();input.push_back({p,0});weigh(i,*p,*p,p->activation);
                }
                for(std::size_t i=0;i<after.pieces.size();++i){
                    if(!std::isfinite(nd[i]))continue;
                    const auto& p=after.pieces[i];const auto target=input.size();input.push_back({&p,0});
                    const auto it=old_indices.find(p.root);if(it==old_indices.end())continue;
                    for(auto j:it->second)weigh(target,before.pieces[j],p,od[j]);
                }
                // Allocate each pre-edit wet pool to surviving water space.
                // Excavation does not seed unrelated dry depressions.
                // Deposition displaces its stock proportionally to surviving
                // wet overlap; no loss or fabricated extra input.
                for(std::size_t pool=0;pool<pool_count;++pool){
                    const auto stock=partition_?partition_->pools[pool].stock_ml:stock_ml;
                    if(!stock)continue;
                    if(totals[pool]<=0){r.reason="WET_PARTITION_NO_SURVIVING_WITNESS";return r;}
                    long double cumulative=0;std::int64_t prior=0;
                    for(auto it=weights[pool].begin();it!=weights[pool].end();++it){
                        cumulative+=it->second;
                        const auto amount=std::next(it)==weights[pool].end()?stock:
                            std::clamp(std::llround(static_cast<long double>(stock)*cumulative/totals[pool]),static_cast<long long>(prior),static_cast<long long>(stock));
                        input[it->first].stock_ml+=amount-prior;prior=amount;
                    }
                }
                auto solved=W::Solver{}.solve(std::move(input),cap());
                r.partition_visits=solved.visits;
                if(!solved.state||solved.state->stock_ml!=stock_ml){r.reason=solved.reason;return r;}
                next_partition=std::move(solved.state);r.pool_count=next_partition->pools.size();r.new_head=next_partition->primary_level;
            }
        }
        r.reused=parts_-r.removed;r.new_ml=next->ml.back();
        std::vector<std::uint8_t> extended;
        if(growing){
            // Closure has been proved using only the local enlarged patch.
            // Request the unobserved lower slab only now, to retain a
            // rectangular sample envelope for subsequent edits.
            if(!slab){r.reason="LOWER_ENVELOPE_SLAB_REQUIRED";return r;}
            const auto slab_count=std::size_t(r.slab_size[0])*std::size_t(r.slab_size[1])*std::size_t(r.slab_size[2]);
            if(!slab->available||slab->revision!=f.revision||slab->origin!=r.slab_origin||slab->size!=r.slab_size||slab->bytes.size()!=2*slab_count){
                r.reason="LOWER_SLAB_UNAVAILABLE_OR_SHAPE";return r;
            }
            for(int z=r.slab_origin[2];z<r.slab_origin[2]+r.slab_size[2];++z)
                for(int x=r.slab_origin[0];x<r.slab_origin[0]+r.slab_size[0];++x)
                    for(int y=r.slab_origin[1];y<r.slab_origin[1]+r.slab_size[1];++y){
                        const Root k{x,y,z};const auto i=offset(k,slab->origin,slab->size);
                        if(inside(k,f.origin,f.size,true)){
                            const auto j=offset(k,f.origin,f.size);
                            if(slab->bytes[i]!=f.bytes[j]||slab->bytes[i+1]!=f.bytes[j+1]){r.reason="LOWER_SLAB_PATCH_MISMATCH";return r;}
                        }else if(y==origin_[1]){
                            const auto j=offset(k,origin_,size_);
                            if(slab->bytes[i]!=bytes_[j]||slab->bytes[i+1]!=bytes_[j+1]){r.reason="LOWER_SLAB_UNCHANGED_SEAM_MISMATCH";return r;}
                        }
                    }
            extended.resize(2*std::size_t(envelope_s[0])*std::size_t(envelope_s[1])*std::size_t(envelope_s[2]));
            auto copy_rows=[&](const Sdf16Capture& source){
                for(int z=source.origin[2];z<source.origin[2]+source.size[2];++z)for(int x=source.origin[0];x<source.origin[0]+source.size[0];++x){
                    const Root k{x,source.origin[1],z};
                    const auto i=offset(k,source.origin,source.size),j=offset(k,envelope_o,envelope_s);
                    std::copy_n(source.bytes.begin()+std::ptrdiff_t(i),2*std::size_t(source.size[1]),extended.begin()+std::ptrdiff_t(j));
                }
            };
            copy_rows(field());copy_rows(*slab);copy_rows(f);
        }
        // All allocation/validation completed; commit atomic under owner
        // thread. std::map node transfer does not allocate replacement nodes.
        for(int z=f.origin[2];z<f.origin[2]+f.size[2]-1;++z)for(int x=f.origin[0];x<f.origin[0]+f.size[0]-1;++x)for(int y=f.origin[1];y<f.origin[1]+f.size[1]-1;++y)pieces_.erase({x,y,z});
        pieces_.merge(replacement);
        if(cut_patch){
            for(auto it=cut_records_.begin();it!=cut_records_.end();){
                if(inside(it->first,f.origin,f.size))it=cut_records_.erase(it);else ++it;
            }
            cut_records_.merge(next_cut_records);
            for(std::size_t i=retained_cuts_.size();i<revised_cuts.size();++i)owned_cuts_.push_back(i);
            retained_cuts_.swap(revised_cuts);
            // Retain an observed new minimum, not the patch's lower bound.
            for(std::size_t i=0;i<retained_cuts_.size();++i){
                double bed=inf;
                for(const auto& [root,rec]:cut_records_){
                    (void)root;
                    if(i>=rec.faces.size())continue;
                    for(std::size_t k=0;k<rec.faces[i].size();k+=7)
                        for(std::size_t j:{1u,3u,5u})bed=std::min(bed,rec.faces[i][k+j]);
                }
                if(std::isfinite(bed)&&plane_hits(retained_cuts_[i],f.origin,f.size))retained_cuts_[i].bottom=std::min(retained_cuts_[i].bottom,bed);
            }
        }
        for(const auto& [old,level]:relabel){
            // Outside map nodes were never erased; no allocation here.
            auto& parts=pieces_.find(old->root)->second;
            for(auto& p:parts)if(&p==old){p.activation=level;break;}
        }
        if(next_partition)partition_=std::move(next_partition);
        delta_.swap(next_delta);profile_=std::move(*next);parts_=r.reused+r.inserted;seed_=next_anchor;
        if(growing){bytes_.swap(extended);origin_=envelope_o;size_=envelope_s;}
        else for(int z=f.origin[2];z<f.origin[2]+f.size[2];++z)for(int x=f.origin[0];x<f.origin[0]+f.size[0];++x){
            const Root k{x,f.origin[1],z};const auto i=offset(k,f.origin,f.size),j=offset(k,origin_,size_);
            std::copy_n(f.bytes.begin()+std::ptrdiff_t(i),2*std::size_t(f.size[1]),bytes_.begin()+std::ptrdiff_t(j));
        }
        revision_=f.revision;r.status="PATCHED";r.reason=growing?"LOCAL_LOWER_ENVELOPE_EXTENDED":r.new_outlets?"LOCAL_NEW_OUTLET_EQUIVALENT_BOUNDARY":cut_patch?"LOCAL_CUT_EQUIVALENT_BOUNDARY":same?"LOCAL_EQUIVALENT_BOUNDARY":"LOCAL_ROOTED_RECONCILE";return r;
    }
public:
    // All siblings receive the same bounded edit. Each private candidate
    // proves its own stock and exact retained graph; all seam receipts and
    // untouched external outlets are verified before any adapter publication.
    std::vector<ImplicitStorageRevision> patch_wet_family(
        const std::vector<const ImplicitStorageRevision*>& siblings,const std::vector<std::int64_t>& stocks,
        const Sdf16Capture& f,std::uint64_t gen,const Root& lo,const Root& hi,
        Receipt& r,std::vector<WetLink>& links)const{
        r=Receipt{};links.clear();r.reason="WET_PAIR_IDENTITY";
        if(!wet_family_||siblings.size()!=wet_family_->count||siblings.size()!=stocks.size()||
           siblings.empty()||siblings.front()!=this||f.revision!=revision_+1||gen!=generation_||
           (f.origin==origin_&&f.size==size_)||f.origin[1]<origin_[1])return {};
        std::vector<ImplicitStorageRevision> next;
        std::vector<CutRecord> receipts;
        std::set<std::pair<Root,int>> ids;
        auto revised_columns=wet_family_->columns;
        Receipt total;
        for(std::size_t k=0;k<siblings.size();++k){
            const auto* prior=siblings[k];
            if(!prior||prior->wet_family_!=wet_family_||prior->wet_slot_!=int(k)||prior->revision_!=revision_||
               prior->generation_!=gen||prior->origin_!=origin_||prior->size_!=size_||prior->bytes_!=bytes_||
               stocks[k]<0||stocks[k]>prior->profile_.ml.back())return {};
            next.push_back(*prior);
            auto& child=next.back();
            auto q=child.patch_impl(f,gen,lo,hi,nullptr,stocks[k],true,true,false,false,false,true);
            if(std::string_view(q.status)!="PATCHED"){r=q;return {};}
            if(stocks[k]>child.profile_.ml.back()){r.reason="WET_PAIR_CAPACITY";return {};}
            // New internal bed may be lower; external mouth geometry must
            // remain intact, though its connected activation can change.
            const auto old=prior->cut_receipts();
            const auto external=wet_family_->external_cuts;
            for(std::size_t j=external;j<child.retained_cuts_.size();++j)child.retained_cuts_[j].bottom=double(origin_[1]);
            B worker(child.retained_cuts_,child.ceiling_,child.terminal_m_);
            CutRecords records;
            for(const auto& [root,parts]:child.pieces_){
                if(!record_root(worker,root,parts,records)){r.reason="WET_PAIR_CUT_PROOF";return {};}
                for(const auto& piece:parts){
                    if(!ids.emplace(root,piece.part).second){r.reason="WET_PAIR_FOREIGN_OWNERSHIP";return {};}
                    if(!wet_family_->columns.empty()){
                        // A newly excavated column in the retained
                        // observation is permitted only when exactly one
                        // privately rooted child reaches it. Previously
                        // published ownership may never be reassigned by
                        // an ordinary re-edit.
                        const auto [own,inserted]=revised_columns.emplace(wet_column(root),k);
                        (void)inserted;
                        if(own->second!=k){r.reason="WET_FAMILY_COLUMN_UNPROVEN";return {};}
                        continue;
                    }
                    for(std::size_t j=external;j<child.retained_cuts_.size();++j){
                        const auto& cut=child.retained_cuts_[j];
                        const int axis=std::abs(cut.nx)>0.5?0:2;
                        const double plane=axis==0?cut.x:cut.z;
                        const bool negative=(axis==0?cut.nx:cut.nz)>0;
                        if((root[axis]<plane)!=negative){r.reason="WET_PAIR_FOREIGN_OWNERSHIP";return {};}
                        for(const auto& portal:piece.portals)if(portal.level<child.cap()&&
                            ((portal.target[axis]<plane)!=negative)){r.reason="WET_PAIR_BYPASS";return {};}
                    }
                }
            }
            child.cut_records_=std::move(records);
            const auto faces=child.cut_receipts();
            for(std::size_t j=0;j<external;++j){
                if(!same_cut_geometry(old,faces,j)){r.reason="WET_FAMILY_EXTERNAL_CUT_CHANGED";return {};}
                child.retained_cuts_[j]=prior->retained_cuts_[j];
            }
            for(std::size_t j=external;j<child.retained_cuts_.size();++j){
                double bed=inf;
                for(std::size_t i=0;i<faces.faces[j].size();i+=7){
                    const auto& v=faces.faces[j];bed=std::min(bed,std::min({v[i+1],v[i+3],v[i+5]}));
                }
                if(std::isfinite(bed))child.retained_cuts_[j].bottom=bed;
            }
            receipts.push_back(faces);
            total.roots+=q.roots;total.reused+=q.reused;total.inserted+=q.inserted;
            total.removed+=q.removed;total.changed_samples=std::max(total.changed_samples,q.changed_samples);
            total.exterior_checked+=q.exterior_checked;total.exterior_relabelled+=q.exterior_relabelled;
            total.old_ml+=q.old_ml;total.new_ml+=q.new_ml;
        }
        if(!wet_family_->columns.empty()){
            // Every admitted fragment and open portal must be contained
            // in a single owner's complete current column inventory.
            // A newly opened unrecorded cross-owner face is not silently
            // converted into a route, and neither candidate is published.
            for(std::size_t k=0;k<next.size();++k)for(const auto& [root,parts]:next[k].pieces_){
                const auto own=revised_columns.find(wet_column(root));
                if(own==revised_columns.end()||own->second!=k){r.reason="WET_FAMILY_COLUMN_UNPROVEN";return {};}
                for(const auto& piece:parts)for(const auto& portal:piece.portals)if(portal.level<next[k].cap()){
                    const auto target=revised_columns.find(wet_column(portal.target));
                    if(target==revised_columns.end()||target->second!=k){r.reason="WET_PAIR_BYPASS";return {};}
                }
            }
        }
        auto updated=wet_family_->links;
        for(auto& link:updated){
            const auto& a=receipts[link.a];const auto& b=receipts[link.b];
            const auto aa=a.areas[link.ca],bb=b.areas[link.cb];
            link.closed=aa<=implicit_geometry::epsilon&&bb<=implicit_geometry::epsilon;
            if(!link.closed&&(aa<=implicit_geometry::epsilon||bb<=implicit_geometry::epsilon||std::abs(aa-bb)>1e-8||
                !std::isfinite(cut_floor(a,link.ca))||!std::isfinite(cut_floor(b,link.cb)))){
                r.reason="WET_PAIR_APERTURE_MISMATCH";return {};
            }
            link.sill=link.closed?cap():std::max(cut_floor(a,link.ca),cut_floor(b,link.cb));
        }
        if(revised_columns!=wet_family_->columns){
            auto family=std::make_shared<const WetFamily>(WetFamily{wet_family_->count,wet_family_->links,wet_family_->external_cuts,std::move(revised_columns)});
            for(auto& child:next)child.wet_family_=family;
        }
        links=std::move(updated);
        r=total;r.status="WET_FAMILY_PATCHED";r.reason="WET_FAMILY_APERTURES_PROVEN";
        r.pool_count=next.size();r.capture_origin=f.origin;r.capture_size=f.size;
        return next;
    }
    // Compatibility: the binary lifecycle still uses the same family proof.
    std::vector<ImplicitStorageRevision> patch_wet_pair(const ImplicitStorageRevision& other,
        const Sdf16Capture& f,std::uint64_t gen,const Root& lo,const Root& hi,
        const std::array<std::int64_t,2>& stocks,Receipt& r)const{
        std::vector<WetLink> links;
        auto next=patch_wet_family({this,&other},{stocks[0],stocks[1]},f,gen,lo,hi,r,links);
        if(next.size()!=2||links.size()!=1)return {};
        r.status="WET_PAIR_PATCHED";r.reason=links[0].closed?"WET_SADDLE_CLOSED":"WET_SADDLE_OPEN";r.split_sill=links[0].sill;
        return next;
    }
    std::optional<std::vector<Point>> section(double h)const{
        if(!network_children_.empty()||!std::isfinite(h)||h<double(profile_.floor_ticks)/16||h>cap()||(partition_&&std::abs(h-partition_->primary_level)>1e-9))return {};
        std::vector<Point> out;
        for(const auto& [root,parts]:pieces_)for(const auto& p:parts){
            if(partition_){
                const auto it=partition_->membership.find(implicit_wet_partition::id(p));
                if(it==partition_->membership.end())continue;
                auto render=p;render.activation=-inf;
                implicit_view::triangles(implicit_view::section(render,partition_->pools[it->second].level),root,out);
            }else implicit_view::triangles(implicit_view::section(p,h),root,out);
        }
        return out;
    }
};
}
