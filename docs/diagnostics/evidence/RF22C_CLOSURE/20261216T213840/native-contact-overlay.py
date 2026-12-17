from pathlib import Path

ROOT = Path(__file__).resolve().parents[5]
SOURCE = ROOT / "native/src/v3_world_session.cpp"
OUT = Path(__file__).resolve().parent
NEEDLE = "    const auto revision=state_->core->revision();\n    RevisionedVoxelProbe probe(world,revision);"
BRANCH = r'''    const auto revision=state_->core->revision();
    RevisionedVoxelProbe probe(world,revision);
    if(OS::get_singleton()->get_environment("RF22C_CONTACT_DIAGNOSTIC")=="1") {
        using namespace sandbox::rpl;
        Basin basin;basin.anchor={104.0,6.0,27.0};basin.bottom_m=6.0;
        basin.spacing_m=0.375;basin.g20.initialized=true;
        basin.geometry.capacity={{6.0,0},{6.2,1800},{6.8,7200}};
        basin.geometry.slices.push_back({6.2,1800,{{104.0,27.0}}});
        basin.geometry.slices.push_back({6.8,7200,{{104.0,27.0}}});
        index_certified_basin(basin);
        const Capacity physical({{6.0,0},{6.2,1800},{6.8,7200}});
        const double head=physical.head(99);
        Parcel body;body.position_m={position.x,position.y,position.z};
        body.half_axes_m={0.08258889836,0.035,0.08258889836};body.litres=1;
        std::size_t contact_sdf_queries=0;
        auto sampler=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            ++contact_sdf_queries;
            double sdf=0;
            if(!probe.sample({p.x,p.y,p.z},rev,sdf))return std::nullopt;
            return sdf;
        };
        const std::array<Vec3,5> preflight={{
            {104.0,head-r14::g20_cut_margin,27.0},
            {104.0,head+r14::g20_cut_margin,27.0},
            {104.0,6.007,27.0},{104.0,6.035,27.0},
            {104.0,6.199,27.0}}};
        double min_clearance=std::numeric_limits<double>::infinity();
        bool preflight_known=true;
        for(const auto& p:preflight){double value=0;
            if(!probe.sample({p.x,p.y,p.z},revision,value))preflight_known=false;
            else min_clearance=std::min(min_clearance,value);
        }
        result["geometry_preflight_known"]=preflight_known;
        result["geometry_preflight_min_sdf_m"]=min_clearance;
        result["geometry_preflight_points"]=static_cast<int>(preflight.size());
        G20ContactEvidence positive_evidence;
        const bool accepted=preflight_known && min_clearance>r14::g20_cut_margin &&
            g20_parcel_contact(basin,body,head,revision,sampler,&positive_evidence);
        result["contact_positive"]=accepted;
        result["contact_reason"]=static_cast<int>(positive_evidence.reason);
        result["contact_probes"]=static_cast<int64_t>(positive_evidence.probes);
        result["head_m"]=head;result["C_head_litres"]=physical.volume_at(head);
        result["first_slice_m"]=basin.geometry.slices.front().head;
        result["first_slice_excluded_by_head_plus_015"]=
            basin.geometry.slices.front().head>head+0.15;
        G20ContactEvidence empty_evidence;
        result["empty_head_accepted"]=g20_parcel_contact(
            basin,body,basin.bottom_m,revision,sampler,&empty_evidence);
        result["empty_head_reason"]=static_cast<int>(empty_evidence.reason);
        G20ContactEvidence unknown_evidence;
        result["stale_revision_accepted"]=g20_parcel_contact(
            basin,body,head,revision+1,sampler,&unknown_evidence);
        result["stale_revision_reason"]=static_cast<int>(unknown_evidence.reason);
        Basin below_bed=basin;below_bed.bottom_m=5.0;
        below_bed.geometry.slices.clear();below_bed.connected_index.clear();
        below_bed.geometry.slices.push_back({5.2,40,{{104.0,27.0}}});
        below_bed.geometry.slices.push_back({5.8,160,{{104.0,27.0}}});
        index_certified_basin(below_bed);
        Parcel unsupported=body;unsupported.position_m.y=5.035;
        G20ContactEvidence bed_evidence;
        result["below_bed_accepted"]=g20_parcel_contact(
            below_bed,unsupported,5.005,revision,sampler,&bed_evidence);
        result["below_bed_reason"]=static_cast<int>(bed_evidence.reason);
        result["native_contact_sdf_queries"]=static_cast<int64_t>(contact_sdf_queries);
        result["rpl2_step_calls"]=0;result["hydraulic_consumer_called"]=false;
        result["synthetic_body_inserted_in_hydraulic_runtime"]=false;
        result["revision"]=static_cast<int64_t>(revision);
        return result;
    }
'''
raw = SOURCE.read_text(encoding="utf-8-sig")
if raw.count(NEEDLE) != 1:
    raise SystemExit("unexpected dfl4_sdf_probe insertion point")
if "#include <godot_cpp/classes/os.hpp>" not in raw:
    raw = raw.replace("#include <godot_cpp/classes/voxel_lod_terrain.hpp>",
                      "#include <godot_cpp/classes/os.hpp>\n#include <godot_cpp/classes/voxel_lod_terrain.hpp>", 1)
patched = raw.replace(NEEDLE, BRANCH, 1)
(OUT / "v3_world_session.diagnostic.cpp").write_text(patched, encoding="utf-8")
(OUT / "native-contact-overlay.diff").write_text(
    "Only the disposable R1 clone's dfl4_sdf_probe branch is extended.\n"
    "Production native/src/v3_world_session.cpp remains unchanged.\n",
    encoding="utf-8")
print("overlay bytes", len(patched.encode("utf-8")))
