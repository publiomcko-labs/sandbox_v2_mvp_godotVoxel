extends Node
# DFL4 integrated gameplay: immutable scenario-authored 1.5m brushes,
# not chosen from solver waypoints. All operations in one world/session.
const RADIUS:=1.5
var runtime:Node
var controller:Node
var player:Node3D
var camera:Camera3D
var cfg:Dictionary
var phase:="initial"
var _phase_us:=0
var _start_us:=0
var _attempted:=0
var _accepted:=0
var _no_effect:=0
var _strokes:Array[Vector3]=[]
var _next:=0
var _last_brush_us:=0
var _stopped:=false
var _last_snapshot:Dictionary={}
var _first_owner:String=""
var _first_receiver:String=""
var _initial_capacity:=0
var _expanded_capacity:=0
var _built_capacity:=0
var _wet_add_count:=0
var _last_defer_reason:="NONE"
var _defer_summary:Dictionary={}
var _wet_build_litres_before:=0
var _first_owner_litres:=0
var _first_receiver_litres:=0
var _simultaneous_seen:=false
var _first_outlets:=0
var _screenshots:Array[String]=[]
var _camera_viewpoints:Array[Dictionary]=[]
var _capture_in_flight:=false
var _op_events:Array[Dictionary]=[]
var _max_routes:=0
var _first_transfer_ms:=-1.0
var _last_frame_us:=0
var _frame_ms:Array[float]=[]
var _solver_ms:Array[float]=[]
var _last_routes:Array=[]
var _split_wall_strokes:Array[Vector3]=[]
var _split_seen:=false
var _merge_seen:=false
var _split_capture_requested:=false
var _split_child_litres:=0
var _split_baseline_capacity:=0
var _side_capacity:=0
var _review_screenshots:Array[String]=[]
# Optional extension in the same un-reloaded WorldBootstrap and VoxelTool session.
var _chain_test:=false
var _annex_mode:=false
var _legacy_annex_mode:=false
var _legacy_rock_count:=0
var _legacy_annex_proven:=false
var _basin_mode:=false
var _basin_verified:=false
var _basin_owner_litres:=0
var _basin_capacity_litres:=0
var _annex_proven:=false
var _annex_owner_litres:=0
var _annex_owner_capacity_litres:=0
var _annex_owner_head:=0.0
var _original_outlet_ids:Array[String]=[]
var _chain_third_route:=""
var _chain_third_owner:=""
var _chain_fourth_route:=""
var _chain_fourth_owner:=""
var _chain_first_spill_litres:=0
var _chain_second_spill_litres:=0
var _chain_evidence_requested:=false
var _sdf_verified_camera_views:=0
var _mesh_sdf_checked:=0
var _mesh_sdf_unknown:=0
var _occupied_link_guard:="NOT_EXECUTED"
var _f9_export_path:=""
var _debug_water_views:Array[String]=[]
var _f9_matched_openings:=0
var _f9_timed_admissions:=0
var _f9_timed_publications:=0
var _terrain_sdf_profile:Array[Dictionary]=[]
func _ready() -> void:
    runtime=get_parent().get_parent()
    controller=get_parent().get_node("EditController")
    player=get_parent().get_node("Player")
    camera=player.get_node("Camera3D")
    cfg=runtime.fluid_config
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    controller.set_process(false)
    controller.set_process_unhandled_input(false)
    _chain_test=OS.get_environment("DFL4_GAMEPLAY_CASE")=="chain"
    _annex_mode=OS.get_environment("DFL4_GAMEPLAY_CASE")=="annex"
    _legacy_annex_mode=OS.get_environment("DFL4_GAMEPLAY_CASE")=="legacy_annex"
    _basin_mode=OS.get_environment("DFL4_GAMEPLAY_CASE")=="basin"
    # Independent visual topology contract: adjacent occupied FIFO
    # sections must join; empty/dry sections must never be invented.
    var synthetic:=PackedVector2Array([
        Vector2(0.0,0.83),Vector2(0.0,0.83),
        Vector2(0.1,0.5),Vector2(0.0,0.0)])
    var joined:PackedVector2Array=runtime.dynamic_layer.call(
        "_continuous_wet_spans",synthetic,[0.4,0.4,0.0,0.0])
    if (absf(joined[0].y-1.0)>0.00001 or
        absf(joined[1].x)>0.00001 or
        absf(joined[1].y-0.83)>0.00001 or
        absf(joined[2].x-0.1)>0.00001 or
        absf(joined[2].y-0.5)>0.00001 or
        joined[3].length_squared()>0.00001):
        _fail("DFL4_D_VISUAL_JOIN_OR_DRY_GAP_CONTRACT")
        return
    print("DFL4_D_VISUAL_JOIN_PRESERVE_DRY_PASS")
    # A SDF-certified falling reach must produce a finite-area tube,
    # never a two-triangle suspended ribbon. The area is read-only
    # geometry derived from the same wet Core FIFO span.
    var falling_vertices:Array=runtime.dynamic_layer.call(
        "_geometry",
        PackedVector3Array([Vector3(0,2,0),Vector3(0,1,0)]),
        PackedVector2Array([Vector2(0,1)]),
        PackedFloat32Array([0.18]))
    var fv:PackedVector3Array=falling_vertices[Mesh.ARRAY_VERTEX]
    var fi:PackedInt32Array=falling_vertices[Mesh.ARRAY_INDEX]
    if fv.size()!=16 or fi.size()!=48:
        _fail("DFL4R_G5_GRAVITY_FALL_STILL_FLAT_RIBBON")
        return
    for point in fv:
        if Vector2(point.x,point.z).length()>0.181:
            _fail("DFL4R_G5_GRAVITY_FALL_EXCEEDS_KNOWN_SECTION")
            return
    print("DFL4R_G5_FINITE_GRAVITY_STREAM_MESH_PASS faces=8")
    _start_us=Time.get_ticks_usec()
    _phase_us=_start_us
    _last_frame_us=_start_us
    _prepare("initial")
    print("DFL4_GAMEPLAY_START scenario=one_world radius=",RADIUS,
        " gpu=",RenderingServer.get_video_adapter_name())
func _position(angle:float,r:float,h:float,tangent:float=0.0) -> Vector3:
    var d:=Vector3(cos(angle),0,sin(angle))
    var lateral:=Vector3(-d.z,0,d.x)
    return Vector3(float(cfg["lake_center_x_m"]),0,
        float(cfg["lake_center_z_m"]))+d*r+lateral*tangent+Vector3(0,h,0)
