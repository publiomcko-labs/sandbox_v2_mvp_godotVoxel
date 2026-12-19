#pragma once
#include "capacity.hpp"
#include "discovery.hpp"
namespace sandbox::clean_hydraulics {
struct CapacityInterval { std::int64_t lower_ml, upper_ml; };
// Snapshot only: caller certifies FREE and SOLID leaves at the same revision.
// Upper includes all remaining envelope space, even disconnected/unknown space.
class CapacityBounds {
    Envelope envelope_;
    CapacityCurve free_, solid_;
    static std::int64_t multiply(std::int64_t a,std::int64_t b){
        if(b && a>std::numeric_limits<std::int64_t>::max()/b)throw std::overflow_error("envelope volume");
        return a*b;
    }
    static std::vector<CellKey> validate(const Envelope& e,const std::vector<CellKey>& f,const std::vector<CellKey>& s){
        for(int i=0;i<3;++i)if(e.lo[i]>e.hi[i])throw std::invalid_argument("envelope");
        if(f.size()>262144 || s.size()>262144-f.size())throw std::invalid_argument("combined cell limit");
        auto all=f;all.insert(all.end(),s.begin(),s.end());
        for(const auto& k:all)if(!e.contains(k.root))throw std::invalid_argument("outside envelope");
        return all;
    }
public:
    CapacityBounds(Envelope e,const std::vector<CellKey>& f,const std::vector<CellKey>& s,std::uint64_t revision):envelope_(e),free_(f,revision),solid_(s,revision){
        const CapacityCurve disjoint(validate(e,f,s),revision); (void)disjoint;
        (void)at(std::numeric_limits<std::int64_t>::max());
    }
    std::uint64_t revision()const{return free_.revision();}
    CapacityInterval at(std::int64_t h)const{
        const auto span=[&](int i){return (std::int64_t(envelope_.hi[i])-envelope_.lo[i]+1)*16;};
        const auto bottom=std::int64_t(envelope_.lo[1])*16;
        const auto depth=h<=bottom?0:h>=bottom+span(1)?span(1):h-bottom;
        const auto ticks=depth?multiply(multiply(span(0),span(2)),depth):0;
        const auto possible=ticks-solid_.cubic_ticks(h);
        // Divide before multiplying to avoid overflow; round upper outward.
        const auto whole=multiply(possible/4096,1000000);
        const auto fraction=(possible%4096*1000000+4095)/4096;
        if(whole>std::numeric_limits<std::int64_t>::max()-fraction)throw std::overflow_error("upper capacity");
        return {free_.millilitres(h),whole+fraction};
    }
};
}
