extends "res://tests/rpl2_gpu_smoke.gd"
# Fixed normal-edit geographic A/B/C fixture from the historical GPU gate.
# Baseline and candidate use identical schedule and physical source.
# No artificial source, head, recipient, SDF or altered stress semantics.
var _samples:Array=[]
var _selected:String=""
var _initial_cap:int=0
var _initial_top:float=0.0
var _crossed:bool=false
var _peak_head:float=-1e9
var _peak_requested:float=0.0
var _peak_out:int=0
var _c_arrived:int=0
var _source_closed:bool=false
var _surface:bool=false

func _source_emission(s:Dictionary)->int:
    var n:int=0
    for o:Dictionary in s.get("openings",[]):
        if String(o.get("source",""))==String(s.get("primary_owner","")):
            n+=int(o.get("emitted_litres",0))
    return n

func _observe(s:Dictionary,phase:String)->Dictionary:
    var b:Dictionary={}
    var c:Dictionary={}
    for owner:Dictionary in s.get("basins",[]):
        var at:Vector3=owner.get("center",Vector3.ZERO)
        if _selected.is_empty() and Vector2(at.x-123.0,at.z-27.0).length()<=4.0 and bool(owner.get("g20_cut",{}).get("physical_sill",false)):
            _selected=String(owner.get("id",""))
            _initial_cap=int(owner.get("capacity_litres",0))
            _initial_top=float(owner.get("maximum_head_m",0.0))
        if String(owner.get("id",""))==_selected:
            b=owner
        if Vector2(at.x-147.0,at.z-27.0).length()<=4.0:
            c[String(owner.get("id",""))]=owner
    var emitted:int=0
    var requested:float=0.0
    var active:bool=false
    for o:Dictionary in s.get("openings",[]):
        if String(o.get("source",""))!=_selected:
            continue
        emitted+=int(o.get("emitted_litres",0))
        requested+=float(o.get("g21_requested_lps",0.0))
        if String(o.get("reason","")) in ["READY","PARCEL_BUDGET_OR_SPATIAL_BACKPRESSURE","SDF_UNKNOWN_OR_REVISION"]:
            active=true
        for dest:Dictionary in c.values():
            _c_arrived=maxi(_c_arrived,int(dest.get("received_from_outlet_litres",{}).get(o.get("id",""),0)))
    _peak_requested=maxf(_peak_requested,requested)
    _peak_out=maxi(_peak_out,emitted)
    if not b.is_empty():
        var litres:int=int(b.get("litres",0))
        var cap:int=int(b.get("capacity_litres",0))
        var head:float=float(b.get("head_m",0.0))
        _peak_head=maxf(_peak_head,head)
        var previous:int=int(b.get("g21_previous_capacity_litres",0))
        if int(b.get("g21_extensions",0))>0 and previous>0 and litres>previous and cap>previous:
            _crossed=true
            if not report.has("g21_first_cross"):
                report["g21_first_cross"]={"sim_s":s.get("g20_simulated_seconds",0.0),"owner":b,"emitted":emitted,"requested_lps":requested}
        var footprint:Dictionary=runtime.session.rpl3_surface_cells(_selected)
        var mesh:MeshInstance3D=runtime.rpl_diagnostic_layer.get_node_or_null("RPL3Surface_"+_selected.replace(":","_")) as MeshInstance3D
        if bool(footprint.get("known",false)) and not bool(footprint.get("truncated",false)) and mesh!=null and mesh.mesh!=null:
            _surface=true
    var step:Dictionary=runtime.last_rpl2_step
    var entry:Dictionary={"phase":phase,"sim_s":s.get("g20_simulated_seconds",0.0),
        "b":b,"c":c,"b_emitted_litres":emitted,"b_requested_lps":requested,
        "b_active_or_pending":active,"c_from_b_litres":_c_arrived,
        "source_emitted":_source_emission(s),"mobile_litres":s.get("parcel_litres",0),
        "parcels":s.get("parcels",[]).size(),"ledger_exact":s.get("ledger_exact",false),
        "fps":Engine.get_frames_per_second(),"motion_ms":step.get("rpl3_motion_ms",0.0),
        "step_ms":step.get("rpl3_step_ms",0.0),"sdf_queries":step.get("sdf_queries",0),
        "halo":step.get("g20_halo_demands",[])}
    _samples.append(entry)
    report["g21_samples"]=_samples
    return entry

