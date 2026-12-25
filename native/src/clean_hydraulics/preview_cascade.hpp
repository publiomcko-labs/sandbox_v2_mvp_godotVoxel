#pragma once
#include "preview_capacity.hpp"
#include "ledger.hpp"
#include <deque>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace sandbox::clean_hydraulics {
// Provisional serial cascade. Append only after all observed basins fill and
// transit drains. Stock is never re-injected or transferred out of a full
// basin; new source water travels through each edge as accounted overflow.
class PreviewCascade {
public:
    static constexpr std::size_t max_basins=64;
    // Preview commands are monotonic; cached receipts are bounded in Ledger.
    // Keep packet deadlines representable as signed Godot integers.
    static constexpr std::uint64_t max_ticks=std::uint64_t(INT64_MAX)-100000;
    static constexpr std::size_t max_inflight_packets=65536;
    struct Packet { std::uint64_t departure,due; std::int64_t ml; };
    struct Edge {
        std::uint64_t delay;
        std::int64_t quota;
        double length;
        std::int64_t emitted=0,arrived=0;
        std::deque<Packet> packets;
        Edge(std::uint64_t ticks,std::int64_t rate,double distance):delay(ticks),quota(rate),length(distance){}
    };
    struct BasinState {
        std::int64_t stock,pending,capacity;
        double height;
        std::uint64_t group;
    };
    // Stable topology IDs are separate from recyclable serial ledger slots.
    // Group 1 is the original source leaf; a merge creates a new parent.
    struct MergeNode {
        std::uint64_t group,left,right;
        std::int64_t stock,ceiling_ticks;
    };
    struct State {
        std::uint64_t tick=0;
        std::int64_t input=0,total=0,capacity=0,pending=0,transit=0,remaining=0;
        bool conserved=false,frozen=false,full=false;
        std::vector<BasinState> basins;
    };
private:
    std::uint64_t material_,tick_=0,merges_=0;
    bool frozen_=false;
    std::uint64_t next_group_=2;
    std::vector<std::uint64_t> groups_;
    std::vector<MergeNode> history_;
    Ledger ledger_{Ledger::ReceiptPolicy::MonotonePreview};
    std::vector<PreviewCapacity> basins_;
    std::vector<Edge> edges_;
    LedgerAccount account(std::size_t index,LedgerOwner kind)const{return {material_,std::uint64_t(index)+1,kind};}
public:
    PreviewCascade(std::uint64_t material,PreviewCapacity source):material_(material){
        if(!material||!source.valid())throw std::invalid_argument("cascade source");
        basins_.reserve(max_basins);edges_.reserve(max_basins-1);
        groups_.reserve(max_basins);history_.reserve(4096);
        basins_.push_back(std::move(source));groups_.push_back(1);
    }
    void freeze(){frozen_=true;}
    std::uint64_t material()const{return material_;}
    const std::vector<Edge>& edges()const{return edges_;}
    std::uint64_t source_identity()const{return 1;}
    std::uint64_t source_group()const{return groups_.front();}
    const std::vector<MergeNode>& merge_history()const{return history_;}
    State state()const{
        State s;s.tick=tick_;s.frozen=frozen_;
        const auto audit=ledger_.audit(material_);s.input=audit.incoming;s.total=audit.total;
        std::int64_t stock=0;
        bool valid=true;
        s.basins.reserve(basins_.size());
        for(std::size_t i=0;i<basins_.size();++i){
            const auto volume=ledger_.balance(account(i,LedgerOwner::Stock));
            const auto pending=ledger_.balance(account(i,LedgerOwner::Pending));
            const auto cap=basins_[i].maximum();
            s.basins.push_back({volume,pending,cap,basins_[i].height(volume),groups_[i]});
            stock+=volume;s.pending+=pending;s.capacity+=cap;
            valid=valid&&volume>=0&&volume<=cap&&pending>=0;
            // All upstream basins have already reached their observed crest.
            if(i+1<basins_.size())valid=valid&&volume==cap;
        }
        for(std::size_t i=0;i<edges_.size();++i){
            const auto transit=ledger_.balance(account(i,LedgerOwner::Transit));
            const auto& edge=edges_[i];
            // Queue volume can be audited by the monotone emitted/arrived ledger.
            valid=valid&&transit>=0&&edge.emitted-edge.arrived==transit;
            s.transit+=transit;
        }
        s.remaining=s.capacity-s.total;
        s.conserved=valid&&s.remaining>=0&&stock+s.pending+s.transit==s.total&&s.total==s.input&&audit.outgoing==0;
        s.full=s.conserved&&stock==s.capacity&&s.pending==0&&s.transit==0;
        return s;
    }
    bool append(PreviewCapacity child,std::int64_t route_steps,double length,std::int64_t rate_ml_tick){
        const auto s=state();
        if(frozen_||!s.full||basins_.size()>=max_basins||!child.valid()||
           child.ceiling_ticks>basins_.back().ceiling_ticks||
           route_steps<=0||route_steps>100000||!std::isfinite(length)||length<=0||length>10000||
           rate_ml_tick<=0||rate_ml_tick>10000000)return false;
        // Capacity is appended dry. All existing accounts and IDs persist.
        edges_.emplace_back(std::uint64_t((route_steps+11)/12),rate_ml_tick,length);
        try{basins_.push_back(std::move(child));}
        catch(...){edges_.pop_back();throw;}
        groups_.push_back(next_group_++);
        return true;
    }
    // Only the adjacent saturated tail pair can coalesce. Binding owns
    // geometry/epoch checks; topology transfer never changes input history.
    bool merge_tail(PreviewCapacity joined){
        const auto before=state();
        const auto n=basins_.size();
        if(frozen_||n<2||!before.full||!joined.valid()||merges_>=4096||
           basins_[n-2].ceiling_ticks!=basins_[n-1].ceiling_ticks||
           joined.ceiling_ticks<=basins_[n-1].ceiling_ticks||
           (n>2&&joined.ceiling_ticks>basins_[n-3].ceiling_ticks))return false;
        const auto old_tick=basins_[n-1].ceiling_ticks;
        const auto stock=before.basins[n-2].stock+before.basins[n-1].stock;
        if(joined.floor_ticks>old_tick||joined.ml[std::size_t(old_tick-joined.floor_ticks)]!=stock||
           joined.maximum()<=stock||!edges_.back().packets.empty())return false;
        const std::vector<Ledger::Transfer> move{{account(n-1,LedgerOwner::Stock),account(n-2,LedgerOwner::Stock),before.basins[n-1].stock}};
        if(ledger_.transfer(merges_+1,move,true)!=LedgerResult::Accepted)return false;
        // All group/history storage is pre-reserved. Record the parents
        // after the atomic transfer, without changing external source ID 1.
        history_.push_back({next_group_,groups_[n-2],groups_[n-1],stock,joined.ceiling_ticks});
        groups_[n-2]=next_group_++;groups_.pop_back();
        ++merges_;
        basins_[n-2]=std::move(joined);basins_.pop_back();edges_.pop_back();
        return true;
    }
    LedgerResult input(std::uint64_t id,std::int64_t ml){
        if(frozen_||!id||ml<=0)return LedgerResult::Invalid;
        const auto source=account(0,LedgerOwner::Pending);
        if(const auto prior=ledger_.input_receipt(id,source,ml))return *prior;
        const auto s=state();
        if(!s.conserved||ml>s.remaining)return LedgerResult::ResourceLimit;
        return ledger_.input_once(id,source,ml);
    }
    bool advance(){
        if(frozen_||tick_>=max_ticks)return false;
        const auto before=state();if(!before.conserved)return false;
        const auto next=tick_+1;
        struct Move {std::int64_t due=0,dispatch=0;std::size_t count=0;bool staged=false;};
        std::vector<Move> moves(edges_.size());
        std::vector<Ledger::Transfer> batch;batch.reserve(basins_.size()*3);
        for(std::size_t i=0;i<edges_.size();++i){
            for(const auto& packet:edges_[i].packets){
                if(packet.due>next)break;
                moves[i].due+=packet.ml;++moves[i].count;
            }
        }
        // One ordered transaction, from upstream to downstream. A packet
        // arrives into pending at its own receiver, fills it if not full,
        // then only the overflow may enter the next edge. Every link delay
        // is paid even after its receiver has filled.
        for(std::size_t i=0;i<basins_.size();++i){
            const auto pending=account(i,LedgerOwner::Pending);
            const auto due=i?moves[i-1].due:0;
            if(due)batch.push_back({account(i-1,LedgerOwner::Transit),pending,due});
            const auto available=before.basins[i].pending+due;
            const auto fill=std::min(available,before.basins[i].capacity-before.basins[i].stock);
            if(fill)batch.push_back({pending,account(i,LedgerOwner::Stock),fill});
            if(i<edges_.size()){
                auto& move=moves[i];
                move.dispatch=std::min(available-fill,edges_[i].quota);
                if(move.dispatch)batch.push_back({pending,account(i,LedgerOwner::Transit),move.dispatch});
            }
        }
        // Allocate all new packets first. Roll back only staged pushes on
        // failure, preserving the ledger and the existing packet queues.
        const auto rollback=[&](){for(std::size_t i=0;i<moves.size();++i)if(moves[i].staged)edges_[i].packets.pop_back();};
        try{
            for(std::size_t i=0;i<moves.size();++i){
                auto& move=moves[i];auto& edge=edges_[i];
                if(!move.dispatch)continue;
                if(edge.packets.size()>=max_inflight_packets){rollback();return false;}
                edge.packets.push_back({next,next+edge.delay,move.dispatch});move.staged=true;
            }
            if(!batch.empty()&&ledger_.transfer(next,batch)!=LedgerResult::Accepted){rollback();return false;}
        }catch(...){rollback();throw;}
        for(std::size_t i=0;i<moves.size();++i){
            auto& move=moves[i];auto& edge=edges_[i];
            while(move.count>0){edge.packets.pop_front();--move.count;}
            edge.emitted+=move.dispatch;edge.arrived+=move.due;
        }
        tick_=next;
        return state().conserved;
    }
};
}
