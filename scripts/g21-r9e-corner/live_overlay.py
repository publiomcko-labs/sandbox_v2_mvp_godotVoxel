"""Apply read-only R9-E2 diagnostic overlay to the immutable R9-D checkout.
No production source is committed or fluid algorithm changed.
"""
import hashlib,json,pathlib,subprocess,sys
root=pathlib.Path(sys.argv[1]).resolve()
expected="1d3cd00c2d1d55a264ae44be2cefb3232cc17965"
def git(*args):
    return subprocess.check_output(["git","-c","safe.directory="+root.as_posix(),"-C",str(root),*args],text=True).strip()
assert git("rev-parse","HEAD")==expected
assert not git("status","--porcelain","--untracked-files=no")
changed={}
def edit(path,blob,replace):
    assert git("rev-parse","HEAD:"+path)==blob,path
    assert git("diff","--",path)=="",path
    p=root/path
    old=p.read_text(encoding="utf-8")
    new=replace(old)
    assert old!=new,path
    p.write_text(new,encoding="utf-8",newline="\n")
    changed[path]={"original_blob":blob,"overlay_sha256":hashlib.sha256(p.read_bytes()).hexdigest()}
def once(s,a,b):
    assert s.count(a)==1,a
    return s.replace(a,b)
def native(s):
    anchor='            item["g20_capacity_operational_litres"]=static_cast<int64_t>(operational_capacity);'
    return once(s,anchor,anchor+'''
            // R9-E2 overlay only: exact local installed lattice, no mutation.
            // Window contains the recorded R9-D corner; absent cells are
            // meaningful only when this complete, non-dirty receipt is valid.
            if(detailed){
                Dictionary local;
                local["schema"]="r9e_local_owner_lattice_v1";
                local["owner"]=String::utf8(id.c_str());
                local["anchor"]=Vector3(b.anchor.x,b.anchor.y,b.anchor.z);
                local["spacing_m"]=b.spacing_m;
                local["bottom_m"]=b.geometry.bottom_m;
                local["owned_top_m"]=sandbox::rpl::g21_wet_owned_top(b);
                local["head_m"]=reservoir.head();
                local["revision"]=static_cast<int64_t>(b.revision);
                local["generation"]=static_cast<int64_t>(b.surface_generation);
                local["dirty"]=simulation.basin_dirty(id);
                local["adaptive"]=b.g20.initialized;
                local["certified"]=b.geometry.certified();
                local["admission_litres"]=static_cast<int64_t>(sandbox::rpl::g21_admission_limit(b,reservoir));
                local["storage_litres"]=static_cast<int64_t>(operational_capacity);
                local["pending_external_crest_m"]=std::isfinite(b.g21_pending_external_sill_m)?
                    b.g21_pending_external_sill_m:0.0;
                local["pending_external_crest_known"]=std::isfinite(b.g21_pending_external_sill_m);
                constexpr double x_min=117.,x_max=125.,z_min=44.,z_max=52.;
                local["window_min_xz"]=Vector2(x_min,z_min);
                local["window_max_xz"]=Vector2(x_max,z_max);
                Array cells;
                Array bands;
                bool complete=b.g20.initialized&&b.geometry.certified()&&
                    !simulation.basin_dirty(id)&&std::isfinite(b.spacing_m)&&b.spacing_m>0;
                if(complete){
                    const double spacing=b.spacing_m;
                    const int x0=static_cast<int>(std::floor((x_min-b.anchor.x)/spacing-.5));
                    const int x1=static_cast<int>(std::ceil((x_max-b.anchor.x)/spacing+.5));
                    const int z0=static_cast<int>(std::floor((z_min-b.anchor.z)/spacing-.5));
                    const int z1=static_cast<int>(std::ceil((z_max-b.anchor.z)/spacing+.5));
                    local["index_min"]=Vector2i(x0,z0);
                    local["index_max"]=Vector2i(x1,z1);
                    if(x1-x0>128||z1-z0>128||b.geometry.slices.size()>512)complete=false;
                    else{
                        double low=b.geometry.bottom_m;
                        for(std::size_t i=0;i<b.geometry.slices.size();++i){
                            const double high=b.geometry.slices[i].head;
                            Array band;band.push_back(low);band.push_back(high);bands.push_back(band);
                            for(int ix=x0;ix<=x1;++ix)for(int iz=z0;iz<=z1;++iz){
                                if(!b.connected_index.contains({ix,static_cast<int>(i),iz}))continue;
                                Array cell;cell.push_back(ix);cell.push_back(static_cast<int>(i));cell.push_back(iz);
                                cells.push_back(cell);
                            }
                            low=high;
                        }
                    }
                }
                local["complete"]=complete;
                local["bands"]=bands;
                local["connected_cells"]=cells;
                item["r9e_local_owner_lattice"]=local;
            }''')
