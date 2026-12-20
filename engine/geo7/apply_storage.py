from pathlib import Path
import subprocess
import sys

root = Path(sys.argv[1]).resolve()
base = "2ac9f5f8a8219bf499314cc0fad54ffc47df908f"
def git(*args):
    return subprocess.check_output(["git", "-C", str(root), *args], text=True).strip()
if git("rev-parse", "HEAD") != base or git("status", "--porcelain"):
    raise SystemExit("Expected clean pinned Voxel Tools checkout")
changes = {}
def replace(path, old, new):
    p = root / path
    s = changes.get(p, p.read_text(encoding="utf-8"))
    if s.count(old) != 1:
        raise RuntimeError(f"Anchor mismatch: {path}: {old}")
    changes[p] = s.replace(old, new, 1)

h = "storage/voxel_data_map.h"
c = "storage/voxel_data_map.cpp"
d = "storage/voxel_data.h"
v = "storage/voxel_data.cpp"
replace(h, '#include "voxel_format.h"', '#include "voxel_format.h"\n#include "geo7_availability_journal.hpp"\n#include <optional>')
replace(h, 'VoxelDataMap();', '''using GeoJournal = geo7::Journal<>;
    void attach_geo_journal(GeoJournal *journal) { _geo_journal = journal; }
    VoxelDataMap();''')
replace(h, 'pre_delete(it->second);', 'auto geo_guard = geo_mutation(bpos);\n\t\t\tpre_delete(it->second);')
replace(h, 'unsigned int _lod_index = 0;', '''GeoJournal *_geo_journal = nullptr;
    std::optional<GeoJournal::Mutation> geo_mutation(Vector3i p, bool global = false) {
        if (_geo_journal == nullptr) return std::nullopt;
        return std::optional<GeoJournal::Mutation>(std::in_place, *_geo_journal,
            GeoJournal::Block{p.x, p.y, p.z}, global);
    }
    unsigned int _lod_index = 0;''')
replace(c, 'VoxelDataBlock &map_block = _blocks_map[bpos];\n\tmap_block = VoxelDataBlock(buffer, _lod_index);', 'auto geo_guard = geo_mutation(bpos);\n\tVoxelDataBlock &map_block = _blocks_map[bpos];\n\tmap_block = VoxelDataBlock(buffer, _lod_index);')
replace(c, 'VoxelDataBlock &map_block = _blocks_map[bpos];\n\t\tmap_block = VoxelDataBlock(buffer, _lod_index);', 'auto geo_guard = geo_mutation(bpos);\n\t\tVoxelDataBlock &map_block = _blocks_map[bpos];\n\t\tmap_block = VoxelDataBlock(buffer, _lod_index);')
replace(c, 'block->set_voxels(buffer);', 'auto geo_guard = geo_mutation(bpos);\n\t\tblock->set_voxels(buffer);')
replace(c, '_blocks_map[bpos] = block;', 'auto geo_guard = geo_mutation(bpos);\n\t_blocks_map[bpos] = block;')
replace(c, 'VoxelDataBlock &map_block = _blocks_map[bpos];\n\t\tmap_block = VoxelDataBlock(_lod_index);', 'auto geo_guard = geo_mutation(bpos);\n\t\tVoxelDataBlock &map_block = _blocks_map[bpos];\n\t\tmap_block = VoxelDataBlock(_lod_index);')
replace(c, 'block->clear_voxels();', 'auto geo_guard = geo_mutation(bpos);\n\t\tblock->clear_voxels();')
replace(c, '_blocks_map.clear();', 'auto geo_guard = geo_mutation(Vector3i(), true);\n\t_blocks_map.clear();')
replace(d, '#include "voxel_data_map.h"', '#include "voxel_data_map.h"\n#include <atomic>')
replace(d, 'FixedArray<Lod, constants::MAX_LOD> _lods;', 'VoxelDataMap::GeoJournal _geo_journal;\n\tFixedArray<Lod, constants::MAX_LOD> _lods;')
replace(d, 'bool _streaming_enabled = true;', 'std::atomic<bool> _streaming_enabled{true};')
replace(d, 'bool _full_load_completed = false;', 'std::atomic<bool> _full_load_completed{false};')
replace(v, 'VoxelData::VoxelData() {}', 'VoxelData::VoxelData() { _lods[0].map.attach_geo_journal(&_geo_journal); }')
for anchor in ['_lod_count = p_lod_count;', '_bounds_in_voxels = bounds;', '_generator = generator;', '_format = format;', '_stream = stream;', '_streaming_enabled = enabled;', '_full_load_completed = complete;']:
    replace(v, anchor, 'VoxelDataMap::GeoJournal::Mutation geo_guard(_geo_journal, {0,0,0}, true);\n\t'+anchor)
replace(v, 'void VoxelData::reset_maps_no_settings_lock() {', 'void VoxelData::reset_maps_no_settings_lock() {\n\tVoxelDataMap::GeoJournal::Mutation geo_guard(_geo_journal, {0,0,0}, true);')
replace(v, 'blocks_box.for_each_cell_zxy([&lod](const Vector3i bpos) {', 'blocks_box.for_each_cell_zxy([&lod, this, lod_index](const Vector3i bpos) {')
replace(v, '\\t\\t\\tblock->clear_voxels();', '\\t\\t\\tstd::optional<VoxelDataMap::GeoJournal::Mutation> geo_guard;\\n\\t\\t\\tif (lod_index == 0 && block->has_voxels()) geo_guard.emplace(_geo_journal, VoxelDataMap::GeoJournal::Block{bpos.x,bpos.y,bpos.z});\\n\\t\\t\\tblock->clear_voxels();')
journal = root / "storage/geo7_availability_journal.hpp"
if journal.exists():
    raise RuntimeError("Journal already exists")
changes[journal] = Path(__file__).with_name("availability_journal.hpp").read_text(encoding="utf-8")
for p, s in changes.items():
    p.write_text(s, encoding="utf-8", newline="\n")
print("GEO7_B2_APPLIED", len(changes))
