#pragma once
// RF-C123 observational trace. No solver feedback, geometry queries or owner mutations.
// One world/process, opt-in through RF_C123_TRACE_PATH; no file created by normal play.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <locale>

namespace sandbox::rpl::rf {
using Clock=std::chrono::steady_clock;
inline std::uint64_t ns(Clock::time_point a,Clock::time_point b=Clock::now()) {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(b-a).count());
}
inline std::string token(const std::string& s) {
    std::string out;
    for(char c:s) {
        if(c=='%'||c=='|'||c==','||c=='\n'||c=='\r'||c=='\t'){
            constexpr char hex[]="0123456789ABCDEF";
            const auto u=static_cast<unsigned char>(c);
            out.push_back('%');out.push_back(hex[u>>4]);out.push_back(hex[u&15]);
        }else out.push_back(c);
    }
    return out;
}
template<class V> void vec(std::ostream& os,const V& v){os<<','<<v.x<<','<<v.y<<','<<v.z;}
template<class P> void parcel(std::ostream& os,char side,const P& p) {
    os<<"|P,"<<side<<','<<p.id<<','<<token(p.material)<<','<<p.litres<<','
      <<token(p.source_opening)<<','<<token(p.relay_origin_opening)<<','<<token(p.relay_origin_owner)<<','
      <<p.relay_hops<<','<<p.terrain_revision<<','<<p.emission_witness.version<<','
      <<p.emission_witness.revision<<','<<p.emission_witness.adaptive<<','<<p.energy_head_m;
    vec(os,p.position_m);vec(os,p.velocity_mps);vec(os,p.half_axes_m);
    vec(os,p.emission_witness.throat);vec(os,p.emission_witness.end);
}
template<class R> void owner(std::ostream& os,char side,const R& r) {
    os<<"|R,"<<side<<','<<token(r.id)<<','<<token(r.material)<<','<<r.litres<<','
      <<r.terrain_revision<<','<<static_cast<int>(r.kind)<<','<<r.head()<<','<<r.capacity.maximum();
}
struct OpKey {
    std::uint64_t id=0;
    unsigned op=0,cohort=0;
    int x=0,y=0,z=0;
    bool operator<(const OpKey& o)const{
        return std::tie(id,op,cohort,x,y,z)<std::tie(o.id,o.op,o.cohort,o.x,o.y,o.z);
    }
};
struct Profile {
    std::uint64_t calls=0,inclusive=0,exclusive=0,queries=0,hits=0,substeps=0,collisions=0,litre_ticks=0;
    std::array<std::uint64_t,32> hist{};
};
struct GateKey {
    std::uint64_t id=0;
    std::uint32_t owner=0;
    unsigned reason=0,cohort=0;
    bool operator<(const GateKey& o)const{
        return std::tie(id,owner,reason,cohort)<std::tie(o.id,o.owner,o.reason,o.cohort);
    }
};
struct Gate {
    std::uint64_t count=0,cost=0;
    std::int64_t available=0,requested=0,accepted=0;
    std::uint64_t revision=0,pose=0,other=0;
    double x=0,y=0,z=0,head=0,bottom=0;
};
enum Operation : unsigned {MotionParcel=1,Pressure=2,MotionOther=3,Emission=4,
    IntakeParcel=5,Merge=6,Split=7,Relay=8,Survey=9,Step=10,Export=11,Visual=12,Interface=13,
    Support=14,Force=15,Sweep=16,PostMotion=17,Retention=18,RelayTry=19};
enum Reason : unsigned {Height=1,HeightHigh=2,HeightLow=3,Footprint=4,Solid=5,Unknown=6,
    ContactAccepted=7,OtherContact=8,DirtyMaterial=9,InternalExcluded=10,
    LegacyRejected=11,Admission=12,NoRetentionCandidate=13,DeferredRegion=14,
    RecentEdit=15,SurveyBudget=16,RelayedThisTick=17,Suspended=18,TerminalGeometry=19,
    RelayVerdict=32,MergeVerdict=48,MergeAccepted=49,BirthRefused=64};
