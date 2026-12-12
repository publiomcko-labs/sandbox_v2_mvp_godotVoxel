#pragma once
// G2e1: prediction grants bounded dry certification work only.
// Actual owner mass is sampled after a completed tick, not requested inflow.
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include "rpl0_core.hpp"

namespace sandbox::rpl {
// Loan one existing ordinary owner turn after seven actual ordinary
// demand turns. No extra owner work, no credit from idle ticks.
// A mobile-region turn or protected recovery is never borrowed.
struct G2eOwnerTurnCredit {
    static constexpr unsigned required=7;
    unsigned credit=0;
    void reset(){credit=0;}
    void ordinary(){if(credit<required)++credit;}
    bool can_loan(bool demand,bool mobile_turn,bool protected_work,bool arrival)const{
        return demand&&!mobile_turn&&!protected_work&&arrival&&credit==required;
    }
    void loan(){credit=0;}
};
struct G2eDemandWindow {
    static constexpr std::size_t window=4;
    static constexpr std::size_t max_turns=4;
    static constexpr double lead_seconds=1.0; // conservative first focal, not calibrated latency
    std::uint64_t revision=0,generation=0;
    Litres limit=0,last_litres=0;
    bool initialized=false,stopped=false;
    std::size_t count=0,cursor=0,turns=0;
    std::array<double,window> delta{},duration{};
    void observe(std::uint64_t rev,std::uint64_t gen,Litres capacity,Litres owned,double dt){
        if(!initialized||revision!=rev||generation!=gen||limit!=capacity||
           !std::isfinite(dt)||dt<=0||owned<0||capacity<=0){
            *this=G2eDemandWindow{};
            if(!std::isfinite(dt)||dt<=0||owned<0||capacity<=0)return;
            initialized=true;revision=rev;generation=gen;limit=capacity;last_litres=owned;
            return;
        }
        // A net change includes real admission minus actual discharge;
        // topology/generation changes establish a new baseline instead.
        delta[cursor]=static_cast<double>(owned)-static_cast<double>(last_litres);
        duration[cursor]=dt;last_litres=owned;
        cursor=(cursor+1)%window;if(count<window)++count;
    }
    double net_lps()const{
        if(count!=window)return 0;
        double sum=0,time=0;std::size_t positive=0;
        for(std::size_t i=0;i<window;++i){
            sum+=delta[i];time+=duration[i];if(delta[i]>0)++positive;
        }
        if(positive<3||delta[(cursor+window-1)%window]<=0||time<=0)return 0;
        return sum/time;
    }
    bool ready(std::uint64_t rev,std::uint64_t gen,Litres capacity,Litres owned)const{
        if(!initialized||stopped||turns>=max_turns||revision!=rev||generation!=gen||
           limit!=capacity||owned<=0||owned>=capacity||owned<last_litres)return false;
        const double rate=net_lps();
        return rate>0&&static_cast<double>(capacity-owned)<=rate*lead_seconds;
    }
    void spent(bool stop){++turns;stopped=stopped||stop;}
};
} // namespace sandbox::rpl
