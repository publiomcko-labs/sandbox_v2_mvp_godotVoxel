#pragma once
#include "spill_shell_witness.hpp"
#include <deque>
#include <set>

namespace sandbox::clean_hydraulics {
// Sufficient irregular lower exclusion. Explore an OVER-approximation of
// all potentially traversable roots below H. Mixed is traversable here;
// only a certified SOLID clipped box cuts the graph. 26-neighbour adjacency
// includes corner/edge crossings and therefore cannot miss a continuous
// route. Unknown data, open side/bottom, competing applicable declaration,
// exhaustion or a changed dependency never establishes a lower bound.
// This intentionally does not prove reservoir ownership or hydraulic flow.
class SpillCutWitness {
    const Envelope envelope_;
    const TickPoint seed_;
    const std::int64_t ceiling_;
    const SpillTraceEpoch epoch_;
    const std::size_t limit_;
    std::vector<ScoutSinkDeclaration> sinks_;
    ScoutDependencies deps_;
    std::set<Root> seen_;
    std::set<Root> potential_;
    std::deque<Root> pending_;
    bool seeded_=false,verifying_=false;
    SpillShellResult result_;
    SpillShellResult stop(SpillShellState state){return result_={state,{},false};}
    bool below(const Root& root)const{return std::int64_t(root[1])*16<ceiling_;}
    bool enqueue(const Root& root){
        if(seen_.count(root))return true;
        if(seen_.size()>=limit_)return false;
        seen_.insert(root);pending_.push_back(root);return true;
    }
    bool any_declaration(const Root& root)const{
        for(const auto& d:sinks_){
            const auto p=global_lo(d.cell);const auto e=edge(d.cell);
            bool overlap=p[1]<ceiling_;
            for(int i=0;i<3;++i){
                const auto lo=std::int64_t(root[i])*16;
                // Closed broad phase, even if the actual declaration is
                // half-open. False overlap is inconclusive, never exclusion.
                if(p[i]+e<lo||p[i]>lo+16)overlap=false;
            }
            if(overlap)return true;
        }
        return false;
    }
public:
    SpillCutWitness(Envelope env,TickPoint seed,std::int64_t ceiling,SpillTraceEpoch epoch,
        std::uint64_t material,const std::vector<ScoutSinkDeclaration>& declarations,
        bool complete_snapshot,std::size_t limit=32768):
        envelope_(env),seed_(seed),ceiling_(ceiling),epoch_(epoch),limit_(limit),deps_(epoch.revision){
        if(!epoch.generation||!epoch.declarations||!epoch.available||!material||
           !complete_snapshot||declarations.size()>256||!limit||limit>32768){
            stop(SpillShellState::Inconclusive);return;
        }
        for(int i=0;i<3;++i)
            if(env.lo[i]==INT32_MIN||env.hi[i]==INT32_MAX||
               std::int64_t(env.hi[i])-env.lo[i]<2||std::int64_t(env.hi[i])-env.lo[i]>30||
               seed[i]<std::int64_t(env.lo[i])*16||seed[i]>=(std::int64_t(env.hi[i])+1)*16){
                stop(SpillShellState::Inconclusive);return;
            }
        if(seed[1]>=ceiling||ceiling>(std::int64_t(env.hi[1])+1)*16){
            stop(SpillShellState::Inconclusive);return;
        }
        for(const auto& d:declarations){
            if(!d.authorized||d.material!=material)continue;
            if(!d.id||!d.available||d.revision!=epoch.revision||d.generation!=epoch.generation){
                stop(SpillShellState::Unknown);return;
            }
            try{(void)global_lo(d.cell);}catch(const std::invalid_argument&){stop(SpillShellState::Unknown);return;}
            sinks_.push_back(d);
        }
    }
    // Only the exact successfully revalidated lower level permits an
    // exclusion query. A potential root is not positive source membership.
    // Above H or outside the supported coordinates no owner is inferred.
    enum class Membership { Unknown, Potential, ExcludedBelowLevel };
    Membership membership(const TickPoint& point,const SpillTraceEpoch& now)const{
        if(now!=epoch_||!now.available||result_.state!=SpillShellState::Excluded||point[1]>=ceiling_)
            return Membership::Unknown;
        Root root{};
        for(int i=0;i<3;++i){
            const auto r=floor_root(point[i]);
            if(r<INT32_MIN||r>INT32_MAX)return Membership::Unknown;
            root[i]=static_cast<int32_t>(r);
        }
        return potential_.count(root)?Membership::Potential:Membership::ExcludedBelowLevel;
    }
    template<class Provider,class Current>
    SpillShellResult advance(Provider&& provider,Current&& current,std::size_t budget){
        if(result_.state==SpillShellState::Stale||current()!=epoch_)return stop(SpillShellState::Stale);
        if(result_.state!=SpillShellState::Pending||!budget||budget>4096)return result_;
        auto get=[&](const DependencyRoot& root){
            if(current()!=epoch_)return FieldCell{};
            auto f=provider(root);return current()==epoch_?f:FieldCell{};
        };
        if(verifying_){
            const auto s=deps_.revalidate(get,epoch_.revision,budget);
            if(current()!=epoch_)return stop(SpillShellState::Stale);
            if(s==DependencyState::Ready&&deps_.usable())return result_={SpillShellState::Excluded,ceiling_,false};
            if(s!=DependencyState::Pending)return stop(SpillShellState::Unknown);
            return result_;
        }
        auto record=deps_.recording(get);
        if(!seeded_){
            Root root{};Box box;
            for(int i=0;i<3;++i){
                root[i]=static_cast<int32_t>(floor_root(seed_[i]));
                box.lo[i]=static_cast<int>(seed_[i]-std::int64_t(root[i])*16);
                box.hi[i]=box.lo[i]+1;
            }
            const auto g=classify(record(root),box,epoch_.revision).state;
            if(current()!=epoch_)return stop(SpillShellState::Stale);
            if(g!=Geometry::Free)return stop(g==Geometry::Unknown?SpillShellState::Unknown:SpillShellState::Inconclusive);
            if(!enqueue(root))return stop(SpillShellState::Inconclusive);
            seeded_=true;return result_;
        }
        while(budget--&&!pending_.empty()){
            const auto root=pending_.front();pending_.pop_front();
            Box box;box.hi[1]=static_cast<int>(std::min<std::int64_t>(16,ceiling_-std::int64_t(root[1])*16));
            const auto state=classify(record(root),box,epoch_.revision).state;
            if(current()!=epoch_)return stop(SpillShellState::Stale);
            if(state==Geometry::Unknown)return stop(SpillShellState::Unknown);
            if(state==Geometry::Solid)continue;
            potential_.insert(root);
            if(root[0]==envelope_.lo[0]||root[0]==envelope_.hi[0]||
               root[1]==envelope_.lo[1]||root[2]==envelope_.lo[2]||root[2]==envelope_.hi[2]||
               any_declaration(root))return stop(SpillShellState::Inconclusive);
            for(int z=-1;z<=1;++z)for(int x=-1;x<=1;++x)for(int y=-1;y<=1;++y){
                if(!x&&!y&&!z)continue;
                const Root next{root[0]+x,root[1]+y,root[2]+z};
                if(!below(next))continue;
                if(!envelope_.contains(next)||!enqueue(next))return stop(SpillShellState::Inconclusive);
            }
        }
        if(pending_.empty()){
            if(!deps_.seal())return stop(SpillShellState::Unknown);
            verifying_=true;
        }
        return result_;
    }
};
}
