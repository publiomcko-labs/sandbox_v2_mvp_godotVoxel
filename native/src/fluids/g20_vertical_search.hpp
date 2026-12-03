#pragma once
// G20.2: integer-centimetre vertical search policy. Geometry owns the
// verdict; neither an exhausted budget nor a search boundary is an opening.
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace sandbox::rpl::r14 {
enum class CutVerdict {Closed, PhysicalOpen, Frontier, Unknown, CpuDebt};
struct CutReceipt {
    int cm=0, increment_cm=0, closed_cm=0, open_cm=-1;
    CutVerdict verdict=CutVerdict::CpuDebt;
};
struct VerticalSearch {
    int closed_cm=0, open_cm=-1, target_cm=10, increment_cm=10;
    std::uint64_t attempts=0, closed_count=0, open_count=0;
    std::vector<CutReceipt> cuts;
    bool bracketed() const {return open_cm>=0;}
    bool refined() const {return bracketed() && open_cm-closed_cm<=1;}
    bool needs_cut() const {return !refined();}
    void observe(CutVerdict verdict) {
        if(refined())throw std::logic_error("completed vertical bracket");
        ++attempts;
        if(verdict==CutVerdict::Closed){
            closed_cm=target_cm;++closed_count;
        }else if(verdict==CutVerdict::PhysicalOpen){
            open_cm=target_cm;++open_count;
        }
        // Bounded history; total counters are never truncated.
        if(cuts.size()>=128)cuts.erase(cuts.begin());
        cuts.push_back({target_cm,increment_cm,closed_cm,open_cm,verdict});
        if(verdict!=CutVerdict::Closed && verdict!=CutVerdict::PhysicalOpen)
            return;
        if(bracketed()){
            if(!refined())target_cm=closed_cm+(open_cm-closed_cm)/2;
        }else{
            increment_cm=std::min(100,increment_cm*2);
            target_cm=closed_cm+increment_cm;
        }
    }
};
} // namespace sandbox::rpl::r14