func _prepare(next_phase:String) -> void:
    phase=next_phase
    _phase_us=Time.get_ticks_usec()
    _last_brush_us=_phase_us
    _next=0
    _strokes.clear()
    var r:=float(cfg["lake_radius_m"])
    var head:=float(cfg["lake_head_m"])
    if phase=="initial" and _basin_mode:
        # Construct the distal physically bounded bowl FIRST, then connect
        # the ordinary 1.5m spheres towards the actual source shore.
        # The old 13 edits stopped x<=94 and never created any receiving
        # air at x>=98 according to 90 real VoxelTools SDF probes.
        # This is terrain CSG, NOT a solver waypoint or fake receiver.
        for depth in [6.4,7.7,8.9]:
            _strokes.append(_position(0.0,r+10.0,head-float(depth)))
        for side in [-1.2,1.2]:
            _strokes.append(_position(0.0,r+10.0,head-7.8,float(side)))
        # Excavation from distal pocket towards one source overflow.
        for i in range(11):
            var distance:=r+9.4-0.86*float(i)
            var depth:=6.75-0.50*float(i)
            _strokes.append(_position(0.0,distance,head-depth))
        for near in [[r+0.80,1.45],[r-0.20,1.00],[r-1.20,0.70]]:
            _strokes.append(_position(0.0,float(near[0]),
                head-float(near[1])))
    elif phase=="initial" or phase=="second":
        var a:=0.0 if phase=="initial" else PI/2.0
        for i in range(7):
            _strokes.append(_position(a,r-1.8+float(i)*0.85,
                head-0.8-0.14*float(i)))
        for depth in [2.4,3.25,4.1]:
            _strokes.append(_position(a,r+3.0,head-depth))
        for side in [-1.0,0.0,1.0]:
            _strokes.append(_position(a,r+3.0,head-3.3,side))
    elif phase=="third" or phase=="fourth":
        var angle:=0.31 if phase=="third" else 0.62
        for i in range(7):
            _strokes.append(_position(angle,r-1.8+float(i)*0.85,
                head-0.8-0.14*float(i)))
        for depth in [2.4,3.25,4.1]:
            _strokes.append(_position(angle,r+3.0,head-float(depth)))
        for side in [-1.0,0.0,1.0]:
            _strokes.append(_position(angle,r+3.0,head-3.3,float(side)))
        # VoxelTool 1.5m path through the intermediate throat:
        # on the prior real-GPU trace, route:14 stopped at
        # (89.25,3.0,40.5) while the distal excavation began
        # >3m away. A physical passage, not a solver parameter,
        # must join the two. Keep the first/second approved fixture.
        for intermediate in [1.5,2.25]:
            _strokes.append(_position(
                angle,r+intermediate,head-2.6))
    elif phase=="lower_fourth":
        for side in [-1.2,0.0,1.2]:
            _strokes.append(_position(0.62,r+3.0,head-5.55,float(side)))
    elif phase=="bridge_first_third" or phase=="bridge_third_fourth":
        var origin_owner:=_first_receiver if phase=="bridge_first_third" else _chain_third_owner
        var dest_owner:=_chain_third_owner if phase=="bridge_first_third" else _chain_fourth_owner
        # A user opens a physical passage BETWEEN real, SDF-certified
        # receiving basins. Use surveyed basin centres for endpoints,
        # not any solver path/waypoint; brushes remain normal radius 1.5m.
        var origin:=Vector3.ZERO
        var destination:=Vector3.ZERO
        var have_origin:=false
        var have_destination:=false
        for item in _last_routes:
            var owner_id:=String(item.get("receiver_id",""))
            if bool(item.get("is_spill",false)):continue
            if owner_id==origin_owner:
                origin=item.get("receiver_center",origin)
                have_origin=true
            if owner_id==dest_owner:
                destination=item.get("receiver_center",destination)
                have_destination=true
        if not have_origin or not have_destination:
            _fail("CHAIN_PHYSICAL_BASIN_CENTER_UNAVAILABLE")
            return
        for i in range(1,11):
            var midpoint:Vector3=origin.lerp(destination,float(i)/11.0)
            midpoint.y=head-3.3
            _strokes.append(midpoint)
    elif phase=="side":
        # Use exactly the normal 1.5 m player brush positions from the
        # physical GCC/MSVC gate; not generated from a solver path.
        for side in [2.5,3.5,4.5,5.5,6.5]:
            _strokes.append(_position(0.0,r+3.0,head-3.3,side))
    elif phase=="split_wall":
        for height in [head-3.3,head-1.8]:
            _strokes.append(_position(0.0,r+3.0,height,2.8))
    elif phase=="rejoin":
        # Undo only successful wall constructions, in reverse chronological
        # order; do not remove pre-existing solid or invent an empty wall.
        for i in range(_split_wall_strokes.size()-1,-1,-1):
            _strokes.append(_split_wall_strokes[i])
    elif phase=="build":
        # An independent side-wall sphere in the genuinely excavated
        # receiver. Position is fixed by scenario geometry, not inferred
        # from the solver's route/receiver or water surface.
        _strokes.append(_position(0.0,r+3.0,head-2.8,2.3))
    elif phase=="wet":
        # Expand a previously filled 1.5m receiver on its real two flanks
        # and deepen the bottom. These points never depend on solver output.
        for side in [-2.2,2.2]:
            _strokes.append(_position(0.0,r+3.0,head-3.3,side))
        for depth in [4.7,5.4]:
            _strokes.append(_position(0.0,r+3.0,head-depth))
        _strokes.append(_position(0.0,r+4.5,head-4.5))
    print("DFL4_PHASE_START name=",phase," strokes=",_strokes.size())
func _try_edit(point:Vector3) -> bool:
    if not runtime.world.can_edit_sphere(point,RADIUS):
        _last_defer_reason="TERRAIN_NOT_RESIDENT_OR_NOT_EDITABLE"
        return false
    _last_defer_reason=""
    var before:=int(runtime.last_revision)
    var start:=Time.get_ticks_usec()
    controller.call("_do_edit",point,phase=="build" or phase=="split_wall")
    var result:=String(controller.get("last_edit_result"))
    var after:=int(runtime.last_revision)
    if result=="deferred" and after==before:
        _last_defer_reason=String(runtime.session.get_last_error())
        if _last_defer_reason.is_empty():
            _last_defer_reason="HYDRAULIC_DEFERRED_UNSPECIFIED"
        return false
    _attempted+=1
    if result=="accepted" and after==before+1:
        _accepted+=1
        if phase=="build":
            _wet_add_count+=1
        if phase=="split_wall":
            _split_wall_strokes.append(point)
    elif result=="no_effect" and after==before:
        _no_effect+=1
    else:
        _fail("brush_"+result+"_at_"+str(point)+
            "_before_"+str(before)+"_after_"+str(after))
        return true
    _op_events.append({
        "phase":phase,"point":point,"status":result,
        "revision":after,
        "latency_ms":float(Time.get_ticks_usec()-start)/1000.0})
    print("DFL4_PLAYER_EDIT phase=",phase," status=",result,
        " revision=",after," point=",point)
    return true
# Read-only VoxelTools cross-section, recorded ONLY when the
# historical receiving-basin expectation fails. Never use these probe
# positions to create a solver path or choose an edit dynamically.
func _diagnose_real_receiver_sdf() -> void:
    _terrain_sdf_profile.clear()
    var cx:=float(cfg["lake_center_x_m"])
    var cz:=float(cfg["lake_center_z_m"])
    var radius:=float(cfg["lake_radius_m"])
    var head:=float(cfg["lake_head_m"])
    for distance in [1.5,3.0,5.0,7.0,9.0,12.0]:
        for delta in [1.0,3.0,5.0,7.0,9.0]:
            for lateral in [-2.0,0.0,2.0]:
                var location:=Vector3(
                    cx+radius+float(distance),
                    head-float(delta),
                    cz+float(lateral))
                var probe:Dictionary=runtime.session.dfl4_sdf_probe(
                    runtime.world,location)
                _terrain_sdf_profile.append({
                    "x":location.x,"y":location.y,"z":location.z,
                    "known":bool(probe.get("known",false)),
                    "sdf":float(probe.get("sdf",-999.0))})
    print("DFL4R_REAL_SDF_PROFILE ",JSON.stringify(
        _terrain_sdf_profile))
