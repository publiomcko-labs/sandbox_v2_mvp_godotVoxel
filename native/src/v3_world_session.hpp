#pragma once
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/vector3i.hpp>
#include <memory>
#include <cstdint>

namespace godot {
class WorldBootstrap;
class DomainSnapshotProbe;
class V3WorldSession : public RefCounted {
    GDCLASS(V3WorldSession, RefCounted)
    struct State;
    std::unique_ptr<State> state_;
    String last_error_;
    bool open_impl(const String &first_party,const String &external,const String &world_root,
                   const String &world_id,int64_t seed,const String &geology_root,const String &profile,
                   const String &cave_root,const String &cave_profile);
    String submit_impl(WorldBootstrap *world,int64_t command,const Vector3 &center,bool add,double radius,int slot);
protected:
    static void _bind_methods();
public:
    V3WorldSession();
    ~V3WorldSession() override;
    bool open(const String &first_party, const String &external, const String &world_root,
              const String &world_id, int64_t seed);
    bool open_geology(const String &first_party,const String &external,const String &world_root,
                      const String &world_id,int64_t seed,const String &geology_root,const String &profile);
    bool open_caves(const String &first_party,const String &external,const String &world_root,
                    const String &world_id,int64_t seed,const String &geology_root,const String &profile,
                    const String &cave_root,const String &cave_profile);
    String get_geology_json() const;
    String get_cave_json() const;
    String submit_material(WorldBootstrap *world,int64_t command,const Vector3 &center,bool add,double radius,const String &material_id);
    bool bind_world(WorldBootstrap *world);
    String get_last_error() const;
    String get_world_path() const;
    Array get_content_ids() const;
    int64_t get_fluid_id(const String &id) const;
    Dictionary get_fluid_properties(int64_t id) const;
    String get_record_json(const String &id) const;
    Dictionary get_state() const;
    Dictionary get_scout_session_state() const;
    Dictionary inspect_scout_motion() const;
    Dictionary get_spill_catalogue(int64_t revision,int64_t generation) const;
    bool begin_spill_assessment(DomainSnapshotProbe* probe,Dictionary spec,Array declarations,int64_t revision,int64_t generation,int64_t serial,int64_t material,int64_t owner);
    Dictionary advance_spill_assessment(Callable capture,Callable current,Callable retain,Callable live,int64_t serial,int64_t budget);
    void retire_spill_assessment();
    Dictionary drain_spill_assessment(Callable release,int64_t limit);
    bool prepare_unpublished_spill_epoch(int64_t revision,int64_t generation);
    bool prepare_empty_hydraulic_preview_epoch(int64_t revision,int64_t generation);
    Dictionary inspect_unpublished_spill_segment(Vector3 from,Vector3 to,int64_t revision,int64_t generation) const;
    Dictionary inspect_scout_segment(Vector3 from,Vector3 to,int64_t source,int64_t material,int64_t revision) const;
    Dictionary inspect_scout_domain(int64_t owner,int64_t height) const;
    Dictionary inspect_scout_stock(int64_t owner,int64_t material) const;
    bool begin_scout_recovery(Callable current);
    bool finish_scout_recovery(Callable current);
    void abort_scout_recovery();
    int64_t recertify_scout_domain(int64_t owner,Callable capture,Callable current,int64_t limit);
    int64_t restore_scout_intent(int64_t intent,int64_t mouth,Callable capture,Callable current,Callable retain);
    bool observe_scout_session(int64_t generation);
    Dictionary advance_scout_publication(Callable capture,Callable current,int64_t limit);
    Dictionary step_scout_job(Callable capture,Callable current,Callable retain,int64_t owner);
    Dictionary drain_scout_session(Callable release,int64_t limit,bool retire);
    bool begin_scout_scan(int64_t source,Vector3i lo,Vector3i hi,int64_t owner,int64_t generation);
    Dictionary step_scout_scan(Callable capture,Callable current,Callable retain,int64_t limit);
    Dictionary prepare_hybrid_mouth(int64_t index,int64_t material,double speed,Callable capture,Callable current,Callable retain);
    int64_t submit_scout_mouth(int64_t index,int64_t material,double speed,Callable capture,Callable current,Callable retain);
    int64_t begin_scout_publication(DomainSnapshotProbe* probe,int64_t generation);
    int64_t admit_scout_stock(int64_t command,int64_t owner,int64_t material,int64_t volume,int64_t generation);
    String submit(WorldBootstrap *world, int64_t command, const Vector3 &center,
                  bool add, double radius);
    Dictionary peek_terrain_event() const;
    bool ack_terrain_event(int64_t revision);
    bool update_interest(const Vector3 &position);
    int64_t advance_ticks(int64_t elapsed_ns, int64_t budget);
    bool finish(bool terrain_saved, bool rocks_saved);
};
}
