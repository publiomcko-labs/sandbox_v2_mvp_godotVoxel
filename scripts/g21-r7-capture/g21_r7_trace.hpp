#pragma once
// Additive, opt-in, single-session Human37 diagnostics. No solver decisions.
#include "rpl0_core.hpp"
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string_view>
namespace sandbox::rpl::r7trace {
inline std::string env(const char* key){
#ifdef _MSC_VER
    char* value=nullptr;std::size_t n=0;
    if(_dupenv_s(&value,&n,key)!=0||!value)return {};
    std::string result(value);std::free(value);return result;
#else
    const char* value=std::getenv(key);return value?value:"";
#endif
}
inline const std::string& root(){static const auto p=env("G21_R7_TRACE_ROOT");return p;}
inline bool enabled(){return !root().empty();}
struct State {
    std::uint64_t tick=0,rev=0,gen=0,seq=0,position=0,attempt=0,parcel=0;
    double sim=0;
    Id b,c,mouth;
    Litres before=0,first_litres=0,absorbed=0;
    bool pending=false,published=false,turn=false,turn_done=false,survey=false,done=false;
};
inline thread_local State state;
inline std::ostream& str(std::ostream& o,const std::string& s){return o<<std::quoted(s);}
inline std::ostream& num(std::ostream& o,double d){if(std::isfinite(d))o<<d;else o<<"null";return o;}
inline std::ostream& vec(std::ostream& o,Vec3 p){o<<"[";num(o,p.x)<<",";num(o,p.y)<<",";num(o,p.z)<<"]";return o;}
template<class T> inline std::ostream& array(std::ostream& o,const T& a){
    o<<"[";bool comma=false;for(const auto& v:a){if(comma)o<<",";comma=true;num(o,v);}o<<"]";return o;
}
inline std::ofstream& output(){
    static thread_local std::ofstream out(root()+"/decision.jsonl",std::ios::out|std::ios::app);return out;
}
template<class F> inline void event(const char* kind,F&& fields){
    if(!enabled())return;
    auto& out=output();if(!out)return;
    out<<std::setprecision(17)<<"{\"event\":";str(out,kind)
        <<",\"seq\":"<<++state.seq<<",\"tick\":"<<state.tick<<",\"sim_s\":"<<state.sim
        <<",\"revision\":"<<state.rev<<",\"generation\":"<<state.gen<<",\"B\":";
    str(out,state.b)<<",\"C\":";str(out,state.c)<<",\"mouth\":";str(out,state.mouth);
    fields(out);out<<"}\n";out.flush();
}
inline void finish(const char* reason){
    if(state.done)return;
    event("capture_complete",[&](auto& o){o<<",\"reason\":";str(o,reason);});
    std::ofstream file(root()+"/capture-complete.json",std::ios::out|std::ios::trunc);
    file<<"{\"reason\":";str(file,reason)<<",\"tick\":"<<state.tick<<",\"sim_s\":"<<std::setprecision(17)<<state.sim<<"}\n";file.flush();
    state.done=static_cast<bool>(file);
}
struct Position {
    bool active=false;
    const char* occupancy="NOT_EVALUATED";const char* direction="NOT_EVALUATED";
    const char* crossing="NOT_EVALUATED";const char* own="NOT_EVALUATED";
    const char* entrance="NOT_EVALUATED";const char* body="NOT_EVALUATED";
    const char* veto="NONE";const char* external_cache="NOT_EVALUATED";
    std::size_t occupancy_hits=0,geometry_hits=0,sdf=0;
    std::uint64_t number=0;
    Vec3 at{},axes{};Litres litres=0;
};
inline thread_local Position* pose=nullptr;
struct PoseScope {
    Position p;
    Position* previous=nullptr;
    PoseScope(Vec3 at,Vec3 axes,Litres litres){
        if(!state.turn)return;
        p.active=true;p.at=at;p.axes=axes;p.litres=litres;p.number=++state.position;
        previous=pose;pose=&p;
        event("position_begin",[&](auto& o){o<<",\"attempt\":"<<state.attempt<<",\"position\":"<<p.number
            <<",\"litres\":"<<litres<<",\"xyz\":";vec(o,at)<<",\"half_axes\":";vec(o,axes);});
    }
    ~PoseScope(){
        if(!p.active)return;
        event("position_end",[&](auto& o){
            o<<",\"attempt\":"<<state.attempt<<",\"position\":"<<p.number<<",\"litres\":"<<p.litres
             <<",\"xyz\":";vec(o,p.at)<<",\"half_axes\":";vec(o,p.axes)
             <<",\"occupancy\":";str(o,p.occupancy)<<",\"terminal_direction\":";str(o,p.direction)
             <<",\"exterior_crossing\":";str(o,p.crossing)<<",\"owned_interior\":";str(o,p.own)
             <<",\"entrance_sdf\":";str(o,p.entrance)<<",\"body_sweep_sdf\":";str(o,p.body)
             <<",\"first_veto\":";str(o,p.veto)<<",\"external_cache\":";str(o,p.external_cache)
             <<",\"occupancy_cache_hits\":"<<p.occupancy_hits<<",\"geometry_cache_hits\":"<<p.geometry_hits
             <<",\"actual_sdf_queries\":"<<p.sdf;
        });
        pose=previous;
    }
};
inline void guard(const char* name,bool pass){
    if(!state.turn)return;
    event("relay_guard",[&](auto& o){o<<",\"attempt\":"<<state.attempt<<",\"guard\":";str(o,name)<<",\"pass\":"<<pass;});
}
struct SurveyScope {
    bool prev=false;
    explicit SurveyScope(bool active):prev(state.survey){state.survey=active;}
    ~SurveyScope(){state.survey=prev;}
};
} // namespace sandbox::rpl::r7trace
