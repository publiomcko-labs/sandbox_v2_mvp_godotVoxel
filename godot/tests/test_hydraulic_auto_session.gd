extends SceneTree
const OVERFLOW=preload("res://scripts/hydraulics/hydraulic_overflow_launch.gd")
const SESSION=preload("res://scripts/hydraulics/hydraulic_auto_session.gd")
const VIEW=preload("res://scripts/hydraulics/hydraulic_implicit_view.gd")
const PACING=preload("res://scripts/hydraulics/hydraulic_scout_pacing.gd")
const REPLAY=preload("res://scripts/hydraulics/hydraulic_auto_replay.gd")
class Geo extends RefCounted:
    var revision:=0
    func _generation_matches(g: int) -> bool:
        return g==1
class Model extends RefCounted:
    var id: int
    var empty_below_head:=0.0
    var section_status:=""
    func _init(n: int) -> void:
        id=n
    func water_overlaps(other: RefCounted) -> bool:
        return other.id==id
    func water_contains(_r: int,_g: int,point: Vector3) -> bool:
        return absf(point.x-id*10.0)<1.0
    func water_covers(r: int,g: int,point: Vector3) -> bool:
        return water_contains(r,g,point)
    func storage_profile(_r: int,_g: int) -> Dictionary:
        var curve:=PackedInt64Array()
        for k in 65:
            curve.append(k*1000)
        return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"revision":0,"generation":1,"origin":Vector3i(0,0,0),"size":Vector3i(2,5,2),"floor_ticks":0,"ceiling_ticks":64,"capacity_samples_ml":curve,"capacity_ml":curve[-1]}
    func storage_section(_r: int,_g: int,h: float) -> Dictionary:
        return {"status":"OBSERVED_STORAGE_SECTION" if section_status.is_empty() else section_status,"vertices":PackedVector3Array() if h<empty_below_head else PackedVector3Array([Vector3(id*10,h,0),Vector3(id*10+1,h,0),Vector3(id*10,h,1)])}

    func water_section(r: int,g: int,h: float) -> Dictionary:
        var section:=storage_section(r,g,h)
        if section_status.is_empty():
            section.status="OBSERVED_WATER_SECTION"
        return section

class PrefetchControl extends RefCounted:
    var stock_ml:=0
    var status:="READY"
    var ready_count:=0
    var calls:=0
    var _requested:=72
    var work_calls:=0
    func work() -> bool:
        work_calls+=1
        return false
    func expand() -> bool:
        calls+=1
        status="PORTS"
        return true

func _initialize() -> void:
    call_deferred("_run")

func _preview(parent: Node3D,at: float) -> Node3D:
    var view:=VIEW.new()
    parent.add_child(view)
    var triangle:=PackedVector3Array([Vector3(at,4,0),Vector3(at+1,4,0),Vector3(at,4,1)])
    if not view.append_shell(triangle) or not view.append_top(triangle,64):
        return null
    return view

# A transverse cut before a higher, flat-topped ridge is not a safe seed.
# Keep the original cut, seed beyond the last peak in the observed descent.
func _downstream_case() -> bool:
    var model:=Model.new(0)
    var section: Dictionary={"route_outlet_index":1,"control_m":4.0,"forward":Vector2.RIGHT}
    var route:=PackedVector3Array([Vector3(-0.5,3.6,0),Vector3(0,3.8,0),Vector3(0.5,4,0),Vector3(1,4,0),Vector3(1.25,3.96,0),Vector3(1.5,3.90,0),Vector3(2,3.70,0)])
    var plans:=OVERFLOW.plans_after_crest(section,route,model,0,1)
    if plans.is_empty():
        return false
    for plan in plans:
        if plan.cut!=route[1] or plan.crest!=route[3] or plan.seed_bed.x<=route[3].x or plan.seed_bed.y>=route[3].y or model.water_covers(0,1,plan.seed_bed) or plan.direction.dot(Vector3.RIGHT)<0.99 or plan.prefix[0]!=route[1] or plan.prefix[-1]!=plan.seed_bed:
            return false
    var plan: Dictionary=plans[0]
    var trace:=PackedVector3Array([plan.start,Vector3(2,3.7,0),Vector3(10,0,0)])
    var transit:=OVERFLOW.transport_path(plan,trace)
    if transit[0]!=route[1] or transit.size()!=plan.prefix.size()+trace.size() or not OVERFLOW.departure(plan,trace,trace[-1],model,0,1).ok:
        return false
    var back:=PackedVector3Array([plan.start,Vector3.ZERO])
    if OVERFLOW.departure(plan,back,back[-1],model,0,1).ok:
        return false
    var unknown:=route.duplicate()
    unknown[4]=Vector3.INF
    if not OVERFLOW.plans_after_crest(section,unknown,model,0,1).is_empty():
        return false
    var inside:=PackedVector3Array([Vector3(-0.5,3.6,0),Vector3(0,3.8,0),Vector3(0.25,4,0),Vector3(0.5,3.95,0),Vector3(0.75,3.7,0)])
    if not OVERFLOW.plans_after_crest(section,inside,model,0,1).is_empty() or not OVERFLOW.plans_after_crest(section,route.slice(0,4),model,0,1).is_empty():
        return false
    print("HYD AUTO DOWNSTREAM SEED FOCAL PASS cut=",plan.cut," crest=",plan.crest," seed=",plan.seed_bed," last_peak=true no_inside_seed=true unknown_rejected=true no_return=true prefix_separate=true")
    return true

