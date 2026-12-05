#pragma once
// G20.2: integer-centimetre vertical search policy. Geometry owns the
// verdict; neither an exhausted budget nor a search boundary is an opening.
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace sandbox::rpl::r14 {
enum class CutVerdict {Closed, PhysicalOpen, Frontier, Unknown, CpuDebt, LocalPartition, OwnerContact, FrontierExhausted, FrontierPaging};
struct CutReceipt {
    int cm=0, increment_cm=0, closed_cm=0, open_cm=-1;
    CutVerdict verdict=CutVerdict::CpuDebt;
    int local_cm=0;
};
struct VerticalSearch {
    int closed_cm=0, open_cm=-1, target_cm=10, increment_cm=10;
    int local_cm=0,owner_cm=-1;
    int frontier_hint_cm=-1; // scheduling hint ONLY, never a physical upper bound
    std::size_t directed_frontier_cuts=0;
    bool direct_frontier(const std::vector<int>& references){
        if(frontier_hint_cm>=0||target_cm-retained_cm()<=1)return false;
        frontier_hint_cm=target_cm;
        int next=retained_cm()+(target_cm-retained_cm())/2;
        for(int cm:references)if(cm>retained_cm()&&cm<next)next=cm;
        target_cm=next;++directed_frontier_cuts;return true;
    }
    int retained_cm()const{return std::max(closed_cm,local_cm);}
    std::uint64_t attempts=0, closed_count=0, open_count=0;
    std::vector<CutReceipt> cuts;
    bool bracketed() const {return open_cm>=0;}
    int upper_cm()const{return owner_cm<0?open_cm:open_cm<0?owner_cm:std::min(owner_cm,open_cm);}
    bool owner_refined()const{return owner_cm>=0&&(open_cm<0||owner_cm<open_cm)&&owner_cm-retained_cm()<=1;}
    bool refined() const {return bracketed() && (owner_cm<0||open_cm<=owner_cm) && open_cm-retained_cm()<=1;}
    bool needs_cut() const {return !refined()&&!owner_refined();}
    void observe(CutVerdict verdict) {
        if(refined())throw std::logic_error("completed vertical bracket");
        ++attempts;
        if(verdict==CutVerdict::Closed){
            closed_cm=target_cm;++closed_count;
        }else if(verdict==CutVerdict::LocalPartition){
            local_cm=target_cm; // local proof, never a global closed cut
        }else if(verdict==CutVerdict::PhysicalOpen){
            open_cm=target_cm;++open_count;
            if(owner_cm>=open_cm)owner_cm=-1;
        }else if(verdict==CutVerdict::OwnerContact){
            owner_cm=target_cm;
        }
        // Bounded history; total counters are never truncated.
        if(cuts.size()>=128)cuts.erase(cuts.begin());
        cuts.push_back({target_cm,increment_cm,closed_cm,open_cm,verdict,local_cm});
        if(verdict!=CutVerdict::Closed && verdict!=CutVerdict::PhysicalOpen && verdict!=CutVerdict::LocalPartition && verdict!=CutVerdict::OwnerContact)
            return;
        if(verdict==CutVerdict::PhysicalOpen||retained_cm()>=frontier_hint_cm)frontier_hint_cm=-1;
        if(upper_cm()>=0){
            if(needs_cut())target_cm=retained_cm()+(upper_cm()-retained_cm())/2;
        }else if(frontier_hint_cm>retained_cm()){
            // The intermediate cut has now been physically classified.
            // Retry the parked upper graph, not a sequence of tiny
            // closed cuts converging on a NON-physical horizon.
            target_cm=frontier_hint_cm;
        }else{
            increment_cm=std::min(100,increment_cm*2);
            target_cm=retained_cm()+increment_cm;
        }
    }
};
} // namespace sandbox::rpl::r14