func _fail(why:String) -> void:
    if _stopped:return
    push_error("DFL4_GAMEPLAY_FAIL "+why)
    _finish(1,why)
func _route_source(routes:Array) -> String:
    for item in routes:
        if bool(item.get("certified",false)):
            return String(item.get("owner",""))
    return ""
func _finish(exit_code:int,why:String="") -> void:
    if _stopped:return
    _stopped=true
    var snap:Dictionary=runtime.session.dfl3_snapshot()
    var report={
        "status":"PASS" if exit_code==0 else "FAIL",
        "reason":why,"phase":phase,
        "defer_detail":_defer_summary,
        "attempted":_attempted,"accepted":_accepted,
        "no_effect":_no_effect,"op_events":_op_events,
        "first_owner":_first_owner,
        "initial_capacity_litres":_initial_capacity,
        "expanded_capacity_litres":_expanded_capacity,
        "first_receiver_initial_litres":_first_receiver_litres,
        "wet_add_count":_wet_add_count,
        "wet_build_capacity_after":_built_capacity,
        "wet_build_capacity_before":_expanded_capacity,
        "wet_build_litres_before":_wet_build_litres_before,
        "first_outlets":_first_outlets,"max_routes":_max_routes,
        "split_seen":_split_seen,"merge_seen":_merge_seen,
        "split_child_litres":_split_child_litres,
        "split_baseline_capacity":_split_baseline_capacity,
        "side_capacity":_side_capacity,
        "chain_requested":_chain_test,
        "annex_case_requested":_annex_mode,
        "legacy_case_requested":_legacy_annex_mode,
        "legacy_distal_rock_samples":_legacy_rock_count,
        "legacy_distal_rock_confirmed":_legacy_annex_proven,
        "basin_case_requested":_basin_mode,
        "basin_physical_proof":_basin_verified,
        "basin_owner_litres":_basin_owner_litres,
        "basin_capacity_litres":_basin_capacity_litres,
        "annex_physical_proof":_annex_proven,
        "annex_owner_litres":_annex_owner_litres,
        "annex_owner_capacity_litres":_annex_owner_capacity_litres,
        "annex_owner_head_m":_annex_owner_head,
        "chain_third_owner":_chain_third_owner,
        "chain_fourth_owner":_chain_fourth_owner,
        "chain_first_spill_litres":_chain_first_spill_litres,
        "chain_second_spill_litres":_chain_second_spill_litres,
        "simultaneous_flow":_simultaneous_seen,
        "last_snapshot":snap,
        "screenshots":_screenshots,
        "camera_viewpoints":_camera_viewpoints,
        "sdf_verified_camera_views":_sdf_verified_camera_views,
        "mesh_sdf_checked":_mesh_sdf_checked,
        "mesh_sdf_unknown":_mesh_sdf_unknown,
        "occupied_link_guard":_occupied_link_guard,
        "f9_export_path":_f9_export_path,
        "debug_water_only_not_gameplay":_debug_water_views,
        "f9_matched_openings":_f9_matched_openings,
        "f9_timed_admissions":_f9_timed_admissions,
        "f9_timed_publications":_f9_timed_publications,
        "terrain_sdf_profile":_terrain_sdf_profile,
        "frames_ms":_frame_ms,"solver_ms":_solver_ms,
        "renderer":RenderingServer.get_current_rendering_method(),
        "gpu":RenderingServer.get_video_adapter_name(),
        "dynamic_render":runtime.dynamic_layer.get_report()
    }
    var path:=OS.get_environment("DFL4_JSON")
    var file:=FileAccess.open(path,FileAccess.WRITE)
    if file!=null:
        file.store_string(JSON.stringify(report,"  "))
        file.close()
    if exit_code==0:
        print("DFL4_GAMEPLAY_PASS ",JSON.stringify({
            "attempted":_attempted,"accepted":_accepted,
            "no_effect":_no_effect,"outlets":_max_routes,
            "initial_capacity":_initial_capacity,
            "expanded_capacity":_expanded_capacity,
            "wet_build_capacity_after":_built_capacity,
            "wet_add_count":_wet_add_count,
            "ledger":snap.get("ledger_exact",false)}))
    get_tree().quit(exit_code)
func _sdf_air(p:Vector3) -> bool:
    var result:Dictionary=runtime.session.dfl4_sdf_probe(
        runtime.world,p)
    return bool(result.get("known",false)) and float(
        result.get("sdf",-999.0))>0.30
func _sdf_clear_ray(eye:Vector3,look_at:Vector3) -> bool:
    # The camera must not see through solid terrain. Seven distinct,
    # revision-pinned samples on the actual camera line of sight.
    if not _sdf_air(eye) or not _sdf_air(look_at):
        return false
    for n in range(1,7):
        if not _sdf_air(eye.lerp(look_at,float(n)/7.0)):
            return false
    return true
