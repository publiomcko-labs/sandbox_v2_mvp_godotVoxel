#pragma once
#include "implicit_basin_view.hpp"

// Provisional quasi-static fill/spill on the retained cap-connected graph.
// Only actual below-cap shared portals connect pieces. No new SDF reads,
// external links, arbitrary relocation, or kinetic routing. Integer mL
// allocation is deterministic; volume inversions use continuous geometry.
namespace sandbox::clean_hydraulics::implicit_wet_partition {
using B=ImplicitBasin;
using Id=std::pair<B::Root,int>;
using Piece=B::Piece;
inline Id id(const Piece& p){return {p.root,p.part};}
struct Pool {
    std::int64_t stock_ml=0;
    double level=0;
};
struct State {
    std::vector<Pool> pools;
    std::map<Id,std::size_t> membership;
    std::int64_t stock_ml=0;
    double primary_level=0;
};
struct Input {
    const Piece* p=nullptr;
    std::int64_t stock_ml=0;
};
struct Result {
    const char* reason="WET_PARTITION_GRAPH_INVALID";
    std::optional<State> state;
    std::size_t visits=0;
};

class Solver {
    static constexpr std::size_t none=std::numeric_limits<std::size_t>::max();
    static constexpr std::size_t max_parts=65536,max_visits=4000000,max_pools=1024;
    struct Node {
        std::size_t left=none,right=none;
        double merge=0,min=0,max=0;
        long double full=0;
        std::int64_t initial=0;
        double cached_h=std::numeric_limits<double>::quiet_NaN();
        long double cached_volume=0;
    };
    std::vector<Input> in_;
    std::vector<Node> nodes_;
    Result result_;
    double cap_=0;
    bool exhausted_=false;
    bool visit(){
        if(++result_.visits>max_visits){exhausted_=true;return false;}
        return true;
    }
    // Evaluate sublevel volume of a component. Entirely full/dry subtrees
    // collapse to one scalar; reuse same-height portal event computations.
    long double volume_at(std::size_t root,double h){
        std::vector<std::pair<std::size_t,bool>> stack{{root,false}};
        while(!stack.empty()){
            const auto [i,expanded]=stack.back();stack.pop_back();
            if(!visit())return 0;
            auto& n=nodes_[i];
            if(n.cached_h==h)continue;
            if(h<=n.min)n.cached_volume=0;
            else if(h>=n.max)n.cached_volume=n.full;
            else if(n.left==none)n.cached_volume=in_[i].p->below(h);
            else if(expanded)n.cached_volume=nodes_[n.left].cached_volume+nodes_[n.right].cached_volume;
            else{
                stack.emplace_back(i,true);stack.emplace_back(n.right,false);stack.emplace_back(n.left,false);
                continue;
            }
            n.cached_h=h;
        }
        return nodes_[root].cached_volume;
    }
    std::int64_t capacity(std::size_t i,double h){
        return std::llround(std::max(0.0L,volume_at(i,h))*1000000.0L);
    }
    bool publish_pool(State& out,std::size_t root,std::int64_t stock,double lo,double hi){
        if(!stock)return true;
        if(out.pools.size()>=max_pools||hi<lo||capacity(root,hi)<stock||exhausted_)return false;
        // Bracket a continuous level, never below the group's joining
        // saddle. Rounding error is at most sub-mL in the geometric volume.
        const long double target=static_cast<long double>(stock)/1000000.0L;
        if(volume_at(root,lo)<target){
            for(int k=0;k<42;++k){
                const double mid=(lo+hi)/2;
                if(volume_at(root,mid)<target)lo=mid;else hi=mid;
                if(exhausted_)return false;
            }
        }else hi=lo;
        const double h=hi;
        const auto index=out.pools.size();out.pools.push_back({stock,h});
        out.primary_level=std::min(out.primary_level,h);
        std::vector<std::size_t> stack{root};
        while(!stack.empty()){
            const auto i=stack.back();stack.pop_back();
            if(!visit())return false;
            const auto& n=nodes_[i];
            if(n.left==none){
                if(in_[i].p->below(h)>implicit_geometry::epsilon)
                    if(!out.membership.emplace(id(*in_[i].p),index).second)return false;
            }else{
                stack.push_back(n.right);stack.push_back(n.left);
            }
        }
        return true;
    }
public:
    Result solve(std::vector<Input> input,double cap){
        in_=std::move(input);cap_=cap;
        if(in_.empty()||in_.size()>max_parts||!std::isfinite(cap_))return result_;
        if(std::any_of(in_.begin(),in_.end(),[](const auto& i){return !i.p||i.stock_ml<0;}))return result_;
        std::sort(in_.begin(),in_.end(),[](const auto& a,const auto& b){return id(*a.p)<id(*b.p);});
        const auto count=in_.size();
        nodes_.reserve(2*count);
        std::vector<std::size_t> parent(count),tree(count),size(count,1);
        struct Port {std::size_t node;const B::Portal* portal;};
        std::map<B::Face,std::vector<Port>> ports;
        for(std::size_t i=0;i<count;++i){
            const auto& p=*in_[i].p;
            if(i&&id(*in_[i-1].p)==id(p))return result_;
            const double low=double(p.root[1])+p.min_y,high=double(p.root[1])+p.max_y;
            if(low>=cap_||p.full_volume<=0)return result_;
            nodes_.push_back({none,none,low,low,high,p.full_volume,in_[i].stock_ml});
            parent[i]=tree[i]=i;
            for(const auto& port:p.portals)if(port.level<cap_)ports[port.key].push_back({i,&port});
        }
        struct Edge {double h;std::size_t a,b;};
        std::vector<Edge> edges;edges.reserve(ports.size());
        for(const auto& [face,links]:ports){
            (void)face;
            if(links.size()!=2)return result_;
            const auto& a=links[0];const auto& b=links[1];
            if(a.node==b.node||in_[a.node].p->root!=b.portal->target||in_[b.node].p->root!=a.portal->target||
               std::abs(a.portal->level-b.portal->level)>1e-9)return result_;
            edges.push_back({std::max(a.portal->level,b.portal->level),a.node,b.node});
        }
        std::sort(edges.begin(),edges.end(),[](const auto& a,const auto& b){return std::tie(a.h,a.a,a.b)<std::tie(b.h,b.a,b.b);});
        auto find=[&](std::size_t a){
            while(a!=parent[a]){parent[a]=parent[parent[a]];a=parent[a];}
            return a;
        };
        for(const auto& edge:edges){
            auto a=find(edge.a),b=find(edge.b);if(a==b)continue;
            const auto l=tree[a],r=tree[b];
            const auto& x=nodes_[l];const auto& y=nodes_[r];
            if(edge.h+1e-9<std::max(x.merge,y.merge))return result_;
            if(x.initial>INT64_MAX-y.initial)return result_;
            const auto root=nodes_.size();
            nodes_.push_back({l,r,edge.h,std::min(x.min,y.min),std::max(x.max,y.max),x.full+y.full,x.initial+y.initial});
            if(size[a]<size[b])std::swap(a,b);
            parent[b]=a;size[a]+=size[b];tree[a]=root;
        }
        if(size[find(0)]!=count){result_.reason="WET_PARTITION_CAP_COMPONENT_MISMATCH";return result_;}
        const auto root=tree[find(0)];
        State out;out.stock_ml=nodes_[root].initial;
        out.primary_level=std::numeric_limits<double>::infinity();
        if(out.stock_ml>capacity(root,cap_)){result_.reason="WET_PARTITION_CAPACITY_EXCEEDED";return result_;}
        struct Job {std::size_t node;std::int64_t stock;double limit;};
        std::vector<Job> jobs{{root,out.stock_ml,cap_}};
        while(!jobs.empty()){
            auto job=jobs.back();jobs.pop_back();
            if(!job.stock)continue;
            if(!visit())break;
            const auto& n=nodes_[job.node];
            if(n.left==none){
                if(!publish_pool(out,job.node,job.stock,n.min,job.limit)){result_.reason="WET_PARTITION_LEVEL_OR_BUDGET";return result_;}
                continue;
            }
            const auto ca=capacity(n.left,n.merge),cb=capacity(n.right,n.merge);
            if(exhausted_)break;
            // At or above both children's spill capacities the union has a
            // common head. At a strictly lower stock, only actual excess
            // from a child can fill the other; trapped stocks stay local.
            if(job.stock>=ca+cb){
                if(!publish_pool(out,job.node,job.stock,n.merge,job.limit)){result_.reason="WET_PARTITION_LEVEL_OR_BUDGET";return result_;}
                continue;
            }
            auto va=std::min(nodes_[n.left].initial,ca),vb=std::min(nodes_[n.right].initial,cb);
            auto remainder=job.stock-va-vb;
            // One-mL independent rounding can leave a negative remainder
            // at a quantized seam; allocate exactly, never create volume.
            if(remainder<0){result_.reason="WET_PARTITION_ALLOCATION_INCONSISTENT";return result_;}
            // If an incoming surplus can reach multiple lower pockets,
            // use deterministic lower-floor-first routing. This is static
            // fill/spill, not a claim about transient flow rates.
            auto add_a=[&](){const auto add=std::min(remainder,ca-va);va+=add;remainder-=add;};
            auto add_b=[&](){const auto add=std::min(remainder,cb-vb);vb+=add;remainder-=add;};
            if(nodes_[n.left].min<=nodes_[n.right].min){add_a();add_b();}else{add_b();add_a();}
            if(remainder){result_.reason="WET_PARTITION_ALLOCATION_INCONSISTENT";return result_;}
            jobs.push_back({n.right,vb,n.merge});jobs.push_back({n.left,va,n.merge});
        }
        if(exhausted_){result_.reason="WET_PARTITION_WORK_BUDGET";return result_;}
        std::int64_t total=0;for(const auto& p:out.pools)total+=p.stock_ml;
        if(total!=out.stock_ml||(out.stock_ml>0&&out.membership.empty())){result_.reason="WET_PARTITION_MASS_MISMATCH";return result_;}
        if(!out.stock_ml)out.primary_level=nodes_[root].min;
        result_.reason="WET_PARTITION_SOLVED";result_.state=std::move(out);return result_;
    }
};
}