class Trace {
public:
    explicit Trace(const char* path):out_(path,std::ios::binary|std::ios::trunc){
        if(!out_)failed=true;
        // Optional explicit disk budget; default remains the historical 256 MiB.
        // Reject invalid settings rather than silently reducing coverage.
        if(const char* raw=std::getenv("RF_C123_TRACE_BUDGET_MIB")){
            std::uint64_t mib=0;
            bool valid=*raw!='\0';
            for(const char* p=raw;*p&&valid;++p){
                if(*p<'0'||*p>'9'||mib>8192){valid=false;break;}
                mib=mib*10+static_cast<unsigned>(*p-'0');
            }
            if(!valid||mib<16||mib>8192)failed=true;
            else budget=mib*1024ull*1024ull;
        }
        emit("H","rfc123-v1");
    }
    ~Trace(){finish();}
    bool failed=false,finished=false;
    const char* failure_reason="UNSPECIFIED";
    std::uint64_t tick=0,sequence=0,bytes=0,overhead_ns=0,step_ns=0;
    std::uint64_t budget=256ull*1024*1024;
    std::map<OpKey,Profile> profiles;
    std::map<GateKey,Gate> gates;
    std::unordered_map<std::string,std::uint32_t> owners;
    bool live()const noexcept{return !failed&&!finished;}
    void emit(const char* kind,const std::string& body) noexcept {
        if(!live())return;
        const auto start=Clock::now();
        try {
            std::string row=std::to_string(sequence+1)+"|"+std::to_string(tick)+"|"+kind+"|"+body+"\n";
            // Reserve a small trailer; never silently discard a transaction.
            if(bytes>budget||row.size()>budget-bytes || budget-bytes-row.size()<256){
                failure_reason="DISK_BUDGET";failed=true;overhead_ns+=ns(start);return;
            }
            out_.write(row.data(),static_cast<std::streamsize>(row.size()));
            if(!out_){failed=true;return;}
            bytes+=row.size();++sequence;
        }catch(...){failed=true;}
        overhead_ns+=ns(start);
    }
    std::uint32_t intern(const std::string& name){
        const auto it=owners.find(name);
        if(it!=owners.end())return it->second;
        const auto code=static_cast<std::uint32_t>(owners.size()+1);
        owners.emplace(name,code);
        emit("D",std::to_string(code)+"|"+token(name));
        return code;
    }
    template<class P>
    void gate(const P& p,const std::string& dest,unsigned why,
              std::int64_t available=0,std::int64_t accepted=0,
              double head=0,double bottom=0,std::uint64_t cost=0)noexcept{
        if(!live())return;
        const auto start=Clock::now();
        try{
            const unsigned size=p.litres<=5?0u:(p.litres<=20?1u:2u);
            const auto& v=p.velocity_mps;
            const unsigned cohort=size+(p.relay_hops?3u:0u)+(v.x*v.x+v.y*v.y+v.z*v.z<=1.0e-6?6u:0u);
            auto& g=gates[{p.id,intern(dest),why,cohort}];
            if(g.count==0){
                g.revision=p.terrain_revision;g.pose=p.emission_witness.version;
                g.x=p.position_m.x;g.y=p.position_m.y;g.z=p.position_m.z;
                g.head=head;g.bottom=bottom;
            }
            if(gates.size()>200000){failed=true;return;}
            ++g.count;g.cost+=cost;g.available+=available;g.requested+=p.litres;g.accepted+=accepted;
        }catch(...){failed=true;}
        overhead_ns+=ns(start);
    }
    void profile(const OpKey& key,std::uint64_t elapsed,std::uint64_t exclusive,
                 std::uint64_t queries,std::uint64_t hits,std::uint64_t substeps,
                 std::uint64_t collisions,std::uint64_t litre_ticks)noexcept{
        if(!live())return;
        const auto start=Clock::now();
        try{
            auto& p=profiles[key];if(profiles.size()>100000){failed=true;return;}++p.calls;p.inclusive+=elapsed;p.exclusive+=exclusive;
            p.queries+=queries;p.hits+=hits;p.substeps+=substeps;p.collisions+=collisions;p.litre_ticks+=litre_ticks;
            unsigned bin=0;for(auto v=elapsed;v>1&&bin+1<p.hist.size();v>>=1)++bin;
            ++p.hist[bin];
        }catch(...){failed=true;}
        overhead_ns+=ns(start);
    }
    void pair(std::uint64_t first,std::uint64_t second,const std::string& reason)noexcept{
        if(!live())return;
        const auto start=Clock::now();
        try{auto& g=gates[{first,intern(reason),MergeVerdict}];if(!g.count)g.other=second;++g.count;}
        catch(...){failed=true;}
        overhead_ns+=ns(start);
    }
    void flush_window()noexcept{
        if(!live())return;
        const auto start=Clock::now();
        try{
            for(const auto& [key,g]:gates){
                std::ostringstream s;
                s<<key.id<<'|'<<key.owner<<'|'<<key.reason<<'|'<<g.count<<'|'<<g.cost<<'|'
                 <<g.available<<'|'<<g.requested<<'|'<<g.accepted<<'|'<<g.revision<<'|'<<g.pose
                 <<'|'<<std::setprecision(17)<<g.x<<'|'<<g.y<<'|'<<g.z<<'|'<<g.head<<'|'<<g.bottom<<'|'<<g.other<<'|'<<key.cohort;
                emit("G",s.str());
            }
            for(const auto& [key,p]:profiles){
                std::ostringstream s;
                s<<key.id<<'|'<<key.op<<'|'<<key.cohort<<'|'<<key.x<<'|'<<key.y<<'|'<<key.z
                 <<'|'<<p.calls<<'|'<<p.inclusive<<'|'<<p.exclusive<<'|'<<p.queries<<'|'<<p.hits<<'|'
                 <<p.substeps<<'|'<<p.collisions<<'|'<<p.litre_ticks;
                // Sparse log2(ns) histogram, exact count per occupied bin.
                for(unsigned i=0;i<p.hist.size();++i)if(p.hist[i])s<<'|'<<i<<','<<p.hist[i];
                emit("Q",s.str());
            }
            gates.clear();profiles.clear();out_.flush();if(!out_)failed=true;
        }catch(...){failed=true;}
        // Includes nested emit time, conservatively overcounts direct work.
        overhead_ns+=ns(start);
    }
    void finish()noexcept{
        if(finished)return;
        if(!failed)flush_window();
        try{
            const std::string row=std::to_string(sequence+1)+"|"+std::to_string(tick)+"|F|"+
                (failed?"INCOMPLETE":"COMPLETE")+"|"+std::to_string(bytes)+"|"+
                std::to_string(overhead_ns)+"|"+std::to_string(step_ns)+"|"+
                (failed?failure_reason:"OK")+"\n";
            if(row.size()<=budget-bytes&&out_){out_.write(row.data(),static_cast<std::streamsize>(row.size()));out_.flush();}
        }catch(...){}
        finished=true;
    }
private:
    std::ofstream out_;
};
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable:4996)
#endif
inline Trace* trace()noexcept{
    // Only the simulation thread calls the instrument. A failed stream is
    // retained so the harness can report failure instead of treating it OFF.
    static thread_local std::optional<Trace> instance;
    static thread_local bool initialized=false;
    if(!initialized){
        initialized=true;
        const char* path=std::getenv("RF_C123_TRACE_PATH");
        if(path&&*path)try{instance.emplace(path);}catch(...){}
    }
    return instance?&*instance:nullptr;
}
#ifdef _MSC_VER
#pragma warning(pop)
#endif
inline bool active()noexcept{const auto* t=trace();return t&&t->live();}
// Synchronous proof correlation; nested body certificates inherit the parent.
inline thread_local std::uint64_t proof_attempt=0;
class ProofScope {
public:
    ProofScope() noexcept:prior_(proof_attempt){
        if(auto* t=trace();t&&t->live())proof_attempt=t->sequence+1;
    }
    ~ProofScope(){proof_attempt=prior_;}
    ProofScope(const ProofScope&)=delete;
    ProofScope& operator=(const ProofScope&)=delete;
private:
    std::uint64_t prior_;
};
template<class P,class... A> inline void witness(const char* kind,const P& p,const A&... args)noexcept{
    if(auto* t=trace();t&&t->live()){
        const auto start=Clock::now();
        try{std::ostringstream row;row.imbue(std::locale::classic());row<<std::setprecision(17)<<kind;((row<<'|'<<args),...);parcel(row,'W',p);t->emit("W",row.str());}
        catch(...){t->failed=true;}t->overhead_ns+=ns(start);
    }
}
inline void pair(std::uint64_t first,std::uint64_t second,const char* reason)noexcept{
    if(auto* t=trace();t&&t->live())try{t->pair(first,second,reason);}catch(...){t->failed=true;}
}
class Tx {
public:
    explicit Tx(const char* kind)noexcept:t_(trace()){
        if(!t_||!t_->live()){t_=nullptr;return;}
        start_=Clock::now();
        try{s_.emplace();*s_<<std::setprecision(17)<<kind;}
        catch(...){t_->failed=true;t_=nullptr;}
    }
    Tx(const Tx&)=delete;Tx& operator=(const Tx&)=delete;
    ~Tx(){commit();}
    template<class... A> void args(const A&... a)noexcept{
        if(!t_)return;
        try{((*s_<<'|'<<a),...);}catch(...){t_->failed=true;}
    }
    template<class P> void p(char side,const P& v)noexcept{
        if(!t_)return;
        try{parcel(*s_,side,v);}catch(...){t_->failed=true;}
    }
    template<class R> void r(char side,const R& v)noexcept{
        if(!t_)return;
        try{owner(*s_,side,v);}catch(...){t_->failed=true;}
    }
    void commit()noexcept{
        if(!t_)return;
        try{t_->emit("E",s_->str());}catch(...){t_->failed=true;}
        t_->overhead_ns+=ns(start_);
        t_=nullptr;
    }
private:
    Trace* t_=nullptr;Clock::time_point start_{};
    std::optional<std::ostringstream> s_;
};
template<class P> inline OpKey key(unsigned op,const P& p){
    const unsigned size=p.litres<=5?0u:(p.litres<=20?1u:2u);
    return {p.id,op,size+(p.relay_hops?3u:0u)+(p.velocity_mps.norm()<=0.001?6u:0u),
        static_cast<int>(std::floor(p.position_m.x/10)),static_cast<int>(std::floor(p.position_m.y/10)),
        static_cast<int>(std::floor(p.position_m.z/10))};
}
class Scope {
public:
    explicit Scope(unsigned op)noexcept:Scope(OpKey{0,op,0,0,0,0}){}
    template<class P> Scope(unsigned op,const P& p)noexcept:Scope(active()?key(op,p):OpKey{}){}
    Scope(const Scope&)=delete;Scope& operator=(const Scope&)=delete;
    ~Scope(){finish();}
    void finish(std::uint64_t queries=0,std::uint64_t hits=0,std::uint64_t substeps=0,
                std::uint64_t collisions=0,std::uint64_t litre_ticks=0)noexcept{
        if(!t_)return;
        const auto elapsed=ns(start_);
        current_=parent_;
        if(parent_)parent_->child_+=elapsed;
        t_->profile(k_,elapsed,elapsed>=child_?elapsed-child_:0,queries,hits,substeps,collisions,litre_ticks);
        if(k_.op==Step)t_->step_ns+=elapsed;
        t_=nullptr;
    }
private:
    explicit Scope(OpKey k)noexcept:k_(k),t_(trace()){
        if(!t_||!t_->live()){t_=nullptr;return;}
        parent_=current_;current_=this;start_=Clock::now();
    }
    OpKey k_;Trace* t_=nullptr;Scope* parent_=nullptr;
    std::uint64_t child_=0;Clock::time_point start_{};
    inline static thread_local Scope* current_=nullptr;
};
template<class P,class Report> class MotionSample {
public:
    MotionSample(const P& p,const Report& r,unsigned op=MotionParcel):scope_(op,p),r_(r),
        q_(r.sdf_queries),h_(r.sdf_cache_hits),s_(r.substeps),c_(r.collisions),
        litres_(op==MotionParcel?static_cast<std::uint64_t>(p.litres):0){}
    ~MotionSample(){finish();}
    void finish(){scope_.finish(r_.sdf_queries-q_,r_.sdf_cache_hits-h_,r_.substeps-s_,r_.collisions-c_,litres_);}
private:
    Scope scope_;const Report& r_;std::uint64_t q_,h_,s_,c_,litres_;
};
template<class P> inline void gate(const P& p,const std::string& owner_id,unsigned reason,
        std::int64_t available=0,std::int64_t accepted=0,double head=0,double bottom=0,
        std::uint64_t cost=0)noexcept{
    if(auto* t=trace();t&&t->live())t->gate(p,owner_id,reason,available,accepted,head,bottom,cost);
}
} // namespace sandbox::rpl::rf
