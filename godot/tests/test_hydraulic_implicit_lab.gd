extends SceneTree
const VIEW=preload("res://scripts/hydraulics/hydraulic_implicit_view.gd")

func _initialize() -> void:
    call_deferred("_run")

func _renderer() -> bool:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    terrain.position=Vector3(-2,4,8)
    var camera:=Camera3D.new()
    root.add_child(camera)
    camera.position=Vector3(7,8,9)
    var before:=camera.global_transform
    var view: Node3D=VIEW.new()
    terrain.add_child(view)
    var triangle:=PackedVector3Array([Vector3.ZERO,Vector3.RIGHT,Vector3.BACK])
    var large:=PackedVector3Array()
    for i in range(int(VIEW.CHUNK_VERTICES/3.0)):
        large.append_array(triangle)
    var ok: bool=view.append_shell(large)
    var first: MeshInstance3D=view.get_child(0)
    var mesh:=first.mesh
    ok=ok and view.append_shell(triangle) and view.shell_count==large.size()+3 and first.mesh==mesh
    ok=ok and mesh.surface_get_array_len(0)==large.size() and view.get_child_count()==2
    ok=ok and not view.append_shell(PackedVector3Array([Vector3.ZERO]))
    ok=ok and not view.append_top(triangle,16) and view.top_count==0
    var plane:=PackedVector3Array([Vector3(0,1,0),Vector3(1,1,0),Vector3(0,1,1)])
    ok=ok and view.append_top(plane,16) and view.top_count==3
    var water_plane:=PackedVector3Array([Vector3(0,0.5,0),Vector3(1,0.5,0),Vector3(0,0.5,1)])
    ok=ok and view.set_water(water_plane,0.5) and view.water_count==3
    var water_mesh: MeshInstance3D=view.get_child(view.get_child_count()-1)
    ok=ok and water_mesh.material_override.albedo_color!=first.material_override.albedo_color
    view.set_search_visible(false)
    ok=ok and not first.visible and water_mesh.visible
    view.set_search_visible(true)
    ok=ok and first.visible and water_mesh.visible
    ok=ok and not view.set_water(plane,0.5) and view.water_count==3
    ok=ok and view.set_water(PackedVector3Array(),0.0) and view.water_count==0 and not water_mesh.visible
    view.set_xray(false)
    ok=ok and not first.material_override.no_depth_test and camera.global_transform==before and view.global_position==terrain.global_position
    view.visible=false
    ok=ok and not view.visible
    terrain.queue_free()
    camera.queue_free()
    return ok

class FixtureGeometry extends RefCounted:
    var revision:=7
    var generation:=3
    var captures:=0
    var available:=true
    var changed:=false
    var offset:=Vector3i.ZERO
    const LO:=Vector3i(-17,-4,-15)
    const HI:=Vector3i(17,3,15)
    func _generation_matches(value: int) -> bool:
        return value==generation
    func capture_field(origin: Vector3i,size: Vector3i) -> Dictionary:
        var end:=origin+size-Vector3i.ONE
        var result: Dictionary={"available":false,"revision":revision,"generation":generation,"origin":origin,"size":size}
        if not available:
            return result
        for axis in range(3):
            if origin[axis]<LO[axis]+offset[axis] or end[axis]>HI[axis]+offset[axis]:
                return result
        captures+=1
        var bytes:=PackedByteArray()
        bytes.resize(size.x*size.y*size.z*2)
        for z in range(size.z):
            for x in range(size.x):
                for y in range(size.y):
                    var dx:=origin.x+x-offset.x
                    var dz:=origin.z+z-offset.z
                    var h:=origin.y+y
                    var raw:=roundi(64.0*(float(h)+1.5-float(dx*dx+dz*dz)/50.0))
                    # A byte mutation with unchanged revision must fail the
                    # exact final check, regardless of the epoch fast path.
                    if changed and dx==0 and h==-2 and dz==0:
                        raw+=1
                    bytes.encode_s16(2*((z*size.x+x)*size.y+y),raw)
        result["available"]=true
        result["bytes"]=bytes
        return result