func _capture(kind:String) -> void:
    if _capture_in_flight or _stopped:
        return
    _capture_in_flight=true
    var center:=_position(0.0,float(cfg["lake_radius_m"])+3.0,0.0)
    var head:=float(cfg["lake_head_m"])-1.0
    var proven_route:PackedVector3Array=PackedVector3Array()
    var receiver_surface:PackedVector3Array=PackedVector3Array()
    var split_surface:PackedVector3Array=PackedVector3Array()
    for item in _last_routes:
        if String(item.get("receiver_id",""))==_first_receiver and not bool(item.get("is_spill",false)):
            center=item.get("receiver_center",center)
            head=float(item.get("receiver_head_m",head))
            proven_route=item.get("points",PackedVector3Array())
            receiver_surface=item.get(
                "receiver_surface_triangles",PackedVector3Array())
            break
    if kind in ["annex_oblique","annex_bank"]:
        for body in _last_snapshot.get("annexes",[]):
            receiver_surface=body.get(
                "surface_triangles",PackedVector3Array())
            if receiver_surface.size()>=3:
                head=float(body.get("head_m",head))
                var pivot:Vector3=(receiver_surface[0]+
                    receiver_surface[1]+receiver_surface[2])/3.0
                center=Vector3(pivot.x,head,pivot.z)
                break
    if kind=="split":
        for basin in _last_snapshot.get("basins",[]):
            if String(basin.get("component",""))=="detached_partition":
                center=basin.get("center",center)
                head=float(basin.get("head_m",head))
                split_surface=basin.get("surface_triangles",PackedVector3Array())
                break
    if kind=="chain":
        for basin in _last_snapshot.get("basins",[]):
            if String(basin.get("id",""))==_chain_fourth_owner:
                center=basin.get("center",center)
                head=float(basin.get("head_m",head))
                split_surface=basin.get("surface_triangles",PackedVector3Array())
                break
    var eye:Vector3
    var target:Vector3
    if kind=="overview":
        # The previous 5.5m camera height was inside the steep
        # occluding bank and did not show the actual owned basin.
        eye=Vector3(center.x-4.0,
            float(cfg["lake_head_m"])+25.0,center.z-3.8)
        target=Vector3(center.x,head-0.12,center.z)
    elif kind in ["receiver","lateral","annex_oblique","annex_bank"]:
        # Use the verified SDF-air input trajectory, not a guessed high
        # point which may be behind solid cave roof or a cliff.
        eye=center+Vector3(0.0,0.30,0.0)
        if not proven_route.is_empty():
            var selected:int=proven_route.size()-1
            var closest:=1.0e12
            for i in range(proven_route.size()):
                var point:Vector3=proven_route[i]
                var penalty:=maxf(0.0,head-point.y)*3.0
                var score:=absf(point.y-head-0.30)+penalty+0.02*point.distance_to(center)
                if score<closest:
                    selected=i
                    closest=score
            eye=proven_route[selected]+Vector3(0.0,0.12,0.0)
        if kind in ["lateral","annex_bank"]:
            eye+=Vector3(0.12,0.10,-0.10)
            target=Vector3(center.x-0.55,head+0.01,center.z-0.35)
        else:
            target=Vector3(center.x,head+0.01,center.z)
    elif kind=="split" or kind=="chain":
        # Directly inspect a measured owner-water triangle from the
        # detached owner's authoritative SDF surface. This camera has
        # a genuine SDF-air reference even under a cave ceiling.
        if split_surface.size()>=3:
            var middle:int=3*int(floor(float(split_surface.size()-3)/6.0))
            var pivot:Vector3=(split_surface[middle]+split_surface[middle+1]+split_surface[middle+2])/3.0
            eye=pivot+Vector3(-0.18,0.30,-0.18)
            target=pivot+Vector3(0.7,-0.10,0.55)
        else:
            eye=Vector3(center.x+0.10,head+0.30,center.z+0.10)
            target=Vector3(center.x-0.50,head-0.10,center.z-0.50)
    var sdf_eye_verified:=false
    var sdf_line_verified:=false
    if kind!="overview":
        # The Godot side does not infer terrain occupancy from static
        # mesh or camera height. Ask the C++ Voxel Tools SDF authority.
        # Target a measured wet triangle when available.
        var wet_triangles:PackedVector3Array=split_surface if kind=="split" or kind=="chain" else receiver_surface
        if wet_triangles.size()>=3:
            # Two basins screenshots must depict genuinely different
            # physical viewpoints. Previously both kinds reused the same
            # halfway triangle and maximized the same camera score, so
            # their PNG hashes and camera pose were IDENTICAL.
            var target_triangle:int=int(floor(
                float(wet_triangles.size()/3-1)*
                (0.75 if kind=="lateral" else 0.30)))
            var tri_index:int=3*target_triangle
            target=(wet_triangles[tri_index]+wet_triangles[tri_index+1]+
                wet_triangles[tri_index+2])/3.0+Vector3(0,0.12,0)
        # The former camera target was sampled from an SDF-clipped
        # shoreline triangle with only 0.16m clearance, often INSIDE the
        # bank at y=head+0.12. Pick a physically clear water-side target
        # and eye, certifying all intermediate VoxelTools ray points.
        # Stay near the edited bank; never accept a fallback as proof.
        if kind in ["annex_oblique","annex_bank"]:
            # Ternary Array literals are untyped Variants in GDScript,
            # and assigning one to Array[float] raised SCRIPT ERROR
            # after setting _capture_in_flight, hanging E2E for 200 sec.
            var z_offsets: Array = [0.0,-0.75,0.75]
            if kind=="annex_bank":
                z_offsets=[0.75,0.0,-0.75]
            var eye_offsets: Array = [
                Vector3(-3.0,2.6,-2.0),
                Vector3(-3.0,2.6,2.0),
                Vector3(-2.0,1.7,-3.0),
                Vector3(-2.0,1.7,3.0),
                Vector3(-1.5,1.1,-1.5),
                Vector3(-1.5,1.1,1.5)]
            for retreat in [-1.5,-2.75,-4.0,-5.5,-8.0]:
                if sdf_line_verified:break
                for lateral in z_offsets:
                    if sdf_line_verified:break
                    var safe_target:Vector3=Vector3(
                        center.x+retreat,head+0.48,center.z+lateral)
                    if not _sdf_air(safe_target):continue
                    for offset in eye_offsets:
                        var candidate_eye:Vector3=safe_target+offset
                        if not _sdf_clear_ray(candidate_eye,safe_target):
                            continue
                        target=safe_target
                        eye=candidate_eye
                        sdf_eye_verified=true
                        sdf_line_verified=true
                        break
        var best_score:float=-1.0e9
        if not sdf_line_verified:
            for height in [2.7,1.7,0.95,0.55]:
                for reach in [3.4,2.2,1.25]:
                    for direction in [Vector3(1,0,0),Vector3(-1,0,0),
                            Vector3(0,0,1),Vector3(0,0,-1)]:
                        var candidate:Vector3=target+direction*float(reach)+Vector3.UP*float(height)
                        if not _sdf_clear_ray(candidate,target):
                            continue
                        if kind=="lateral" and _basin_mode and _camera_viewpoints.size()>0:
                            var prior_eye:Vector3=_camera_viewpoints.back()["eye"]
                            if candidate.distance_to(prior_eye)<1.25:
                                continue
                        var score:float=float(height)*2.0+float(reach)
                        if score>best_score:
                            best_score=score
                            eye=candidate
                            sdf_eye_verified=true
                            sdf_line_verified=true
        if sdf_line_verified:
            _sdf_verified_camera_views+=1
    player.global_position=eye
    camera.fov=75.0
    camera.make_current()
    camera.look_at(target,Vector3.UP)
    # The previous harness read the frame buffer in the SAME _process
    # callback that moved the eye, capturing the previous camera view.
    # Wait for the GPU to render this actual pose before recording proof.
    await RenderingServer.frame_post_draw
    if _stopped:
        _capture_in_flight=false
        return
    var path:=OS.get_environment("DFL4_OUTPUT").path_join(
        "dfl4_"+kind+".png")
    var status:=get_viewport().get_texture().get_image().save_png(path)
    if status!=OK:
        _capture_in_flight=false
        _fail("PNG_SAVE_FAILED_"+kind)
        return
    _screenshots.append(path)
    if kind in ["overview","receiver","lateral","annex_oblique","annex_bank"]:
        _review_screenshots.append(path)
    _camera_viewpoints.append({
        "kind":kind,"eye":eye,"target":target,"head_m":head,
        "water_visible_candidate":kind!="overview",
        "view_provenance":"voxel-authoritative SDF-probed line of sight" if sdf_line_verified else "fallback not certified",
        "camera_sdf_air":sdf_eye_verified,
        "camera_sdf_line_of_sight":sdf_line_verified,
        "frame_gpu_synchronized":true
    })
    _capture_in_flight=false

