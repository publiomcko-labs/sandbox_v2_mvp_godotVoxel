#include "spatial_field_query.hpp"
#include "clean_hydraulics/scout_geo.hpp"
#include "clean_hydraulics/scout_swept_observation.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/core/error_macros.hpp>

#include <cmath>
#include <cstdint>
#include <limits>

namespace godot {

    namespace {

    constexpr int64_t MAX_FIELD_VALUES = 10'000'000;
    constexpr int64_t MAX_QUERY_POINTS = 10'000'000;

    bool valid_field_size(const Vector3i &size) {
        if (size.x < 2 || size.y < 2 || size.z < 2) {
            return false;
        }

        const int64_t xy =
            int64_t(size.x) * int64_t(size.y);

        return xy <= MAX_FIELD_VALUES / size.z;
    }

    }

PackedFloat32Array SpatialFieldQuery::scout_root_corners(const PackedByteArray& bytes, Vector3i origin, Vector3i root, int64_t revision, int64_t current, bool available) const {
    using namespace sandbox::clean_hydraulics;
    PackedFloat32Array out;
    if(revision<0||current<0||bytes.size()!=16)return out;
    const ScoutGeoCapture capture{{origin.x,origin.y,origin.z},static_cast<uint64_t>(revision),available,
        std::span<const uint8_t>(bytes.ptr(),static_cast<size_t>(bytes.size()))};
    const auto f=scout_geo_cell(capture,{root.x,root.y,root.z},static_cast<uint64_t>(current));
    if(!f.available||out.resize(8)!=OK)return PackedFloat32Array();
    for(int i=0;i<8;++i)out.set(i,f.corners[static_cast<size_t>(i)]);
    return out;
}

Dictionary SpatialFieldQuery::inspect_scout_swept(const PackedByteArray& bytes, Vector3i origin, Vector3i size, Vector3 lower, Vector3 upper, Vector3 endpoint, bool contact, bool possible_recovery, int64_t revision, int64_t budget) const {
    using namespace sandbox::clean_hydraulics;
    Dictionary out;
    out["envelope"]="UNKNOWN";out["continuous_clear"]=false;out["authorized"]=false;out["certified"]=false;
    out["support_candidate"]=false;out["operations"]=0;
    if(revision<0||budget<1||budget>256||!valid_field_size(size)||size.x>9||size.y>9||size.z>9||
        bytes.size()!=int64_t(size.x)*size.y*size.z*2)return out;
    const Sdf16Capture capture{{origin.x,origin.y,origin.z},{size.x,size.y,size.z},static_cast<uint64_t>(revision),true,
        std::span<const uint8_t>(bytes.ptr(),static_cast<size_t>(bytes.size()))};
    const auto r=scout_swept_observation(capture,{lower.x,lower.y,lower.z},{upper.x,upper.y,upper.z},
        {endpoint.x,endpoint.y,endpoint.z},contact,possible_recovery,static_cast<uint64_t>(revision),static_cast<size_t>(budget));
    switch(r.envelope){
        case PathState::Free:out["envelope"]="FREE";break;
        case PathState::Blocked:out["envelope"]="BLOCKED";break;
        case PathState::Pending:out["envelope"]="PENDING";break;
        case PathState::Inconclusive:out["envelope"]="INCONCLUSIVE";break;
        case PathState::Stale:out["envelope"]="STALE";break;
        default:break;
    }
    out["continuous_clear"]=r.continuous_clear;
    out["support_candidate"]=r.support.state==ScoutSupportState::Candidate;
    out["operations"]=static_cast<int64_t>(r.operations);
    return out;
}

namespace {
using namespace sandbox::clean_hydraulics;
Dictionary ordered_summary(const ScoutOrderedCertificate* route,const char* status){
    Dictionary d;
    d["status"]=status;d["authorized"]=false;d["certified"]=false;d["full_geometry"]=false;
    if(route){
        d["steps"]=int64_t(route->steps());d["pieces"]=int64_t(route->pieces());d["roots"]=int64_t(route->roots());
        d["eligible"]=int64_t(route->eligible());d["free_capsules"]=int64_t(route->free());
        d["supported"]=int64_t(route->supported());d["recovery_supported"]=int64_t(route->recovery_supported());
        d["penetration_recovery"]=int64_t(route->penetration());d["blocked"]=int64_t(route->blocked());
        d["limits"]=int64_t(route->limits());d["operations"]=int64_t(route->operations());
        const auto as_array=[](const std::array<std::size_t,3>& counts){
            return Vector3i(static_cast<int32_t>(counts[0]),static_cast<int32_t>(counts[1]),static_cast<int32_t>(counts[2]));
        };
        d["pieces_by_kind"]=as_array(route->by_kind());
        d["physical_blocked_by_kind"]=as_array(route->physical_blocked());
        d["physical_free_by_kind"]=as_array(route->physical_free());
        d["first_penetration_by_kind"]=as_array(route->first_penetration());
        d["support_normal_matches"]=int64_t(route->normal_matches());
    }
    return d;
}
uint64_t ordered_generation(const Callable& current){
    const int64_t generation=current.call();return generation>0?uint64_t(generation):0;
}
}
bool SpatialFieldQuery::begin_ordered_certificate(int64_t owner,int64_t revision,int64_t generation){
    if(ordered_||owner<=0||revision<0||generation<=0)return false;
    ordered_=std::make_unique<sandbox::clean_hydraulics::ScoutOrderedCertificate>(uint64_t(owner),uint64_t(revision),uint64_t(generation));
    return true;
}
Dictionary SpatialFieldQuery::inspect_ordered_piece(Callable capture,Dictionary piece,Callable current,Callable retain){
    using namespace sandbox::clean_hydraulics;
    if(!ordered_)return ordered_summary(nullptr,"UNKNOWN");
    const auto reject=[&](){ordered_->fail();return ordered_summary(ordered_.get(),"UNKNOWN");};
    if(!capture.is_valid()||!current.is_valid()||!retain.is_valid())return reject();
    const int64_t step=piece.get("step",0),kind=piece.get("kind",-1);
    if(step<=0||kind<0||kind>2)return reject();
    const Vector3 a=piece.get("from",Vector3()),b=piece.get("to",Vector3()),normal=piece.get("normal",Vector3());
    const int64_t revision=int64_t(ordered_->revision());
    PackedByteArray bytes;
    // The GEO lease registers each root BEFORE the live owner capture.
    const auto read=[&](const DependencyRoot& root){
        const Dictionary d=capture.call(Vector3i(root[0],root[1],root[2]),revision);
        bytes=d.get("bytes",PackedByteArray());const Vector3i origin=d.get("origin",Vector3i());
        const int64_t r=d.get("revision",-1),g=d.get("generation",0);
        return ScoutGeoCapture{{origin.x,origin.y,origin.z},uint64_t(r),bool(d.get("available",false))&&r>=0,
            std::span<const uint8_t>(bytes.ptr(),size_t(bytes.size())),g>0?uint64_t(g):0};
    };
    const auto generation=[&](){return ordered_generation(current);};
    const auto reg=[&](uint64_t owner,const DependencyRoot& root,uint64_t g){return bool(retain.call(int64_t(owner),Vector3i(root[0],root[1],root[2]),int64_t(g)));};
    const auto evidence=ordered_->piece(read,generation,reg,size_t(step),int(kind),{a.x,a.y,a.z},{b.x,b.y,b.z},
        bool(piece.get("contact",false)),bool(piece.get("recovery",false)),{normal.x,normal.y,normal.z},256);
    Dictionary out;
    out["status"]=evidence.capsule==CapsuleState::Unknown?"UNKNOWN":"OBSERVED";
    out["capsule"]=int(evidence.capsule);out["contact_witness"]=int(evidence.contact);out["eligible"]=evidence.eligible;
    out["physical"]=int(evidence.physical);out["support_normal"]=evidence.support_normal;
    out["authorized"]=false;out["certified"]=false;out["operations"]=int64_t(evidence.operations);return out;
}
Dictionary SpatialFieldQuery::inspect_ordered_physical(Callable capture,Vector3 a,Vector3 b,Callable current,Callable retain){
    using namespace sandbox::clean_hydraulics;
    if(!ordered_)return ordered_summary(nullptr,"UNKNOWN");
    const auto reject=[&](){ordered_->fail();return ordered_summary(ordered_.get(),"UNKNOWN");};
    if(!capture.is_valid()||!current.is_valid()||!retain.is_valid())return reject();
    const int64_t revision=int64_t(ordered_->revision());
    PackedByteArray bytes;
    // The GEO lease registers each root BEFORE the live owner capture.
    const auto read=[&](const DependencyRoot& root){
        const Dictionary d=capture.call(Vector3i(root[0],root[1],root[2]),revision);
        bytes=d.get("bytes",PackedByteArray());const Vector3i origin=d.get("origin",Vector3i());
        const int64_t r=d.get("revision",-1),g=d.get("generation",0);
        return ScoutGeoCapture{{origin.x,origin.y,origin.z},uint64_t(r),bool(d.get("available",false))&&r>=0,
            std::span<const uint8_t>(bytes.ptr(),size_t(bytes.size())),g>0?uint64_t(g):0};
    };
    const auto generation=[&](){return ordered_generation(current);};
    const auto reg=[&](uint64_t owner,const DependencyRoot& root,uint64_t g){return bool(retain.call(int64_t(owner),Vector3i(root[0],root[1],root[2]),int64_t(g)));};
    const auto evidence=ordered_->physical_sweep(read,generation,reg,{a.x,a.y,a.z},{b.x,b.y,b.z},256);
    Dictionary out;
    out["status"]=evidence.capsule==CapsuleState::Unknown?"UNKNOWN":"OBSERVED";
    out["physical"]=int(evidence.physical);
    out["authorized"]=false;out["certified"]=false;out["operations"]=int64_t(evidence.operations);
    return out;
}
bool SpatialFieldQuery::seal_ordered_certificate(int64_t steps,int64_t pieces,int64_t revision,int64_t generation){
    return ordered_&&steps>0&&pieces>0&&revision>=0&&generation>0&&ordered_->seal(size_t(steps),size_t(pieces),uint64_t(revision),uint64_t(generation));
}
Dictionary SpatialFieldQuery::advance_ordered_certificate(Callable capture,Callable current,Callable retain,int64_t revision,int64_t limit){
    using namespace sandbox::clean_hydraulics;
    if(!ordered_||revision<0||limit<1||limit>256||!capture.is_valid()||!current.is_valid()||!retain.is_valid())return ordered_summary(ordered_.get(),"UNKNOWN");
    PackedByteArray bytes;
    const auto read=[&](const DependencyRoot& root){
        const Dictionary d=capture.call(Vector3i(root[0],root[1],root[2]),revision);
        bytes=d.get("bytes",PackedByteArray());const Vector3i origin=d.get("origin",Vector3i());
        const int64_t r=d.get("revision",-1),g=d.get("generation",0);
        return ScoutGeoCapture{{origin.x,origin.y,origin.z},uint64_t(r),bool(d.get("available",false))&&r>=0,
            std::span<const uint8_t>(bytes.ptr(),size_t(bytes.size())),g>0?uint64_t(g):0};
    };
    const auto generation=[&](){return ordered_generation(current);};
    const auto reg=[&](uint64_t owner,const DependencyRoot& root,uint64_t g){return bool(retain.call(int64_t(owner),Vector3i(root[0],root[1],root[2]),int64_t(g)));};
    const auto state=ordered_->revalidate(read,generation,reg,uint64_t(revision),size_t(limit));
    const bool live=ordered_->usable(uint64_t(revision),generation());
    auto out=ordered_summary(ordered_.get(),live?"VALIDATED":state==DependencyState::Pending?"PENDING":state==DependencyState::Stale?"STALE":"UNKNOWN");
    out["full_geometry"]=live&&ordered_->full(uint64_t(revision),generation());
    // Bounded, exact replay material from the owned and revalidated read
    // set, emitted only at final validation. No authority or cached reuse.
    if(live){
        const auto& roots=ordered_->exact_bytes();
        PackedInt32Array replay;
        if(roots.size()<=64){
            replay.resize(static_cast<int64_t>(roots.size()*19));
            int64_t pos=0;
            for(const auto& item:roots){
                for(const auto coordinate:item.first)replay.set(pos++,coordinate);
                for(const auto byte:item.second)replay.set(pos++,int32_t(byte));
            }
        }
        out["replay_complete"]=roots.size()<=64;
        out["replay_sdf16"]=replay;
    }
    out["used"]=limit;return out;
}
void SpatialFieldQuery::retire_ordered_certificate(){if(ordered_)ordered_->retire();}
Dictionary SpatialFieldQuery::drain_ordered_certificate(Callable release,int64_t limit){
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["ready"]=!ordered_;out["used"]=0;
    if(!ordered_||limit<1||limit>256||!release.is_valid())return out;
    const auto used=ordered_->drain([&](uint64_t id,const DependencyRoot& r){return bool(release.call(int64_t(id),Vector3i(r[0],r[1],r[2])));},size_t(limit));
    out["used"]=int64_t(used);
    if(ordered_->drained()){ordered_.reset();out["ready"]=true;}
    return out;
}

void SpatialFieldQuery::_bind_methods() {
    ClassDB::bind_method(D_METHOD("begin_ordered_certificate","owner","revision","generation"),&SpatialFieldQuery::begin_ordered_certificate);
    ClassDB::bind_method(D_METHOD("inspect_ordered_physical","capture","a","b","current","retain"),&SpatialFieldQuery::inspect_ordered_physical);
    ClassDB::bind_method(D_METHOD("inspect_ordered_piece","capture","piece","current","retain"),&SpatialFieldQuery::inspect_ordered_piece);
    ClassDB::bind_method(D_METHOD("seal_ordered_certificate","steps","pieces","revision","generation"),&SpatialFieldQuery::seal_ordered_certificate);
    ClassDB::bind_method(D_METHOD("advance_ordered_certificate","capture","current","retain","revision","limit"),&SpatialFieldQuery::advance_ordered_certificate);
    ClassDB::bind_method(D_METHOD("retire_ordered_certificate"),&SpatialFieldQuery::retire_ordered_certificate);
    ClassDB::bind_method(D_METHOD("drain_ordered_certificate","release","limit"),&SpatialFieldQuery::drain_ordered_certificate);
    ClassDB::bind_method(D_METHOD("inspect_scout_swept","bytes","origin","size","lower","upper","endpoint","contact","possible_recovery","revision","budget"),&SpatialFieldQuery::inspect_scout_swept);
    ClassDB::bind_method(D_METHOD("scout_root_corners","bytes","origin","root","revision","current","available"),&SpatialFieldQuery::scout_root_corners);
    ClassDB::bind_method(
        D_METHOD("interpolate_sdf16_grid",
                 "bytes", "size", "grid_size",
                 "origin", "step"),
        &SpatialFieldQuery::interpolate_sdf16_grid
    );
    ClassDB::bind_method(
        D_METHOD("interpolate_sdf16_batch",
                 "bytes", "size", "points"),
        &SpatialFieldQuery::interpolate_sdf16_batch
    );
    ClassDB::bind_method(
        D_METHOD("interpolate_batch",
                 "values", "size", "points"),
        &SpatialFieldQuery::interpolate_batch
    );
}

PackedFloat32Array SpatialFieldQuery::interpolate_sdf16_batch(
    const PackedByteArray &bytes,
    const Vector3i &size,
    const PackedVector3Array &points
) const {
    PackedFloat32Array values;

    ERR_FAIL_COND_V(
        !valid_field_size(size),
        values
    );

    ERR_FAIL_COND_V(
        points.size() > MAX_QUERY_POINTS,
        values
    );

    ERR_FAIL_COND_V(
        bytes.size() > MAX_FIELD_VALUES * 2,
        values
    );

    const int64_t stride_z =
        int64_t(size.x) * size.y;

    ERR_FAIL_COND_V(
        bytes.size() % 2 != 0,
        values
    );

    const int64_t count = bytes.size() / 2;

    ERR_FAIL_COND_V(
        count % stride_z != 0 ||
        count / stride_z != size.z,
        values
    );

    ERR_FAIL_COND_V(
        values.resize(count) != OK,
        PackedFloat32Array()
    );

    const uint8_t *raw = bytes.ptr();
    float *decoded = values.ptrw();

    constexpr float scale = 1.0f / 0.002f;

    for (int64_t i = 0; i < count; ++i) {
        const uint32_t bits =
            uint32_t(raw[i * 2]) |
            (uint32_t(raw[i * 2 + 1]) << 8);

        const int32_t signed_value =
            bits >= 32768u
            ? int32_t(bits) - 65536
            : int32_t(bits);

        const float normalized =
            float(signed_value) / 32767.0f;

        decoded[i] =
            (normalized < -1.0f ? -1.0f : normalized)
            * scale;
    }

    return interpolate_batch(values, size, points);
}

PackedFloat32Array SpatialFieldQuery::interpolate_sdf16_grid(
    const PackedByteArray &bytes,
    const Vector3i &size,
    const Vector3i &grid_size,
    const Vector3 &origin,
    const Vector3 &step
) const {
    PackedFloat32Array empty;

    ERR_FAIL_COND_V(
        grid_size.x <= 0 ||
        grid_size.y <= 0 ||
        grid_size.z <= 0,
        empty
    );

    ERR_FAIL_COND_V(
        !std::isfinite(origin.x) ||
        !std::isfinite(origin.y) ||
        !std::isfinite(origin.z) ||
        !std::isfinite(step.x) ||
        !std::isfinite(step.y) ||
        !std::isfinite(step.z),
        empty
    );

        ERR_FAIL_COND_V(
        !valid_field_size(size),
        empty
    );

    ERR_FAIL_COND_V(
        bytes.size() > MAX_FIELD_VALUES * 2 ||
        bytes.size() % 2 != 0,
        empty
    );

    const int64_t expected_values =
        int64_t(size.x) * size.y * size.z;

    ERR_FAIL_COND_V(
        bytes.size() / 2 != expected_values,
        empty
    );

    const int64_t xy =
        int64_t(grid_size.x) * grid_size.y;

    ERR_FAIL_COND_V(
        xy > MAX_QUERY_POINTS / grid_size.z,
        empty
    );

    const int64_t count = xy * grid_size.z;

    PackedVector3Array points;

    ERR_FAIL_COND_V(
        points.resize(count) != OK,
        empty
    );

    Vector3 *positions = points.ptrw();

    int64_t n = 0;

    for (int x = 0; x < grid_size.x; ++x) {
        for (int y = 0; y < grid_size.y; ++y) {
            for (int z = 0; z < grid_size.z; ++z) {
                positions[n++] = Vector3(
                    origin.x + x * step.x,
                    origin.y + y * step.y,
                    origin.z + z * step.z
                );
            }
        }
    }

    return interpolate_sdf16_batch(
        bytes,
        size,
        points
    );
}


static inline float interpolate(
    float a, float b, float t
) {
    return a + (b - a) * t;
}

PackedFloat32Array SpatialFieldQuery::interpolate_batch(
    const PackedFloat32Array &values,
    const Vector3i &size,
    const PackedVector3Array &points
) const {
    PackedFloat32Array results;

    ERR_FAIL_COND_V(
        !valid_field_size(size),
        results
    );

    ERR_FAIL_COND_V(
        values.size() > MAX_FIELD_VALUES ||
        points.size() > MAX_QUERY_POINTS,
        results
    );

    const int64_t stride_x = size.y;
    const int64_t stride_z =
        int64_t(size.x) * size.y;

    ERR_FAIL_COND_V(
        values.size() % stride_z != 0 ||
        values.size() / stride_z != size.z,
        results
    );

    ERR_FAIL_COND_V(
        results.resize(points.size()) != OK,
        PackedFloat32Array()
    );

    const float *data = values.ptr();
    const Vector3 *positions = points.ptr();
    float *output = results.ptrw();

    const float unknown =
        std::numeric_limits<float>::quiet_NaN();

    for (int64_t n = 0; n < points.size(); ++n) {
        const Vector3 &p = positions[n];

        if (!std::isfinite(p.x) ||
            !std::isfinite(p.y) ||
            !std::isfinite(p.z) ||
            p.x < 0 || p.y < 0 || p.z < 0 ||
            p.x >= size.x - 1 ||
            p.y >= size.y - 1 ||
            p.z >= size.z - 1) {
            output[n] = unknown;
            continue;
        }

        const int64_t x = static_cast<int64_t>(p.x);
        const int64_t y = static_cast<int64_t>(p.y);
        const int64_t z = static_cast<int64_t>(p.z);

        const float fx = float(p.x - x);
        const float fy = float(p.y - y);
        const float fz = float(p.z - z);

        const int64_t i =
            z * stride_z + x * stride_x + y;

        const float a = interpolate(
            data[i],
            data[i + stride_x],
            fx
        );

        const float b = interpolate(
            data[i + 1],
            data[i + stride_x + 1],
            fx
        );

        const float d = interpolate(
            data[i + stride_z],
            data[i + stride_z + stride_x],
            fx
        );

        const float e = interpolate(
            data[i + stride_z + 1],
            data[i + stride_z + stride_x + 1],
            fx
        );

        output[n] = interpolate(
            interpolate(a, b, fy),
            interpolate(d, e, fy),
            fz
        );
    }

    return results;
}

}