def harness(s):
    s=once(s,"const SEARCH_END:float=882.75","const SEARCH_END:float=510.0")
    anchor='        if event_sim<0 and sim<=SEARCH_END+EPS:'
    s=once(s,anchor,'''        # Capture exact live installed lattice before drawing or another tick.
        # Geometry match uses region and original corner, not historical owner ID.
        if not owner.is_empty():
            for mouth:Dictionary in s.get("openings",[]):
                if String(mouth.get("source",""))!=String(owner.get("id","")):
                    continue
                if String(mouth.get("seal_reason",""))!="CORE_BIRTH_SOLID":
                    continue
                var at:Vector3=mouth.get("exit",Vector3.ZERO)
                if Vector2(at.x,at.z).distance_to(Vector2(121.6049,48.63719))>0.5:
                    continue
                var oid:String=String(mouth.get("id",""))
                if int(s.get("survey_reasons",{}).get("g21_r9_pose_attempt:"+oid,0))<1:
                    continue
                var detail:Dictionary=runtime.session.rpl2_snapshot(true)
                var source:Dictionary=_basin(detail,String(owner["id"]))
                var lattice:Dictionary=source.get("r9e_local_owner_lattice",{})
                if not bool(lattice.get("complete",false)):
                    _write_json("r9e-seal-snapshot.json",detail)
                    _finish("R9E_LOCAL_LATTICE_INCOMPLETE",23)
                    return
                var camera:Camera3D=root.get_camera_3d()
                var camera_receipt:Dictionary={}
                if camera!=null:
                    camera_receipt={"position":camera.global_position,"transform":camera.global_transform,"fov":camera.fov}
                _write_json("r9e-event.json",{"sim_s":sim,"owner":owner["id"],"mouth":oid,"camera":camera_receipt,
                    "revision":detail.get("revision"),"head_m":source.get("head_m"),"generation":source.get("surface_generation"),
                    "admission_litres":lattice.get("admission_litres"),"ledger_exact":detail.get("ledger_exact")})
                _write_json("r9e-seal-snapshot.json",detail)
                _sample(detail,source,"r9e_seal")
                _write_json("end-snapshot.json",detail)
                print("R9E_SEAL_CAPTURED sim=",sim," mouth=",oid," cells=",lattice.get("connected_cells",[]).size())
                await _capture("end",detail)
                _finish("R9E_SEAL_CAPTURED",0)
                return
'''+anchor)
    s=once(s,'        var end_sim:float=event_sim+POST_SECONDS if event_sim>=0 else SEARCH_END','        var end_sim:float=SEARCH_END')
    s=once(s,'            _finish(conclusion,0)','            _finish("R9E_SEAL_NOT_REPRODUCED",24)')
    # Avoid unused variable warning in strict GDScript mode: preserve normal
    # computed result in the report instead of silently discarding it.
    s=once(s,'            _finish("R9E_SEAL_NOT_REPRODUCED",24)','            report["r9e_legacy_outcome"]=conclusion\n            _finish("R9E_SEAL_NOT_REPRODUCED",24)')
    return s
def launcher(s):
    return once(s,"@('DIAGNOSTIC_SILL_CERTIFIED','DIAGNOSTIC_NO_SILL_600S','DIAGNOSTIC_TARGET_UNRESOLVED')","@('R9E_SEAL_CAPTURED')")
edit("native/src/v3_world_session.cpp","a7905c256a37fad2bcdd135f8c5c4fafdc1b5eb2",native)
edit("godot/tests/rpl3_g21_human_prolonged.gd","8eabeba5d21a6dd664e38735e619031ca7e522af",harness)
edit("scripts/g21-human-prolonged.ps1","d5594620be2b8452e07c2868267223b5202a03cb",launcher)
assert set(git("diff","--name-only").splitlines())==set(changed)
(root/"r9e-overlay-manifest.json").write_text(json.dumps({"base":expected,"files":changed},indent=2))
print("R9E_OVERLAY",changed)