# Independent R1 surface proof: triangle centroids are checked against
# the currently authoritative world SDF, at the vertices' probe height.
func _audit_annex_surface_sdf() -> bool:
    var tested:=0
    var unknown:=0
    for body in _last_snapshot.get("annexes",[]):
        var vertices:PackedVector3Array=body.get(
            "surface_triangles",PackedVector3Array())
        if vertices.size()<3 or vertices.size()%3!=0:
            continue
        var triangles:int=vertices.size()/3
        var stride:int=maxi(1,ceili(float(triangles)/24.0))
        for i in range(0,triangles,stride):
            var p:Vector3=(vertices[i*3]+vertices[i*3+1]+
                vertices[i*3+2])/3.0
            p.y-=0.065
            var proof:Dictionary=runtime.session.dfl4_sdf_probe(
                runtime.world,p)
            if not bool(proof.get("known",false)):
                unknown+=1
                continue
            tested+=1
            if float(proof.get("sdf",-999.0))<0.04:
                _fail("DFL4R_G1_MESH_INTERSECTS_SOLID "+str(p))
                return false
    _mesh_sdf_checked=tested
    _mesh_sdf_unknown=unknown
    return tested>=8 and unknown==0

# DFL4-D: Sample actual authoritative Voxel Tool SDF below the
# triangles published by the native basin owner. Mesh volume is never a
# replacement for this external solid/air proof. Skip UNKNOWN samples
# rather than treating unloaded terrain as air, but require real coverage.
func _audit_surface_sdf() -> bool:
    var checked:=0
    var unknown:=0
    var wet_basin_count:=0
    for basin in _last_snapshot.get("basins",[]):
        if int(basin.get("litres",0))<=0:
            continue
        var triangles:PackedVector3Array=basin.get(
            "surface_triangles",PackedVector3Array())
        if triangles.size()<3 or triangles.size()%3!=0:
            _fail("DFL4_D_WET_OWNER_MISSING_TRIANGULATED_SURFACE")
            return false
        wet_basin_count+=1
        var triangle_count:int=triangles.size()/3
        var stride:=maxi(1,ceili(float(triangle_count)/24.0))
        for i in range(0,triangle_count,stride):
            var a:Vector3=triangles[i*3]
            var b:Vector3=triangles[i*3+1]
            var d:Vector3=triangles[i*3+2]
            # Sample just below the material surface, as in the same
            # authoritative head-level SDF clipper used to build it.
            var probe_at:Vector3=(a+b+d)/3.0
            probe_at.y-=0.05
            var probe:Dictionary=runtime.session.dfl4_sdf_probe(
                runtime.world,probe_at)
            if not bool(probe.get("known",false)):
                unknown+=1
                continue
            checked+=1
            if float(probe.get("sdf",-999.0))< -0.10:
                _fail("DFL4_D_SURFACE_INTERSECTS_SOLID "+str(probe_at))
                return false
    _mesh_sdf_checked=checked
    _mesh_sdf_unknown=unknown
    print("DFL4_D_SURFACE_SDF_AUDIT owners=",wet_basin_count,
        " known=",checked," unknown=",unknown)
    if wet_basin_count<3 or checked<16:
        _fail("DFL4_D_SDF_SURFACE_COVERAGE_INSUFFICIENT")
        return false
    return true

# Build one normal 1.5m solid brush across an ACTUALLY occupied,
# SDF-air-proved finite-to-finite link. A fully severed FIFO corridor
# must be rejected before mutation unless a conservative split/remap
# has been pre-certified. The Core's separate partial-section fixture
# proves the positive remap case on both GCC and MSVC.
func _audit_occupied_link_guard() -> bool:
    var chosen:Vector3=Vector3.ZERO
    var chosen_id:=""
    var selected_distance:float=-1.0
    var source_volume:=0
    for r in _last_routes:
        if not bool(r.get("is_spill",false)) or int(
            r.get("volume_litres",0))<=0:
            continue
        var points:PackedVector3Array=r.get(
            "points",PackedVector3Array())
        if points.size()<5:
            continue
        for i in range(1,points.size()-2):
            var midpoint:Vector3=points[i].lerp(points[i+1],0.5)
            var separation:=minf(
                midpoint.distance_to(points[0]),
                midpoint.distance_to(points[points.size()-1]))
            if separation<3.0 or separation<=selected_distance:
                continue
            if not runtime.world.can_edit_sphere(midpoint,RADIUS):
                continue
            var probe:Dictionary=runtime.session.dfl4_sdf_probe(
                runtime.world,midpoint)
            if not bool(probe.get("known",false)) or float(
                probe.get("sdf",-999.0))<=0.25:
                continue
            chosen=midpoint
            chosen_id=String(r.get("id",""))
            source_volume=int(r.get("volume_litres",0))
            selected_distance=separation
    if chosen_id.is_empty():
        _fail("DFL4_B_NO_OCCUPIED_CERTIFIED_LINK_BRUSH_TARGET")
        return false
    var before_revision:=int(runtime.last_revision)
    controller.call("_do_edit",chosen,true)
    var outcome:=String(controller.get("last_edit_result"))
    var after:Dictionary=runtime.session.dfl3_snapshot()
    var conserved:=bool(after.get("ledger_exact",false))
    var after_volume:=-1
    for r in after.get("routes",[]):
        if String(r.get("id",""))==chosen_id:
            after_volume=int(r.get("volume_litres",0))
            break
    _occupied_link_guard=outcome
    if (outcome!="deferred" or not conserved or
        before_revision!=int(runtime.last_revision) or
        after_volume!=source_volume):
        _fail("DFL4_B_OCCUPIED_LINK_NONATOMIC_EDIT "+
            JSON.stringify({"status":outcome,"old_volume":source_volume,
            "new_volume":after_volume,"revision":int(runtime.last_revision)}))
        return false
    print("DFL4_B_OCCUPIED_LINK_GUARD_PASS link=",chosen_id,
        " in_flight_litres=",source_volume," status=",outcome,
        " revision=",before_revision,
        " reason=",runtime.session.get_last_error())
    return true