# Reproduce a source still in native GEOMETRY after the first local route.
# With no accepted cut, the dry DOM receipt cannot create stock or a link.
func _early_case(terrain: Node3D,changed: bool,geometric: bool=false,reuse_native: bool=false) -> bool:
    var s:=SESSION.new(Geo.new(),terrain,0,1)
    var empty: Array[Dictionary]=[]
    if s.admit(Model.new(0),empty,Vector3.ZERO)!=0:
        return false
    var section: Dictionary={"anchor":Vector3(0,3.8,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"route_outlet_index":1,"control_m":3.8,"level_m":4.0,"native_rating":{"area_m2":0.2,"floor_m":3.8,"strips":PackedFloat64Array([3.8,4.0,0.0,2.0,3.8])},"native_faces":PackedFloat64Array([-1.0,3.8,1.0,4.0,-1.0,4.0,3.8])}
    var route:=PackedVector3Array([Vector3(-1,3.6,0),Vector3(0,3.8,0),Vector3(1,3.7,0),Vector3(2,3.5,0)])
    if reuse_native:
        section.left=PackedFloat64Array([3.8,4.1])
        section.right=PackedFloat64Array([3.8,4.1])
        section.step_m=1.0
    section.points=PackedVector3Array([Vector3(0,4.1,-1),Vector3(0,3.8,0),Vector3(0,4.1,1)])
    var c: RefCounted=s.nodes[0].control
    c._candidate.assign([section])
    c._paths.assign([route])
    c.status="GEOMETRY"
    s.nodes[0].mouths=[{}]
    s._sync_local_visual(0)
    var marks: Array=s.nodes[0].marks
    if marks.size()!=6 or not marks[2].visible or not marks[3].visible or marks[2].mesh.get_surface_count()!=1 or marks[3].mesh.get_surface_count()!=1:
        return false
    if not marks[4].position.is_equal_approx(route[1]+Vector3.UP*0.12):
        return false
    s.set_xray(false)
    if marks[2].material_override.no_depth_test or marks[3].material_override.no_depth_test:
        return false
    s.set_xray(true)
    var key:=s.candidate()
    if key!=Vector2i(0,0) or s.ports.size()!=0 or s.source_on:
        return false
    s.started(key)
    var plans: Array[Dictionary]=s.plans(key)
    if not s.is_early(key) or plans.is_empty() or s.candidate()!=Vector2i(-1,-1):
        return false
    var plan: Dictionary=plans[0].duplicate(true)
    if geometric:
        plan["scout_method"]="GEOMETRIC"
    var rest:=Vector3(10,0,0)
    var dom_seed: Variant=Vector3(10.03125,0.09375,0.03125) if geometric else null
    var child_mouths: Array[Dictionary]=[]
    if geometric:
        child_mouths.append({"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"position":Vector3(11,3.8,0),"approach":Vector3(10,3.5,0),"downstream":Vector3(12,3.5,0)})
    var trajectory:=PackedVector3Array([plan.start,Vector3(2,3.5,0),rest])
    var view:=_preview(terrain,10)
    var old_stock:=s.ledger.stocks[0]
    if s.record_early(key,plan,PackedVector3Array([plan.start,Vector3(2,3.5,0),Vector3.ZERO]),Vector3.ZERO,Model.new(1),empty,view):
        return false # a Scout returning to its own source is not an outlet
    if geometric:
        if s.record_early(key,plan,trajectory,rest,Model.new(1),child_mouths,view) or s.record_early(key,plan,trajectory,rest,Model.new(1),child_mouths,view,Vector3.ZERO) or s.record_early(key,plan,trajectory,rest,Model.new(1),child_mouths,view,Vector3.INF):
            return false
        if s.admit(Model.new(1),child_mouths,rest,Vector3.ZERO)>=0 or s.nodes.size()!=1 or s.ledger.stocks[0]!=old_stock:
            return false
    if not s.record_early(key,plan,trajectory,rest,Model.new(1),child_mouths,view,dom_seed):
        return false
    if s.nodes.size()!=1 or s.ledger.links.size()!=0 or not s.step() or s.ledger.stocks[0]!=old_stock or s.ledger.transit_ml()!=0 or not view.get_child(1).visible:
        return false
    c.model=s.nodes[0].model
    c.profile=s.ledger.profiles[0]
    c.sections.assign([section])
    var final_path:=route.duplicate()
    if changed:
        for j in final_path.size():
            final_path[j]+=Vector3(0,0,1)
    c.routes.assign([final_path])
    c.ready_count=1
    c.status="READY"
    if not s._publish(0) or not s.ledger.conserved() or s.ledger.stocks[0]!=old_stock or not s.early.is_empty():
        return false
    if changed and not reuse_native:
        if s.nodes.size()!=1 or s.ledger.links.size()!=0 or s.candidate()!=key or view.is_queued_for_deletion()==geometric:
            return false
        if geometric:
            if not s.retained_doms.has(0):
                return false
            s.started(key)
            var next: Dictionary=s.plans(key)[0].duplicate(true)
            next.scout_method="GEOMETRIC"
            var high:=Vector3(8,1,0)
            var fresh:=PackedVector3Array([next.start,Vector3(3,3,1),high])
            var tail:=PackedVector3Array([high,Vector3(8.5,0.8,0),Vector3(9,0.6,0),Vector3(9.5,0.3,0),rest])
            var survey: Dictionary={"status":"RIM_CANDIDATE","relocated":true,"revision":0,"generation":1,"authorized":false,"ceiling_ticks":64,"crest":child_mouths[0].position,"source_surface":rest,"descent_path":tail}
            if s.reuse_retained_dom(key,next,fresh,high):
                return false
            survey.generation=2
            if s.reuse_retained_dom(key,next,fresh,high,survey,dom_seed):
                return false
            survey.generation=1
            if not s.reuse_retained_dom(key,next,fresh,high,survey,dom_seed) or s.nodes.size()!=2 or s.nodes[1].preview!=view or s.nodes[1].control_seed!=dom_seed or s.ledger.links.size()!=1 or s.ledger.stocks[1]!=0 or not s.retained_doms.is_empty() or not s.ledger.conserved():
                return false
            print("HYD AUTO RETAINED DOM FOCAL PASS changed_route=true fresh_descent=true original_seed=true stale_guard=true dry_before_link=true conserved=true")
    else:
        if s.nodes.size()!=2 or s.ledger.links.size()!=1 or s.ledger.links[0].receipt.scout_method!=("GEOMETRIC" if geometric else "GRAVITY") or s.ledger.stocks[1]!=0 or s.nodes[1].preview!=view or view.is_queued_for_deletion() or s.ports[key].state!="LINKED" or s.candidate()!=Vector2i(-1,-1) or s.ledger.links[0].receipt.route[0]!=plan.cut or s.ledger.links[0].receipt.local_prefix_samples!=plan.prefix.size() or s.ledger.links[0].receipt.route[plan.prefix.size()]!=plan.start:
            return false
        if geometric and (s.nodes[1].rest!=rest or s.nodes[1].control_seed!=dom_seed or s.nodes[1].control._seed!=dom_seed or s.ledger.links[0].receipt.route[-1]!=rest):
            return false
    s.close()
    return true

func _rebound_cut_case(terrain: Node3D) -> bool:
    var s:=SESSION.new(Geo.new(),terrain,0,1)
    var empty: Array[Dictionary]=[]
    if s.admit(Model.new(0),empty,Vector3.ZERO)!=0:
        return false
    var section: Dictionary={"anchor":Vector3(0,3.8,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"route_outlet_index":1,"control_m":3.8,"level_m":4.0,"left":PackedFloat64Array([3.8,4.1]),"right":PackedFloat64Array([3.8,4.1]),"step_m":1.0,"points":PackedVector3Array([Vector3(0,4.1,-1),Vector3(0,3.8,0),Vector3(0,4.1,1)])}
    var route:=PackedVector3Array([Vector3(-1,3.6,0),Vector3(0,3.8,0),Vector3(1,3.7,0),Vector3(2,3.5,0)])
    var c: RefCounted=s.nodes[0].control
    c._candidate.assign([section])
    c._paths.assign([route])
    c.status="GEOMETRY"
    s.nodes[0].mouths=[{}]
    var key:=s.candidate()
    s.started(key)
    var plan: Dictionary=s.plans(key)[0].duplicate(true)
    plan.scout_method="GEOMETRIC"
    var rest:=Vector3(10,0,0)
    var seed:=Vector3(10.03125,0.09375,0.03125)
    var trace:=PackedVector3Array([plan.start,Vector3(2,3.5,0),rest])
    var view:=_preview(terrain,10)
    if not s.record_early(key,plan,trace,rest,Model.new(1),empty,view,seed):
        return false
    var next:=section.duplicate(true)
    next.anchor=Vector3(0.25,3.775,0)
    next.forward=Vector2.RIGHT.rotated(deg_to_rad(15.0))
    next.normal=Vector2(-next.forward.y,next.forward.x)
    next.left=PackedFloat64Array([3.775,4.1])
    next.right=next.left.duplicate()
    next.native_faces=PackedFloat64Array([-1.0,3.7,1.0,4.0,-1.0,4.0,3.7])
    next.native_rating={"area_m2":0.3,"floor_m":3.7,"strips":PackedFloat64Array([3.7,4.0,2.0,0.0,3.7])}
    s.nodes[0].sections=[next.duplicate(true)]
    var e: Dictionary=s.early[0]
    var rebased:=s._revalidate_geometric_plan(0,0,e)
    if rebased.is_empty() or not rebased.get("rebound_cut",false) or absf(float(rebased.cut.x)-0.25)>0.0001 or rebased.start!=plan.start or rebased.seed_bed!=plan.seed_bed or rebased.prefix[-1]!=plan.seed_bed:
        return false
    # Missing native area or a new cut beyond the already launched seed
    # cannot be bridged by coordinate proximity.
    s.nodes[0].sections[0].native_faces=PackedFloat64Array()
    if not s._revalidate_geometric_plan(0,0,e).is_empty():
        return false
    s.nodes[0].sections[0]=next.duplicate(true)
    s.nodes[0].sections[0].native_faces=PackedFloat64Array([2.0,3.7,4.0,4.0,2.0,4.0,3.7])
    if not s._revalidate_geometric_plan(0,0,e).is_empty():
        return false
    s.nodes[0].sections[0]=next.duplicate(true)
    s.nodes[0].sections[0].anchor=Vector3(1.5,3.6,0)
    if not s._revalidate_geometric_plan(0,0,e).is_empty():
        return false
    s.nodes[0].sections.clear()
    c.model=s.nodes[0].model
    c.profile=s.ledger.profiles[0]
    c.sections.assign([next])
    # Final preferred launch ray is not the one that produced the DOM.
    var final_path:=route.duplicate()
    for j in final_path.size():
        final_path[j]+=Vector3(0,0,0.9)
    c.routes.assign([final_path])
    c.ready_count=1
    c.status="READY"
    if not s._publish(0) or s.nodes.size()!=2 or s.ledger.links.size()!=1 or s.nodes[1].preview!=view or s.nodes[1].control_seed!=seed or s.ledger.stocks[1]!=0 or not s.ledger.conserved():
        return false
    var link: Dictionary=s.ledger.links[0]
    var ok: bool=absf(float(link.receipt.route[0].x)-0.25)<0.0001 and link.receipt.route[-1]==rest and link.receipt.scout_method=="GEOMETRIC"
    s.close()
    return ok

func _geometric_tail_case() -> bool:
    var start:=Vector3(2,3.0,0)
    var stop:=Vector3(8.5,2.5,0)
    var seed:=Vector3(10.03125,0.09375,0.03125)
    var trace:=PackedVector3Array([start,stop])
    var tail:=PackedVector3Array([Vector3(8.5,2.5,0),Vector3(9,1.9,0),Vector3(9.5,0.9,0),Vector3(10,0.0,0)])
    var survey:={"status":"RIM_CANDIDATE","relocated":true,"authorized":false,"revision":0,"generation":1,"descent_path":tail,"source_surface":tail[-1]}
    var joined:=SESSION.OVERFLOW.geometric_dom_tail(trace,stop,survey,seed,Model.new(1),Model.new(0),0,1)
    if joined.size()!=trace.size()+tail.size()+1 or joined[-1]!=seed:
        return false
    survey.generation=2
    if not SESSION.OVERFLOW.geometric_dom_tail(trace,stop,survey,seed,Model.new(1),Model.new(0),0,1).is_empty():
        return false
    survey.generation=1
    survey.descent_path=PackedVector3Array([tail[0],tail[-1]])
    return SESSION.OVERFLOW.geometric_dom_tail(trace,stop,survey,seed,Model.new(1),Model.new(0),0,1).is_empty()

# Validate the mapping and fixed streaming anchor independently of the
# custom Voxel engine. The Windows replay still has to observe real colliders.
func _replay_case(terrain: Node3D) -> bool:
    if not REPLAY.enabled(true,false,0,"20261119","1") or REPLAY.enabled(false,false,0,"20261119","1") or REPLAY.enabled(true,true,0,"20261119","1") or REPLAY.enabled(true,false,1,"20261119","1") or REPLAY.enabled(true,false,0,"20261120","1") or REPLAY.enabled(true,false,0,"20261119","0"):
        return false
    var launch:=REPLAY.launch_transform()
    if launch.origin!=Vector3(34.92336,22.0,-51.77179) or not (-launch.basis.z*6.0).is_equal_approx(REPLAY.VELOCITY):
        return false
    var parent:=Node3D.new()
    terrain.add_child(parent)
    parent.position=Vector3(5,22,18)
    parent.rotation.y=0.5
    var viewer:=Node3D.new()
    var camera:=Node3D.new()
    parent.add_child(viewer)
    parent.add_child(camera)
    var old:=viewer.transform
    var camera_before:=camera.global_transform
    if not REPLAY.anchor(terrain,viewer) or not terrain.to_local(viewer.global_position).is_equal_approx(REPLAY.VIEWER_ANCHOR) or camera.global_transform!=camera_before:
        return false
    viewer.transform=old
    if viewer.transform!=old:
        return false
    parent.queue_free()
    print("HYD AUTO REPLAY CORRIDOR FOCAL PASS original_launch=true fixed_viewer=true camera_independent=true restore=true seed_and_mode_guard=true")
    return true

# Two observed heads on one identical native rating, dry receiver and
# no competing link. Verify requested rate vs actual integer-ledger dose.
func _replay_source_case(terrain: Node3D) -> bool:
    var s:=SESSION.new(Geo.new(),terrain,0,1)
    var empty: Array[Dictionary]=[]
    for i in 3:
        if s.admit(Model.new(i),empty,Vector3(i*10,0,0))!=i:
            return false
    var section: Dictionary={"control_m":3.8,"level_m":4.0,"native_rating":{"area_m2":0.02,"floor_m":3.8,"strips":PackedFloat64Array([3.8,4.0,0.0,0.2,3.8])}}
    s.nodes[0].sections=[section]
    s.nodes[1].sections=[section,section]
    s.nodes[0].base=false
    s.nodes[1].base=false
    var initial: int=s.ledger.input_ml
    s.arm_replay_source()
    s.toggle_source()
    if s.source_on or s.try_replay_source() or not s.replay_source_pending or s.ledger.input_ml!=initial:
        return false
    if s.ledger.add_link(0,1,0,3.8,108)!=0 or s.try_replay_source():
        return false
    # A reverse route is not the required distinct A-B-C path.
    if s.ledger.add_link(1,0,0,3.8,108)!=1 or s.try_replay_source():
        return false
    if s.ledger.add_link(1,2,1,3.8,108)!=2:
        return false
    s.ledger.links[2].reciprocal_pending=true
    if s.try_replay_source():
        return false
    s.ledger.links[2].erase("reciprocal_pending")
    s.geo.revision=1
    if s.try_replay_source():
        return false
    s.geo.revision=0
    if not s.try_replay_source() or not s.source_on or s.replay_source_pending or not s.replay_source_started or s.speed!=10 or s.source_lps!=1000.0 or s.ledger.input_ml!=initial or not s.ledger.cascade_chain().is_empty():
        return false
    if not s.step() or s.ledger.input_ml<=initial or not s.ledger.conserved():
        return false
    s.toggle_source()
    var paused: int=s.ledger.input_ml
    if s.source_on or s.try_replay_source() or not s.step() or s.ledger.input_ml!=paused:
        return false
    s.toggle_source()
    if not s.source_on or s.try_replay_source():
        return false
    s.close()
    print("HYD AUTO REPLAY SOURCE FOCAL PASS dry_chain=true return_guard=true pending_guard=true stale_guard=true starts_once=true manual_pause_resume=true no_fake_delivery=true conserved=true")
    return true

func _flow_case(terrain: Node3D,target_ml: int) -> Dictionary:
    var s:=SESSION.new(Geo.new(),terrain,0,1)
    var empty: Array[Dictionary]=[]
    if s.admit(Model.new(0),empty,Vector3.ZERO)!=0 or s.admit(Model.new(1),empty,Vector3(10,0,0))!=1:
        return {}
    var section: Dictionary={"control_m":3.8,"level_m":4.0,"native_rating":{"area_m2":0.02,"floor_m":3.8,"strips":PackedFloat64Array([3.8,4.0,0.0,0.2,3.8])}}
    s.nodes[0].sections=[section]
    if not s.ledger.step(0,float(target_ml-s.ledger.stocks[0])/100.0,PackedFloat64Array()):
        return {}
    for i in 98:
        if not s.step():
            return {}
    if s.ledger.add_link(0,1,0,3.8,108)!=0 or not s.step() or s.last_flow_samples.size()!=1 or not s.ledger.conserved():
        return {}
    var receipt: Dictionary=s.last_flow_samples[0]
    if receipt.tick!=100 or receipt.rating_status!="OBSERVED_LOCAL_ESTIMATE" or receipt.receiver_stock_ml!=0 or receipt.requested_lps!=receipt.free_lps or absf(receipt.sent_lps-receipt.requested_lps)>0.010001 or receipt.sent_total_ml!=s.ledger.transit_ml() or not receipt.conserved:
        return {}
    s.close()
    return receipt

func _prefetch_case(terrain: Node3D) -> bool:
    var s:=SESSION.new(Geo.new(),terrain,0,1)
    var empty: Array[Dictionary]=[]
    if s.admit(Model.new(0),empty,Vector3.ZERO)!=0 or s.admit(Model.new(1),empty,Vector3(10,0,0))!=1:
        return false
    if s.ledger.add_link(0,1,0,0.5,1000)!=0:
        return false
    s.speed=10
    s._forecast_net_lps=PackedFloat64Array([0.0,0.06])
    # Forecast alone is not sufficient when there is ample capacity.
    if not s._growth_need(1).is_empty():
        return false
    # Actual integer-mL packet reservation, receiver still visually dry.
    if not s.ledger.step(0,0.0,PackedFloat64Array([300.0])) or s.ledger.stocks[1]!=0 or s.ledger.transit_ml()!=30000:
        return false
    var need:=s._growth_need(1)
    if need.is_empty() or need.reason!="COMMITTED_LOOKAHEAD" or need.room_ml!=34000 or need.reserved_ml!=30000 or need.head_m!=0.0:
        return false
    s.speed=1
    if not s._growth_need(1).is_empty():
        return false
    s.speed=10
    s.geo.revision=1
    if not s._growth_need(1).is_empty():
        return false
    s.geo.revision=0
    s._update_growth_forecast(PackedFloat64Array([300.0]))
    if not is_equal_approx(s._forecast_net_lps[1],300.0) or not is_equal_approx(s._forecast_net_lps[0],-300.0):
        return false
    # No prefetch in the settled case, even with reserved packets.
    s._forecast_net_lps.fill(0.0)
    if not s._growth_need(1).is_empty():
        return false
    s._forecast_net_lps[1]=0.06
    var before: int=s.ledger.input_ml
    var cap: int=s.ledger.profiles[1].capacity_ml
    var control:=PrefetchControl.new()
    s.nodes[0].extension_failed=true
    s.nodes[1].base=false
    s.nodes[1].control=control
    s.work()
    if control.calls!=1 or control.status!="PORTS" or s.ledger.input_ml!=before or s.ledger.profiles[1].capacity_ml!=cap or s.ledger.transit_ml()!=30000 or not s.ledger.conserved():
        return false
    # Even at the artificial cap, forecast never grants extra room.
    # The ledger must refuse further unreserved packets until geometric
    # publication; the forecast is not a bypass of the original guard.
    if not s.ledger.step(0,1000.0,PackedFloat64Array([1000.0])) or not s.ledger.step(0,1000.0,PackedFloat64Array([1000.0])) or s.ledger.room(1)!=0 or s.ledger.transit_ml()!=cap or not s.ledger.conserved():
        return false
    print("HYD AUTO CAPACITY PREFETCH FOCAL PASS early_dry_receiver=true reserved_ml=",need.reserved_ml," room_ml=",need.room_ml," speed_scaled=true stale_guard=true zero_net_guard=true observed_capacity_guard=true conserved=true")
    s.close()
    return true

# Independent forward cache delivery can exceed the raw mouth rating.
# It must request observation even after a split, without creating room.
# During candidate DOM, the emitting model and all speculative controls
# are frozen; eligible published controls progress using one dispatch.
func _background_growth_case(terrain: Node3D) -> bool:
    var g:=Geo.new()
    var s:=SESSION.new(g,terrain,0,1)
    var empty: Array[Dictionary]=[]
    var controls: Array[PrefetchControl]=[]
    for i in 4:
        if s.admit(Model.new(i),empty,Vector3(i*10,0,0))!=i:
            return false
        var ctl:=PrefetchControl.new()
        controls.append(ctl)
        s.nodes[i].control=ctl
        s.nodes[i].base=i==2
    s.nodes[3].base=false
    s.early[3]={"state":"BLOCKED"}
    s.speed=10
    var e:=s.ledger.add_link(0,1,0,1.0,20)
    s.ledger.links[e].q_lps=0.2
    s._update_growth_forecast(PackedFloat64Array([0.05]))
    if s._forecast_net_lps[1]!=0.2 or s.ledger.members(1).size()!=1:
        return false
    var input:=s.ledger.input_ml
    var before:=s.ledger.stocks.duplicate()
    var old_cap: int=s.ledger.profiles[1].capacity_ml
    # Source is also eligible in isolation, but is frozen during its DOM.
    s._forecast_net_lps[0]=0.5
    s._forecast_net_lps[2]=0.5
    s._forecast_net_lps[3]=0.5
    if s.work(0)!=1 or controls[1].calls!=1 or controls[0].calls!=0 or controls[2].calls!=0 or controls[3].calls!=0:
        return false
    if s.work(0)!=1 or controls[1].work_calls!=1:
        return false
    g.revision=1
    if s.work(0)!=-1 or controls[1].work_calls!=1:
        return false
    g.revision=0
    if s.ledger.input_ml!=input or s.ledger.stocks!=before or s.ledger.profiles[1].capacity_ml!=old_cap or not s.ledger.conserved():
        return false
    s.early.erase(3)
    s.close()
    print("HYD AUTO BACKGROUND GROWTH FOCAL PASS emitter_frozen=true speculative_guard=true independent_cache_forecast=true stale_guard=true one_dispatch=true conserved=true")
    return true

func _interface_section(cap: float,reverse: bool) -> Dictionary:
    var direction:= -1.0 if reverse else 1.0
    var faces:=PackedFloat64Array([0,1,direction,1,direction,cap,1,0,1,direction,cap,0,cap,1])
    return {"anchor":Vector3(0,1,0),"forward":Vector2(direction,0),"normal":Vector2(0,direction),"revision":0,"generation":1,"control_m":1.0,"level_m":cap,"native_faces":faces,"native_rating":SESSION.RATING.prepare(faces,cap-1.0)}

func _reciprocal_prefetch_case(terrain: Node3D) -> bool:
    var s:=SESSION.new(Geo.new(),terrain,0,1)
    var empty: Array[Dictionary]=[]
    if s.admit(Model.new(0),empty,Vector3.ZERO)!=0 or s.admit(Model.new(1),empty,Vector3(10,0,0))!=1:
        return false
    var full: Dictionary=s.ledger.profiles[1].duplicate(true)
    var small:=full.duplicate(true)
    small.ceiling_ticks=32
    small.capacity_samples_ml=full.capacity_samples_ml.slice(0,33)
    small.capacity_ml=small.capacity_samples_ml[-1]
    s.ledger.profiles[1]=small
    var a:=_interface_section(4.0,false)
    var b:=_interface_section(2.0,true)
    s.nodes[0].base=false
    s.nodes[1].base=false
    s.nodes[0].sections=[a]
    s.nodes[1].sections=[b]
    var joint:=SESSION.INTERFACE.shared(a,b)
    if joint.is_empty():
        return false
    var e:=s.ledger.add_link(0,1,0,1.0,5)
    if e<0 or not s.ledger.reconcile_links(e,-1,joint,0,b):
        return false
    s._forecast_net_lps=PackedFloat64Array([0.0,0.0])
    var need:=s._growth_need(1)
    if need.get("reason")!="RECIPROCAL_APERTURE_LOOKAHEAD" or need.interface.edge!=1 or need.interface.common_cap_m!=2.0 or s.ledger.stocks[1]!=0 or not s._growth_need(0).is_empty():
        return false
    s.geo.revision=1
    if not s._growth_need(1).is_empty():
        return false
    s.geo.revision=0
    var input: int=s.ledger.input_ml
    var before:=s.ledger.stocks.duplicate()
    var rate_before:=SESSION.INTERFACE.local_rate(joint,s.ledger.level(0),s.ledger.level(1))
    var ctl:=PrefetchControl.new()
    s.nodes[0].extension_failed=true
    s.nodes[1].control=ctl
    s.work()
    if ctl.calls!=1 or s.ledger.stocks!=before or s.ledger.input_ml!=input or s.ledger.profiles[1].capacity_ml!=small.capacity_ml:
        return false
    var widened:=_interface_section(4.0,true)
    if not s.ledger.replace_profile(1,full):
        return false
    s.nodes[1].sections=[widened]
    s.nodes[1].ready_count+=1
    s._reciprocal_links()
    var after: Dictionary=s.ledger.links[e].receipt.shared_section
    var rate_after:=SESSION.INTERFACE.local_rate(after,s.ledger.level(0),s.ledger.level(1))
    if after.level_m!=4.0 or rate_after<=rate_before or not s._growth_need(1).is_empty() or s.ledger.stocks!=before or not s.ledger.conserved():
        return false
    print("HYD AUTO RECIPROCAL PREFETCH FOCAL PASS dry_receiver=true no_stock_change=true common_cap_before=",joint.level_m," common_cap_after=",after.level_m," q_before=",rate_before," q_after=",rate_after," stale_guard=true conserved=true")
    s.close()
    return true

func _merged_prefetch_case(terrain: Node3D) -> bool:
    var s:=SESSION.new(Geo.new(),terrain,0,1)
    var empty: Array[Dictionary]=[]
    if s.admit(Model.new(0),empty,Vector3.ZERO)!=0 or s.admit(Model.new(1),empty,Vector3(10,0,0))!=1:
        return false
    var full: Dictionary=s.ledger.profiles[0].duplicate(true)
    var small:=full.duplicate(true)
    small.ceiling_ticks=32
    small.capacity_samples_ml=full.capacity_samples_ml.slice(0,33)
    small.capacity_ml=small.capacity_samples_ml[-1]
    s.ledger.profiles[0]=small
    # Fixture start with the same independently measured wet head.
    s.ledger.stocks[0]=30000
    s.ledger.stocks[1]=30000
    s.ledger.input_ml=60000
    s.nodes[0].base=false
    s.nodes[1].base=false
    var a:=_interface_section(2.0,false)
    var b:=_interface_section(4.0,true)
    s.nodes[0].sections=[a]
    s.nodes[1].sections=[b]
    var shared:=SESSION.INTERFACE.shared(a,b)
    var edge:=s.ledger.add_link(0,1,0,1.0,5)
    if shared.is_empty() or not s.ledger.reconcile_links(edge,-1,shared,0,b) or not s.ledger.try_merge(edge):
        return false
    s.ports[Vector2i(0,0)]={"state":"LINKED","edge":edge}
    s.ports[Vector2i(1,0)]={"state":"LINKED","edge":edge}
    s._refresh_dynamic_candidates()
    if not s.ledger.links[edge].dynamic_terminal_observed:
        return false
    s.nodes[0].sections.append({"anchor":Vector3(3,2,0)})
    s._refresh_dynamic_candidates()
    if s.ledger.links[edge].dynamic_terminal_observed:
        return false
    s.nodes[0].sections.pop_back()
    s._forecast_net_lps=PackedFloat64Array([0.0,1.0])
    var need:=s._growth_need(0)
    if need.get("reason")!="MERGED_LOOKAHEAD" or need.net_lps!=1.0 or need.stock_ml!=60000 or need.room_ml!=4000 or not s._growth_need(1).is_empty():
        return false
    var before:=s.ledger.stocks.duplicate()
    if not s.ledger.replace_profile(0,full) or s.ledger.room(0)!=4000:
        return false
    s.nodes[0].sections=[_interface_section(4.0,false)]
    s.nodes[0].ready_count+=1
    s._reciprocal_links()
    if s.ledger.room(1)!=68000 or s.ledger.stocks!=before or s.ledger.groups()!=1 or not s.ledger.conserved():
        return false
    print("HYD AUTO MERGED PREFETCH FOCAL PASS limiting_leaf=true shared_cap_guard=true aggregate_forecast=true unresolved_port_guard=true stocks_preserved=true conserved=true")
    s.close()
    return true

func _crest_cache_policy(terrain: Node3D) -> bool:
    var s:=SESSION.new(Geo.new(),terrain,0,1)
    var empty: Array[Dictionary]=[]
    s.admit(Model.new(0),empty,Vector3.ZERO)
    s.admit(Model.new(1),empty,Vector3(10,0,0))
    s.ledger.streaming_forward=true
    s.nodes[0].base=false
    var c: RefCounted=s.nodes[0].control
    var proof:={"port":0,"revision":0,"generation":1,"inventory_complete":true,"cap_m":4.0,"anchor":Vector3.ZERO,"forward":Vector2.RIGHT}
    s.nodes[0].sections=[{"anchor":Vector3.ZERO,"forward":Vector2.RIGHT}]
    s.ledger.add_link(0,1,0,3.0,3)
    s.ports[Vector2i(0,0)]={"state":"LINKED","edge":0}
    c.reason="OBSERVED_BANK_CAP_LIMIT"
    c.cache_receipt=proof.duplicate()
    s._refresh_flow_cache()
    if not s.ledger.cache_edges.is_empty():
        return false
    c.reason="CREST_FLOW_CACHE_OBSERVED"
    s._refresh_flow_cache()
    if s.ledger.cache_edges.get(0,-1)!=0:
        return false
    s.ports[Vector2i(0,1)]={"state":"UNSEEN"}
    s._refresh_flow_cache()
    if not s.ledger.cache_edges.is_empty():
        return false
    s.ports.erase(Vector2i(0,1))
    c.cache_receipt.revision=1
    s._refresh_flow_cache()
    if not s.ledger.cache_edges.is_empty():
        return false
    c.cache_receipt.revision=0
    s.ledger.links[0].reciprocal_pending=true
    s._refresh_flow_cache()
    var ok:=s.ledger.cache_edges.is_empty() and s.ledger.conserved()
    s.close()
    return ok

func _run() -> void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    if not _background_growth_case(terrain):
        push_error("HYD AUTO BACKGROUND GROWTH FAIL")
        quit(1)
        return
    if not _crest_cache_policy(terrain):
        push_error("HYD AUTO CREST CACHE POLICY FAIL")
        quit(1)
        return
    print("HYD AUTO CREST CACHE POLICY FOCAL PASS positive_proof=true budget_not_proof=true pending_route_guard=true stale_guard=true reciprocal_guard=true")
    if not _replay_case(terrain):
        push_error("HYD AUTO ADAPTER FAIL replay corridor")
        quit(1)
        return
    if not _reciprocal_prefetch_case(terrain):
        push_error("HYD AUTO RECIPROCAL PREFETCH FAIL")
        quit(1)
        return
    if not _merged_prefetch_case(terrain):
        push_error("HYD AUTO MERGED PREFETCH FAIL")
        quit(1)
        return
    if not _prefetch_case(terrain):
        push_error("HYD AUTO ADAPTER FAIL capacity prefetch")
        quit(1)
        return
    if not _replay_source_case(terrain):
        push_error("HYD AUTO ADAPTER FAIL replay source")
        quit(1)
        return
    var low:=_flow_case(terrain,61600)
    var high:=_flow_case(terrain,63200)
    if low.is_empty() or high.is_empty() or high.head_m<=low.head_m or high.free_lps<=low.free_lps or high.sent_lps<=low.sent_lps:
        push_error("HYD AUTO ADAPTER FAIL variable head flow telemetry")
        quit(1)
        return
    print("HYD AUTO LINK FLOW FOCAL PASS low_m=",low.head_m," high_m=",high.head_m," low_lps=",low.sent_lps," high_lps=",high.sent_lps," same_cut=true exact_integer_dose=true conserved=true")
    if not _downstream_case():
        push_error("HYD AUTO ADAPTER FAIL downstream seed")
        quit(1)
        return
    if not _early_case(terrain,false) or not _early_case(terrain,true):
        push_error("HYD AUTO ADAPTER FAIL early route reconciliation")
        quit(1)
        return
    if not _early_case(terrain,false,true) or not _early_case(terrain,true,true):
        push_error("HYD AUTO ADAPTER FAIL geometric early route reconciliation")
        quit(1)
        return
    if not _early_case(terrain,true,true,true) or not _geometric_tail_case():
        push_error("HYD AUTO NATIVE GEOMETRIC REUSE FAIL")
        quit(1)
        return
    print("HYD AUTO NATIVE GEOMETRIC REUSE FOCAL PASS changed_ray=true native_witness=true connected_dom_tail=true stale_and_gap_rejected=true")
    if not _rebound_cut_case(terrain):
        push_error("HYD AUTO REBOUND CUT FAIL")
        quit(1)
        return
    print("HYD AUTO REBOUND CUT FOCAL PASS shifted_plane=true native_witness=true same_trace_and_dom=true no_guessed_connector=true invalid_face_and_late_cut_rejected=true")
    print("HYD AUTO GEOMETRIC RECEIVER FOCAL PASS provenance=true canonical_revalidation=true changed_cut_rejected=true dry_before_link=true conserved=true")
    print("HYD AUTO DOM CONTROL SEED FOCAL PASS same_native_seed=true separate_route_endpoint=true missing_or_foreign_rejected=true preserved_on_promotion=true conserved=true")
    print("HYD AUTO LOCAL CUT VISUAL FOCAL PASS before_native_cut=true profile_line=true filled_vertical_section=true crest_marker=true xray_toggle=true")
    print("HYD AUTO EARLY RECEIVER FOCAL PASS before_native_cut=true no_water_before_cut=true source_return_rejected=true retained_preview=true exact_plan_promoted=true changed_plan_rejected=true")
    var s:=SESSION.new(Geo.new(),terrain,0,1)
    var empty: Array[Dictionary]=[]
    if s.admit(Model.new(0),empty,Vector3.ZERO)!=0 or s.admit(Model.new(1),empty,Vector3(10,0,0))!=1 or s.admit(Model.new(1),empty,Vector3(10,0,0))!=-1:
        push_error("HYD AUTO ADAPTER FAIL disjoint admission")
        quit(1)
        return
    var source_view:=_preview(terrain,0)
    var receiver_view:=_preview(terrain,10)
    if not s.retain_preview(0,source_view) or not s.retain_preview(1,receiver_view) or not s.draw() or s.nodes[1].surface.visible or not receiver_view.get_child(1).visible or receiver_view.top_count!=3:
        push_error("HYD AUTO ADAPTER FAIL dry preview")
        quit(1)
        return
    s.set_search_visible(false)
    if receiver_view.get_child(1).visible:
        push_error("HYD AUTO ADAPTER FAIL C hide")
        quit(1)
        return
    s.set_search_visible(true)
    # Isolate orchestration from native SDF producer. Native rating receipt
    # shape is supplied rather than calling a real Voxel backend.
    var section: Dictionary={"anchor":Vector3(0,3.8,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"route_outlet_index":1,"control_m":3.8,"level_m":4.0,"native_rating":{"area_m2":0.2,"floor_m":3.8,"strips":PackedFloat64Array([3.8,4.0,0.0,2.0,3.8])}}
    section.native_faces=PackedFloat64Array([-1.0,3.8,1.0,4.0,-1.0,4.0,3.8])
    var route:=PackedVector3Array([Vector3(-1,3.6,0),Vector3(0,3.8,0),Vector3(1,3.7,0),Vector3(2,3.5,0)])
    for i in 2:
        var c: RefCounted=s.nodes[i].control
        var mouth:=section.duplicate(true)
        mouth.anchor+=Vector3(i*10,0,0)
        if i==1:
            mouth.forward=Vector2.RIGHT
        c.model=s.nodes[i].model
        c.profile=s.ledger.profiles[i]
        c.sections.assign([mouth])
        var path:=route.duplicate()
        for j in path.size():
            path[j]+=Vector3(i*10,0,0)
        c.routes.assign([path])
        c.ready_count=1
        s.nodes[i].mouths=[{}]
        if not s._publish(i) or s.nodes[i].marks.size()!=3 or not s.nodes[i].marks[2].visible:
            push_error("HYD AUTO ADAPTER FAIL measured mouth visual")
            quit(1)
            return
    # Both controls are observed; the source is still OFF.
    s.source_lps=50.0
    var key:=s.candidate()
    if key!=Vector2i(0,0) or s.plans(key).is_empty() or s.ledger.level(0)>=3.8:
        push_error("HYD AUTO ADAPTER FAIL anticipation")
        quit(1)
        return
    s.started(key)
    if s.candidate()!=Vector2i(1,0) or not s.connect_receiver(key,1,PackedVector3Array([Vector3(0,3.92,0),Vector3(10,0,0)]),true):
        push_error("HYD AUTO ADAPTER FAIL route")
        quit(1)
        return
    # The receiver has its own queued mouth despite zero stock. This focal
    # stops that route intentionally; no fabricated downstream geometry.
    var dry_key:=s.candidate()
    if dry_key!=Vector2i(1,0) or s.ledger.stocks[1]!=0 or s.source_on:
        push_error("HYD AUTO ADAPTER FAIL dry eager")
        quit(1)
        return
    s.started(dry_key)
    s.reject(dry_key,"FOCAL_END_OF_FIXTURE")
    if s.candidate()!=Vector2i(-1,-1) or not s.step() or s.ledger.stocks[1]!=0 or s.ledger.transit_ml()!=0 or not s.draw() or not receiver_view.get_child(1).visible or s.nodes[1].surface.visible:
        push_error("HYD AUTO ADAPTER FAIL dry conservation/visibility")
        quit(1)
        return
    print("HYD AUTO EAGER VISUAL FOCAL PASS source_off=true dry_child=true retained_preview=true measured_mouth=true no_early_transfer=true duplicate_guard=true")
    var budget:=12000
    for i in 20:
        budget=PACING.adapt(budget,16000,10000)
    if budget!=PACING.MAX_US or PACING.adapt(budget,90000,12000)!=PACING.MIN_US or PACING.adapt(PACING.MIN_US,16000,1000)>PACING.MIN_US+1500:
        push_error("HYD AUTO ADAPTER FAIL adaptive pacing")
        quit(1)
        return
    print("HYD AUTO PACING FOCAL PASS max_dispatches=",PACING.MAX_DISPATCHES," max_us=",budget," heavy_frame_backoff=true gradual_recovery=true")
    # Regression: charge the source, enqueue exactly 1 mL via the real
    # ledger, let it travel at the real route delay. The mock native section
    # is legitimately empty below a small visual threshold (both APIs).
    s.nodes[1].model.empty_below_head=0.015
    if not s.ledger.step(0,100.0,PackedFloat64Array([0.0])) or not s.ledger.step(0,0.0,PackedFloat64Array([0.01])) or s.ledger.transit_ml()!=1:
        push_error("HYD AUTO ADAPTER FAIL tiny packet admission")
        quit(1)
        return
    var spans: Dictionary=s._inflight_spans()
    if not spans.has(0) or spans[0][0].x>0.00001 or spans[0][-1].y>=1.0 or not s.draw() or s.ledger.stocks[1]!=0:
        push_error("HYD AUTO ADAPTER FAIL first packet visualization")
        quit(1)
        return
    var due: int=s.ledger.packets[0].due
    while s.ledger.tick<due:
        if not s.step() or not s.draw():
            push_error("HYD AUTO ADAPTER FAIL tiny packet arrival")
            quit(1)
            return
    if s.ledger.stocks[1]!=1 or s.ledger.delivered_ml!=1 or s.nodes[1].render_state!="SUBRESOLUTION" or s.nodes[1].surface.visible or not s.fault.is_empty() or not s.ledger.conserved():
        push_error("HYD AUTO ADAPTER FAIL first millilitre")
        quit(1)
        return
    # Same mock profile served by the original base API, which is how
    # the natural receiver is admitted before native cut reconciliation.
    s.nodes[1].base=true
    s.nodes[1].render_head=NAN
    if not s.draw() or s.nodes[1].render_state!="SUBRESOLUTION" or not s.fault.is_empty():
        push_error("HYD AUTO ADAPTER FAIL base subresolution")
        quit(1)
        return
    s.nodes[1].base=false
    s.nodes[1].render_head=NAN
    s.source_on=true
    var arrival_tick:=s.ledger.tick
    var reserved_block_seen:=false
    for i in 250:
        if not s.step() or not s.draw():
            push_error("HYD AUTO ADAPTER FAIL continuing balance/draw")
            quit(1)
            return
        if s.ledger.tick%SESSION.FLOW_SAMPLE_TICKS==0 and s.last_flow_samples.size()==1:
            var sample: Dictionary=s.last_flow_samples[0]
            if sample.requested_lps>0.0 and sample.receiver_room_ml==0 and sample.sent_lps==0.0:
                reserved_block_seen=true
    if not reserved_block_seen or s.ledger.tick<=arrival_tick or s.nodes[1].render_state!="WET" or not s.nodes[1].surface.visible or s.ledger.stocks[1]<=1 or s.ledger.delivered_ml<=1 or not s.ledger.conserved() or s.prelaunches!=2 or s.returned_receivers!=1:
        push_error("HYD AUTO ADAPTER FAIL delivery")
        quit(1)
        return
    print("HYD AUTO MICROSCOPIC DELIVERY FOCAL PASS first_ml=1 base_and_expanded=true continue_ticks=",s.ledger.tick-arrival_tick," receiver_ml=",s.ledger.stocks[1]," visible=true conserved=true reserved_capacity_telemetry=true")
    print("HYD AUTO ADAPTER FOCAL PASS before_spill=true duplicate_guard=true overlap_guard=true receiver_ml=",s.ledger.stocks[1]," transit_ml=",s.ledger.transit_ml()," conserved=true")
    s.nodes[1].model.section_status="INVALID"
    s.nodes[1].render_head=NAN
    if s.draw() or s.fault!="SURFACE_RECEIPT_2_INVALID" or s.step() or not s.ledger.conserved():
        push_error("HYD AUTO ADAPTER FAIL invalid receipt guard")
        quit(1)
        return
    print("HYD AUTO SURFACE GUARD FOCAL PASS invalid_receipt_rejected=true ledger_preserved=true")
    s.close()
    terrain.queue_free()
    quit(0)
