#include "scout_observer.hpp"
#include "clean_hydraulics/scout_geo.hpp"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
namespace godot {
using namespace sandbox::clean_hydraulics;
void ScoutObserver::_bind_methods(){
    ClassDB::bind_method(D_METHOD("begin","source","mouth","material","revision","generation","seed","outward","speed"),&ScoutObserver::begin);
    ClassDB::bind_method(D_METHOD("step","revision","generation","capture","current","retain","owner"),&ScoutObserver::step);
    ClassDB::bind_method(D_METHOD("cancel"),&ScoutObserver::cancel);
}
bool ScoutObserver::begin(int64_t source,int64_t mouth,int64_t material,int64_t revision,int64_t generation,Vector3i seed,Vector3 outward,double speed){
    if(job_||source<=0||mouth<=0||material<=0||revision<0||generation<=0)return false;
    ScoutRequest r;
    r.source=source;r.mouth=mouth;r.material=material;r.revision=revision;r.generation=generation;
    r.start={seed.x,seed.y,seed.z};r.outward={outward.x,outward.y,outward.z};r.speed=speed;
    if(!r.valid())return false;
    job_=std::make_unique<ScoutJob>(r);return true;
}
void ScoutObserver::cancel(){job_.reset();}
Dictionary ScoutObserver::step(int64_t revision,int64_t generation,Callable capture,Callable current,Callable retain,int64_t owner){
    Dictionary out;out["authorized"]=false;out["status"]="INVALID";
    if(!job_||revision<0||generation<=0||owner<=0||!capture.is_valid()||!current.is_valid()||!retain.is_valid())return out;
    auto gen=[&]()->uint64_t{const int64_t g=current.call();return g>0?uint64_t(g):0;};
    PackedByteArray bytes;
    auto read=[&](const DependencyRoot& root){
        auto snap=[&](const DependencyRoot& p){
            const Dictionary d=capture.call(Vector3i(p[0],p[1],p[2]),revision);
            bytes=d.get("bytes",PackedByteArray());
            const Vector3i origin=d.get("origin",Vector3i());
            const int64_t rev=d.get("revision",-1),g=d.get("generation",0);
            const bool available=d.get("available",false);
            return ScoutGeoCapture{{origin.x,origin.y,origin.z},uint64_t(rev),available,
                std::span<const uint8_t>(bytes.ptr(),size_t(bytes.size())),g>0?uint64_t(g):0};
        };
        auto reg=[&](uint64_t id,const DependencyRoot& p,uint64_t g)->bool{
            return bool(retain.call(int64_t(id),Vector3i(p[0],p[1],p[2]),int64_t(g)));
        };
        return scout_geo7_owned_read(snap,gen,reg,root,uint64_t(revision),uint64_t(generation),uint64_t(owner));
    };
    // Latch gate failure into the job itself, not only the returned dictionary.
    const auto observed=gen();
    const auto work=job_->advance(read,uint64_t(revision),observed==uint64_t(generation)?observed:0);
    if(gen()!=uint64_t(generation))job_->advance(read,uint64_t(revision),0);
    const auto state=job_->state();
    out["status"]=gen()!=uint64_t(generation)||state==ScoutControllerState::Stale?"STALE":
        state==ScoutControllerState::PendingUnknown?"UNKNOWN":
        state==ScoutControllerState::ResourceLimit?"RESOURCE_LIMIT":
        work==ScoutWork::Continue?"PENDING":"COMPLETE";
    out["state"]=int(job_->state());out["roots"]=int64_t(job_->roots());out["steps"]=int64_t(job_->steps());
    return out;
}
}