func _native_and_owner() -> bool:
    if not ClassDB.class_exists("DomainSnapshotProbe"):
        return false
    OS.set_environment("HYD_SCOUT_VISUAL_LAB","1")
    var observer_script: Script=load("res://scripts/hydraulics/domain_incremental_observer.gd")
    if observer_script==null:
        return false
    var source: RefCounted=observer_script.new()
    var geo:=FixtureGeometry.new()
    var start: Dictionary=source.begin_implicit(geo,Vector3i(0,-22,0),Vector3i(-1,-2,-1),Vector3i(0,0,0),24,3)
    if start.get("status")!="PENDING":
        print("HYD IMPLICIT OWNER BEGIN FAIL ",start)
        return false
    var progress: Dictionary={}
    var cursor:=0
    var shell:=PackedVector3Array()
    var top:=PackedVector3Array()
    var live_pages:=0
    for i in range(30000):
        progress=source.advance_implicit(61,2000)
        if progress.get("status") not in ["PENDING","READY"]:
            print("HYD IMPLICIT OWNER STEP FAIL ",progress)
            return false
        while cursor<int(progress.get("admitted",0)):
            var page: Dictionary=source.implicit_page(cursor,17)
            if page.get("status")!="OBSERVED_GEOMETRY" or page.get("authorized",true) or page.get("certified",true) or page.get("cursor",0)<=cursor:
                return false
            shell.append_array(page.shell)
            top.append_array(page.top)
            cursor=page.cursor
            if not page.shell.is_empty() and progress.status=="PENDING":
                live_pages+=1
        if progress.get("status")=="READY":
            break
    if progress.get("status")!="READY" or cursor!=int(progress.get("admitted",-1)) or int(progress.get("expansions",0))<=0 or live_pages<2 or shell.is_empty() or top.is_empty():
        print("HYD IMPLICIT OWNER FINAL FAIL ",progress)
        return false
    var profile: Dictionary=source.implicit_profile()
    var curve: PackedInt64Array=profile.get("capacity_samples_ml",PackedInt64Array())
    if profile.get("status")!="OBSERVED_PROFILE" or profile.get("authorized",true) or profile.get("certified",true) or profile.get("parts")!=cursor or curve.is_empty() or absf(float(profile.get("capacity_ml",0))-703800623.0)>1000.0:
        print("HYD IMPLICIT OWNER PROFILE FAIL ",profile)
        return false
    var view: Node3D=VIEW.new()
    root.add_child(view)
    var ok: bool=view.append_shell(shell)
    for i in range(0,top.size(),VIEW.CHUNK_VERTICES):
        ok=ok and view.append_top(top.slice(i,mini(top.size(),i+VIEW.CHUNK_VERTICES)),24)
    ok=ok and view.shell_count==shell.size() and view.top_count==top.size()
    var wrong_epoch: Dictionary=source._native.call("implicit_geometry_page",8,3,0,17)
    ok=ok and wrong_epoch.get("status")=="STALE"
    var model: RefCounted=source._native.implicit_water_model(7,3)
    if not is_instance_valid(model):
        return false
    var section: Dictionary=model.water_section(7,3,1.5)
    ok=ok and section.get("status")=="OBSERVED_WATER_SECTION" and section.vertices==top
    ok=ok and model.water_overlaps(model) and model.water_covers(7,3,Vector3.ZERO)
    ok=ok and model.water_section(8,3,1.5).get("status")=="STALE"
    geo.changed=true
    ok=ok and source.implicit_profile().get("status")=="STALE"
    geo.revision+=1
    ok=ok and source.advance_implicit(61,2000).get("status")=="STALE"
    source.cancel()
    ok=ok and source.drain().get("status")=="IDLE"
    ok=ok and model.water_profile(7,3).get("capacity_ml")==profile.capacity_ml
    var geo2:=FixtureGeometry.new()
    geo2.offset=Vector3i(50,0,0)
    var receiver: RefCounted=observer_script.new()
    var start2: Dictionary=receiver.begin_implicit(geo2,Vector3i(800,-22,0),Vector3i(33,-4,-15),Vector3i(66,2,14),24,3)
    if start2.get("status")!="PENDING":
        return false
    var progress2: Dictionary={}
    for i in range(30000):
        progress2=receiver.advance_implicit(256,2000)
        if progress2.get("status")!="PENDING":
            break
    if progress2.get("status")!="READY":
        return false
    var model2: RefCounted=receiver._native.implicit_water_model(7,3)
    if not is_instance_valid(model2):
        return false
    receiver.cancel()
    ok=ok and receiver.drain().get("status")=="IDLE" and not model.water_overlaps(model2)
    var flow: RefCounted=ClassDB.instantiate("HydraulicLinkPreview") as RefCounted
    ok=ok and is_instance_valid(flow) and flow.configure_implicit_source(model,2)
    ok=ok and flow.input(1,profile.capacity_ml)==0 and flow.step() and flow.state().source_ml==profile.capacity_ml
    ok=ok and not flow.attach_implicit_receiver(model,24,5.0,1000)
    ok=ok and flow.attach_implicit_receiver(model2,24,5.0,1000) and flow.input(2,1000)==0 and flow.step()
    ok=ok and flow.state().transit_ml==1000 and flow.state().destination_ml==0
    ok=ok and flow.step() and flow.state().destination_ml==0 and flow.step()
    ok=ok and flow.state().destination_ml==1000 and flow.state().conserved and not flow.state().authorized
    print("HYD IMPLICIT NATIVE WATER FLOW ","PASS" if ok else "FAIL")
    view.queue_free()
    print("HYD IMPLICIT OWNER ", "PASS" if ok else "FAIL"," parts=",cursor," expansions=",progress.get("expansions")," live_pages=",live_pages," capacity_ml=",profile.get("capacity_ml"))
    return ok

func _run() -> void:
    var visual_ok:=_renderer()
    print("HYD IMPLICIT GODOT VIEW PASS" if visual_ok else "HYD IMPLICIT GODOT VIEW FAIL")
    # Stock Godot is sufficient for the independent renderer test only.
    # The Windows runner must never set this switch; it requires the native
    # binding and actual observer integration focal in addition.
    if OS.get_environment("HYD_IMPLICIT_VIEW_ONLY")=="1":
        quit(0 if visual_ok else 1)
        return
    var native_ok:=_native_and_owner()
    print("HYD IMPLICIT NATIVE AND OWNER PASS" if native_ok else "HYD IMPLICIT NATIVE AND OWNER FAIL")
    quit(0 if visual_ok and native_ok else 1)
