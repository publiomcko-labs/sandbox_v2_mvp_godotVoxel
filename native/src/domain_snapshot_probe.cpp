#include "domain_snapshot_probe.hpp"
#include "clean_hydraulics/snapshot_probe.hpp"
#include <godot_cpp/core/class_db.hpp>
namespace godot {
void DomainSnapshotProbe::_bind_methods(){
    ClassDB::bind_method(D_METHOD("begin_session","bytes","origin","size","revision","seed_ticks","envelope_hi","ceiling_ticks","prove_shell"), &DomainSnapshotProbe::begin_session, DEFVAL(false));
    ClassDB::bind_method(D_METHOD("step_session","revision","available","budget","time_us"), &DomainSnapshotProbe::step_session);
    ClassDB::bind_method(D_METHOD("drain_session","budget","time_us"), &DomainSnapshotProbe::drain_session);
    ClassDB::bind_method(D_METHOD("cancel_session"), &DomainSnapshotProbe::cancel_session);
    ClassDB::bind_method(D_METHOD("inspect","bytes","origin","size","available","revision","current","seed_ticks","envelope_lo","envelope_hi","ceiling_ticks","budget"), &DomainSnapshotProbe::inspect);
}
Dictionary DomainSnapshotProbe::inspect(const PackedByteArray& bytes, Vector3i origin, Vector3i size, bool available, int64_t revision, int64_t current, Vector3i seed_ticks, Vector3i envelope_lo, Vector3i envelope_hi, int64_t ceiling_ticks, int64_t budget) const {
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["status"]="INVALID";out["authorized"]=false;
    if(revision<0||current<0||budget<1||budget>4096)return out;
    if(revision!=current){out["status"]="STALE";return out;}
    if(!available){out["status"]="UNKNOWN";return out;}
    try {
        const Sdf16Capture capture{{origin.x,origin.y,origin.z},{size.x,size.y,size.z},static_cast<uint64_t>(revision),available,std::span<const uint8_t>(bytes.ptr(),static_cast<size_t>(bytes.size()))};
        const auto p=probe_snapshot(capture,{seed_ticks.x,seed_ticks.y,seed_ticks.z},{{envelope_lo.x,envelope_lo.y,envelope_lo.z},{envelope_hi.x,envelope_hi.y,envelope_hi.z}},static_cast<uint64_t>(current),ceiling_ticks,static_cast<size_t>(budget));
        switch(p.state){case DemandState::Pending:out["status"]="PENDING";break;case DemandState::LevelReached:out["status"]="LEVEL_REACHED";break;case DemandState::Unknown:out["status"]="UNKNOWN";break;case DemandState::Stale:out["status"]="STALE";break;case DemandState::ResourceLimit:out["status"]="RESOURCE_LIMIT";break;}
        out["leaves"]=static_cast<int64_t>(p.leaves);out["reads"]=static_cast<int64_t>(p.reads);out["capacity_ml"]=p.capacity_ml;out["boundary"]=p.boundary;out["boundary_at_level"]=p.boundary_at_level;out["solid_shell_proven"]=p.solid_shell_proven;out["mixed"]=p.mixed;
    }catch(const std::exception&){out["status"]="INVALID";}
    return out;
}
namespace {
void add_telemetry(Dictionary& out, const sandbox::clean_hydraulics::IncrementalProbe& p) {
    const auto& c=p.counters();
    out["peak_bytes"]=static_cast<int64_t>(p.allocation().peak);
    out["live_bytes"]=static_cast<int64_t>(p.allocation().live);
    out["face_tiles"]=static_cast<int64_t>(c.face_tiles);
    out["queue_pops"]=static_cast<int64_t>(c.queue_pops);
    out["queue_cache_hits"]=static_cast<int64_t>(c.queue_cache_hits);
    out["queue_batched_entries"]=static_cast<int64_t>(c.queue_batched_entries);
    out["queue_tree_checks"]=static_cast<int64_t>(c.queue_tree_checks);
    out["classifications"]=static_cast<int64_t>(c.classifications);
    out["root_requests"]=static_cast<int64_t>(c.root_requests);
    out["sdf_reads"]=static_cast<int64_t>(p.sdf_reads());
    out["capacity_ops"]=static_cast<int64_t>(p.capacity_ops());
}
}
void DomainSnapshotProbe::cancel_session(){draining_=bool(session_);}
Dictionary DomainSnapshotProbe::drain_session(int64_t budget,int64_t time_us){
    Dictionary out;out["authorized"]=false;out["status"]="INVALID";
    if(budget<1||budget>4096||time_us<1||time_us>2000)return out;
    const auto start=std::chrono::steady_clock::now();
    if(session_ && !draining_)return out;
    if(session_ && session_.use_count()>1){out["status"]="DRAINING";out["session_live"]=true;return out;}
    if(session_){
        const bool done=session_->drain(static_cast<size_t>(budget),time_us);
        add_telemetry(out,*session_);
        if(done){session_.reset();draining_=false;}
    }
    out["session_live"]=bool(session_);
    out["status"]=session_?"DRAINING":"IDLE";
    out["cleanup_us"]=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
    return out;
}
Dictionary DomainSnapshotProbe::begin_session(const PackedByteArray& bytes, Vector3i origin, Vector3i size, int64_t revision, Vector3i seed_ticks, Vector3i envelope_hi, int64_t ceiling_ticks, bool prove_shell){
    using namespace sandbox::clean_hydraulics;
    Dictionary out; out["status"]="INVALID"; out["authorized"]=false;
    if(session_){out["status"]="BUSY";return out;}
    if(revision<0)return out;
    for(int i=0;i<3;++i){
        const int64_t lo=origin[i], hi=envelope_hi[i];
        if(lo< -134217728 || hi>134217726 || hi<lo || hi-lo>30 || size[i]!=hi-lo+2 || seed_ticks[i]<lo*16 || seed_ticks[i]>=(hi+1)*16)return out;
    }
    if(bytes.size()!=int64_t(size.x)*size.y*size.z*2)return out;
    try {
        const Sdf16Capture c{{origin.x,origin.y,origin.z},{size.x,size.y,size.z},static_cast<uint64_t>(revision),true,std::span<const uint8_t>(bytes.ptr(),static_cast<size_t>(bytes.size()))};
        session_=std::make_shared<IncrementalProbe>(c,TickPoint{seed_ticks.x,seed_ticks.y,seed_ticks.z},Envelope{{origin.x,origin.y,origin.z},{envelope_hi.x,envelope_hi.y,envelope_hi.z}},ceiling_ticks,prove_shell);
        out["status"]="PENDING";
    }catch(const std::exception&){cancel_session();}
    return out;
}
Dictionary DomainSnapshotProbe::step_session(int64_t revision,bool available,int64_t budget,int64_t time_us){
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["status"]="INVALID";out["authorized"]=false;
    if(!session_||draining_||revision<0||budget<1||budget>4096||time_us<1||time_us>2000){cancel_session();return out;}
    try{
        const auto s=session_->advance(static_cast<uint64_t>(revision),available,static_cast<size_t>(budget),time_us);const auto& p=s.result;
        switch(p.state){case DemandState::Pending:out["status"]="PENDING";break;case DemandState::LevelReached:out["status"]="LEVEL_REACHED";break;case DemandState::Unknown:out["status"]="UNKNOWN";break;case DemandState::Stale:out["status"]="STALE";break;case DemandState::ResourceLimit:out["status"]="RESOURCE_LIMIT";break;}
        out["leaves"]=static_cast<int64_t>(p.leaves);out["reads"]=static_cast<int64_t>(p.reads);out["capacity_ml"]=p.capacity_ml;out["boundary"]=p.boundary;out["boundary_at_level"]=p.boundary_at_level;out["solid_shell_proven"]=p.solid_shell_proven;out["mixed"]=p.mixed;
        out["operations"]=static_cast<int64_t>(s.operations);out["discovery_us"]=s.discovery_us;out["capacity_us"]=s.capacity_us;
        out["seen_count"]=static_cast<int64_t>(session_->seen_count());out["seen_limit"]=static_cast<int64_t>(session_->seen_limit());
        add_telemetry(out,*session_);
        if(p.state!=DemandState::Pending)cancel_session();
    }catch(const std::exception&){cancel_session();out.clear();out["status"]="INVALID";out["authorized"]=false;}
    return out;
}
}
