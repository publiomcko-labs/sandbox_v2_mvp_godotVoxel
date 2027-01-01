#pragma once
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/classes/ref.hpp>
#include "clean_hydraulics/spill_level.hpp"
#include <memory>
#include "clean_hydraulics/surface_basin.hpp"
#include "clean_hydraulics/implicit_basin_view.hpp"
#include "clean_hydraulics/implicit_storage_revision.hpp"
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float64_array.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/vector3i.hpp>
#include <godot_cpp/variant/vector2i.hpp>
#include <godot_cpp/variant/vector3.hpp>
namespace godot {
class DomainSnapshotProbe : public RefCounted {
    GDCLASS(DomainSnapshotProbe, RefCounted)
    std::shared_ptr<sandbox::clean_hydraulics::IncrementalProbe> session_;
    std::shared_ptr<sandbox::clean_hydraulics::SpillLevel> spill_level_;
    sandbox::clean_hydraulics::TickPoint spill_seed_{};
    std::unique_ptr<sandbox::clean_hydraulics::SurfaceBasin> surface_;
    std::unique_ptr<sandbox::clean_hydraulics::ImplicitBasin> implicit_;
    bool implicit_partitioned_=false;
    Vector3i water_origin_{},water_size_{};
    int64_t implicit_revision_=-1,implicit_generation_=0;
    std::unique_ptr<sandbox::clean_hydraulics::implicit_view::WaterModel> water_model_;
    std::unique_ptr<sandbox::clean_hydraulics::ImplicitStorageRevision> editable_storage_;
    int64_t surface_revision_=-1,surface_generation_=0;
    bool draining_ = false;
    bool adaptive_ = false;
protected:
    static void _bind_methods();
public:
    std::shared_ptr<const sandbox::clean_hydraulics::IncrementalProbe> publication_probe() const { return adaptive_ ? nullptr : session_; }
    std::shared_ptr<const sandbox::clean_hydraulics::SpillLevel> spill_level_snapshot() const { return !draining_ ? spill_level_ : nullptr; }
    std::shared_ptr<const sandbox::clean_hydraulics::IncrementalProbe> spill_probe_snapshot() const { return spill_level_&&!draining_ ? session_ : nullptr; }
    sandbox::clean_hydraulics::TickPoint spill_seed() const { return spill_seed_; }
    Dictionary begin_implicit(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3 seed,int64_t ceiling);
    Dictionary begin_implicit_cut(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3 seed,int64_t ceiling,Vector2i bank_z,int64_t minimum);
    Dictionary begin_implicit_sections(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3 seed,int64_t ceiling,const PackedFloat64Array& sections,double terminal_m=std::numeric_limits<double>::quiet_NaN());
    Dictionary step_implicit(int64_t revision,int64_t generation,int64_t budget,int64_t time_us);
    bool extend_implicit(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation);
    Dictionary implicit_geometry_page(int64_t revision,int64_t generation,int64_t cursor,int64_t budget)const;
    Dictionary implicit_profile(int64_t revision,int64_t generation)const;
    Ref<DomainSnapshotProbe> implicit_water_model(int64_t revision,int64_t generation)const;
    Ref<DomainSnapshotProbe> implicit_editable_model(int64_t revision,int64_t generation)const;
    Ref<DomainSnapshotProbe> implicit_network_model(int64_t revision,int64_t generation)const;
    Ref<DomainSnapshotProbe> network_edit_copy(int64_t revision,int64_t generation)const;
    bool network_sync_water(int64_t revision,int64_t generation);
    Dictionary network_partition_models(int64_t revision,int64_t generation)const;
    Dictionary network_cap_family_patch(const Array& children,const PackedInt64Array& stocks,const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3i dirty_lo,Vector3i dirty_hi,const PackedByteArray& slab_bytes,Vector3i slab_origin,Vector3i slab_size)const;
    Dictionary network_rejoin_models(const Array& children,const PackedInt64Array& stocks,const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3i dirty_lo,Vector3i dirty_hi)const;
    Dictionary network_wet_saddle_patch(const Array& children,const PackedInt64Array& stocks,const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3i dirty_lo,Vector3i dirty_hi)const;
    Dictionary network_storage_patch(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3i dirty_lo,Vector3i dirty_hi,int64_t stock_ml);
    Dictionary network_cut_receipts(int64_t revision,int64_t generation)const;
    bool network_rebase_disjoint(Vector3i lo,Vector3i hi,int64_t revision,int64_t generation);
    Dictionary storage_profile(int64_t revision,int64_t generation)const;
    Dictionary storage_patch(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3i dirty_lo,Vector3i dirty_hi,int64_t stock_ml=-1,bool resolve_partition=false,bool reconcile_cuts=false,bool reconcile_banks=false,bool reconcile_outlets=false);
    Dictionary storage_patch_extended(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3i dirty_lo,Vector3i dirty_hi,const PackedByteArray& slab_bytes,Vector3i slab_origin,Vector3i slab_size,int64_t stock_ml=-1,bool resolve_partition=false);
    Dictionary storage_disjoint(Vector3i dirty_lo,Vector3i dirty_hi,int64_t revision,int64_t generation);
    Dictionary storage_section(int64_t revision,int64_t generation,double height)const;
    Dictionary water_profile(int64_t revision,int64_t generation)const;
    Dictionary water_section(int64_t revision,int64_t generation,double height)const;
    bool water_contains(int64_t revision,int64_t generation,Vector3 point)const;
    bool water_covers(int64_t revision,int64_t generation,Vector3 point)const;
    Ref<DomainSnapshotProbe> water_coalesce(const Ref<DomainSnapshotProbe>& a,const Ref<DomainSnapshotProbe>& b,int64_t upper)const;
    bool water_retains_wet_connection(const Ref<DomainSnapshotProbe>& old,double old_head,double new_head)const;
    bool water_overlaps(const Ref<DomainSnapshotProbe>& other)const;
    const sandbox::clean_hydraulics::implicit_view::WaterModel* water_model_read()const{return implicit_partitioned_ ? nullptr : water_model_.get();}
    int64_t water_revision()const{return implicit_revision_;}
    int64_t water_generation()const{return implicit_generation_;}
    Dictionary begin_surface(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3i seed,int64_t ceiling);
    Dictionary step_surface(int64_t revision,int64_t generation,int64_t budget,int64_t time_us);
    Dictionary surface_cells(int64_t revision,int64_t generation,bool profile)const;
    bool surface_contains(Vector3i point,int64_t revision,int64_t generation)const;
    Dictionary preview_discovery_cells(int64_t revision,int64_t generation,int64_t limit) const;
    Dictionary spill_preview_mouths(int64_t revision,int64_t generation,int64_t cursor,int64_t budget) const;
    Dictionary spill_preview_profile(int64_t revision,int64_t generation) const;
    Dictionary preview_section(const PackedByteArray& bytes,Vector3i origin,Vector3i size,Vector3i anchor,int64_t axis,int64_t revision,int64_t generation) const;
    bool spill_component_may_overlap(Vector3i lo,Vector3i hi,int64_t revision,int64_t generation) const;
    bool raise_spill_level(int64_t ceiling,int64_t revision,int64_t generation);
    Dictionary begin_session(const PackedByteArray& bytes, Vector3i origin, Vector3i size, int64_t revision, Vector3i seed_ticks, Vector3i envelope_hi, int64_t ceiling_ticks, bool prove_shell=false, bool adaptive=false, bool witness=false, bool clip_free_at_ceiling=false,bool compact_lab=false);
    Dictionary step_adaptive(Vector3i allowed_lo, Vector3i allowed_hi, int64_t revision, bool available, int64_t budget, int64_t time_us);
    Dictionary step_spill_level(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,bool available,int64_t budget);
    Dictionary spill_chain(Vector3i target,int64_t revision,int64_t generation,bool available) const;
    Dictionary spill_tile(int64_t index,int64_t revision,int64_t generation) const;
    bool begin_growth(const PackedByteArray& bytes, Vector3i origin, Vector3i size, int64_t revision);
    Dictionary step_growth(int64_t revision,bool available,int64_t budget,int64_t time_us);
    Dictionary step_session(int64_t revision, bool available, int64_t budget, int64_t time_us);
    void cancel_session();
    Dictionary drain_session(int64_t budget, int64_t time_us);
    Dictionary inspect(const PackedByteArray& bytes, Vector3i origin, Vector3i size, bool available, int64_t revision, int64_t current, Vector3i seed_ticks, Vector3i envelope_lo, Vector3i envelope_hi, int64_t ceiling_ticks, int64_t budget) const;
};
}
