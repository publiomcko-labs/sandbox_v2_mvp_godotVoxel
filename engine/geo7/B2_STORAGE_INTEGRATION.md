# GEO7-B2 storage integration specification
Pinned module: 2ac9f5f8a8219bf499314cc0fad54ffc47df908f.

Use a nullable journal pointer on VoxelDataMap, attached only by VoxelData constructor to _lods[0]. Declare journal before _lods so map destruction precedes journal destruction. Optional RAII mutation guard must not allocate. Do not change standalone maps or higher LOD behavior.

Guard actual insertion in create_default_block, set_block_buffer, set_empty_block; guard set_block assignment and actual remove_block erase. Guard overwrite of existing buffers conservatively until cache-only equivalence is proven. Guard clear with global marker. No event on rejected duplicate. Keep guards within existing spatial/map lock scope; no new storage lock acquisition from journal. Global guards span reset_maps_no_settings_lock, set_lod_count mutation, bounds, generator, stream, format and streaming/full-load changes. Nested guards are permitted. Convert streaming/full-load bools to atomic bool; verify all uses compile. Avoid treating unchanged flag writes as events only if serialized compare/update is safe.

Audit direct VoxelDataBlock buffer replacements (try_set_block callback, generated cache materialization, modifier invalidation) before claiming full SDF-change coverage. Presence-only changes and content changes are distinct; WorldCore edits retain revision authority. External modifiers/generator mutations must be excluded or globally invalidated.

B2 is not complete until a reproducible patch is produced and reviewed against pinned sources. B1 tests still pending. No engine compilation or local changes authorized in this substep.
