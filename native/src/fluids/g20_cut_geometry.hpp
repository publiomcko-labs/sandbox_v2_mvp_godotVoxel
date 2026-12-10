#pragma once
// G20.2 geometry only: a revisioned connected air graph at independent XZ/Y
// resolution. No voxel owns liquid. The frontier is NOT a hydraulic boundary.
// Closed prefixes and interrupted edge cursors survive demand and CPU pauses.
#include "rpl3_adaptive_certificate.hpp"
#include "g20_vertical_search.hpp"
#include "rpl3_temporal_retention.hpp"
#include <deque>
#include <set>
#include <map>
#include <memory>

namespace sandbox::rpl::r14 {
using sandbox::fluids::DomainCell;
using sandbox::fluids::DomainFootprint;

inline bool g20_same_cell(DomainCell a,DomainCell b){
    return a.x==b.x && a.y==b.y && a.z==b.z;
}
inline constexpr double g20_cut_margin=0.001;
inline constexpr double g20_horizontal_spacing=0.375;

// Revalidate the temporal minimum and the current contact at the same SDF
// revision. A blocked or missing connecting path falls back to the current
// parcel; it must never re-anchor ownership in a detached cave.
template<class Sampler>
std::optional<Vec3> g20_connected_minimum(const RetentionHistory& h,
        std::uint64_t rev,Sampler&& sdf,RevisionCache& cache){
    if(!h.valid || !h.current_known || !h.current_floor ||
       h.revision!=rev || !h.minimum.finite() || !h.current.finite())
        return std::nullopt;
    auto a=h.minimum,b=h.current;
    for(Vec3 p:{a,b}){
        const auto lo=cache.at(p-Vec3{0,0.006,0},rev,sdf);
        const auto hi=cache.at(p+Vec3{0,0.006,0},rev,sdf);
        if(!lo || !hi || *lo>0.0 || *hi<=0.0)return std::nullopt;
    }
    // Try several known-free elevations, including a shallow wet path.
    // No inference from two matching XZ footprints or a shared region key.
    for(double rise:{0.025,0.075}){
        const double y=std::max(a.y,b.y)+rise;
        Vec3 from{a.x,y,a.z},to{b.x,y,b.z};
        const double length=(to-from).norm();
        if(length>12.0)continue;
        bool free=true;
        auto line=[&](Vec3 p,Vec3 q){
            const int n=std::max(1,static_cast<int>(std::ceil((q-p).norm()/0.04)));
            for(int i=0;i<=n;++i){
                const auto v=cache.at(p+(q-p)*(static_cast<double>(i)/n),rev,sdf);
                if(!v || *v<=g20_cut_margin)return false;
            }
            return true;
        };
        free=line(a+Vec3{0,0.006,0},from) && line(from,to) &&
             line(to,b+Vec3{0,0.006,0});
        if(free)return a;
        if(cache.pending_budget() || cache.pending_unknown())return std::nullopt;
    }
    return std::nullopt;
}

// Local bed along a *known connected* air column. The last few millimetres
// are a numerical bracket, not a promise of terrain physical resolution.
template<class Sampler>
std::optional<double> g20_column_floor(Vec3 high,std::uint64_t rev,
        Sampler&& sdf,RevisionCache& cache,double depth=4.0){
    auto v=cache.at(high,rev,sdf);
    if(!v || *v<=g20_cut_margin)return std::nullopt;
    const double limit=high.y-depth;
    while(high.y>limit+1e-8){
        Vec3 low=high;
        low.y-=std::min(high.y-limit,std::clamp(*v*0.8,0.005,0.08));
        auto w=cache.at(low,rev,sdf);
        if(!w)return std::nullopt;
        if(*w<=0.0){
            for(int k=0;k<8 && high.y-low.y>0.0005;++k){
                const Vec3 mid=(high+low)*0.5;
                const auto m=cache.at(mid,rev,sdf);
                if(!m)return std::nullopt;
                if(*m>0)high=mid;else low=mid;
            }
            return high.y; // known-free upper endpoint of the floor bracket
        }
        high=low;v=w;
    }
    return std::nullopt;
}

inline constexpr int g20_tile_cells=24;
inline int g20_tile_index(int cell){
    return static_cast<int>(std::floor(static_cast<double>(cell)/g20_tile_cells));
}

// A local broad-phase hit is not a hydraulic opening. Store the precise
// owner receipt, stop only this edge, and distinguish a physical path
// from unresolved overlap. No water or owner is created by a flood.
struct G20OwnerBoundary {
    Id owner;
    std::uint64_t revision=0,generation=0;
    Vec3 target{};
    double low=0,high=0,head=0,bottom=0,retained_top=0;
    bool prism_overlap=false,usable=false;
    bool logical_partition=false; // reservation only; no physical path or crest
};
using G20OwnerQuery=std::function<std::vector<G20OwnerBoundary>(Vec3,double,double,double)>;
struct G20OwnerEdge {
    std::pair<DomainCell,DomainCell> edge;
    G20OwnerBoundary receipt;
    bool known_connection=false;
};
struct G20OwnerWitness { G20OwnerEdge face; std::vector<Vec3> local_path; };
template<class Sampler>
std::optional<bool> g20_owner_segment(Vec3 a,Vec3 b,std::uint64_t rev,
        Sampler&& sdf,RevisionCache& cache){
    const double length=(b-a).norm();
    if(!std::isfinite(length)||length>4.5)return false;
    // Adaptive positive-clearance steps, no skipping thin solid separator.
    double travelled=0;
    for(int n=0;n<2048;++n){
        const Vec3 p=length>1e-12?a+(b-a)*(travelled/length):a;
        const auto d=cache.at(p,rev,sdf);
        if(!d)return std::nullopt;
        if(!std::isfinite(*d)||*d<=g20_cut_margin)return false;
        if(travelled>=length-1e-9)return true;
        travelled=std::min(length,travelled+std::min(.025,(*d-g20_cut_margin)*.8));
    }
    return false;
}

// Geometric work partitions use the existing G20 horizontal tile lattice
// and bounded vertical pages. They are NOT independent water owners or
// hydraulic walls. The complete connected receipt is assembled only once
// every page has finished. Migration preserves every node, parent and edge
// cursor and consumes the same per-call work budget as ordinary flood work.
// Certified input geometry, not water ownership. A joint survey projects
// both domains onto one lattice and proves every newly imported connector.
struct G21JointBand {
    double low=0,high=0,sample_y=0;
    std::vector<std::pair<double,double>> centers;
};
struct G21JointSeeds {
    std::vector<Vec3> beds;
    std::vector<G21JointBand> bands;
    std::vector<int> sill_reference_cm; // measured historical heights, not verdicts
};
struct G20Flood {
    Vec3 anchor{};
    double bottom=0,spacing=g20_horizontal_spacing;
    int radius=12;
    bool tiled=false;
    // A rejected formation receipt may require a finer local edge proof.
    // Grid centers, C(h) integration, budgets and ownership are unchanged.
    bool fine_horizontal_edges=false;
    int min_x=0,max_x=0,min_z=0,max_z=0;
    // Page admission changes only the computational horizon. A page is
    // reached exclusively through an already SDF-verified frontier edge.
    std::set<std::pair<int,int>> horizontal_pages;
    std::size_t frontier_resume=0,horizontal_edges=0,horizontal_waves=0;
    bool horizontal_admitting=false,joint_horizontal_work=false;
    bool joint_horizon()const{return joint_horizontal_work||static_cast<bool>(joint_seeds);}
    double horizontal_reach_m()const{
        const int ax=static_cast<int>(std::floor(anchor.x/spacing));
        const int az=static_cast<int>(std::floor(anchor.z/spacing));
        double reach=static_cast<double>(radius)*spacing*1.42;
        for(const auto& [x,z]:horizontal_pages){
            const double dx=std::max(std::abs(x*g20_tile_cells-ax),std::abs((x+1)*g20_tile_cells-ax))*spacing;
            const double dz=std::max(std::abs(z*g20_tile_cells-az),std::abs((z+1)*g20_tile_cells-az))*spacing;
            reach=std::max(reach,std::hypot(dx,dz));
        }
        return reach+3.0;
    }
    std::pair<int,int> horizontal_page(DomainCell c)const{
        const int ax=static_cast<int>(std::floor(anchor.x/spacing));
        const int az=static_cast<int>(std::floor(anchor.z/spacing));
        return {g20_tile_index(ax+c.x),g20_tile_index(az+c.z)};
    }
    bool outside(DomainCell c)const{
        return tiled?(c.x<min_x||c.x>max_x||c.z<min_z||c.z>max_z):
            ((std::abs(c.x)>radius||std::abs(c.z)>radius)&&!horizontal_pages.contains(horizontal_page(c)));
    }
    std::size_t max_nodes=32768,steps=0;
    std::vector<int> levels; // top of each vertical integration band in cm
    std::set<DomainCell> visited;
    std::map<DomainCell,DomainCell> parents;
    std::deque<DomainCell> queue;
    std::optional<DomainCell> cursor;
    int neighbor=0,edge_probe=0;
    std::vector<std::pair<DomainCell,DomainCell>> frontier;
    std::vector<G20OwnerEdge> owner_frontier;
    std::size_t owner_lookups=0;
    bool seed_done=false,done=false;
    std::shared_ptr<const G21JointSeeds> joint_seeds;
    std::size_t joint_bed=0,joint_level=0,joint_band=0,joint_cell=0;
    std::size_t joint_imported=0,joint_reused=0,joint_rejected=0;
    std::size_t joint_reject_outside=0,joint_reject_connector=0,joint_reject_owner=0,joint_import_bent=0;
    bool joint_import_done=false;
    template<class Sampler>
    std::optional<bool> joint_seed_at(Vec3 source,DomainCell cell,std::uint64_t rev,
            Sampler&& sdf,RevisionCache& cache,const G20OwnerQuery* owners){
        if(contains_cell(cell)){++joint_reused;return true;}
        if(outside(cell)){++joint_rejected;++joint_reject_outside;return false;}
        const auto p=world(cell);
        auto connected=g20_owner_segment(source,p,rev,sdf,cache);
        if(!connected)return std::nullopt;
        if(!*connected){
            // A diagonal between different vertical band samples can cross
            // rock although descent then lateral projection is clear.
            const Vec3 corner{source.x,p.y,source.z};
            const auto vertical=g20_owner_segment(source,corner,rev,sdf,cache);
            if(!vertical)return std::nullopt;
            if(*vertical){
                connected=g20_owner_segment(corner,p,rev,sdf,cache);
                if(!connected)return std::nullopt;
                if(*connected)++joint_import_bent;
            }
        }
        if(!*connected){++joint_rejected;++joint_reject_connector;return false;}
        if(owners){
            const auto i=static_cast<std::size_t>(cell.y);
            const double low=bottom+(i?levels[i-1]:0)*.01,high=bottom+levels[i]*.01;
            ++owner_lookups;
            for(const auto& hit:(*owners)(p,low,high,spacing)){
                const auto link=hit.logical_partition?std::optional<bool>{false}:
                    g20_owner_segment(p,hit.target,rev,sdf,cache);
                if(!link)return std::nullopt;
                if(!*link&&!hit.prism_overlap)continue;
                owner_frontier.push_back({{cell,cell},hit,*link});
                ++joint_rejected;++joint_reject_owner;return false;
            }
        }
        if(insert_cell(cell)){enqueue(cell);++joint_imported;}
        return true;
    }
    template<class Sampler>
    bool joint_seed_beds(std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,const G20OwnerQuery* owners){
        if(!joint_seeds)return true;
        while(joint_bed<joint_seeds->beds.size()){
            const auto& bed=joint_seeds->beds[joint_bed];
            const auto level=std::find_if(levels.begin(),levels.end(),[&](int cm){
                return bottom+cm*.01-g20_cut_margin>bed.y+.004;
            });
            if(level==levels.end())return true;
            const DomainCell cell{static_cast<int>(std::llround((bed.x-anchor.x)/spacing)),
                static_cast<int>(level-levels.begin()),
                static_cast<int>(std::llround((bed.z-anchor.z)/spacing))};
            const Vec3 source{bed.x,world(cell).y,bed.z};
            const auto ok=joint_seed_at(source,cell,rev,sdf,cache,owners);
            if(!ok)return false;
            ++joint_bed;
        }
        return true;
    }
    template<class Sampler>
    bool joint_import(std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,
            const G20OwnerQuery* owners,std::size_t work){
        if(!joint_seeds||joint_import_done)return true;
        std::size_t performed=0;
        while(joint_level<levels.size()&&performed<work){
            const double y=bottom+levels[joint_level]*.01-g20_cut_margin;
            if(joint_band>=joint_seeds->bands.size()){
                ++joint_level;joint_band=0;joint_cell=0;continue;
            }
            const auto& band=joint_seeds->bands[joint_band];
            if(y<=band.low||y>band.high||joint_cell>=band.centers.size()){
                ++joint_band;joint_cell=0;continue;
            }
            const auto& [x,z]=band.centers[joint_cell];
            const DomainCell cell{static_cast<int>(std::llround((x-anchor.x)/spacing)),
                static_cast<int>(joint_level),static_cast<int>(std::llround((z-anchor.z)/spacing))};
            const auto ok=joint_seed_at({x,band.sample_y,z},cell,rev,sdf,cache,owners);
            if(!ok)return false;
            ++joint_cell;++performed;
            // Ordinary flood establishes parents before adding another
            // root. Already reached cells do not need reprojection.
            if(queued_count()>0)return false;
        }
        joint_import_done=joint_level==levels.size();
        return joint_import_done;
    }
    using PageKey=std::tuple<int,int,int>;
    static constexpr int page_layers=16;
    static constexpr std::size_t page_capacity=g20_tile_cells*g20_tile_cells*page_layers;
    struct Page {
        std::set<DomainCell> cells;
        std::map<DomainCell,DomainCell> parents;
        std::deque<DomainCell> pending;
    };
    bool allow_partition_work=false,paged=false,migrating=false,structural_limit=false;
    std::map<PageKey,Page> pages;
    std::set<PageKey> active_pages;
    std::optional<PageKey> last_page;
    std::size_t paged_nodes=0,paged_pending=0,migrations=0;
    PageKey page_key(DomainCell c)const{
        const int ax=static_cast<int>(std::floor(anchor.x/spacing));
        const int az=static_cast<int>(std::floor(anchor.z/spacing));
        return {g20_tile_index(ax+c.x),g20_tile_index(az+c.z),c.y/page_layers};
    }
    std::size_t node_count()const{return visited.size()+paged_nodes;}
    std::size_t queued_count()const{return queue.size()+paged_pending;}
    std::vector<DomainCell> all_cells()const{
        std::vector<DomainCell> out;
        out.reserve(node_count());
        out.insert(out.end(),visited.begin(),visited.end());
        for(const auto& [key,page]:pages){
            (void)key;out.insert(out.end(),page.cells.begin(),page.cells.end());
        }
        if(!pages.empty())std::sort(out.begin(),out.end());
        return out;
    }
    bool contains_cell(DomainCell c)const{
        if(!paged||migrating)if(visited.contains(c))return true;
        if(!paged)return false;
        const auto it=pages.find(page_key(c));
        return it!=pages.end()&&it->second.cells.contains(c);
    }
    bool insert_cell(DomainCell c){
        if(!paged)return visited.insert(c).second;
        auto& page=pages[page_key(c)];
        if(!page.cells.insert(c).second)return false;
        if(page.cells.size()>page_capacity)throw std::logic_error("G20 page bound");
        ++paged_nodes;return true;
    }
    void set_parent(DomainCell child,DomainCell parent){
        if(paged)pages.at(page_key(child)).parents.emplace(child,parent);
        else parents.emplace(child,parent);
    }
    std::optional<DomainCell> parent_of(DomainCell child)const{
        if(paged){
            const auto page=pages.find(page_key(child));
            if(page!=pages.end()){
                const auto it=page->second.parents.find(child);
                if(it!=page->second.parents.end())return it->second;
            }
        }
        const auto it=parents.find(child);
        if(it!=parents.end())return it->second;
        return std::nullopt;
    }
    void enqueue(DomainCell c){
        if(!paged){queue.push_back(c);return;}
        const auto key=page_key(c);
        pages.at(key).pending.push_back(c);active_pages.insert(key);++paged_pending;
    }
    std::optional<DomainCell> pop(){
        if(!paged){
            if(queue.empty())return std::nullopt;
            const auto c=queue.front();queue.pop_front();return c;
        }
        if(active_pages.empty())return std::nullopt;
        auto it=last_page?active_pages.upper_bound(*last_page):active_pages.begin();
        if(it==active_pages.end())it=active_pages.begin();
        const auto key=*it;last_page=key;
        auto& pending=pages.at(key).pending;
        const auto c=pending.front();pending.pop_front();--paged_pending;
        if(pending.empty())active_pages.erase(it);
        return c;
    }
    void clear_graph(){
        visited.clear();parents.clear();queue.clear();pages.clear();
        active_pages.clear();last_page.reset();paged_nodes=0;paged_pending=0;
        cursor.reset();migrating=false;
    }
    void migrate(std::size_t work){
        // No SDF query, no fresh cut, no change to physical connectivity.
        std::size_t count=0;
        while(count<work&&!visited.empty()){
            const auto cell=*visited.begin();
            auto& page=pages[page_key(cell)];
            page.cells.insert(visited.extract(visited.begin()));
            if(page.cells.size()>page_capacity)throw std::logic_error("G20 migration page bound");
            ++paged_nodes;
            if(auto it=parents.find(cell);it!=parents.end())
                page.parents.insert(parents.extract(it));
            ++count;
        }
        while(count<work&&visited.empty()&&!queue.empty()){
            const auto cell=queue.front();queue.pop_front();enqueue(cell);++count;
        }
        if(visited.empty()&&queue.empty()){
            if(!parents.empty())throw std::logic_error("G20 migration lost parent");
            migrating=false;++migrations;
        }
    }
    Vec3 world(DomainCell c) const{
        return {anchor.x+c.x*spacing,
            bottom+static_cast<double>(levels.at(static_cast<std::size_t>(c.y)))*0.01-g20_cut_margin,
            anchor.z+c.z*spacing};
    }
    void extend(int target){
        const int old=levels.empty()?0:levels.back();
        if(target<=old)throw std::logic_error("non-increasing G20 trial");
        const int previous_count=static_cast<int>(levels.size());
        for(int cm=old;cm<target;){
            const int gap=cm<10?5:10;
            cm=std::min(target,cm+gap);levels.push_back(cm);
        }
        // Preserve the complete previous flood. Only its former top layer
        // needs new vertical edges; new nodes may then reach lower cavities.
        if(paged){for(const auto& c:all_cells())if(c.y==previous_count-1)enqueue(c);}
        else for(const auto& c:visited)if(c.y==previous_count-1)enqueue(c);
        cursor.reset();neighbor=0;edge_probe=0;done=false;
        if(joint_seeds){
            if(joint_import_done)joint_level=static_cast<std::size_t>(previous_count);
            joint_import_done=false;joint_band=0;joint_cell=0;
        }
        if(!tiled)frontier.clear();
        owner_frontier.clear();
    }
    void expand(int next_radius){
        radius=next_radius;
        for(const auto& [from,to]:frontier)
            if(insert_cell(to)){set_parent(to,from);enqueue(to);}
        frontier.clear();done=false;
    }
    // Bounded admission cursor. Old edges were checked in advance()
    // against SDF and third-party owners; no fictitious wall or outlet.
    bool continue_horizontal(std::size_t work=280){
        if(tiled||frontier.empty())return false;
        if(!horizontal_admitting){horizontal_admitting=true;frontier_resume=0;++horizontal_waves;}
        if(!paged){paged=true;migrating=true;allow_partition_work=true;}
        if(migrating){migrate(work);return false;}
        for(std::size_t n=0;frontier_resume<frontier.size()&&n<work;++n,++frontier_resume){
            const auto& [from,to]=frontier[frontier_resume];
            horizontal_pages.insert(horizontal_page(to));
            if(insert_cell(to)){set_parent(to,from);enqueue(to);++horizontal_edges;}
        }
        if(frontier_resume<frontier.size())return false;
        frontier.clear();frontier_resume=0;horizontal_admitting=false;done=false;
        return true;
    }
    template<class Sampler>
    bool advance(std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,
                 std::size_t work=280,const G20OwnerQuery* owners=nullptr){
        if(done)return true;
        // The existing capacity-knot guard remains; distinguish permanent
        // structural debt from a renewable frame budget.
        if(levels.size()>256){structural_limit=true;return false;}
        if(migrating){migrate(work);return false;}
        if(!seed_done){
            const DomainCell seed{0,0,0};
            const auto s=cache.at(world(seed),rev,sdf);
            if(!s || *s<=g20_cut_margin)return false;
            if(owners){
                ++owner_lookups;
                std::vector<G20OwnerEdge> seed_faces;
                for(const auto& hit:(*owners)(world(seed),bottom,bottom+levels.front()*.01,spacing)){
                    const auto connection=hit.logical_partition?std::optional<bool>{false}:
                        g20_owner_segment(world(seed),hit.target,rev,sdf,cache);
                    if(!connection)return false;
                    if(!*connection&&!hit.prism_overlap)continue;
                    seed_faces.push_back({{seed,seed},hit,*connection});
                }
                owner_frontier=std::move(seed_faces);
                if(!owner_frontier.empty()){
                    // The connected-bed seed itself is in a disputed owner
                    // prism. No capacity is inferred from an empty flood.
                    seed_done=true;done=true;return true;
                }
            }
            insert_cell(seed);enqueue(seed);seed_done=true;
        }
        if(!joint_seed_beds(rev,sdf,cache,owners))return false;
        constexpr std::array<DomainCell,6> directions={
            DomainCell{1,0,0},DomainCell{-1,0,0},DomainCell{0,0,1},
            DomainCell{0,0,-1},DomainCell{0,1,0},DomainCell{0,-1,0}};
        std::size_t performed=0;
        while(performed<work){
            if(!cursor){
                cursor=pop();
                if(!cursor){
                    if(!joint_import(rev,sdf,cache,owners,work-performed))return false;
                    if(queued_count()>0)return false;
                    done=true;return true;
                }
                neighbor=0;edge_probe=0;
            }
            if(!paged&&visited.size()>max_nodes){
                if(!allow_partition_work){structural_limit=true;return false;}
                paged=true;migrating=true;migrate(work-performed);return false;
            }
            if(neighbor>=6){cursor.reset();++steps;++performed;continue;}
            const auto c=*cursor,d=directions[static_cast<std::size_t>(neighbor)];
            const DomainCell n{c.x+d.x,c.y+d.y,c.z+d.z};
            if(n.y<0 || n.y>=static_cast<int>(levels.size()) || contains_cell(n)){
                ++neighbor;edge_probe=0;continue;
            }
            const auto p=world(c),q=world(n);
            const auto end=cache.at(q,rev,sdf);
            if(!end)return false;
            if(*end<=g20_cut_margin){++neighbor;edge_probe=0;continue;}
            const int count=std::max(1,static_cast<int>(std::ceil(
                (q-p).norm()/(n.y==c.y&&!fine_horizontal_edges?0.0625:0.025))));
            bool blocked=false;
            for(int i=std::max(1,edge_probe);i<count;++i){
                const auto v=cache.at(p+(q-p)*(static_cast<double>(i)/count),rev,sdf);
                if(!v){edge_probe=i;return false;}
                if(*v<=g20_cut_margin){blocked=true;break;}
            }
            if(!blocked&&owners){
                const auto level=static_cast<std::size_t>(n.y);
                const double low=bottom+(level?levels[level-1]:0)*.01;
                const double high=bottom+levels[level]*.01;
                ++owner_lookups;
                for(const auto& hit:(*owners)(q,low,high,spacing)){
                    // For a projected hit above another pool, the vertical
                    // connection must be known air. A solid-separated cave
                    // is not an interface. True disputed prisms remain
                    // unresolved even if their sample centres are separated.
                    const auto connection=hit.logical_partition?std::optional<bool>{false}:
                        g20_owner_segment(q,hit.target,rev,sdf,cache);
                    if(!connection)return false;
                    if(!*connection&&!hit.prism_overlap)continue;
                    const auto found=std::find_if(owner_frontier.begin(),owner_frontier.end(),
                        [&](const G20OwnerEdge& e){
                            return e.receipt.owner==hit.owner&&g20_same_cell(e.edge.first,c)&&
                                g20_same_cell(e.edge.second,n);
                        });
                    if(found==owner_frontier.end())owner_frontier.push_back({{c,n},hit,*connection});
                    blocked=true;
                }
            }
            if(!blocked){
                if(outside(n)){
                    if(std::none_of(frontier.begin(),frontier.end(),[&](const auto& e){
                        return g20_same_cell(e.first,c)&&g20_same_cell(e.second,n);
                    }))frontier.emplace_back(c,n);
                }
                else if(insert_cell(n)){
                    set_parent(n,c);enqueue(n);
                }
            }
            ++neighbor;edge_probe=0;
        }
        return false;
    }
    std::vector<Vec3> path(std::pair<DomainCell,DomainCell> edge)const{
        std::vector<Vec3> result{world(edge.second)};
        DomainCell at=edge.first;
        while(true){
            result.push_back(world(at));
            const auto prev=parent_of(at);
            if(!prev)break;
            at=*prev;
            if(result.size()>node_count()+1)return {};
        }
        std::reverse(result.begin(),result.end());
        return result;
    }
};

struct G20PhysicalPath {
    SillProof proof;
    std::vector<std::array<double,3>> path;
    // These samples are beyond the connected search route and are included
    // only in the independent exterior witness. They never contribute to
    // retained volume or to the certified C(h) curve.
    std::vector<std::array<double,3>> exterior_witness;
    std::array<double,6> saddle{},exit{};
    std::optional<G20OwnerBoundary> receiving_owner;
    double owner_route_clearance=0;
    double route_clearance_m=0,route_vertical_excursion_m=0;
};

struct G20ExteriorNote {
    Vec3 at{};
    bool no_floor=false;
    double measured_crest=0;
};
struct G20ExteriorCandidateNote {
    std::size_t rank=0,frontier_index=0,parent_points=0;
    Vec3 start{},end{};
    double high_y=0,endpoint_y=0;
    double reference_distance=std::numeric_limits<double>::infinity();
    bool descending=false;
};
struct G20Exterior {
    std::vector<G20ExteriorNote> rejection_notes;
    std::vector<G20ExteriorCandidateNote> priority_notes;
    std::size_t priority_base=0;
    void note(Vec3 at,bool floor){
        for(const auto& n:rejection_notes)if(n.no_floor==floor&&(at-n.at).norm()<.25)return;
        if(rejection_notes.size()>=8)rejection_notes.erase(rejection_notes.begin());
        rejection_notes.push_back({at,floor,std::isfinite(crest)?crest:0});
    }
    std::size_t index=0,point=0;
    std::size_t prioritized_index=std::numeric_limits<std::size_t>::max();
    std::size_t reject_short=0,reject_solid=0,reject_floor=0,reject_crest=0,reject_drop=0,accepted=0;
    std::size_t reject_peer_route=0;
    std::size_t descending_start_point=0;
    bool descending_started=false;
    double crest=-std::numeric_limits<double>::infinity();
    std::size_t crest_index=0;
    double path_clearance=std::numeric_limits<double>::infinity();
    double vertical_excursion=0;
    bool preserve_3d_route=false;
    std::vector<double> beds;
    std::vector<Vec3> path;
    void reset_candidate(){point=0;crest=-std::numeric_limits<double>::infinity();
        crest_index=0;path_clearance=std::numeric_limits<double>::infinity();
        vertical_excursion=0;preserve_3d_route=false;descending_start_point=0;
        descending_started=false;
        beds.clear();path.clear();}
};

inline CutVerdict g20_debt(const RevisionCache& cache){
    return cache.pending_unknown()?CutVerdict::Unknown:CutVerdict::CpuDebt;
}

// Physical-open evidence requires a rock rise on a connected route AND
// R9-B2: a complete cut can disprove an XZ-only veto when the actual
// vertical bands have no possible route to a physical peer outside the
// retained prefix. Six-neighbour adjacency is an OVERAPPROXIMATION:
// even edges not proved free are considered connected. Missing graph,
// unknown/stale contact or work limit preserves the legacy XZ veto.
struct G21PeerBandGuard {
    std::set<DomainCell> blocked;
    bool ready=false;
    std::size_t work=0;
    void prepare(const G20Flood& trial,const G20Flood& closed){
        *this=G21PeerBandGuard{};
        if(!trial.done||trial.levels.empty()||trial.spacing<=0||
           trial.node_count()>262144||trial.owner_frontier.size()>4096)return;
        constexpr std::size_t limit=262144;
        std::deque<DomainCell> queue;
        auto mark=[&](DomainCell c){
            if(blocked.insert(c).second&&trial.contains_cell(c)&&!closed.contains_cell(c))
                queue.push_back(c);
        };
        auto halo=[&](DomainCell c){
            for(int dx=-1;dx<=1;++dx)for(int dz=-1;dz<=1;++dz){
                if(++work>limit)return false;
                mark({c.x+dx,c.y,c.z+dz});
            }
            return true;
        };
        std::set<DomainCell> traced;
        for(const auto& face:trial.owner_frontier){
            const auto& hit=face.receipt;
            if(hit.logical_partition)continue;
            // No narrowing for unusable or geometrically unresolved faces.
            if(!face.known_connection||!hit.usable||!hit.target.finite()||
               !std::isfinite(hit.low)||!std::isfinite(hit.high)||hit.high<=hit.low)return;
            if(!halo(face.edge.first)||!halo(face.edge.second))return;
            const int x=static_cast<int>(std::llround((hit.target.x-trial.anchor.x)/trial.spacing));
            const int z=static_cast<int>(std::llround((hit.target.z-trial.anchor.z)/trial.spacing));
            for(std::size_t i=0;i<trial.levels.size();++i){
                if(++work>limit)return;
                const double low=trial.bottom+(i?trial.levels[i-1]:0)*.01;
                const double high=trial.bottom+trial.levels[i]*.01;
                if(std::min(high,hit.high)>std::max(low,hit.low)+1e-7||
                   (hit.target.y>=low-1e-7&&hit.target.y<=high+1e-7))
                    if(!halo({x,static_cast<int>(i),z}))return;
            }
            auto c=face.edge.first;
            while(traced.insert(c).second){
                if(!halo(c))return;
                if(closed.contains_cell(c))break;
                const auto parent=trial.parent_of(c);
                if(!parent||!trial.contains_cell(*parent))return;
                c=*parent;
            }
        }
        // Unresolved horizontal continuations can hide alternate routes
        // into a peer. Mark their new components as ambiguous too.
        for(const auto& edge:trial.frontier)if(!halo(edge.first))return;
        constexpr std::array<DomainCell,6> dirs={DomainCell{1,0,0},DomainCell{-1,0,0},
            DomainCell{0,1,0},DomainCell{0,-1,0},DomainCell{0,0,1},DomainCell{0,0,-1}};
        while(!queue.empty()){
            const auto c=queue.front();queue.pop_front();
            for(const auto& d:dirs){
                if(++work>limit)return;
                const DomainCell n{c.x+d.x,c.y+d.y,c.z+d.z};
                if(trial.contains_cell(n)&&!closed.contains_cell(n))mark(n);
            }
        }
        ready=true;
    }
    bool independent(DomainCell c)const{return ready&&!blocked.contains(c);}
    bool independent_at(const G20Flood& flood,Vec3 p)const{
        if(!ready||!p.finite())return false;
        const int x=static_cast<int>(std::llround((p.x-flood.anchor.x)/flood.spacing));
        const int z=static_cast<int>(std::llround((p.z-flood.anchor.z)/flood.spacing));
        const double cm=(p.y-flood.bottom+g20_cut_margin)*100.0;
        const auto it=std::lower_bound(flood.levels.begin(),flood.levels.end(),cm-1e-6);
        if(it==flood.levels.end()||cm<0)return false;
        const int y=static_cast<int>(it-flood.levels.begin());
        const DomainCell c{x,y,z};
        if(!flood.contains_cell(c)||blocked.contains(c))return false;
        // Conservative near-band-boundary guard on the densified route.
        if(y>0&&cm-flood.levels[static_cast<std::size_t>(y-1)]<=2.5&&
           blocked.contains({x,y-1,z}))return false;
        if(y+1<static_cast<int>(flood.levels.size())&&*it-cm<=2.5&&
           blocked.contains({x,y+1,z}))return false;
        return true;
    }
};

// a measured downhill exterior. A rectangle crossing alone never narrows
// the bracket. All route points are at or below this trial cut.
template<class Sampler>
std::optional<G20PhysicalPath> g20_exterior(G20Flood& flood,G20Exterior& work,
        std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,double min_sill=-std::numeric_limits<double>::infinity(),
        bool prioritize_descent=false,
        std::vector<std::pair<DomainCell,DomainCell>>* internal_edges=nullptr,
        const std::set<std::pair<int,int>>* peer_columns=nullptr,
        const G21PeerBandGuard* band_guard=nullptr){
    // Internal edges are a separate proof queue, never radius/frontier
    // admissions. Every point comes from the actual connected trial.
    const bool internal=internal_edges!=nullptr;
    auto& edges=internal?*internal_edges:flood.frontier;
    // Inspect a bounded local batch for descending parent paths before the
    // legacy horizontal candidates. Historical sill heights are only an
    // ordering hint; each candidate still needs the same full SDF proof.
    if((prioritize_descent||work.index<16) && work.index<edges.size()&&
       work.prioritized_index!=work.index&&work.path.empty()){
        const auto end=std::min(edges.size(),work.index+16);
        struct Candidate {std::pair<DomainCell,DomainCell> edge;G20ExteriorCandidateNote note;};
        std::vector<Candidate> candidates;candidates.reserve(end-work.index);
        for(std::size_t i=work.index;i<end;++i){
            const auto& edge=edges[i];
            const auto route=flood.path(edge);
            double high=-std::numeric_limits<double>::infinity();
            for(const auto& point:route)high=std::max(high,point.y);
            double reference=std::numeric_limits<double>::infinity();
            if(flood.joint_seeds&&!flood.joint_seeds->sill_reference_cm.empty()){
                const double cm=(high-flood.bottom)*100.0;
                for(const int hint:flood.joint_seeds->sill_reference_cm)
                    reference=std::min(reference,std::abs(cm-static_cast<double>(hint)));
            }
            G20ExteriorCandidateNote note;note.frontier_index=i;note.parent_points=route.size();
            note.reference_distance=reference;
            if(!route.empty()){note.start=route.front();note.end=route.back();
                note.high_y=high;note.endpoint_y=route.back().y;}
            note.descending=route.size()>1&&high-route.back().y>=0.05;
            candidates.push_back({edge,note});
        }
        std::stable_sort(candidates.begin(),candidates.end(),[&](const Candidate& a,const Candidate& b){
            if(a.note.descending!=b.note.descending)return a.note.descending>b.note.descending;
            if(prioritize_descent&&a.note.descending&&b.note.descending){
                const double da=a.note.high_y-a.note.endpoint_y,db=b.note.high_y-b.note.endpoint_y;
                if(da!=db)return da>db;
            }
            if(a.note.reference_distance!=b.note.reference_distance)
                return a.note.reference_distance<b.note.reference_distance;
            return a.note.parent_points<b.note.parent_points;
        });
        work.priority_base=work.index;work.priority_notes.clear();
        for(std::size_t i=0;i<candidates.size();++i){
            edges[work.index+i]=candidates[i].edge;
            auto note=candidates[i].note;note.rank=i;note.frontier_index=work.index+i;
            work.priority_notes.push_back(note);
        }
        work.prioritized_index=work.index;
    }
    const std::size_t candidate_end=std::min(edges.size(),work.index+4);
    std::size_t profile_steps=0;
    while(work.index<candidate_end){
        if(work.path.empty()){
            auto route=flood.path(edges[work.index]);
            if(route.size()<2){++work.index;++work.reject_short;continue;}
            double high_y=-std::numeric_limits<double>::infinity();
            double low_y=std::numeric_limits<double>::infinity();
            for(const auto& point:route){
                high_y=std::max(high_y,point.y);low_y=std::min(low_y,point.y);
            }
            work.preserve_3d_route=high_y-route.back().y>=0.05;
            std::size_t high_index=0;
            if(work.preserve_3d_route){
                for(std::size_t i=0;i<route.size();++i)
                    if(route[i].y>=high_y-1e-8)high_index=i;
            }
            for(std::size_t i=0;i<route.size();++i){
                auto p=route[i];
                const bool descending_tail=work.preserve_3d_route&&i>=high_index;
                if(work.preserve_3d_route&&i<high_index)p.y=high_y;
                else if(!work.preserve_3d_route)p.y=route.back().y;
                if(work.path.empty()){work.path.push_back(p);continue;}
                const auto a=work.path.back();const double len=(p-a).norm();
                if(len<=.0001)continue;
                // Keep the owner-facing prefix at its waterline; preserve
                // the real 3D descent from the highest local control to the
                // exterior. SDF still covers every segment, while the dense
                // crest profile is limited to the passage that can lower the
                // controlling sill.
                const int n=internal||descending_tail||flood.joint_horizon()?
                    std::max(1,static_cast<int>(std::ceil(len/.025))):1;
                if(descending_tail&&!work.descending_started){
                    work.descending_start_point=work.path.size()-1;
                    work.descending_started=true;
                }
                for(int j=1;j<=n;++j)work.path.push_back(a+(p-a)*(static_cast<double>(j)/n));
            }
            if(work.preserve_3d_route&&!work.descending_started){
                work.descending_start_point=0;work.descending_started=true;
            }
            work.vertical_excursion=high_y-low_y;
            if(work.path.size()<2){++work.index;++work.reject_short;work.reset_candidate();continue;}
            if(!internal){
                const Vec3 dir=unit(work.path.back()-work.path[work.path.size()-2]);
                const Vec3 end=work.path.back();
                for(double d:{0.375,0.75,1.5})work.path.push_back(end+dir*d);
            }
        }
        bool rejected=false;
        // In an enclosed depression the downstream evidence is the
        // measured final 0.15 m of the real route, not an extrapolated
        // 1.5 m ray through a tunnel wall. Leave at least two samples.
        std::size_t exterior_start=work.path.size()-std::min<std::size_t>(3,work.path.size());
        double witness_length=1.5;
        if(internal){
            exterior_start=work.path.size()-1;witness_length=0;
            while(exterior_start>0&&witness_length<.15){
                witness_length+=(work.path[exterior_start]-work.path[exterior_start-1]).norm();
                --exterior_start;
            }
            if(witness_length<.15||exterior_start<3){
                ++work.index;++work.reject_short;work.reset_candidate();continue;
            }
        }
        for(;work.point<work.path.size();++work.point){
            if((internal||flood.joint_horizon()||
                (work.descending_started&&work.point>=work.descending_start_point))&&
               profile_steps++>=280)return std::nullopt;
            const Vec3 p=work.path[work.point];
            const Vec3 a=work.point?work.path[work.point-1]:p;
            const int n=std::max(1,static_cast<int>(std::ceil((p-a).norm()/0.0625)));
            for(int j=0;j<=n;++j){
                const auto v=cache.at(a+(p-a)*(static_cast<double>(j)/n),rev,sdf);
                if(!v)return std::nullopt;
                if(*v<=g20_cut_margin){
                    rejected=true;++work.reject_solid;
                    if(flood.joint_horizon())work.note(a+(p-a)*(static_cast<double>(j)/n),false);
                    break;
                }
                work.path_clearance=std::min(work.path_clearance,*v);
            }
            if(rejected)break;
            const auto floor=g20_column_floor(p,rev,sdf,cache);
            if(!floor){
                if(cache.pending_budget()||cache.pending_unknown())return std::nullopt;
                rejected=true;++work.reject_floor;
                if(flood.joint_horizon())work.note(p,true);
                break;
            }
            work.beds.push_back(*floor);
            if(work.point<exterior_start && *floor>work.crest){
                work.crest=*floor;work.crest_index=work.point;
            }
        }
        if(!rejected && work.point==work.path.size() &&
           work.crest_index>0 && work.crest_index+1<exterior_start &&
           work.crest>flood.bottom+0.004 && work.crest>=min_sill &&
           work.crest-work.beds[work.beds.size()-1]>=0.05 &&
           work.crest-work.beds[work.beds.size()-2]>=0.05){
            // In a mixed trial the anonymous crest and entire descending
            // suffix must stay outside the peer branch exclusion. A
            // successful bed profile alone cannot rename a peer passage.
            if(internal&&peer_columns&&!peer_columns->empty()){
                bool needs_bands=false,peer_route=false;
                for(std::size_t i=work.crest_index;i<work.path.size();++i){
                    const auto& at=work.path[i];
                    const int x=static_cast<int>(std::llround((at.x-flood.anchor.x)/flood.spacing));
                    const int z=static_cast<int>(std::llround((at.z-flood.anchor.z)/flood.spacing));
                    needs_bands|=peer_columns->contains({x,z});
                }
                // A recovered route needs the entire suffix proved by the
                // same band guard, including detours outside projected XZ.
                if(needs_bands)for(std::size_t i=work.crest_index;i<work.path.size();++i)
                    if(!band_guard||!band_guard->independent_at(flood,work.path[i])){
                        peer_route=true;break;
                    }
                if(peer_route){
                    ++work.index;++work.reject_peer_route;work.reset_candidate();continue;
                }
            }
            G20PhysicalPath result;
            auto& p=result.proof;
            p.accepted=true;p.reason=internal?"G21_SDF_INTERNAL_HYDRAULIC_DROP":"G20_SDF_CONNECTED_EXTERNAL_DROP";
            p.sill_m=work.crest;p.drop_m=work.crest-work.beds.back();
            p.bed_m=work.beds;p.profile_length_m=witness_length;
            std::size_t before=work.crest_index-1,exit_before=exterior_start-2;
            if(internal||flood.joint_horizon()){
                while(before>0&&(work.path[work.crest_index]-work.path[before]).norm()<.10)--before;
                while(exit_before>0&&(work.path[exterior_start-1]-work.path[exit_before]).norm()<.10)--exit_before;
            }
            const auto from=work.path[before];
            const auto to=work.path[work.crest_index];
            const auto last_in=work.path[exit_before];
            const auto last_out=work.path[exterior_start-1];
            result.saddle={from.x,from.y,from.z,to.x,to.y,to.z};
            result.exit={last_in.x,last_in.y,last_in.z,last_out.x,last_out.y,last_out.z};
            p.departure_x=from.x;p.departure_z=from.z;
            p.exit_x=last_out.x;p.exit_z=last_out.z;
            result.route_clearance_m=std::isfinite(work.path_clearance)?work.path_clearance:0;
            result.route_vertical_excursion_m=work.vertical_excursion;
            for(std::size_t i=0;i<exterior_start;++i){
                const auto at=work.path[i];result.path.push_back({at.x,at.y,at.z});
                p.clearance_m.push_back(at.y-work.beds[i]);
            }
            for(std::size_t i=exterior_start;i<work.path.size();++i){
                const auto at=work.path[i];
                result.exterior_witness.push_back({at.x,at.y,at.z});
            }
            ++work.index;++work.accepted;work.reset_candidate();
            return result;
        }
        if(!rejected){
            if(work.crest_index==0||work.crest_index+1>=exterior_start||work.crest<=flood.bottom+.004||work.crest<min_sill)++work.reject_crest;
            else ++work.reject_drop;
        }
        ++work.index;work.reset_candidate();
    }
    return std::nullopt;
}

// Find an actual crest on the connected path into a lower certified pool.
// Use the same revision cache and physical-path representation as the
// existing exterior witness. Neither neighbour head nor a tile face is
// a crest. Recheck the entire raised path, and independently measure
// the rock profile at <= 2.5cm along it; no synthetic downstream drop.
template<class Sampler>
std::optional<G20PhysicalPath> g20_owner_exterior(G20Flood& flood,G20Exterior& work,
        std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,double min_sill=-std::numeric_limits<double>::infinity(),
        const std::set<Id>* continuation_peers=nullptr){
    const auto end=std::min(flood.owner_frontier.size(),work.index+2);
    std::size_t profile_steps=0;
    while(work.index<end){
        const auto& face=flood.owner_frontier[work.index];
        const auto& hit=face.receipt;
        // An installed owner's separate search for another outlet may
        // pass over a known peer receipt as a *candidate outlet*. The
        // flood still excludes all of the peer's occupied prisms.
        if((continuation_peers&&continuation_peers->contains(hit.owner))||
           hit.logical_partition||!face.known_connection||!hit.usable||hit.revision!=rev){
            ++work.index;work.reset_candidate();continue;
        }
        if(work.path.empty()){
            auto route=flood.path(face.edge);
            if(route.size()<2){++work.index;continue;}
            double y=hit.target.y;
            for(const auto& p:route)y=std::max(y,p.y);
            route.push_back(hit.target);
            // Drop repeated vertical vertices, but preserve all horizontal
            // turns. Densification is local proof, not another flood.
            for(auto p:route){
                p.y=y;
                if(work.path.empty()){work.path.push_back(p);continue;}
                const Vec3 a=work.path.back();
                const double len=(p-a).norm();
                if(len<1e-6)continue;
                const int n=std::max(1,static_cast<int>(std::ceil(len/.025)));
                for(int j=1;j<=n;++j)work.path.push_back(a+(p-a)*(double(j)/n));
            }
            if(work.path.size()<3){++work.index;work.reset_candidate();continue;}
        }
        bool rejected=false;
        for(;work.point<work.path.size();++work.point){
            if(flood.joint_horizon()&&profile_steps++>=280)return std::nullopt;
            const Vec3 p=work.path[work.point];
            const auto d=cache.at(p,rev,sdf);
            if(!d)return std::nullopt;
            if(*d<=g20_cut_margin){rejected=true;break;}
            const auto floor=g20_column_floor(p,rev,sdf,cache);
            if(!floor){
                if(cache.pending_budget()||cache.pending_unknown())return std::nullopt;
                rejected=true;break;
            }
            work.beds.push_back(*floor);
            if(*floor>work.crest){work.crest=*floor;work.crest_index=work.point;}
        }
        if(!rejected&&work.point==work.path.size()&&work.crest_index>0&&
           work.crest_index+1<work.path.size()&&work.crest>flood.bottom+.004&&work.crest>=min_sill&&
           work.crest-hit.head>=.01&&work.crest-work.beds.back()>=.05){
            const auto k=work.crest_index;
            // A section needs a nonzero horizontal approach and a genuine
            // downhill continuation. Do not use a vertical graph edge as a lip.
            std::size_t before=k,after=k;
            while(before>0&&(work.path[k]-work.path[before]).norm()<.10)--before;
            while(after+1<work.path.size()&&(work.path[after]-work.path[k]).norm()<.10)++after;
            if((work.path[k]-work.path[before]).norm()>.04&&
               (work.path[after]-work.path[k]).norm()>.04){
                // Rank alternate witnesses on the SAME crest by their
                // known raised-route clearance. This selects a usable
                // centreline, not a higher hydraulic threshold.
                double quality=0;
                for(double rise:{.14,.20,.30,.40}){
                    double clearance=std::numeric_limits<double>::infinity();
                    for(auto at:work.path){
                        at.y=work.crest+rise;
                        const auto d=cache.at(at,rev,sdf);
                        if(!d)return std::nullopt;
                        clearance=std::min(clearance,*d);
                        if(clearance<=g20_cut_margin)break;
                    }
                    quality=std::max(quality,clearance);
                }
                G20PhysicalPath result;
                result.receiving_owner=hit;result.owner_route_clearance=quality;
                auto& proof=result.proof;
                proof.accepted=true;proof.reason="G21_SDF_OWNER_DIRECTIONAL_DROP";
                proof.receiving_owner=hit.owner;proof.receiving_generation=hit.generation;
                proof.receiving_revision=hit.revision;proof.receiving_head_m=hit.head;
                proof.sill_m=work.crest;proof.drop_m=work.crest-work.beds.back();
                proof.bed_m=work.beds;proof.profile_length_m=0;
                const auto a=work.path[before],b=work.path[k],e=work.path[after];
                result.saddle={a.x,a.y,a.z,b.x,b.y,b.z};
                result.exit={b.x,b.y,b.z,e.x,e.y,e.z};
                proof.departure_x=a.x;proof.departure_z=a.z;
                proof.exit_x=e.x;proof.exit_z=e.z;
                for(std::size_t i=0;i<work.path.size();++i){
                    const auto p=work.path[i];result.path.push_back({p.x,p.y,p.z});
                    proof.clearance_m.push_back(p.y-work.beds[i]);
                    if(i)proof.profile_length_m+=(p-work.path[i-1]).norm();
                }
                ++work.index;work.reset_candidate();return result;
            }
        }
        ++work.index;work.reset_candidate();
    }
    return std::nullopt;
}

// Incremental conservative sampled C(h). Each new band contributes only
// its measured connected columns. Four inset quadrants and the centre
// must be known free at the upper sample; the minimum SDF clearance limits
// the vertical extent counted. This is discretized geometry, not cm-accurate
// physical terrain. No reached exterior air enters capacity.
struct G20VolumeCursor {
    std::vector<DomainCell> cells;
    std::size_t next=0;
    std::vector<double> litres;
    std::vector<DomainFootprint> footprints;
    int old_levels=0;
    bool prepared=false;
    template<class Sampler>
    bool advance(const G20Flood& flood,int prefix,std::uint64_t rev,
                 Sampler&& sdf,RevisionCache& cache,std::size_t budget=280){
        if(!prepared){
            old_levels=prefix;prepared=true;
            for(const auto& c:flood.all_cells())
                if(c.y>=prefix)cells.push_back(c);
            litres.resize(flood.levels.size(),0.0);
            footprints.resize(flood.levels.size());
        }
        for(std::size_t count=0;next<cells.size()&&count<budget;++count){
            const auto c=cells[next];const Vec3 p=flood.world(c);
            const auto level=static_cast<std::size_t>(c.y);
            const double low=flood.bottom+(level?flood.levels[level-1]:0)*0.01;
            const double depth=std::max(0.0,p.y-low);
            const double s=flood.spacing;
            double volume=0;
            const auto center=cache.at(p,rev,sdf);
            if(!center)return false;
            for(double dx:{-0.25,0.25})for(double dz:{-0.25,0.25}){
                const auto q=p+Vec3{dx*s,0,dz*s};
                double clearance=*center;
                // Include quadrant centre and its four corners. No unknown
                // or solid sample is counted as interior volume.
                for(double x:{-0.25,0.0,0.25})for(double z:{-0.25,0.0,0.25}){
                    const auto v=cache.at(q+Vec3{x*s,0,z*s},rev,sdf);
                    if(!v)return false;
                    clearance=std::min(clearance,*v);
                }
                volume+=s*s*0.25*std::clamp(clearance-g20_cut_margin,0.0,depth)*1000.0;
            }
            litres[level]+=volume;
            if(volume>0.0)footprints[level].centers_xz.emplace_back(p.x,p.z);
            ++next;
        }
        return next==cells.size();
    }
    void commit(const G20Flood& flood,DomainCertificate& cert)const{
        for(std::size_t i=static_cast<std::size_t>(old_levels);i<litres.size();++i){
            const auto increment=static_cast<sandbox::fluids::Litres>(std::floor(litres[i]+1e-8));
            if(increment<=0)continue;
            const double head=flood.bottom+flood.levels[i]*0.01;
            const auto sum=sandbox::fluids::checked_sum(cert.capacity.back().litres,increment);
            auto footprint=footprints[i];
            footprint.head=head;footprint.connected_volume=sum;
            cert.capacity.push_back({head,sum});
            cert.slices.push_back(std::move(footprint));
        }
        cert.connected_cells=flood.node_count();
        cert.top_m=cert.capacity.back().head_m;cert.spill_head_m=cert.top_m;
        cert.state="r14_retained_pending";
        cert.open_boundary=false;cert.physical_sill=false;
    }
};

// A local partition is allowed only for a broad, known, approximately
// level continuation, not for a single open horizon edge or narrow drain.
// The canonical XZ grid makes adjacent tiles exactly disjoint in volume.
template<class Sampler>
bool g20_wide_continuation(const G20Flood& f,std::uint64_t rev,
                           Sampler&& sdf,RevisionCache& cache){
    std::map<std::tuple<int,int,int,int>,std::set<int>> rows;
    for(const auto& [a,b]:f.frontier){
        const bool x=a.x!=b.x;
        rows[{a.y,x?0:1,x?a.x:a.z,x?b.x-a.x:b.z-a.z}].insert(x?a.z:a.x);
    }
    for(const auto& [key,positions]:rows){
        int count=0,prev=std::numeric_limits<int>::min(),first=0;
        for(int t:positions){
            if(count==0 || t!=prev+1){count=1;first=t;}else ++count;
            prev=t;if(count<8)continue;
            const auto [level,axis,fixed,dir]=key;
            // A plane with no transverse banks does not become a pond.
            // Require actual known rock on both transverse sides of the
            // investigated valley, not a rectangle clipping the flow.
            const double span=(f.radius+1)*f.spacing;
            const double y=f.bottom+f.levels[static_cast<std::size_t>(level)]*0.01-g20_cut_margin;
            const Vec3 center{f.anchor.x,y,f.anchor.z};
            const Vec3 side=axis==0?Vec3{0,0,span}:Vec3{span,0,0};
            const auto bank_a=cache.at(center-side,rev,sdf);
            const auto bank_b=cache.at(center+side,rev,sdf);
            if(!bank_a||!bank_b)return false;
            if(*bank_a>0 || *bank_b>0)continue;
            bool known=true;
            for(int offset:{0,3,7}){
                const int v=first+offset;
                const DomainCell a=axis==0?DomainCell{fixed,level,v}:DomainCell{v,level,fixed};
                const Vec3 in=f.world(a);
                const Vec3 delta=axis==0?Vec3{dir*f.spacing,0,0}:Vec3{0,0,dir*f.spacing};
                const auto left=g20_column_floor(in,rev,sdf,cache);
                const auto right=g20_column_floor(in+delta,rev,sdf,cache);
                if(!left||!right || std::abs(*left-*right)>0.035 ||
                   *right<f.bottom-0.04){known=false;break;}
                const auto next=cache.at(in+delta*1.5,rev,sdf);
                if(!next||*next<=g20_cut_margin){known=false;break;}
            }
            if(known)return true;
            if(cache.pending_budget()||cache.pending_unknown())return false;
        }
    }
    return false;
}
template<class Sampler>
std::optional<G20Flood> g20_canonical_partition(const G20Flood& f,
        std::uint64_t rev,Sampler&& sdf,RevisionCache& cache){
    if(!g20_wide_continuation(f,rev,sdf,cache))return std::nullopt;
    const double s=f.spacing;
    const int ix=static_cast<int>(std::floor(f.anchor.x/s));
    const int iz=static_cast<int>(std::floor(f.anchor.z/s));
    const double y=f.bottom+0.045;
    const Vec3 from{f.anchor.x,y,f.anchor.z},to{(ix+0.5)*s,y,(iz+0.5)*s};
    const int n=std::max(1,static_cast<int>(std::ceil((to-from).norm()/0.035)));
    for(int k=0;k<=n;++k){
        const auto v=cache.at(from+(to-from)*(static_cast<double>(k)/n),rev,sdf);
        if(!v||*v<=g20_cut_margin)return std::nullopt;
    }
    const auto floor=g20_column_floor(to,rev,sdf,cache);
    if(!floor||std::abs(*floor-f.bottom)>0.025)return std::nullopt;
    G20Flood tile;
    tile.anchor={to.x,*floor,to.z};tile.bottom=*floor;tile.spacing=s;
    tile.fine_horizontal_edges=f.fine_horizontal_edges;
    tile.tiled=true;tile.radius=g20_tile_cells;
    tile.min_x=g20_tile_index(ix)*g20_tile_cells-ix;
    tile.max_x=tile.min_x+g20_tile_cells-1;
    tile.min_z=g20_tile_index(iz)*g20_tile_cells-iz;
    tile.max_z=tile.min_z+g20_tile_cells-1;
    return tile;
}
inline void g20_save_virtual_faces(const G20Flood& f,DomainCertificate& cert){
    cert.virtual_partition=f.tiled;
    if(!f.tiled)return;
    cert.virtual_faces.clear();
    for(const auto& [a,b]:f.frontier){
        const auto p=f.world(a),q=f.world(b);
        const auto i=static_cast<std::size_t>(a.y);
        const double low=f.bottom+(i?f.levels[i-1]:0)*0.01;
        const double high=f.bottom+f.levels[i]*0.01;
        if(high>cert.top_m+1e-7)continue;
        cert.virtual_faces.push_back({{p.x,p.y,p.z},{q.x,q.y,q.z},low,high});
    }
    cert.open_boundary=!cert.virtual_faces.empty();
}

// Detect newly connected LOW columns behind a higher control inside
// the computational horizon. A trial is not an ownership certificate.
// An ordinary widening at the current top has no lower-column witness;
// a communicating cavity already present in the retained cut is not
// split. Proof still requires the measured rock profile and SDF route.
struct G21InternalDropWork {
    using Column=std::pair<int,int>;
    std::vector<std::pair<DomainCell,DomainCell>> edges;
    G20Exterior profile;
    std::set<Column> peer_columns;
    G21PeerBandGuard peer_bands;
    std::size_t band_recovered=0;
    std::size_t nodes=0,prefix=0,contacts=0,rejected_peer_branches=0;
    std::size_t newly_lower_existing_columns=0;
    // An excluded candidate is not a proof of closed retention.
    bool retention_ambiguous()const{
        return allow_mixed&&mixed&&(guard_limited||rejected_peer_branches>0||profile.reject_peer_route>0||
            (band_recovered>0&&profile.accepted==0));
    }
    bool prepared=false,mixed=false,guard_limited=false,allow_mixed=false;
    void prepare(const G20Flood& trial,const G20Flood& closed,bool installed_independent=false){
        // Only a completed non-joint installed-owner cut may distinguish
        // an independent anonymous branch from a physical owner frontier.
        // Formation/joint surveys keep the R7 all-frontier veto.
        if(prepared&&nodes==trial.node_count()&&prefix==closed.levels.size()&&
           contacts==trial.owner_frontier.size()&&allow_mixed==installed_independent)return;
        *this=G21InternalDropWork{};prepared=true;allow_mixed=installed_independent;
        nodes=trial.node_count();prefix=closed.levels.size();contacts=trial.owner_frontier.size();
        mixed=std::any_of(trial.owner_frontier.begin(),trial.owner_frontier.end(),
            [](const G20OwnerEdge& e){return !e.receipt.logical_partition;});
        if(!prefix||trial.tiled||trial.joint_horizon()||(mixed&&!installed_independent))return;
        // Reuse the completed cut, not another flood or streamer. Bound
        // the additional graph/projection work in this first version.
        if(mixed&&(!trial.done||nodes>262144||closed.node_count()>262144||contacts>4096)){
            guard_limited=true;return;
        }
        const double prior_top=closed.bottom+closed.levels.back()*.01;
        std::set<Column> old_columns,low_new;
        for(const auto& c:closed.all_cells())old_columns.emplace(c.x,c.z);
        const auto cells=trial.all_cells();
        std::map<Column,DomainCell> upper,lower_new,lower_existing;
        for(const auto& c:cells){
            const Column key{c.x,c.z};
            // XZ membership is not 3D retention: an upper passage can
            // reach a previously dry lower band in an old column.
            if(old_columns.contains(key)){
                if(!closed.contains_cell(c)&&static_cast<std::size_t>(c.y)<prefix&&
                   trial.world(c).y<=prior_top-.05){
                    const auto it=lower_existing.find(key);
                    if(it==lower_existing.end()||c.y<it->second.y)
                        lower_existing.insert_or_assign(key,c);
                }
                continue;
            }
            if(static_cast<std::size_t>(c.y)<prefix&&trial.world(c).y<=prior_top-.05){
                low_new.insert(key);
                const auto it=lower_new.find(key);
                if(it==lower_new.end()||c.y<it->second.y)lower_new.insert_or_assign(key,c);
            }
            auto it=upper.find(key);
            if(it==upper.end()||c.y>it->second.y)upper.insert_or_assign(key,c);
        }
        if(mixed){
            // Every physical frontier is a veto witness, even a stale,
            // solid-separated, or deliberately skipped continuation peer.
            // Project conservatively across height: no route may use the
            // same downstream branch just because its final Y differs.
            auto halo=[&](Column p){
                for(int dx=-1;dx<=1;++dx)for(int dz=-1;dz<=1;++dz)
                    peer_columns.emplace(p.first+dx,p.second+dz);
            };
            std::set<DomainCell> traced;
            std::size_t parent_work=0;
            for(const auto& face:trial.owner_frontier){
                if(face.receipt.logical_partition)continue;
                halo({face.edge.first.x,face.edge.first.z});
                halo({face.edge.second.x,face.edge.second.z});
                const auto& p=face.receipt.target;
                if(!p.finite()||trial.spacing<=0){guard_limited=true;return;}
                halo({static_cast<int>(std::llround((p.x-trial.anchor.x)/trial.spacing)),
                      static_cast<int>(std::llround((p.z-trial.anchor.z)/trial.spacing))});
                auto c=face.edge.first;
                while(true){
                    if(++parent_work>65536){guard_limited=true;return;}
                    if(!traced.insert(c).second)break;
                    const Column key{c.x,c.z};
                    halo(key);
                    if(old_columns.contains(key))break;
                    const auto parent=trial.parent_of(c);
                    if(!parent||!trial.contains_cell(*parent)){
                        guard_limited=true;return;
                    }
                    c=*parent;
                }
            }
            // Any NEW horizontal component touching a peer-facing branch
            // is ambiguous, including alternate routes not chosen by the
            // BFS parent tree. Deliberately ignore vertical separation;
            // uncertainty must not become an anonymous outlet.
            std::deque<Column> queue;
            std::set<Column> blocked;
            for(const auto& [p,cell]:upper){
                (void)cell;
                if(peer_columns.contains(p)){blocked.insert(p);queue.push_back(p);}
            }
            constexpr std::array<Column,4> steps={Column{1,0},Column{-1,0},Column{0,1},Column{0,-1}};
            while(!queue.empty()){
                const auto p=queue.front();queue.pop_front();
                for(const auto& d:steps){
                    const Column q{p.first+d.first,p.second+d.second};
                    if(upper.contains(q)&&blocked.insert(q).second)queue.push_back(q);
                }
            }
            peer_columns.insert(blocked.begin(),blocked.end());
            peer_bands.prepare(trial,closed);
        }
        // Profile a genuinely new lower pocket, never a frontier edge as
        // a sill. In mixed cuts its projected downstream component must
        // be independent of every known physical owner contact.
        for(const auto& key:low_new){
            auto cell=upper.at(key);
            if(mixed&&peer_columns.contains(key)){
                // Recover only a genuine lower endpoint with a disjoint
                // 3D component; the complete suffix is checked again.
                cell=lower_new.at(key);
                if(!peer_bands.independent(cell)){++rejected_peer_branches;continue;}
                ++band_recovered;
            }
            const auto parent=trial.parent_of(cell);
            if(parent)edges.emplace_back(*parent,cell);
        }
        // Preserve legacy new-column candidates; add a true descending
        // witness for newly reached lower cells in existing XZ columns.
        // The parent chain is the actual 3D flood path. Profile SDF and
        // peer exclusion remain mandatory; no ownership is granted here.
        for(const auto& [key,cell]:lower_existing){
            ++newly_lower_existing_columns;
            if(mixed&&peer_columns.contains(key)){
                if(!peer_bands.independent(cell)){++rejected_peer_branches;continue;}
                ++band_recovered;
            }
            const auto parent=trial.parent_of(cell);
            if(parent)edges.emplace_back(*parent,cell);
        }
    }
    bool pending()const{return profile.index<edges.size();}
};

struct G20Geometry {
    VerticalSearch search;
    G20Flood closed,trial;
    G20Exterior exterior,owner_exterior;
    G21InternalDropWork internal_drop,open_internal_drop;
    // At most one parked upper trial. Restore only when the lower graph
    // is an exact subset with identical vertical bands and lattice.
    std::optional<G20Flood> parked_frontier;
    G20Exterior parked_exterior,parked_owner_exterior;
    int parked_cm=0;
    std::size_t frontier_exhaustions=0,frontier_resumes=0,frontier_rebases=0;
    std::size_t exterior_short=0,exterior_solid=0,exterior_floor=0,exterior_crest=0,exterior_drop=0,exterior_accepted=0;
    std::vector<G20ExteriorNote> exterior_rejections;
    void account_exterior(const G20Exterior& e){
        for(const auto& note:e.rejection_notes){
            if(exterior_rejections.size()>=8)exterior_rejections.erase(exterior_rejections.begin());
            exterior_rejections.push_back(note);
        }
        exterior_short+=e.reject_short;exterior_solid+=e.reject_solid;
        exterior_floor+=e.reject_floor;exterior_crest+=e.reject_crest;
        exterior_drop+=e.reject_drop;exterior_accepted+=e.accepted;
    }
    bool can_resume_parked()const{
        if(!parked_frontier||parked_cm!=search.target_cm)return false;
        const auto& p=*parked_frontier;
        if(p.levels.size()<closed.levels.size()||!std::equal(closed.levels.begin(),closed.levels.end(),p.levels.begin())||
           p.radius<closed.radius||!std::includes(p.horizontal_pages.begin(),p.horizontal_pages.end(),
                closed.horizontal_pages.begin(),closed.horizontal_pages.end()))return false;
        for(const auto& cell:closed.all_cells())if(!p.contains_cell(cell))return false;
        return true;
    }
    G20VolumeCursor volume;
    DomainCertificate retained;
    std::optional<G20PhysicalPath> opening;
    G20Flood open_trial;
    G20Exterior open_exterior,open_owner_exterior;
    std::optional<G20OwnerEdge> unresolved_owner;
    std::vector<G20OwnerWitness> unresolved_witnesses;
    std::size_t owner_contact_cuts=0;
    std::vector<G20PhysicalPath> open_paths,certified_mouths;
    bool open_paths_complete=false;
    std::uint64_t revision=0;
    int active_cm=0;
    std::size_t expansions=0,trial_starts=0,frontier_expansions=0;
    std::size_t exterior_radius_rechecks=0;
    bool initialized=false,allow_local_partition=false;
    // Installed non-virtual owners may measure exclusive local bands without
    // turning an unresolved owner face into a physical closure or a spill.
    bool independent_owner_growth=false,independent_contact_seen=false;
    struct ExclusiveCutCheckpoint {
        G20Flood closed;
        DomainCertificate retained;
        VerticalSearch search;
    };
    std::optional<ExclusiveCutCheckpoint> exclusive_checkpoint;
    // Only a rejected uncommitted cut can be rolled back. The installed
    // ownership and water are never removed by this operation.
    bool retry_exclusive_cut(){
        if(!exclusive_checkpoint)return false;
        const int rejected_target=exclusive_checkpoint->search.target_cm;
        auto old=std::move(*exclusive_checkpoint);
        exclusive_checkpoint.reset();
        closed=std::move(old.closed);
        retained=std::move(old.retained);
        search=std::move(old.search);
        discard_owner_bracket();
        search.target_cm=std::max(search.retained_cm()+1,rejected_target);
        volume=G20VolumeCursor{};
        return true;
    }
    // Only set by installed-owner continuation. Do not ignore a generic
    // exterior frontier, or infer a closed basin from an excluded peer.
    std::set<Id> continuation_peers;
    bool continuation_search=false;
    // Investigation-only ambiguity: never an open/closed hydraulic bound.
    bool retention_ambiguous=false;
    std::size_t retention_ambiguity_refinements=0;
    bool refine_ambiguous_retention(){
        retention_ambiguous=true;
        const int gap=search.target_cm-search.retained_cm();
        if(gap<=1)return false;
        // Measure the smaller cut from the already proved lower prefix.
        // Do not update closed/local/open bounds on this rejection.
        search.target_cm=search.retained_cm()+gap/2;
        search.frontier_hint_cm=-1;
        parked_frontier.reset();parked_cm=0;
        active_cm=0;
        ++retention_ambiguity_refinements;
        return true;
    }
    CutVerdict last=CutVerdict::CpuDebt;
    void initialize(Vec3 anchor,double floor,std::uint64_t rev,double spacing=g20_horizontal_spacing){
        *this=G20Geometry{};initialized=true;revision=rev;
        closed.anchor=anchor;closed.bottom=floor;closed.spacing=spacing;
        retained.bottom_m=floor;retained.top_m=floor;retained.spill_head_m=floor;
        retained.capacity.push_back({floor,0});
    }
    // Opt in only from an installed retained prefix. Preserve physical-open
    // evidence; remove the owner bracket, which is not a hydraulic ceiling.
    bool enable_independent_owner_growth(){
        if(!initialized||closed.tiled||closed.joint_horizon()||retained.physical_sill||
           retained.capacity.size()<2)return false;
        independent_owner_growth=true;
        if(search.owner_cm>=0){
            const int contact=search.owner_cm;
            search.owner_cm=-1;
            search.target_cm=std::max(search.retained_cm()+1,contact);
            if(search.bracketed())search.target_cm=std::min(search.target_cm,search.open_cm);
            active_cm=0;trial=G20Flood{};parked_frontier.reset();parked_cm=0;
            search.frontier_hint_cm=-1;
        }
        return true;
    }
    // Geometry ownership changes do not imply a terrain edit. Restore the
    // actual lower connected cut before discarding any uncommitted mouth
    // clearance, then repeat the affected bracket rather than the bed.
    void discard_owner_bracket(){
        if(retained.physical_sill){
            const double top=closed.bottom+(closed.levels.empty()?0:closed.levels.back())*.01;
            while(retained.capacity.size()>1&&retained.capacity.back().head_m>top+1e-7)
                retained.capacity.pop_back();
            while(!retained.slices.empty()&&retained.slices.back().head>top+1e-7)
                retained.slices.pop_back();
            retained.top_m=retained.capacity.back().head_m;
            retained.spill_head_m=retained.top_m;retained.physical_sill=false;
            retained.open_boundary=retained.virtual_partition&&!retained.virtual_faces.empty();
            retained.spill_edges.clear();retained.spill_exits.clear();retained.spill_paths.clear();
            retained.state="r14_retained_pending";
        }
        active_cm=0;trial=G20Flood{};search.open_cm=-1;search.owner_cm=-1;
        retention_ambiguous=false;
        parked_frontier.reset();parked_cm=0;search.frontier_hint_cm=-1;
        search.target_cm=search.retained_cm()+std::max(1,search.increment_cm);
        unresolved_owner.reset();unresolved_witnesses.clear();discard_open_proof();
    }
    void discard_open_proof(){
        opening.reset();open_trial=G20Flood{};open_exterior=G20Exterior{};open_owner_exterior=G20Exterior{};
        open_internal_drop=G21InternalDropWork{};
        open_paths.clear();certified_mouths.clear();open_paths_complete=false;
    }
    // A lower closed cut may expand past a previously witnessed outer
    // crossing. The old frontier is then INSIDE the investigated domain,
    // not a physical exterior of the newly retained component. Preserve
    // the closed prefix but re-test the previous upper cut in the new
    // rectangle. Never install a stale exterior or invent a replacement.
    void recheck_open_after_closed_growth(){
        if(!search.bracketed()||closed.tiled||open_trial.tiled||
           (closed.radius<=open_trial.radius&&
            std::includes(open_trial.horizontal_pages.begin(),open_trial.horizontal_pages.end(),
                          closed.horizontal_pages.begin(),closed.horizontal_pages.end())))return;
        const int upper=search.open_cm;
        discard_open_proof();
        search.open_cm=-1;search.owner_cm=-1;unresolved_owner.reset();unresolved_witnesses.clear();
        search.target_cm=upper;
        ++exterior_radius_rechecks;
    }
    double joint_min_sill(const G20Flood& f)const{
        // A significantly lower measured crest contradicts the retained
        // closed cut; do not publish a lower sill on a coarse graph.
        return f.joint_horizon()?closed.bottom+search.retained_cm()*.01-.005:
            -std::numeric_limits<double>::infinity();
    }
    // The first path establishes an upper bracket, not a complete
    // minimum/outlet set. Resume the FINAL open trial and examine every
    // relevant known frontier before installing any hydraulic mouth.
    template<class Sampler>
    bool collect_open_paths(std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,const G20OwnerQuery* owners=nullptr){
        if(open_paths_complete)return true;
        if(!search.refined()||!opening)return false;
        const bool flooded=open_trial.advance(rev,sdf,cache,280,owners);
        auto path=g20_exterior(open_trial,open_exterior,rev,sdf,cache,joint_min_sill(open_trial),continuation_search);
        if(!path&&!cache.pending_budget()&&!cache.pending_unknown())path=g20_owner_exterior(open_trial,open_owner_exterior,rev,sdf,cache,joint_min_sill(open_trial),&continuation_peers);
        if(flooded&&!cache.pending_budget()&&!cache.pending_unknown()){
            open_internal_drop.prepare(open_trial,closed,independent_owner_growth);
            if(!path&&open_internal_drop.pending())
                path=g20_exterior(open_trial,open_internal_drop.profile,rev,sdf,cache,
                    closed.bottom+search.retained_cm()*.01-.005,true,&open_internal_drop.edges,
                    &open_internal_drop.peer_columns,&open_internal_drop.peer_bands);
        }
        if(path){
            const auto& e=path->saddle;
            bool duplicate=false;
            for(auto& prior:open_paths){
                const auto& p=prior.saddle;
                const double dx=(e[0]+e[3]-p[0]-p[3])*0.5;
                const double dz=(e[2]+e[5]-p[2]-p[5])*0.5;
                if(std::hypot(dx,dz)<1.25){
                    // Preserve the lower independent physical crest.
                    // For matching owner-facing crests, prefer a wider
                    // measured centreline over a near-bank BFS artefact.
                    const double delta=path->proof.sill_m-prior.proof.sill_m;
                    const bool same_owner=path->receiving_owner&&prior.receiving_owner&&
                        path->receiving_owner->owner==prior.receiving_owner->owner;
                    const bool new_internal=path->proof.reason=="G21_SDF_INTERNAL_HYDRAULIC_DROP";
                    const bool prior_internal=prior.proof.reason=="G21_SDF_INTERNAL_HYDRAULIC_DROP";
                    if(new_internal&&prior.receiving_owner){duplicate=true;break;}
                    if(prior_internal&&path->receiving_owner){prior=*path;duplicate=true;break;}
                    if(delta<-.001||(same_owner&&std::abs(delta)<=.001&&
                        path->owner_route_clearance>prior.owner_route_clearance+1e-7)||
                        (!same_owner&&delta<0)||(std::abs(delta)<=.001&&
                        path->route_clearance_m>prior.route_clearance_m+1e-7))prior=*path;
                    duplicate=true;break;
                }
            }
            if(!duplicate){
                if(open_paths.size()>=64)return false;
                open_paths.push_back(std::move(*path));
            }
        }
        if(!flooded||cache.pending_unknown()||cache.pending_budget()||
           open_exterior.index<open_trial.frontier.size()||open_owner_exterior.index<open_trial.owner_frontier.size()||
           open_internal_drop.pending())return false;
        std::sort(open_paths.begin(),open_paths.end(),[](const G20PhysicalPath& a,const G20PhysicalPath& b){
            return a.proof.sill_m<b.proof.sill_m;
        });
        opening=open_paths.front();
        open_paths_complete=true;return true;
    }
    // Exactly one completed cut per call. A caller with a cold owner must
    // not invoke this routine again unless capacity is demanded.
    template<class Sampler>
    CutVerdict advance(std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,const G20OwnerQuery* owners=nullptr){
        if(!initialized || revision!=rev || search.refined())
            throw std::logic_error("invalid G20 survey lifecycle");
        if(search.owner_refined())return CutVerdict::OwnerContact;
        exclusive_checkpoint.reset();
        if(active_cm!=search.target_cm){
            retention_ambiguous=false;
            active_cm=search.target_cm;volume=G20VolumeCursor{};++trial_starts;
            internal_drop=G21InternalDropWork{};
            if(can_resume_parked()){
                trial=std::move(*parked_frontier);exterior=std::move(parked_exterior);
                owner_exterior=std::move(parked_owner_exterior);parked_frontier.reset();parked_cm=0;
                ++frontier_resumes;
            }else{
                if(parked_frontier&&parked_cm==active_cm){
                    // Changed vertical discretization or new lower cells:
                    // cannot reuse invalid node indices. Keep the proved
                    // lower prefix and revision cache, not the stale graph.
                    account_exterior(parked_exterior);
                    parked_frontier.reset();parked_cm=0;++frontier_rebases;
                }
                trial=closed;trial.extend(active_cm);
                trial.allow_partition_work=retained.capacity.size()>1||trial.joint_horizon();
                exterior=G20Exterior{};owner_exterior=G20Exterior{};
            }
        }
        const auto pause=[&](CutVerdict v){
            last=v;search.observe(v);return v;
        };
        if(trial.horizontal_admitting){
            if(trial.continue_horizontal()) {account_exterior(exterior);exterior=G20Exterior{};}
            return pause(CutVerdict::FrontierPaging);
        }
        const bool flooded=trial.advance(rev,sdf,cache,280,owners);
        if(trial.migrating||trial.structural_limit)return pause(CutVerdict::CpuDebt);
        // No early exterior verdict from only one participant's component.
        if(trial.joint_horizon()&&!flooded)return pause(g20_debt(cache));
        if(!trial.owner_frontier.empty()){
            if(auto proved=g20_owner_exterior(trial,owner_exterior,rev,sdf,cache,joint_min_sill(trial),&continuation_peers)){
                opening=std::move(proved);
                open_paths={*opening};certified_mouths.clear();open_paths_complete=false;
                open_trial=std::move(trial);open_exterior=std::move(exterior);open_owner_exterior=std::move(owner_exterior);
                open_internal_drop=G21InternalDropWork{};
                if(parked_frontier){account_exterior(parked_exterior);parked_frontier.reset();parked_cm=0;}
                last=CutVerdict::PhysicalOpen;search.observe(last);active_cm=0;
                return last;
            }
            if(cache.pending_unknown()||cache.pending_budget())return pause(g20_debt(cache));
        }
        if(flooded&&!cache.pending_budget()&&!cache.pending_unknown()){
            internal_drop.prepare(trial,closed,independent_owner_growth);
            if(internal_drop.pending()){
                auto proved=g20_exterior(trial,internal_drop.profile,rev,sdf,cache,
                    closed.bottom+search.retained_cm()*.01-.005,true,&internal_drop.edges,
                    &internal_drop.peer_columns,&internal_drop.peer_bands);
                if(proved){
                    opening=std::move(proved);
                    open_paths={*opening};certified_mouths.clear();open_paths_complete=false;
                    open_trial=std::move(trial);open_exterior=std::move(exterior);
                    open_owner_exterior=std::move(owner_exterior);open_internal_drop=std::move(internal_drop);
                    if(parked_frontier){account_exterior(parked_exterior);parked_frontier.reset();parked_cm=0;}
                    last=CutVerdict::PhysicalOpen;search.observe(last);active_cm=0;
                    return last;
                }
                if(cache.pending_unknown()||cache.pending_budget()||internal_drop.pending())
                    return pause(g20_debt(cache));
            }
        }
        if(!trial.frontier.empty()){
            if(allow_local_partition && !trial.tiled && retained.capacity.size()==1){
                if(auto tile=g20_canonical_partition(trial,rev,sdf,cache)){
                    closed=std::move(*tile);trial=G20Flood{};
                    retained=DomainCertificate{};retained.bottom_m=closed.bottom;
                    retained.top_m=closed.bottom;retained.spill_head_m=closed.bottom;
                    retained.capacity.push_back({closed.bottom,0});
                    search=VerticalSearch{};active_cm=0;discard_open_proof();
                    exterior=G20Exterior{};volume=G20VolumeCursor{};
                    return pause(CutVerdict::Frontier);
                }
            }
            auto proved=g20_exterior(trial,exterior,rev,sdf,cache,joint_min_sill(trial),continuation_search);
            if(proved){
                opening=std::move(proved);
                open_paths={*opening};certified_mouths.clear();open_paths_complete=false;
                open_trial=std::move(trial);open_exterior=std::move(exterior);open_owner_exterior=std::move(owner_exterior);
                open_internal_drop=G21InternalDropWork{};
                if(parked_frontier){account_exterior(parked_exterior);parked_frontier.reset();parked_cm=0;}
                last=CutVerdict::PhysicalOpen;search.observe(last);active_cm=0;
                return last;
            }
            if(cache.pending_budget()||cache.pending_unknown() ||
               exterior.index<trial.frontier.size() || !flooded)
                return pause(g20_debt(cache));
            if(!trial.tiled){
                if(trial.radius<64){
                    const int next=trial.radius<18?18:trial.radius<24?24:
                        trial.radius<32?32:trial.radius<48?48:64;
                    trial.expand(next);account_exterior(exterior);exterior=G20Exterior{};++frontier_expansions;
                    return pause(CutVerdict::Frontier);
                }
                if(trial.joint_horizon()||independent_owner_growth){
                    // Installed owners also need a renewable search after
                    // exhausting the rectangle. Keep the existing lower
                    // prefix; page admission is computational work only.
                    ++frontier_exhaustions;
                    // Record the inconclusive cut BEFORE scheduling a
                    // different height. No open/closed bound is changed.
                    last=CutVerdict::FrontierExhausted;search.observe(last);
                    const int previous=active_cm;
                    const std::vector<int> no_references;
                    if(search.direct_frontier(trial.joint_seeds?trial.joint_seeds->sill_reference_cm:no_references)){
                        parked_frontier=std::move(trial);parked_cm=previous;
                        parked_exterior=std::move(exterior);parked_owner_exterior=std::move(owner_exterior);
                        active_cm=0;return last;
                    }
                    if(trial.continue_horizontal()){account_exterior(exterior);exterior=G20Exterior{};}
                    return last;
                }
                return pause(CutVerdict::Frontier);
            }
            // Known local interior may own C(h); no physical closure is
            // inferred from the tile face. The hydraulic interface remains
            // distinct from an exterior sill, and UNKNOWN still suspends.
        }
        if(!flooded)return pause(g20_debt(cache));
        // All alternative exterior probes above have run. A projected
        // peer veto, profile peer veto, or exhausted mixed proof is not
        // a closed cut. Keep the old C(h)/footprint; first investigate a
        // smaller height, then hold the exact 1cm ambiguity until new
        // revision/peer evidence invalidates this trial. No false sill.
        if(independent_owner_growth&&internal_drop.retention_ambiguous()){
            const auto result=pause(CutVerdict::CpuDebt);
            refine_ambiguous_retention();
            return result;
        }
        if(!trial.owner_frontier.empty()){
            if(owner_exterior.index<trial.owner_frontier.size())return pause(g20_debt(cache));
            if(!volume.prepared){
            // Every other front was investigated. The disputed edge is
            // neither a rock wall nor a physical open cut. Find the last
            // disjoint lower prefix without authorizing a fictitious sill.
            const auto preferred=std::find_if(trial.owner_frontier.begin(),trial.owner_frontier.end(),
                [](const G20OwnerEdge& face){return face.receipt.prism_overlap&&face.known_connection;});
            unresolved_owner=preferred==trial.owner_frontier.end()?trial.owner_frontier.front():*preferred;
            // Keep distinct contact faces, including a bounded suffix of
            // their actual flood parents, before the trial lattice moves.
            unresolved_witnesses.clear();
            std::set<std::tuple<Id,long long,long long,long long>> seen;
            auto remember=[&](const G20OwnerEdge& face){
                const auto p=face.receipt.target;
                if(!seen.emplace(face.receipt.owner,std::llround(p.x*1000),
                    std::llround(p.y*1000),std::llround(p.z*1000)).second)return;
                G20OwnerWitness witness;witness.face=face;
                witness.local_path.push_back(trial.world(face.edge.second));
                auto at=face.edge.first;
                for(int i=0;i<16;++i){
                    const auto q=trial.world(at);
                    if((q-p).norm()>1.25)break;
                    witness.local_path.push_back(q);
                    const auto parent=trial.parent_of(at);
                    if(!parent)break;
                    at=*parent;
                }
                std::reverse(witness.local_path.begin(),witness.local_path.end());
                unresolved_witnesses.push_back(std::move(witness));
            };
            remember(*unresolved_owner);
            for(const auto& face:trial.owner_frontier)remember(face);
            std::stable_sort(unresolved_witnesses.begin()+1,unresolved_witnesses.end(),
                [](const auto& a,const auto& b){return a.face.receipt.target.y<b.face.receipt.target.y;});
            ++owner_contact_cuts;
            }
            // The flood already excluded every disputed prism. Only an
            // installed independent prefix may proceed to measured volume;
            // the ordinary formation and joint-survey paths retain their
            // existing contact bracket and merge semantics.
            if(!independent_owner_growth||trial.tiled||trial.joint_horizon()||
               trial.node_count()==0||retained.capacity.size()<2){
                last=CutVerdict::OwnerContact;search.observe(last);active_cm=0;return last;
            }
            independent_contact_seen=true;
        }
        if(retained.capacity.size()+trial.levels.size()-closed.levels.size()>256){
            trial.structural_limit=true;return pause(CutVerdict::CpuDebt);
        }
        int prefix=static_cast<int>(closed.levels.size());
        if(trial.joint_horizon()){
            if(volume.prepared)prefix=volume.old_levels;
            else{
                // Additional seeds may discover lower cells. Reintegrate
                // affected bands without double counting their old prefix.
                for(const auto& cell:trial.all_cells())
                    if(cell.y<prefix&&!closed.contains_cell(cell))prefix=cell.y;
                if(prefix<static_cast<int>(closed.levels.size())){
                    const double top=closed.bottom+(prefix?closed.levels[static_cast<std::size_t>(prefix-1)]*.01:0);
                    while(retained.capacity.size()>1&&retained.capacity.back().head_m>top+1e-7)retained.capacity.pop_back();
                    while(!retained.slices.empty()&&retained.slices.back().head>top+1e-7)retained.slices.pop_back();
                }
            }
        }
        if(!volume.advance(trial,prefix,rev,sdf,cache))
            return pause(g20_debt(cache));
        const auto before=retained.capacity.back().litres;
        if(independent_owner_growth&&!trial.tiled&&!trial.joint_horizon()){
            exclusive_checkpoint.emplace(ExclusiveCutCheckpoint{
                std::move(closed),retained,search});
        }
        volume.commit(trial,retained);
        g20_save_virtual_faces(trial,retained);
        if(before>0 && retained.capacity.back().litres>before)++expansions;
        account_exterior(exterior);exterior=G20Exterior{};
        closed=std::move(trial);
        last=(closed.tiled&&!retained.virtual_faces.empty())||
            (independent_owner_growth&&independent_contact_seen)?CutVerdict::LocalPartition:CutVerdict::Closed;
        search.observe(last);active_cm=0;
        recheck_open_after_closed_growth();
        return last;
    }
};
} // namespace sandbox::rpl::r14
