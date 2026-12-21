#pragma once
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <memory>
#include <cstdint>

namespace godot {
class WorldBootstrap;
class V3WorldSession : public RefCounted {
    GDCLASS(V3WorldSession, RefCounted)
    struct State;
    std::unique_ptr<State> state_;
    String last_error_;
    bool open_impl(const String &first_party,const String &external,const String &world_root,
                   const String &world_id,int64_t seed,const String &geology_root,const String &profile,
                   const String &cave_root,const String &cave_profile,
                   const String &fluid_root,const String &fluid_profile);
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
    bool open_dfl(const String &first_party,const String &external,const String &world_root,
                  const String &world_id,int64_t seed,const String &geology_root,const String &profile,
                  const String &cave_root,const String &cave_profile,
                  const String &fluid_root,const String &fluid_profile);
    // Experimental RPL2 (isolated from ED-DFL transport).
    bool enable_rpl2(WorldBootstrap *world);
    Dictionary rpl2_step(WorldBootstrap *world,int64_t elapsed_ns);
    Dictionary rpl2_snapshot(bool detailed=false) const;
    Dictionary rfc123_status(bool seal=false) const;
    void rfc123_frame(int64_t snapshot_us,int64_t visual_us,int64_t frame_us,int64_t ticks) const;
    Dictionary rpl3_surface_cells(const String &owner) const;
    PackedFloat32Array rpl3_batch_probe(
        WorldBootstrap *world,const PackedVector3Array &points) const;
    // SCOUT2 shadow: read-only replay of RPL basins/openings through the scout graph.
    Dictionary scout_shadow_probe(WorldBootstrap *world) const;
    Dictionary scout_twin_step(WorldBootstrap *world);
    bool scout_substitute_enabled() const;
    Dictionary scout_snapshot(WorldBootstrap *world);
    Dictionary scout_twin_extrapolate(WorldBootstrap *world,double seconds,double every_s);
    bool rpl2_enabled() const;
    bool enable_dfl3(WorldBootstrap *world);
    bool dfl4_enable_domains(bool enabled);
    Dictionary dfl3_step(WorldBootstrap *world,int64_t elapsed_ns);
    Dictionary dfl3_snapshot() const;
    // Read-only, revision-pinned terrain authority for camera/visual
    // evidence; UNKNOWN is never inferred to be air.
    Dictionary dfl4_sdf_probe(WorldBootstrap *world,const Vector3 &position) const;
    bool dfl3_has_flow() const;
    bool dfl3_set_gate(const String &owner,bool open);
    String get_fluid_json() const;
    String get_geology_json() const;
    String get_cave_json() const;
    String submit_material(WorldBootstrap *world,int64_t command,const Vector3 &center,bool add,double radius,const String &material_id);
    bool bind_world(WorldBootstrap *world);
    String get_last_error() const;
    String get_world_path() const;
    Array get_content_ids() const;
    String get_record_json(const String &id) const;
    Dictionary get_state() const;
    String submit(WorldBootstrap *world, int64_t command, const Vector3 &center,
                  bool add, double radius);
    Dictionary peek_terrain_event() const;
    bool ack_terrain_event(int64_t revision);
    bool update_interest(const Vector3 &position);
    int64_t advance_ticks(int64_t elapsed_ns, int64_t budget);
    bool finish(bool terrain_saved, bool rocks_saved);
};
}