func _process(_delta:float) -> void:
    if _stopped:return
    var now:=Time.get_ticks_usec()
    var elapsed:=float(now-_start_us)/1000000.0
    var phase_elapsed:=float(now-_phase_us)/1000000.0
    if elapsed>=12.0 and elapsed<=46.0:
        _frame_ms.append(float(now-_last_frame_us)/1000.0)
        _solver_ms.append(float(runtime.last_dfl3_step.get("solver_ms",0)))
    _last_frame_us=now
    var snap:Dictionary=runtime.session.dfl3_snapshot()
    _last_snapshot=snap
    if not bool(snap.get("ledger_exact",false)):
        _fail("INTEGER_LEDGER_INVALID")
        return
    var routes:Array=snap.get("routes",[])
    _last_routes=routes
    if phase=="split_wall" and int(snap.get("detached_basins",0))>0:
        _split_seen=true
        for basin in snap.get("basins",[]):
            if String(basin.get("component",""))=="detached_partition":
                _split_child_litres=maxi(_split_child_litres,int(basin.get("litres",0)))
        if not _split_capture_requested:
            _split_capture_requested=true
            _capture("split")
        elif not _capture_in_flight:
            _prepare("rejoin")
        return
    _max_routes=maxi(_max_routes,routes.size())
    if routes.size()>=2 and int(routes[0].get("flow_lps",0))>0 and int(routes[1].get("flow_lps",0))>0:
        _simultaneous_seen=true
    if _next<_strokes.size() and phase_elapsed>2.0+0.32*float(_next):
        if _try_edit(_strokes[_next]):
            if _stopped:return
            _next+=1
            _last_brush_us=now
        elif phase_elapsed>25.0:
            # Do not conflate loaded LOD0 with a core conservation guard.
            var reason:String=_last_defer_reason
            var code:="TERRAIN_RESIDENCY_TIMEOUT" if reason.begins_with("TERRAIN_") else "HYDRAULIC_PREFLIGHT_DEFERRED"
            _defer_summary={
                "phase":phase,
                "stroke_index":_next,
                "point":_strokes[_next],
                "reason":reason,
                "revision":int(runtime.last_revision),
                "terrain_can_edit":runtime.world.can_edit_sphere(_strokes[_next],RADIUS)
            }
            _fail(code+" "+JSON.stringify(_defer_summary))
            return
        return
    if _next<_strokes.size():return
    if phase=="initial" and _basin_mode:
        # No virtual endpoint or relay counts: a non-spill physically
        # certified receiving C(h) with >1000 real delivered litres must
        # exist after excavation, with the source losing owned litres.
        for item in routes:
            if bool(item.get("is_spill",false)):
                continue
            if not bool(item.get("certified",false)):
                continue
            var body_litres:int=int(item.get("receiver_volume_litres",0))
            var capacity_litres:int=int(item.get("receiver_capacity_litres",0))
            var target:Vector3=item.get("receiver_center",Vector3.ZERO)
            if body_litres<1000 or capacity_litres<=body_litres:
                continue
            var surface:Dictionary=runtime.session.dfl4_sdf_probe(
                runtime.world,Vector3(target.x,
                    float(item.get("receiver_head_m",target.y))-0.04,
                    target.z))
            if (not bool(surface.get("known",false)) or
                    float(surface.get("sdf",-999.0))<=0.16):
                _fail("DFL4R_B_RECEIVER_SDF_FALSE_POSITIVE")
                return
            _basin_owner_litres=body_litres
            _basin_capacity_litres=capacity_litres
            _basin_verified=true
            _first_owner=String(item.get("owner",""))
            _first_receiver=String(item.get("receiver_id",""))
            break
        if _basin_verified:
            if _screenshots.size()==0 and not _capture_in_flight:
                _capture("receiver")
            elif _screenshots.size()==1 and not _capture_in_flight:
                _capture("lateral")
            elif _screenshots.size()==2 and not _capture_in_flight:
                if _sdf_verified_camera_views<2:
                    _fail("DFL4R_B_CAMERAS_NOT_SDF_CERTIFIED")
                    return
                var first_eye:Vector3=_camera_viewpoints[0]["eye"]
                var second_eye:Vector3=_camera_viewpoints[1]["eye"]
                if first_eye.distance_to(second_eye)<1.25:
                    _fail("DFL4R_B_DUPLICATE_GPU_CAMERA_POSES")
                    return
                if FileAccess.get_sha256(_screenshots[0])==FileAccess.get_sha256(_screenshots[1]):
                    _fail("DFL4R_B_IDENTICAL_GPU_SCREENSHOTS")
                    return
                if OS.get_environment("DFL4R_REQUIRE_F9")=="1":
                    # Exercise actual F9 input dispatcher, not only export().
                    var keyboard:=InputEventKey.new()
                    keyboard.keycode=KEY_F9
                    keyboard.pressed=true
                    Input.parse_input_event(keyboard)
                    await get_tree().process_frame
                    var root_path:=OS.get_environment("DFL4_DIAGNOSTIC_ROOT")
                    var folder:=DirAccess.open(root_path)
                    var found:=""
                    if folder!=null:
                        for file_name in folder.get_files():
                            if file_name.begins_with("dfl4-hydraulic-") and file_name.ends_with(".json"):
                                found=root_path.path_join(file_name)
                    if found.is_empty() or not FileAccess.file_exists(found):
                        _fail("DFL4R_F9_HOTKEY_DID_NOT_EXPORT")
                        return
                    var payload=JSON.parse_string(FileAccess.get_file_as_string(found))
                    if not payload is Dictionary:
                        _fail("DFL4R_F9_JSON_INVALID")
                        return
                    var diagnostic:Dictionary=payload
                    if String(diagnostic.get("schema",""))!="ed_dfl4_diagnostics_2":
                        _fail("DFL4R_F9_SCHEMA_INCORRECT")
                        return
                    var edits:Array=diagnostic.get("edits_last_128",[])
                    var openings:Dictionary=diagnostic.get("opening_metrics_last_128",{})
                    if edits.size()<19 or openings.is_empty():
                        _fail("DFL4R_F9_MISSING_REAL_EDIT_OR_OPENING")
                        return
                    var matched:=0
                    var admitted:=0
                    var published:=0
                    for route_id in openings:
                        var metric:Dictionary=openings[route_id]
                        if String(metric.get("origin_proof",""))!="rim_brush_spatial_match":
                            continue
                        matched+=1
                        var admission=metric.get("edit_to_first_admission_ms")
                        var surface=metric.get("edit_to_first_surface_ms")
                        if admission!=null and float(admission)>=0.0:
                            admitted+=1
                        if surface!=null and float(surface)>=0.0:
                            published+=1
                    _f9_export_path=found
                    _f9_matched_openings=matched
                    _f9_timed_admissions=admitted
                    _f9_timed_publications=published
                    print("DFL4R_F9_REAL_GPU_AUDIT edits=",edits.size(),
                        " routes=",openings.size()," matched=",matched,
                        " admissions=",admitted," surfaces=",published)
                    if matched<1 or admitted<1 or published<1:
                        _fail("DFL4R_F9_PER_EFFECTIVE_OPENING_CAUSALITY_MISSING")
                        return
                print("DFL4R_GPU_NATURAL_B_FIRST_OWNER_PASS owner=",
                    _first_receiver," litres=",_basin_owner_litres,
                    " capacity=",_basin_capacity_litres,
                    " edits=",runtime.last_revision,
                    " screenshots=",_screenshots.size())
                if OS.get_environment("DFL4R_VISUAL_DEBUG")=="1":
                    # Diagnostic *only*. Actual gameplay photos above keep
                    # VoxelTools solid occlusion; hide terrain/rocks briefly
                    # to inspect native water mesh without cave ceilings.
                    # Do not use these frames to certify gameplay continuity.
                    var world_terrain:Node3D=runtime.terrain
                    var world_rocks:Node3D=runtime.rocks
                    world_terrain.hide()
                    world_rocks.hide()
                    var visual_target:Vector3=Vector3.ZERO
                    var visual_head:float=0.0
                    for body in _last_snapshot.get("basins",[]):
                        if String(body.get("id",""))==_first_receiver:
                            visual_target=body.get("center",Vector3.ZERO)
                            visual_head=float(body.get("head_m",0.0))
                            break
                    for pose in ["oblique","overhead"]:
                        if pose=="oblique":
                            camera.global_position=visual_target+Vector3(-4.5,3.8,5.0)
                            camera.look_at(visual_target,Vector3.UP)
                        else:
                            camera.global_position=visual_target+Vector3(0.05,8.0,0.05)
                            camera.look_at(visual_target,Vector3.FORWARD)
                        camera.make_current()
                        await RenderingServer.frame_post_draw
                        var debug_path:=OS.get_environment("DFL4_OUTPUT").path_join(
                            "dfl4r_water_only_"+pose+".png")
                        if get_viewport().get_texture().get_image().save_png(debug_path)==OK:
                            _debug_water_views.append(debug_path)
                    world_terrain.show()
                    world_rocks.show()
                    if _debug_water_views.size()!=2:
                        _fail("DFL4R_WATER_ONLY_DIAGNOSTIC_CAPTURE_FAILED")
                        return
                    print("DFL4R_WATER_ONLY_DIAGNOSTIC_PASS head=",visual_head,
                        " images=",_debug_water_views.size(),
                        " provenance=terrain_hidden_for_debug_only")
                _finish(0)
            return
        if phase_elapsed>40.0:
            _diagnose_real_receiver_sdf()
            _fail("DFL4R_NATURAL_B_NO_PHYSICAL_RECEIVER")
        return
    if phase=="initial" and _legacy_annex_mode:
        # The old 13 1.5m brushes do not excavate any rock-floored B.
        # This is a NEGATIVE VoxelTools physical classification gate;
        # the new independent 19-stroke B scenario below is the
        # indispensable POSITIVE gate in the same Native workflow.
        if phase_elapsed<12.0:return
        var annexes:Array=snap.get("annexes",[])
        if int(snap.get("annex_count",0))<=0 or annexes.is_empty():
            if phase_elapsed>30.0:_fail("LEGACY_ANNEX_NOT_PHYSICALLY_OBSERVED")
            return
        for item in routes:
            if (bool(item.get("certified",false)) and
                    int(item.get("receiver_capacity_litres",0))>0):
                _fail("LEGACY_BOTTOMLESS_PATH_FALSELY_CERTIFIED_B")
                return
        if _terrain_sdf_profile.is_empty():
            _diagnose_real_receiver_sdf()
            _legacy_rock_count=0
            for probe in _terrain_sdf_profile:
                if (bool(probe.get("known",false)) and
                        float(probe.get("x",0))>=98.0 and
                        float(probe.get("y",1))<=0.0 and
                        float(probe.get("sdf",1))<=0.16):
                    _legacy_rock_count+=1
        if _legacy_rock_count<18:
            _fail("LEGACY_DESTINATION_MUST_BE_SOLID_SDF")
            return
        if not _audit_annex_surface_sdf():
            if phase_elapsed>30.0:_fail("LEGACY_ANNEX_SDF_SURFACE_UNPROVEN")
            return
        _legacy_annex_proven=true
        if _screenshots.size()==0 and not _capture_in_flight:
            _capture("annex_oblique")
        elif _screenshots.size()==1 and not _capture_in_flight:
            _capture("annex_bank")
        elif _screenshots.size()==2 and not _capture_in_flight:
            if _sdf_verified_camera_views<2:
                _fail("LEGACY_ANNEX_GPU_CAMERAS_NOT_PROVEN")
                return
            print("DFL4R_GPU_LEGACY_13_BRUSH_NO_FICTITIOUS_B_PASS rock=",
                _legacy_rock_count," annexes=",annexes.size(),
                " screenshots=",_screenshots.size())
            _finish(0)
        return
    if phase=="initial" and _annex_mode:
        if phase_elapsed<6.0:return
        var annexes:Array=snap.get("annexes",[])
        var stable_annex:bool=int(snap.get("annex_count",0))>0 and annexes.size()>0 and routes.is_empty()
        if not stable_annex:
            if phase_elapsed>32.0:
                _fail("DFL4R_G1_NO_STABLE_SOURCE_ANNEX")
            return
        var body:Dictionary=annexes[0]
        var volume:int=int(body.get("owner_litres",0))
        var capacity:int=int(body.get("owner_capacity_litres",0))
        var current_head:float=float(body.get("head_m",0.0))
        if (volume<=0 or capacity<=volume or
                current_head>=float(cfg["lake_head_m"]) or
                int(snap.get("total_delivered",0))!=0 or
                not snap.get("outlets_per_source",{}).is_empty()):
            _fail("DFL4R_G1_SOURCE_OWNERSHIP_OR_CAPACITY_FAIL")
            return
        if not _audit_annex_surface_sdf():
            if _stopped:return
            if phase_elapsed>32.0:
                _fail("DFL4R_G1_SDF_SURFACE_NOT_READY")
            return
        _annex_owner_litres=volume
        _annex_owner_capacity_litres=capacity
        _annex_owner_head=current_head
        _annex_proven=true
        if _screenshots.size()==0 and not _capture_in_flight:
            _capture("annex_oblique")
        elif _screenshots.size()==1 and not _capture_in_flight:
            _capture("annex_bank")
        elif _screenshots.size()==2 and not _capture_in_flight:
            if _sdf_verified_camera_views<2:
                _fail("DFL4R_G1_SDF_CAMERA_UNPROVEN")
                return
            var draw:Dictionary=runtime.dynamic_layer.get_report()
            if int(draw.get("visible_annex_meshes",0))<=0:
                _fail("DFL4R_G1_SOURCE_ANNEX_NOT_RENDERED")
                return
            print("DFL4R_G1_REAL_GPU_SOURCE_ANNEX_PASS owner=",volume,
                " capacity=",capacity," head=",current_head,
                " samples=",_mesh_sdf_checked,
                " screenshots=",_screenshots.size())
            _finish(0)
        return
    if phase=="initial":
        for item in routes:
            if bool(item.get("certified",false)) and int(item.get("receiver_volume_litres",0))>500:
                _first_owner=String(item.get("owner",""))
                _first_receiver=String(item.get("receiver_id",""))
                _initial_capacity=int(item.get("receiver_capacity_litres",0))
                _first_receiver_litres=int(item.get("receiver_volume_litres",0))
                if _initial_capacity<=0:
                    _fail("NO_GEOMETRIC_CAPACITY")
                    return
                print("DFL4_FIRST_RECEIVER_OK litres=",_first_receiver_litres,
                    " capacity=",_initial_capacity)
                _prepare("wet")
                return
        if phase_elapsed>32.0:
            _diagnose_real_receiver_sdf()
            _fail("INITIAL_RECEIVER_NOT_CERTIFIED")
    elif phase=="wet":
        for item in routes:
            if String(item.get("receiver_id",""))==_first_receiver:
                _expanded_capacity=int(item.get("receiver_capacity_litres",0))
                if _expanded_capacity>_initial_capacity and phase_elapsed>4.0:
                    print("DFL4_WET_RESIZE_OK old=",_initial_capacity,
                        " new=",_expanded_capacity)
                    _wet_build_litres_before=int(
                        item.get("receiver_volume_litres",0))
                    _prepare("build")
                    return
        if phase_elapsed>30.0:_fail("WET_CAPACITY_NOT_EXPANDED")
    elif phase=="side":
        for item in routes:
            if String(item.get("receiver_id",""))==_first_receiver:
                _side_capacity=int(item.get("receiver_capacity_litres",0))
                if _side_capacity>_split_baseline_capacity and phase_elapsed>5.0:
                    print("DFL4_SIDE_ARM_CERTIFIED capacity=", _side_capacity)
                    _prepare("split_wall")
                    return
        if phase_elapsed>22.0:
            _fail("SIDE_ARM_NOT_CERTIFIED "+JSON.stringify(snap.get("basins",[])))
    elif phase=="split_wall":
        if phase_elapsed>18.0:
            _fail("NO_PHYSICAL_SPLIT "+JSON.stringify({
                "detached":snap.get("detached_basins",0),
                "basins":snap.get("basins",[])}))
    elif phase=="rejoin":
        if int(snap.get("detached_basins",0))==0 and phase_elapsed>4.0:
            _merge_seen=true
            for item in routes:
                if String(item.get("receiver_id",""))==_first_receiver:
                    _expanded_capacity=int(item.get("receiver_capacity_litres",0))
            print("DFL4_GPU_SPLIT_MERGE_PASS separated=", _split_seen,
                " merged=",_merge_seen," child_litres=", _split_child_litres)
            _prepare("second")
            return
        if phase_elapsed>22.0:
            _fail("PHYSICAL_REJOIN_NOT_OBSERVED")
    elif phase=="build":
        for item in routes:
            if String(item.get("receiver_id",""))!=_first_receiver:
                continue
            _built_capacity=int(item.get("receiver_capacity_litres",0))
            if _next>=1 and _built_capacity<_expanded_capacity:
                if _wet_add_count==1:
                    print("DFL4_WET_ADD_CONSERVATIVE_PASS before=",
                        _expanded_capacity," after=",_built_capacity,
                        " litres=",item.get("receiver_volume_litres",0))
                    _split_baseline_capacity=_built_capacity
                    _prepare("side")
                    return
        if phase_elapsed>28.0:
            _fail("WET_SOLID_CSG_NOT_CERTIFIED "+
                String(runtime.session.get_last_error()))
    elif phase=="second":
        var count:=0
        for item in routes:
            if String(item.get("owner",""))==_first_owner:count+=1
        if count>=2:
            _first_outlets=count
            print("DFL4_SECOND_INLET_OK outlets=",count)
            _prepare("drain")
            return
        if phase_elapsed>30.0:_fail("SECOND_OUTLET_NOT_ACTIVATED")
    elif phase=="drain":
        if phase_elapsed<3.0:return
        if not runtime.session.dfl3_set_gate(_first_owner,false):
            _fail("CANNOT_CLOSE_GATE")
            return
        print("DFL4_DRAIN_GATE_CLOSED")
        _prepare("review")
    elif phase=="review":
        if phase_elapsed>4.0 and _review_screenshots.is_empty() and not _capture_in_flight:
            _capture("overview")
        elif phase_elapsed>5.5 and _review_screenshots.size()==1 and not _capture_in_flight:
            _capture("receiver")
        elif phase_elapsed>6.5 and _review_screenshots.size()==2 and not _capture_in_flight:
            _capture("lateral")
        if phase_elapsed>8.0:
            var render=runtime.dynamic_layer.get_report()
            if not _simultaneous_seen:
                _fail("NO_SIMULTANEOUS_OUTLETS_PROVED")
            elif int(render.get("receiver_publications",0))<=0:
                _fail("NO_RECEIVER_MESH")
            elif not _split_seen or not _merge_seen or _split_child_litres<=0:
                _fail("SPLIT_MERGE_PROOF_MISSING")
            elif _review_screenshots.size()<3 or _screenshots.size()<4:
                _fail("MISSING_VISUAL_EVIDENCE")
            elif _sdf_verified_camera_views<1:
                _fail("NO_UNOBSTRUCTED_VOXEL_SDF_CAMERA")
            elif _chain_test:
                for item in routes:
                    if not bool(item.get("is_spill",false)):
                        _original_outlet_ids.append(String(item.get("id","")))
                _prepare("third")
            else:
                _finish(0)
    elif phase=="third" or phase=="fourth":
        var found:Dictionary={}
        for item in routes:
            if bool(item.get("is_spill",false)):continue
            if String(item.get("owner",""))!=_first_owner:continue
            var candidate:=String(item.get("id",""))
            if _original_outlet_ids.has(candidate) or candidate==_chain_third_route:
                continue
            if not bool(item.get("certified",false)):continue
            found=item
            break
        if not found.is_empty() and phase_elapsed>7.0:
            var route_id:=String(found.get("id",""))
            var owner_id:=String(found.get("receiver_id",""))
            if owner_id.is_empty() or not runtime.session.dfl3_set_gate(route_id,false):
                _fail("CHAIN_FAILED_TO_ISOLATE_RECEIVER_"+phase)
                return
            if phase=="third":
                _chain_third_route=route_id
                _chain_third_owner=owner_id
                _prepare("fourth")
            else:
                _chain_fourth_route=route_id
                _chain_fourth_owner=owner_id
                _prepare("lower_fourth")
        elif phase_elapsed>38.0:
            _fail("CHAIN_NEW_RECEIVER_NOT_CERTIFIED_"+phase)
    elif phase=="lower_fourth":
        if phase_elapsed>5.0:
            _prepare("bridge_first_third")
    elif phase=="bridge_first_third" or phase=="bridge_third_fourth":
        if phase_elapsed>7.0:
            for item in routes:
                if not bool(item.get("is_spill",false)):continue
                var source_owner:=String(item.get("owner",""))
                var receiver_owner:=String(item.get("receiver_id",""))
                var delivered:=int(item.get("delivered_litres",0))
                if (source_owner==_first_receiver and receiver_owner==_chain_third_owner) or (
                    source_owner==_chain_third_owner and receiver_owner==_first_receiver):
                    _chain_first_spill_litres=maxi(_chain_first_spill_litres,delivered)
                if (source_owner==_chain_third_owner and receiver_owner==_chain_fourth_owner) or (
                    source_owner==_chain_fourth_owner and receiver_owner==_chain_third_owner):
                    _chain_second_spill_litres=maxi(_chain_second_spill_litres,delivered)
            if phase=="bridge_first_third" and _chain_first_spill_litres>0:
                _prepare("bridge_third_fourth")
                return
            if phase=="bridge_third_fourth" and _chain_first_spill_litres>0 and _chain_second_spill_litres>0:
                _prepare("chain_visual")
                return
        if phase_elapsed>50.0:
            _fail("CHAIN_SPILL_NOT_DELIVERED "+phase+" "+str(_chain_first_spill_litres)+" "+str(_chain_second_spill_litres))
    elif phase=="chain_visual":
        if phase_elapsed>2.0 and not _chain_evidence_requested:
            _chain_evidence_requested=true
            _capture("chain")
        if phase_elapsed>5.0 and not _capture_in_flight:
            if _chain_first_spill_litres<=0 or _chain_second_spill_litres<=0:
                _fail("CHAIN_NO_CAUSAL_DELIVERY")
            elif not _screenshots.any(func(path:String):return path.ends_with("dfl4_chain.png")):
                _fail("CHAIN_VISUAL_NOT_CAPTURED")
            elif not _audit_surface_sdf():
                return
            elif not _audit_occupied_link_guard():
                return
            else:
                print("DFL4_CHAIN_SPILL_GPU_PASS first=",
                    _chain_first_spill_litres," second=", _chain_second_spill_litres,
                    " ledger=",snap.get("ledger_exact",false))
                _finish(0)
    if elapsed>(280.0 if _chain_test else 145.0):_fail("SCENARIO_TIMEOUT")