func _shot(name:String)->void:
    var camera:Camera3D=player.get_node("Camera3D")
    camera.look_at(Vector3(123,0,27),Vector3.UP)
    await RenderingServer.frame_post_draw
    var image:Image=root.get_texture().get_image()
    var folder:String=OS.get_environment("RPL2_DIAGNOSTIC_ROOT")
    if image!=null and not image.is_empty() and not folder.is_empty():
        report[name]=image.save_png(folder.path_join(name+".png"))==OK

func _seal(where:Vector3)->bool:
    await _move(where+Vector3(0,11,7),12)
    var until:int=Time.get_ticks_msec()+20000
    while Time.get_ticks_msec()<until:
        if runtime.world.can_edit_sphere(where,1.5):
            var before:int=runtime.last_revision
            controller.call("_do_edit",where,true)
            var result:String=String(controller.get("last_edit_result"))
            if result=="accepted" and runtime.last_revision==before+1:
                report["edits"].append({"p":where,"add":true,"revision":runtime.last_revision})
                return true
            if result=="no_effect":
                return true
            if result!="deferred":
                return false
        await create_timer(0.1).timeout
    return false

func _run()->void:
    if DisplayServer.get_name()=="headless":
        _finish("GPU_DESKTOP_REQUIRED",2)
        return
    DisplayServer.window_set_size(Vector2i(1280,720))
    root.size=Vector2i(1280,720)
    var scene:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
    if scene==null:
        _finish("SCENE_MISSING",3)
        return
    runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running or not runtime.session.rpl2_enabled():
        _finish("RPL2_RUNTIME_NOT_READY",4)
        return
    player=runtime.world.get_node("Player")
    controller=runtime.world.get_node("EditController")
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    controller.set_process(false)
    controller.set_process_unhandled_input(false)
    baseline=int(_snap().get("primary_litres",0))
    if baseline<=0:
        _finish("NO_INITIAL_LAKE",5)
        return
    # Physical excavation traverses the entire SDF rock rim: adjacent 1.5m
    # sphere brushes overlap 1m along an actual lake shoreline, with no
    # artificial receivers, vector fields, points or fluid injections.
    var edits:Array[Vector3]=[]
    for n in range(20):
        var x:float=108.0-float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    for n in range(13):
        var x:float=109.0+float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    for p in [Vector3(90.8,3.55,27),Vector3(89.9,3.85,27),
            Vector3(89.0,4.30,27),Vector3(88.7,4.35,26.5)]:
        edits.append(p)
    # Separate physical margin breach in another polar sector, connected
    # to the original trench by an ordinary diagonal brush. No solver
    # emitter is injected: on_edit must discover and certify the second lip
    # in revisioned VoxelTools SDF; both must actually emit positive litres.
    for i in range(18):
        edits.append(Vector3(85.0+float(i),4.10,33))
    for p in [Vector3(100,3.25,33),Vector3(101,3.20,32),
            Vector3(102,3.20,31),Vector3(103,3.25,30),
            Vector3(104,3.30,29),Vector3(105,3.35,28),
            Vector3(106,3.40,27)]:
        edits.append(p)
    # A shallow excavated depression at the end is a *real edit*, not a
    # seeded RPL recipient. Geometric certification decides whether it
    # deserves reservoir ownership.
    for p in [Vector3(121,1.6,27),Vector3(122,1.3,27),
            Vector3(123,1.3,27),Vector3(124,1.6,27),
            Vector3(123,0.3,27),Vector3(123,0.3,28)]:
        edits.append(p)
    # C is NOT an injected owner. The second downstream depression and
    # connecting saddle are only ordinary VoxelTool player brush edits.
    # The native RPL alone decides whether B has a certified crest and
    # whether any physically transported litres can actually arrive in C.
    for i in range(21):
        var x:float=125.0+float(i)
        edits.append(Vector3(x,3.05-0.035*(x-125.0),27))
    for p in [Vector3(145,1.5,27),Vector3(146,1.3,27),
            Vector3(147,1.3,27),Vector3(148,1.5,27),
            Vector3(147,0.3,27),Vector3(147,0.3,28)]:
        edits.append(p)
    print("RPL2_GPU_BEGIN edits=",edits.size())
    for i in range(edits.size()):
        if not await _edit(edits[i],i):
            _finish(String(report["reason"]),10)
            return
        if not bool(_snap().get("ledger_exact",false)):
            _finish("LEDGER_AFTER_EDIT",11)
            return
    await _move(Vector3(107,18,35),60)
    var sim0:float=float(_snap().get("g20_simulated_seconds",0.0))
    var next_sample:float=sim0
    var deadline:int=Time.get_ticks_msec()+360000
    var last:Dictionary={}
    while Time.get_ticks_msec()<deadline:
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)):
            _finish("G21_FEED_LEDGER",40)
            return
        var sim:float=float(s.get("g20_simulated_seconds",0.0))
        if sim>=next_sample:
            last=_observe(s,"feed")
            next_sample=sim+1.0
        if sim-sim0>=240.0:
            report["g21_feed_sim_s"]=sim-sim0
            break
        await create_timer(0.10).timeout
    if not report.has("g21_feed_sim_s"):
        _finish("G21_FEED_HORIZON",41)
        return
    report["g21_first_certified_cap"]=_initial_cap
    report["g21_first_certified_top"]=_initial_top
    report["g21_selected"]=_selected
    report["g21_crossed"]=_crossed
    report["g21_peak_head"]=_peak_head
    report["g21_peak_requested_lps"]=_peak_requested
    report["g21_feed_final"]=last
    report["g21_distinct_c_received"]=_c_arrived
    report["g21_surface"]=_surface
    await _shot("g21-saturated-surface")
    var event:=InputEventKey.new()
    event.keycode=KEY_F10
    event.pressed=true
    runtime.call("_input",event)
    await _shot("g21-saturated-F10")
    # Seal the already certified feeder line upstream of the occupied
    # parcel emitter. The historical wet-edit guard must remain intact.
    # The fixed X=96 plane is outside the primary lake and upstream of
    # both physical outlets near X=99.4. Derive the crossing of each
    # actual certified line and prove open->solid with ordinary brushes.
    var before_close:Dictionary=_snap()
    var mouths:Array[Vector3]=[]
    for o:Dictionary in before_close.get("openings",[]):
        if String(o.get("source",""))!=String(before_close.get("primary_owner","")) or int(o.get("emitted_litres",0))<=0:
            continue
        var throat:Vector3=o.get("throat",Vector3.ZERO)
        var exit:Vector3=o.get("exit",Vector3.ZERO)
        var direction:Vector3=(exit-throat).normalized()
        if direction.x<0.5 or throat.x<97.5:
            _finish("G21_CLOSURE_FEEDER_GEOMETRY",42)
            return
        var at:Vector3=throat+direction*((96.0-throat.x)/direction.x)
        mouths.append(at)
    report["g21_closure_positions"]=mouths
    if mouths.size()<2:
        _finish("G21_NO_SOURCE_MOUTH",42)
        return
    report["g21_closure_sdf"]=[]
    for at:Vector3 in mouths:
        var prior:Dictionary=_probe(at)
        if prior.is_empty() or float(prior.get("sdf",-1.0))<=0.0:
            _finish("G21_CLOSURE_FEEDER_NOT_OPEN",43)
            return
        if not await _seal(at):
            _finish("G21_SOURCE_SEAL_EDIT",43)
            return
        var after:Dictionary=_probe(at)
        report["g21_closure_sdf"].append({"at":at,"before":prior,"after":after})
        if after.is_empty() or float(after.get("sdf",1.0))>=0.0:
            _finish("G21_CLOSURE_FEEDER_NOT_SOLID",43)
            return
    await _move(Vector3(107,18,35),60)
    var closed:Dictionary=_snap()
    var close_sim:float=float(closed.get("g20_simulated_seconds",0.0))
    var close_emitted:int=_source_emission(closed)
    var close_primary:int=int(closed.get("primary_litres",0))
    report["g21_closed_snapshot"]=_observe(closed,"closure")
    next_sample=close_sim+1.0
    deadline=Time.get_ticks_msec()+360000
    while Time.get_ticks_msec()<deadline:
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)):
            _finish("G21_DRAIN_LEDGER",44)
            return
        var sim:float=float(s.get("g20_simulated_seconds",0.0))
        if sim>=next_sample:
            last=_observe(s,"drain")
            next_sample=sim+1.0
        if sim-close_sim>=240.0:
            report["g21_drain_sim_s"]=sim-close_sim
            _source_closed=_source_emission(s)==close_emitted and int(s.get("primary_litres",0))==close_primary
            break
        await create_timer(0.10).timeout
    report["g21_source_closed"]=_source_closed
    report["g21_drain_final"]=last
    var b:Dictionary=last.get("b",{})
    var nominal:int=int(b.get("litres_at_spill",0))
    var head:float=float(b.get("head_m",0.0))
    var sill:float=float(b.get("spill_m",0.0))
    var near:bool=not b.is_empty() and bool(b.get("g20_cut",{}).get("physical_sill",false)) and int(b.get("litres",0))>=nominal and absf(head-sill)<=0.01
    report["g21_near_sill"]=near
    var rest:bool=near and not bool(last.get("b_active_or_pending",true)) and not bool(b.get("geometry_dirty",true))
    var stable:int=0
    var end_litres:int=int(b.get("litres",0))
    for i in range(_samples.size()-1,-1,-1):
        var row:Dictionary=_samples[i]
        if String(row.get("phase",""))!="drain" or int(row.get("b",{}).get("litres",-1))!=end_litres or bool(row.get("b_active_or_pending",true)):
            break
        stable+=1
    report["g21_dormant"]=rest and stable>=10
    report["g21_dormant_samples"]=stable
    await _shot("g21-drained-surface")
    var cave:=Vector3(112,-80,48)
    await _move(cave+Vector3(0,6,0),100)
    var air:Dictionary=_probe(cave)
    var shell:bool=not air.is_empty() and float(air.get("sdf",-1.0))>0.6
    for axis:Vector3 in [Vector3.RIGHT,Vector3.LEFT,Vector3.UP,Vector3.DOWN,Vector3.FORWARD,Vector3.BACK]:
        var v:Dictionary=_probe(cave+axis*11.0)
        shell=shell and not v.is_empty() and float(v.get("sdf",1.0))<=0.16
    var final:Dictionary=_snap()
    var dry:bool=true
    for parcel:Dictionary in final.get("parcels",[]):
        if Vector3(parcel.get("position",Vector3.ZERO)).distance_to(cave)<12:
            dry=false
    for owner:Dictionary in final.get("basins",[]):
        if Vector3(owner.get("center",Vector3.ZERO)).distance_to(cave)<12:
            dry=false
    report["g21_cave"]={"known_air":not air.is_empty(),"rock_shell":shell,"dry":dry}
    if not bool(final.get("ledger_exact",false)) or not shell or not dry:
        _finish("G21_CAVE_OR_LEDGER",45)
        return
    var mode:String=OS.get_environment("G21_COMPARE_MODE")
    if mode=="candidate" and (not _crossed or not _surface or _c_arrived<=0 or _peak_out<=0 or _peak_requested<=0 or not _source_closed or not near or not bool(report["g21_dormant"])):
        _finish("G21_PHYSICAL_GATE_NOT_PROVEN",46)
        return
    if not report.has("g21_drain_sim_s") or not _source_closed:
        _finish("G21_DRAIN_OR_SOURCE_NOT_PROVEN",47)
        return
    print("G21_FOCAL_OBSERVATION mode=",mode," crossed=",_crossed," c=",_c_arrived," close=",_source_closed," near=",near," dormant=",report["g21_dormant"])
    _finish("G21_FOCAL_OBSERVATION",0)
