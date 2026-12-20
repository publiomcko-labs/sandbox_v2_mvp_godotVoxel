# GEO7-A — auditoria parcial (2026-12-20)

Baseline Voxel Tools 2ac9f5f8a8219bf499314cc0fad54ffc47df908f; Godot ed1daf0bf001b61586d9930840f2f1394092c079.

## Autoridade
edition/voxel_tool_lod_terrain.cpp:31-34 delegates is_area_editable to storage.is_area_loaded. storage/voxel_data.cpp:537 checks LOD0 map presence in streaming mode, clipped bounds, otherwise full_load_completed. Placeholder without buffer can be available. GEO must separately reject out-of-bounds regions.

## Mutation audit
storage/voxel_data.h:190-205 try_set_block inserts under map write lock; callback on existing block. cpp:290 writable buffer insertion; :676 pre_generate_box insertion; :954 mip propagation insertion (verify LOD constraints); :1029 unload_blocks; :1247 unview_area removes on zero viewers; :85-106 reset_maps; :109-149 bounds/generator/format/stream/streaming/full-load settings. Update task inserts empty blocks. apply_data_block_response inserts loaded blocks. Clipbox internal loaded queue is not complete. Need audit indirect map mutation helpers and settings callers before claiming complete coverage.

## Proposed contract
Bounded native journal of LOD0 dirty blocks plus global invalidation marker, monotonic generation, overflow fail-closed. Preserve unload/reload invalidation even if final availability unchanged. Publish mutation under appropriate synchronization; no Godot callbacks under storage locks. Main thread drains bounded batches; reverse dependency index handles roots crossing block boundaries; pending or concurrent changes must block stale candidate use. SDF recertification after change, no polling of idle roots. Exact concurrency linearization and API to be finalized before patch. Generic geometry, no fluid-specific code.

## Build audit
Sandbox bootstrap downloads verified prebuilt editor, not engine source. Pinned Voxel Tools .github/workflows/windows.yml uses Godot 4.7.2-stable, module checkout modules/voxel, Python 3.x, scons/pywin32, ANGLE chromium/6601.2 static x64 MSVC release, misc/scripts/install_d3d12_sdk_windows.py, flags verbose=yes warnings=extra voxel_werror=yes strict_checks=yes platform=windows tests=no target=editor dev_build=no precision=single production=yes cache_path=... cache_limit=4 angle_libs=... d3d12=yes. Workflow is evidence of upstream recipe, not proof of exact release binary provenance. Preserve original editor/API/DLL; isolated source and build cache. Previous proposed setup script is provisional, not approved for execution.

## Remaining
Audit map helpers, settings callers and update task synchronization; finalize event API, generation fence, overflow protocol and reproducible patch/build script. GEO7-A remains open; no source patch or local build authorized yet.
