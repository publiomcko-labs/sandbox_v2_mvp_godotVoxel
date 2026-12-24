#pragma once
#include "preview_capacity.hpp"
#include "ledger.hpp"
#include <deque>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace sandbox::clean_hydraulics {
// One isolated two-storage scenario. Existing Ledger is the sole owner of
// each mL. The overflow supply is a separate Pending account, never fictitious
// contained volume above the observed crest. A caller-specified imposed head
// drives that supply only when the source component reaches its crest.
class PreviewLink {
public:
    static constexpr std::uint64_t max_ticks=20000;
    static constexpr std::int64_t max_input_ml=1000000000000LL;
    static constexpr std::int64_t rate_denominator=10000; // uL/s -> mL/100ms
    struct Config {
        std::uint64_t material=0;
        bool source_only=false;
        PreviewCapacity source,destination;
        std::int64_t mouth_tiles=1,section_tiles=0,route_steps=0,head_mm=0;
        double length_m=0.0,gravity=9.81,coefficient=0.6;
    };
    struct Packet { std::uint64_t departure,due; std::int64_t ml; };
    struct State {
        std::int64_t source=0,pending=0,transit=0,destination=0,committed=0,incoming=0,outgoing=0,total=0;
        std::int64_t emitted=0,arrived=0,q_weir_ul_s=0,q_channel_ul_s=0,q_effective_ul_s=0,remainder=0;
        std::uint64_t tick=0,travel_ticks=0;
        double source_height=0,destination_height=0,committed_height=0,net_head=0;
        bool frozen=false,conserved=false;
    };
private:
    Config c_;
    Ledger ledger_;
    LedgerAccount source_,pending_,transit_,destination_;
    std::deque<Packet> packets_;
    std::uint64_t tick_=0,travel_ticks_=0;
    std::int64_t remainder_=0,emitted_=0,arrived_=0,weir_=0,channel_=0,effective_=0;
    double net_head_=0;
    bool frozen_=false;
    std::int64_t test_rate_ml_tick_=0; // explicit lab rate, not inferred aperture/head
    static bool accepted(LedgerResult r){return r==LedgerResult::Accepted;}
    static std::int64_t rate(double cubic_m_per_s){
        const auto scaled=cubic_m_per_s*1e9;
        if(!std::isfinite(scaled)||scaled<0.0||scaled>1e12)throw std::invalid_argument("rate range");
        return static_cast<std::int64_t>(std::floor(scaled));
    }
public:
    explicit PreviewLink(Config c):c_(std::move(c)),
        source_{c_.material,1,LedgerOwner::Stock},pending_{c_.material,1,LedgerOwner::Pending},
        transit_{c_.material,1,LedgerOwner::Transit},destination_{c_.material,2,LedgerOwner::Stock}{
        if(!c_.material||!c_.source.valid())throw std::invalid_argument("preview source");
        // Same Ledger, explicit absence of a receiver. This is an observed
        // capacity scenario, not certified containment or an implied link.
        if(c_.source_only){
            if(!c_.destination.ml.empty()||!c_.destination.cells.empty()||
               c_.mouth_tiles!=0||c_.section_tiles!=0||c_.route_steps!=0||
               c_.head_mm!=0||c_.length_m!=0.0)
                throw std::invalid_argument("source-only has a route");
            return;
        }
        if(!c_.destination.valid()||
           c_.source.ml[c_.source.ml.size()-2]>=c_.source.maximum()||
           c_.mouth_tiles!=1||c_.section_tiles<=0||c_.section_tiles>1089||
           c_.route_steps<=0||c_.route_steps>20000||!std::isfinite(c_.length_m)||
           c_.length_m<=0||c_.length_m>1000||c_.head_mm<=0||c_.head_mm>1000||
           !std::isfinite(c_.gravity)||c_.gravity<=0||c_.gravity>100||
           !std::isfinite(c_.coefficient)||c_.coefficient<=0||c_.coefficient>1)
            throw std::invalid_argument("preview link config");
        // R5 fixed 120-Hz integration; do not equate rendered frames to time.
        travel_ticks_=static_cast<std::uint64_t>((c_.route_steps+11)/12);
        const double area=double(std::min(c_.mouth_tiles,c_.section_tiles))/256.0;
        channel_=rate(area*c_.length_m/(double(c_.route_steps)/120.0));
    }
    // Transition the SAME isolated ledger, without re-injecting prior stock.
    // Only the lab may nominate a disjoint receiver after observed overflow
    // Scout motion. The transfer rate is a declared test boundary, not Q
    // computed from an unmeasured hydraulic section.
    bool attach_test_receiver(PreviewCapacity receiver,std::int64_t steps,double length,std::int64_t rate_ml_tick){
        const auto s=state();
        if(frozen_||!c_.source_only||!s.conserved||s.source!=c_.source.maximum()||
           s.pending||s.transit||s.destination||!receiver.valid()||steps<=0||steps>100000||
           !std::isfinite(length)||length<=0||length>10000||rate_ml_tick<=0||rate_ml_tick>10000000)return false;
        c_.destination=std::move(receiver);c_.source_only=false;c_.route_steps=steps;c_.length_m=length;
        travel_ticks_=static_cast<std::uint64_t>((steps+11)/12);
        test_rate_ml_tick_=rate_ml_tick;channel_=rate_ml_tick*rate_denominator;
        return true;
    }
    bool controlled_test_link()const{return test_rate_ml_tick_>0;}
    const Config& config()const{return c_;}
    const std::deque<Packet>& packets()const{return packets_;}
    void freeze(){frozen_=true;}
    LedgerResult input(std::uint64_t id,std::int64_t volume){
        if(frozen_||!id||volume<=0)return LedgerResult::Invalid;
        if(const auto prior=ledger_.input_receipt(id,pending_,volume))return *prior;
        if(volume>max_input_ml-ledger_.audit(c_.material).incoming)return LedgerResult::ResourceLimit;
        return ledger_.input_once(id,pending_,volume);
    }
    State state()const{
        State s;
        s.source=ledger_.balance(source_);s.pending=ledger_.balance(pending_);
        s.transit=ledger_.balance(transit_);s.destination=ledger_.balance(destination_);
        s.committed=s.destination+s.transit;
        const auto a=ledger_.audit(c_.material);
        s.incoming=a.incoming;s.outgoing=a.outgoing;s.total=a.total;
        s.tick=tick_;s.travel_ticks=travel_ticks_;s.frozen=frozen_;
        s.emitted=emitted_;s.arrived=arrived_;s.q_weir_ul_s=weir_;s.q_channel_ul_s=channel_;
        s.q_effective_ul_s=effective_;s.net_head=net_head_;s.remainder=remainder_;
        s.source_height=c_.source.height(s.source);s.destination_height=c_.destination.height(s.destination);
        s.committed_height=c_.destination.height(s.committed);
        s.conserved=s.source+s.pending+s.transit+s.destination==s.total&&s.total==s.incoming-s.outgoing
            &&s.source<=c_.source.maximum()&&s.committed<=c_.destination.maximum()&&s.emitted-s.arrived==s.transit;
        return s;
    }
    bool advance(){
        if(frozen_||tick_>=max_ticks)return false;
        const auto s=state();if(!s.conserved)return false;
        const auto next=tick_+1;
        if(c_.source_only){
            const auto fill=std::min(s.pending,c_.source.maximum()-s.source);
            if(fill&&!accepted(ledger_.transfer(next,{{pending_,source_,fill}})))return false;
            tick_=next;
            return state().conserved;
        }
        std::int64_t due_ml=0;std::size_t due_count=0;
        for(const auto& packet:packets_){
            if(packet.due>next)break;
            due_ml+=packet.ml;++due_count;
        }
        const auto fill=std::min(s.pending,c_.source.maximum()-s.source);
        const auto overflow=s.pending-fill;
        const auto free=c_.destination.maximum()-s.committed;
        const double crest=double(c_.source.ceiling_ticks)/16.0;
        const double imposed=double(c_.head_mm)/1000.0;
        // Receptor committed level includes water already in flight.
        const double net=std::max(0.0,crest+imposed-std::max(crest,s.committed_height));
        std::int64_t qw=0,qe=0,dispatch=0,new_remainder=0;
        if(test_rate_ml_tick_>0&&overflow>0&&free>0&&s.source+fill==c_.source.maximum()){
            qe=channel_;dispatch=std::min({test_rate_ml_tick_,overflow,free});
        }else if(!test_rate_ml_tick_&&overflow>0&&free>0&&s.source+fill==c_.source.maximum()&&net>0){
            const double width=1.0/16.0;
            qw=rate(c_.coefficient*width*std::sqrt(2*c_.gravity)*net*std::sqrt(net));
            qe=std::min(qw,channel_);
            if(qe>0){
                const auto numerator=qe+remainder_;
                const auto quota=numerator/rate_denominator;
                dispatch=std::min({quota,overflow,free});
                // No accumulation of blocked discharge credit. A remainder
                // describes sub-mL rate integration, not a mass owner.
                new_remainder=dispatch==quota&&dispatch<overflow&&dispatch<free?numerator%rate_denominator:0;
            }
        }
        std::vector<Ledger::Transfer> batch;
        if(fill)batch.push_back({pending_,source_,fill});
        if(due_ml)batch.push_back({transit_,destination_,due_ml});
        if(dispatch)batch.push_back({pending_,transit_,dispatch});
        // Allocate queue storage before committing the ledger; each dispatch
        // commits receiver capacity immediately and atomically moves mass.
        if(dispatch){
            if(packets_.size()>=max_ticks)return false;
            packets_.push_back({next,next+travel_ticks_,dispatch});
        }
        try{
            if(!batch.empty()&&!accepted(ledger_.transfer(next,batch))){
                if(dispatch)packets_.pop_back();
                return false;
            }
        }catch(...){
            if(dispatch)packets_.pop_back();
            throw;
        }
        while(due_count>0){packets_.pop_front();--due_count;}
        tick_=next;remainder_=new_remainder;emitted_+=dispatch;arrived_+=due_ml;
        weir_=qw;effective_=qe;net_head_=overflow>0?net:0.0;
        return state().conserved;
    }
};
}
