#pragma once
#include "preview_capacity.hpp"
#include "ledger.hpp"
#include <array>
#include <algorithm>
#include <deque>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace sandbox::clean_hydraulics {
// Provisional directed, acyclic network. Admission and coalescence happen
// only at a quiescent ledger. Stock is credited only from delivered packets;
// reservations name the final storage account so converging paths cannot
// overcommit it or strand water at a full dead-end.
class PreviewCascade {
public:
    static constexpr std::size_t max_basins=64,max_links=96;
    static_assert(2*max_links+max_basins<=Ledger::batch_limit);
    static constexpr std::uint64_t max_ticks=std::uint64_t(INT64_MAX)-100000;
    static constexpr std::size_t max_inflight_packets=65536;
    struct Packet { std::uint64_t departure,due; std::int64_t ml; std::size_t target; };
    struct Edge {
        std::uint64_t delay,owner;
        std::int64_t quota;
        double length;
        std::size_t from,to;
        std::int64_t emitted=0,arrived=0;
        std::deque<Packet> packets;
        Edge(std::uint64_t ticks,std::int64_t rate,double distance,std::size_t a,std::size_t b,std::uint64_t id):
            delay(ticks),owner(id),quota(rate),length(distance),from(a),to(b){}
    };
    struct BasinState {
        std::int64_t stock,pending,capacity;
        double height;
        std::uint64_t group;
    };
    struct RetiredLink {
        std::uint64_t id,from_group,to_group,delay;
        std::int64_t quota,emitted,arrived;
        double length;
    };
    struct MergeNode {
        std::uint64_t group,left,right;
        std::int64_t stock,ceiling_ticks;
        std::vector<RetiredLink> retired_links;
    };
    struct State {
        std::uint64_t tick=0;
        std::int64_t input=0,total=0,capacity=0,pending=0,transit=0,remaining=0;
        bool conserved=false,frozen=false,full=false;
        std::vector<BasinState> basins;
    };
private:
    using Row=std::array<std::int64_t,max_basins>;
    using Plan=std::array<Row,max_basins>;
    using Reach=std::array<std::array<bool,max_basins>,max_basins>;
    std::uint64_t material_,tick_=0,merges_=0,next_group_=2,next_basin_=2,next_edge_=1;
    bool frozen_=false,physical_direct_=false;
    static constexpr std::int64_t physical_port_limit=10000000;
    std::uint64_t physical_command_=0;
    std::int64_t quota(const Edge& edge)const{return physical_direct_?physical_port_limit:edge.quota;}
    std::vector<std::uint64_t> groups_,owners_;
    std::vector<MergeNode> history_;
    Ledger ledger_{Ledger::ReceiptPolicy::MonotonePreview};
    std::vector<PreviewCapacity> basins_;
    std::vector<Edge> edges_;
    Plan planned_{}; // at each pending account: final storage target -> mL
    Row reserved_{}; // pending + in-flight mL for each target, never stock
    Reach reach_{};
    LedgerAccount account(std::size_t index,LedgerOwner kind)const{return {material_,owners_[index],kind};}
    LedgerAccount transit(const Edge& edge)const{return {material_,edge.owner,LedgerOwner::Transit};}
    void rebuild_reach(){
        reach_={};
        for(std::size_t i=0;i<basins_.size();++i)reach_[i][i]=true;
        for(const auto& edge:edges_)reach_[edge.from][edge.to]=true;
        for(std::size_t k=0;k<basins_.size();++k)
            for(std::size_t i=0;i<basins_.size();++i)if(reach_[i][k])
                for(std::size_t j=0;j<basins_.size();++j)reach_[i][j]=reach_[i][j]||reach_[k][j];
    }
    static bool route_valid(std::int64_t steps,double length,std::int64_t rate){
        return steps>0&&steps<=100000&&std::isfinite(length)&&length>0&&length<=10000&&rate>0&&rate<=10000000;
    }
    static bool idle(const State& s){return s.conserved&&s.pending==0&&s.transit==0;}
public:
    PreviewCascade(std::uint64_t material,PreviewCapacity source):material_(material){
        if(!material||!source.valid())throw std::invalid_argument("cascade source");
        basins_.reserve(max_basins);edges_.reserve(max_links);owners_.reserve(max_basins);
        groups_.reserve(max_basins);history_.reserve(4096);
        basins_.push_back(std::move(source));groups_.push_back(1);owners_.push_back(1);rebuild_reach();
    }
    void freeze(){frozen_=true;}
    std::uint64_t material()const{return material_;}
    const std::vector<Edge>& edges()const{return edges_;}
    std::size_t basin_count()const{return basins_.size();}
    std::uint64_t source_identity()const{return 1;}
    std::uint64_t source_group()const{return groups_.front();}
    const std::vector<MergeNode>& merge_history()const{return history_;}
    bool serial()const{
        if(edges_.size()+1!=basins_.size())return false;
        for(std::size_t i=0;i<edges_.size();++i)if(edges_[i].from!=i||edges_[i].to!=i+1)return false;
        return true;
    }
    State state()const{
        State s;s.tick=tick_;s.frozen=frozen_;
        const auto audit=ledger_.audit(material_);s.input=audit.incoming;s.total=audit.total;
        std::int64_t stock=0,reservations=0;
        bool valid=true;
        s.basins.reserve(basins_.size());
        for(std::size_t i=0;i<basins_.size();++i){
            const auto volume=ledger_.balance(account(i,LedgerOwner::Stock));
            const auto pending=ledger_.balance(account(i,LedgerOwner::Pending));
            const auto cap=basins_[i].maximum();
            s.basins.push_back({volume,pending,cap,basins_[i].height(volume),groups_[i]});
            stock+=volume;s.pending+=pending;s.capacity+=cap;reservations+=reserved_[i];
            std::int64_t planned=0;
            for(std::size_t j=0;j<basins_.size();++j){
                planned+=planned_[i][j];
                valid=valid&&planned_[i][j]>=0&&(!planned_[i][j]||reach_[i][j]);
            }
            valid=valid&&volume>=0&&volume<=cap&&pending==planned&&reserved_[i]>=0&&reserved_[i]<=cap-volume&&reach_[0][i];
        }
        for(const auto& edge:edges_){
            const auto amount=ledger_.balance(transit(edge));
            valid=valid&&amount>=0&&edge.emitted-edge.arrived==amount;
            s.transit+=amount;
        }
        s.remaining=s.capacity-s.total;
        s.conserved=valid&&s.remaining>=0&&stock+s.pending+s.transit==s.total&&reservations==s.pending+s.transit&&s.total==s.input&&audit.outgoing==0;
        s.full=s.conserved&&stock==s.capacity&&s.pending==0&&s.transit==0;
        return s;
    }
    // Legacy serial caller retains the previous all-full requirement.
    bool append(PreviewCapacity child,std::int64_t steps,double length,std::int64_t rate){
        if(!state().full)return false;
        return append_from(basins_.size()-1,std::move(child),steps,length,rate);
    }
    // Multiple dry siblings may be admitted before pumping; source basin
    // must already be saturated, and no in-flight stock may be re-routed.
    bool append_from(std::size_t parent,PreviewCapacity child,std::int64_t steps,double length,std::int64_t rate){
        const auto s=state();
        if(frozen_||physical_direct_||!idle(s)||parent>=basins_.size()||s.basins[parent].stock!=s.basins[parent].capacity||
           basins_.size()>=max_basins||edges_.size()>=max_links||!child.valid()||
           child.ceiling_ticks>basins_[parent].ceiling_ticks||!route_valid(steps,length,rate))return false;
        edges_.emplace_back(std::uint64_t((steps+11)/12),rate,length,parent,basins_.size(),next_edge_);
        try{basins_.push_back(std::move(child));}
        catch(...){edges_.pop_back();throw;}
        groups_.push_back(next_group_++);owners_.push_back(next_basin_++);++next_edge_;rebuild_reach();
        return true;
    }
    // An existing lower receiver may have several inflows. Equal heads
    // require connected-union arbitration, never a recirculating link.
    bool connect(std::size_t from,std::size_t to,std::int64_t steps,double length,std::int64_t rate){
        const auto s=state();
        if(frozen_||physical_direct_||!idle(s)||from>=basins_.size()||to>=basins_.size()||from==to||
           s.basins[from].stock!=s.basins[from].capacity||edges_.size()>=max_links||
           basins_[to].ceiling_ticks>=basins_[from].ceiling_ticks||reach_[to][from]||!route_valid(steps,length,rate))return false;
        for(const auto& edge:edges_)if(edge.from==from&&edge.to==to)return false;
        edges_.emplace_back(std::uint64_t((steps+11)/12),rate,length,from,to,next_edge_++);
        rebuild_reach();return true;
    }
    // A connected equal-head parent/child pair may merge even when other
    // branches feed it. Reject other outbound links: their lower outlets
    // would require a hydraulic topology re-survey before raising the cap.
    bool merge_pair(std::size_t parent,std::size_t child,PreviewCapacity joined){
        const auto before=state();
        const auto n=basins_.size();
        if(frozen_||physical_direct_||!before.full||parent>=n||child>=n||parent==child||child==0||!joined.valid()||merges_>=4096||
           basins_[parent].ceiling_ticks!=basins_[child].ceiling_ticks||
           joined.ceiling_ticks<=basins_[child].ceiling_ticks)return false;
        std::vector<RetiredLink> internal;
        for(std::size_t i=0;i<edges_.size();++i){
            const auto& edge=edges_[i];
            if(edge.from==parent&&edge.to==child){
                if(!edge.packets.empty()||edge.emitted!=edge.arrived)return false;
                internal.push_back({edge.owner,groups_[parent],groups_[child],edge.delay,edge.quota,edge.emitted,edge.arrived,edge.length});
                continue;
            }
            if(edge.from==parent||edge.from==child)return false;
            if((edge.to==parent||edge.to==child)&&joined.ceiling_ticks>basins_[edge.from].ceiling_ticks)return false;
        }
        if(internal.empty())return false;
        const auto old_tick=basins_[child].ceiling_ticks;
        const auto stock=before.basins[parent].stock+before.basins[child].stock;
        if(joined.floor_ticks>old_tick||joined.ml[std::size_t(old_tick-joined.floor_ticks)]!=stock||joined.maximum()<=stock)return false;
        // Prepare all allocations before the mass transaction. Stable
        // stock/transit account IDs survive array compaction.
        auto new_basins=basins_;auto new_owners=owners_;auto new_groups=groups_;auto new_edges=edges_;
        new_basins.reserve(max_basins);new_owners.reserve(max_basins);new_groups.reserve(max_basins);new_edges.reserve(max_links);
        new_basins[parent]=std::move(joined);new_groups[parent]=next_group_;
        new_basins.erase(new_basins.begin()+std::ptrdiff_t(child));new_groups.erase(new_groups.begin()+std::ptrdiff_t(child));
        new_owners.erase(new_owners.begin()+std::ptrdiff_t(child));
        new_edges.erase(std::remove_if(new_edges.begin(),new_edges.end(),[&](const Edge& edge){return edge.from==parent&&edge.to==child;}),new_edges.end());
        for(auto& edge:new_edges){
            if(edge.to==child)edge.to=parent;
            if(edge.from>child)--edge.from;
            if(edge.to>child)--edge.to;
        }
        const auto ceiling=new_basins[parent-(parent>child?1u:0u)].ceiling_ticks;
        const std::vector<Ledger::Transfer> move{{account(child,LedgerOwner::Stock),account(parent,LedgerOwner::Stock),before.basins[child].stock}};
        if(ledger_.transfer(merges_+1,move,true)!=LedgerResult::Accepted)return false;
        history_.push_back({next_group_,groups_[parent],groups_[child],stock,ceiling,std::move(internal)});
        ++next_group_;++merges_;
        basins_.swap(new_basins);groups_.swap(new_groups);owners_.swap(new_owners);edges_.swap(new_edges);
        planned_={};reserved_={};rebuild_reach();
        return true;
    }
    bool merge_tail(PreviewCapacity joined){
        if(!serial()||basins_.size()<2)return false;
        return merge_pair(basins_.size()-2,basins_.size()-1,std::move(joined));
    }
    LedgerResult input(std::uint64_t id,std::int64_t ml){
        if(frozen_||physical_direct_||!id||ml<=0)return LedgerResult::Invalid;
        const auto source=account(0,LedgerOwner::Pending);
        if(const auto prior=ledger_.input_receipt(id,source,ml))return *prior;
        const auto s=state();
        if(!s.conserved||ml>s.remaining)return LedgerResult::ResourceLimit;
        Row allocation{},free{};
        for(std::size_t i=0;i<basins_.size();++i)free[i]=s.basins[i].capacity-s.basins[i].stock-reserved_[i];
        auto left=ml;
        // Fill the earliest uncommitted storage frontier first; divide
        // integer mL fairly among branches. All reservations are at final
        // target accounts, not copied along every possible route.
        while(left>0){
            std::array<std::size_t,max_basins> frontier{};std::size_t count=0;
            for(std::size_t i=0;i<basins_.size();++i)if(free[i]>0){
                bool blocked=false;
                for(const auto& edge:edges_)if(edge.to==i&&free[edge.from]>0){blocked=true;break;}
                if(!blocked)frontier[count++]=i;
            }
            if(!count)return LedgerResult::Invalid;
            const auto share=std::max<std::int64_t>(1,left/std::int64_t(count));
            for(std::size_t j=0;j<count&&left>0;++j){
                const auto target=frontier[(j+std::size_t(id%count))%count];
                const auto v=std::min({share,left,free[target]});
                allocation[target]+=v;free[target]-=v;left-=v;
            }
        }
        const auto accepted=ledger_.input_once(id,source,ml);
        if(accepted==LedgerResult::Accepted)for(std::size_t i=0;i<basins_.size();++i){
            planned_[0][i]+=allocation[i];reserved_[i]+=allocation[i];
        }
        return accepted;
    }
    // Direct, strictly lower, distinct receivers only. No legacy fair-share,
    // secondary outlets, surcharge on receivers or topology changes.
    bool physical_direct()const{return physical_direct_;}
    bool enable_physical_direct(){
        const auto s=state();
        if(frozen_||physical_direct_||!idle(s)||edges_.empty()||edges_.size()>16||
           edges_.size()+1!=basins_.size()||s.basins[0].stock!=s.basins[0].capacity||
           s.input!=s.basins[0].stock)return false;
        std::array<bool,max_basins> seen{};
        for(const auto& e:edges_){
            if(e.from!=0||e.to==0||seen[e.to]||e.emitted||e.arrived||
               s.basins[e.to].stock||basins_[e.to].ceiling_ticks>=basins_[0].ceiling_ticks)return false;
            seen[e.to]=true;
        }
        physical_direct_=true;return true;
    }
    LedgerResult input_physical(std::uint64_t id,const std::vector<std::int64_t>& amounts){
        if(frozen_||!physical_direct_||!id||amounts.size()!=edges_.size())return LedgerResult::Invalid;
        if(id<=physical_command_)return LedgerResult::CommandConflict;
        const auto s=state();
        if(!s.conserved||s.pending)return LedgerResult::Invalid;
        std::int64_t sum=0;
        for(std::size_t i=0;i<edges_.size();++i){
            const auto target=edges_[i].to;
            if(amounts[i]<0||amounts[i]>physical_port_limit)return LedgerResult::Invalid;
            if(amounts[i]>s.basins[target].capacity-s.basins[target].stock-reserved_[target])return LedgerResult::ResourceLimit;
            sum+=amounts[i];
        }
        if(!sum)return LedgerResult::Invalid;
        const auto source=account(0,LedgerOwner::Pending);
        if(ledger_.input_receipt(id,source,sum))return LedgerResult::CommandConflict;
        const auto result=ledger_.input_once(id,source,sum);
        if(result==LedgerResult::Accepted){
            for(std::size_t i=0;i<edges_.size();++i){
                const auto target=edges_[i].to;
                planned_[0][target]+=amounts[i];reserved_[target]+=amounts[i];
            }
            physical_command_=id;
        }
        return result;
    }
    bool advance(){
        if(frozen_||tick_>=max_ticks)return false;
        const auto before=state();if(!before.conserved)return false;
        const auto next=tick_+1;
        struct Move {std::int64_t due=0,dispatch=0;std::size_t count=0,staged=0;Row target{};};
        std::vector<Move> moves(edges_.size());
        std::vector<Ledger::Transfer> batch;batch.reserve(2*edges_.size()+basins_.size());
        auto plan=planned_;auto reserved=reserved_;
        for(std::size_t i=0;i<edges_.size();++i){
            const auto& edge=edges_[i];
            auto& move=moves[i];
            for(const auto& packet:edge.packets){
                if(packet.due>next)break;
                move.due+=packet.ml;++move.count;plan[edge.to][packet.target]+=packet.ml;
            }
            if(move.due)batch.push_back({transit(edge),account(edge.to,LedgerOwner::Pending),move.due});
        }
        for(std::size_t i=0;i<basins_.size();++i){
            const auto pending=account(i,LedgerOwner::Pending);
            const auto fill=plan[i][i];
            if(fill>before.basins[i].capacity-before.basins[i].stock||fill>reserved[i])return false;
            if(fill){batch.push_back({pending,account(i,LedgerOwner::Stock),fill});plan[i][i]=0;reserved[i]-=fill;}
            // Do not bypass a partially filled intermediate reservoir.
            if(before.basins[i].stock+fill!=before.basins[i].capacity)continue;
            for(std::size_t target=0;target<basins_.size();++target){
                auto& left=plan[i][target];
                while(left>0){
                    std::array<std::size_t,max_links> candidates{};std::size_t count=0;
                    for(std::size_t e=0;e<edges_.size();++e)
                        if(edges_[e].from==i&&reach_[edges_[e].to][target]&&moves[e].dispatch<quota(edges_[e]))candidates[count++]=e;
                    if(!count)break;
                    const auto share=std::max<std::int64_t>(1,left/std::int64_t(count));
                    for(std::size_t j=0;j<count&&left>0;++j){
                        const auto e=candidates[(j+std::size_t(next%count))%count];
                        auto& move=moves[e];
                        const auto v=std::min({share,left,quota(edges_[e])-move.dispatch});
                        move_dispatch(move.dispatch,move.target[target],left,v);
                    }
                }
            }
        }
        for(std::size_t e=0;e<edges_.size();++e)if(moves[e].dispatch)
            batch.push_back({account(edges_[e].from,LedgerOwner::Pending),transit(edges_[e]),moves[e].dispatch});
        // Stage packets, then commit one ordered ledger batch. Roll back
        // all staged pushes on refusal; target plans remain untouched.
        const auto rollback=[&](){for(std::size_t i=0;i<moves.size();++i)while(moves[i].staged){edges_[i].packets.pop_back();--moves[i].staged;}};
        try{
            for(std::size_t i=0;i<moves.size();++i){
                auto& move=moves[i];auto& edge=edges_[i];
                for(std::size_t t=0;t<basins_.size();++t)if(move.target[t]){
                    if(edge.packets.size()>=max_inflight_packets){rollback();return false;}
                    edge.packets.push_back({next,next+edge.delay,move.target[t],t});++move.staged;
                }
            }
            if(!batch.empty()&&ledger_.transfer(next,batch)!=LedgerResult::Accepted){rollback();return false;}
        }catch(...){rollback();throw;}
        for(std::size_t i=0;i<moves.size();++i){
            auto& move=moves[i];auto& edge=edges_[i];
            while(move.count>0){edge.packets.pop_front();--move.count;}
            edge.emitted+=move.dispatch;edge.arrived+=move.due;
        }
        planned_=plan;reserved_=reserved;tick_=next;
        return state().conserved;
    }
private:
    static void move_dispatch(std::int64_t& dispatch,std::int64_t& target,std::int64_t& left,std::int64_t amount){
        dispatch+=amount;target+=amount;left-=amount;
    }
};
}
