#pragma once
#include "spill_level.hpp"
#include "scout_geo_lease.hpp"
namespace sandbox::clean_hydraulics {
// A scoped observational source, not a DomainPublication owner.
// Session supplies the unique GEO lease owner and live epoch. The level
// must outlive this object; retirement is explicit and cooperative.
class SpillSource {
    const SpillLevel& level_;
    ScoutGeoLease lease_;
    std::uint64_t revision_,generation_;
    bool retired_=false;
public:
    SpillSource(const SpillLevel& level,std::uint64_t lease_owner,
                std::uint64_t revision,std::uint64_t generation):
        level_(level),lease_(lease_owner,revision,generation),
        revision_(revision),generation_(generation){
        if(!level.boundary()||level.boundary()->revision()!=revision||
           !level.matches(revision,generation))
            throw std::invalid_argument("spill source level");
    }
    bool valid(std::uint64_t revision,std::uint64_t generation,bool available)const{
        return !retired_&&available&&revision==revision_&&generation==generation_&&
               level_.matches(revision,generation);
    }
    template<class Capture,class Current,class Retain>
    FieldCell read(Capture&& capture,Current&& current,Retain&& retain,
                   const DependencyRoot& root,std::uint64_t revision,bool available){
        if(!valid(revision,current(),available)){
            retire();FieldCell unknown;unknown.revision=revision_;return unknown;
        }
        auto field=lease_.read(capture,current,retain,root);
        if(!valid(revision,current(),available)){
            retire();FieldCell unknown;unknown.revision=revision_;return unknown;
        }
        return field;
    }
    bool contains(const TickPoint& point)const{return !retired_&&level_.contains_source(point);}
    bool may_cross(const TickPoint& a,const TickPoint& b)const{return retired_||level_.may_cross_source(a,b);}
    void retire(){retired_=true;lease_.retire();}
    template<class Release> std::size_t drain(Release&& release,std::size_t budget){
        return lease_.drain(release,budget);
    }
    bool drained()const{return lease_.drained();}
};
}
