#pragma once
#include "scout_destination.hpp"
#include "scout_receiver_slide.hpp"
namespace sandbox::clean_hydraulics {
// Restrict each cooperative probe to a small swept envelope. Larger
// intervals are subdivided chronologically by ScoutArbitration.
template<class Level> ScoutEncounterResult scout_destination_slide_interval(
    DomainPublication& dom,const ScoutMotion& start,const std::array<double,3>& normal,
    double gravity,double friction,double lo,double hi,std::uint64_t source,
    std::uint64_t material,std::uint64_t rev,std::uint64_t gen,
    const std::vector<ScoutSinkDeclaration>& sinks,Level&& level){
    if(!material||!gen||!source||sinks.size()>256||!std::isfinite(lo)||
        !std::isfinite(hi)||lo<0||hi<=lo||hi>1)return {ScoutEncounter::Unknown,0};
    try{
        const auto a=lo==0?start:scout_slide(start,normal,gravity,friction,lo);
        const auto b=scout_slide(start,normal,gravity,friction,hi);
        const double dt=hi-lo;
        const auto acceleration=scout_tangent({0,-gravity,0},normal);
        std::array<double,3> lower{},upper{};
        for(std::size_t i=0;i<3;++i){
            const double pad=std::max(std::abs(acceleration[i]-friction*a.velocity[i]),
                std::abs(acceleration[i]-friction*b.velocity[i]))*dt*dt/8;
            lower[i]=16*(std::min(a.position[i],b.position[i])-pad)-1e-7;
            upper[i]=16*(std::max(a.position[i],b.position[i])+pad)+1e-7;
            if(upper[i]-lower[i]>1)return {ScoutEncounter::Ambiguous,0};
        }
        std::uint64_t possible=0;bool multiple=false;
        for(const auto& d:sinks){
            if(!d.authorized||d.material!=material)continue;
            if(!d.id)return {ScoutEncounter::Unknown,0};
            const auto p=global_lo(d.cell);const auto e=edge(d.cell);
            bool overlap=true;
            for(std::size_t i=0;i<3;++i)
                if(upper[i]<double(p[i])||lower[i]>=double(p[i]+e))overlap=false;
            if(!overlap)continue;
            if(d.revision!=rev||d.generation!=gen||!d.available)return {ScoutEncounter::Unknown,0};
            if(possible&&possible!=d.id)multiple=true;
            possible=d.id;
        }
        const auto receiver=scout_receiver_slide(dom,a,normal,gravity,friction,dt,source,rev,level);
        if(receiver.state==ScoutReceiverState::PendingUnknown||receiver.state==ScoutReceiverState::Stale)
            return {ScoutEncounter::Unknown,0};
        if(receiver.state==ScoutReceiverState::Unresolved||multiple)return {ScoutEncounter::Ambiguous,0};
        if(possible){
            if(receiver.state==ScoutReceiverState::Candidate)return {ScoutEncounter::Ambiguous,0};
            for(double t:{lo,(lo+hi)*0.5,hi}){
                const auto hit=scout_sink(t==0?start:scout_slide(start,normal,gravity,friction,t),material,rev,gen,sinks);
                if(hit.state==ScoutSinkState::Candidate&&hit.id==possible)return {ScoutEncounter::Sink,possible};
                if(hit.state!=ScoutSinkState::None)return {ScoutEncounter::Unknown,0};
            }
            return {ScoutEncounter::Ambiguous,0};
        }
        if(receiver.state==ScoutReceiverState::Candidate)return {ScoutEncounter::Receiver,receiver.owner};
        return {};
    }catch(const std::invalid_argument&){return {ScoutEncounter::Unknown,0};}
}
}
