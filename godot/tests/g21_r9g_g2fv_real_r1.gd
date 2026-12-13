extends "res://tests/g21_r9g_g2fv_real.gd"
# R1 focal only: identical input, three variants. Equal-rate candidate
# gets the same one update per snapshot as OFF; final-rate ON gets 2 extra.
var equal:Node3D
var r1_rows:Array=[]
var photo_visible:=0
var photo_attempts:=0

func setup_layers()->void:
    super.setup_layers()
    equal=Layer.new()
    runtime.world.add_child(equal)
    equal.configure(runtime.fluid_layer.lake_material(),true)
    equal.visible=false
    runtime.terrain_edited.connect(func(_bounds:AABB,_revision:int,_command:int): equal.invalidate_visual_geometry())

func counter(layer:Node3D)->Dictionary:
    var c:Dictionary=super.counter(layer)
    var v:Dictionary=layer.get_report()["visual_g2fv"]
    for k:String in ["r1_identity_us","r1_resident_us","r1_contour_us","r1_idle_hits","r1_stable_cells","r1_dynamic_cells"]:
        c[k]=v.get(k,0)
    return c

func measure(data:Dictionary,g:Dictionary,dt:float,update:bool,photo:bool=false)->void:
    var before:Dictionary=counter(equal)
    var snapshot:PackedByteArray=var_to_bytes(data)
    # Equal frequency on exactly the same frozen inputs. No yield before
    # parent comparison; alternate equal layer before/after the pair.
    if update and rows.size()%2==0:
        equal.update_snapshot(data,view,runtime.world,dt)
    await super.measure(data,g,dt,update,false)
    if update and (rows.size()-1)%2!=0:
        equal.update_snapshot(data,view,runtime.world,dt)
    fail_if(snapshot!=var_to_bytes(data),"equal_snapshot_mutated")
    var after:Dictionary=counter(equal)
    var delta:Dictionary={}
    for k:String in before:
        delta[k]=int(after[k])-int(before[k])
    var active:Dictionary=equal.get_report()["visual_g2fv"]["active"].get(owner,{})
    r1_rows.append({"index":rows.size()-1,"update":update,"stage":stage,
        "equal_cost":delta,"equal":active,"equal_total":after,
        "final_total":counter(on),"off_total":counter(off)})
    if update:
        var n:Dictionary=equal._meshes.get(owner,{})
        audit_geometry(g,float(data["basins"][0]["head_m"]),
            float(active.get("visual_head_m",data["basins"][0]["head_m"])),n)
    if photo:
        await capture_pair(rows.back())

func orient(g:Dictionary)->void:
    # Initial camera: near vertical, close to the real waterline.
    var p:Vector3=point_for(g)
    camera.projection=Camera3D.PROJECTION_ORTHOGONAL
    camera.size=3.0
    camera.near=0.01
    camera.global_position=p+Vector3(0,0.55,0)
    camera.look_at(p,Vector3.FORWARD)

func _water_camera()->bool:
    var e:Dictionary=on._meshes.get(owner,{})
    var n:MeshInstance3D=e.get("node")
    var v:PackedVector3Array=vertices(n)
    if v.size()<3:
        return false
    var best:=Vector3.ZERO
    var best_score:=-1.0
    var candidates:=PackedVector3Array()
    var areas:Array=[]
    for i in range(0,v.size()-2,3):
        var a:Vector3=v[i]
        var b:Vector3=v[i+1]
        var c:Vector3=v[i+2]
        var area:float=(b-a).cross(c-a).length()
        var p:Vector3=(a+b+c)/3.0+n.position
        if area>0.00001:
            candidates.append(p+Vector3(0,0.10,0))
            candidates.append(p+Vector3(0,0.45,0))
            areas.append(area)
        if candidates.size()>=2048:
            break
    if candidates.is_empty():
        return false
    var vals:PackedFloat32Array=runtime.session.rpl3_batch_probe(runtime.world,candidates)
    if vals.size()!=candidates.size():
        return false
    for i in range(areas.size()):
        if is_finite(vals[i*2]) and is_finite(vals[i*2+1]) and vals[i*2]>0.02 and vals[i*2+1]>0.03:
            var score:float=float(areas[i])*minf(vals[i*2],vals[i*2+1])
            if score>best_score:
                best_score=score
                best=candidates[i*2+1]
    if best_score<0.0:
        return false
    camera.global_position=best
    camera.look_at(best-Vector3.UP,Vector3.FORWARD)
    return true

func capture_pair(row:Dictionary)->void:
    var running:bool=runtime.is_processing()
    runtime.set_process(false)
    var camera_witness:bool=_water_camera()
    # Allow mesh delivery, exclude capture wait and pixel audit from costs.
    for i in range(8):
        await process_frame
    await super.capture_pair(row)
    if camera_witness and bool(row["on"].get("visible",false)):
        photo_attempts+=1
        # Same view and unchanged text; compare actual rendered water ON
        # against a hidden-surface control. Not a substitute for human review.
        off.visible=false
        on.visible=true
        await process_frame
        await RenderingServer.frame_post_draw
        var with_water:Image=root.get_texture().get_image()
        on.visible=false
        await process_frame
        await RenderingServer.frame_post_draw
        var without:Image=root.get_texture().get_image()
        var changed:=0
        if with_water!=null and without!=null and with_water.get_size()==without.get_size():
            for y in range(120,with_water.get_height(),3):
                for x in range(0,with_water.get_width(),3):
                    var a:Color=with_water.get_pixel(x,y)
                    var b:Color=without.get_pixel(x,y)
                    if absf(a.r-b.r)+absf(a.g-b.g)+absf(a.b-b.b)>0.08:
                        changed+=1
        row["water_pixel_witness_samples"]=changed
        row["camera_clearance_witness"]=camera_witness
        if changed>=20:
            photo_visible+=1
    off.visible=true
    on.visible=false
    runtime.set_process(running)

func controlled(item:Dictionary,g:Dictionary)->void:
    # Exercise the prior real replay's same controlled heads and no-tick
    # sequence. This is not a second hydraulic campaign.
    await super.controlled(item,g)

func finish_real(reason:String)->void:
    report["r1_rows"]=r1_rows
    report["r1_visible_pairs"]=photo_visible
    report["r1_visibility_attempts"]=photo_attempts
    if is_instance_valid(equal):
        report["r1_equal_report"]=equal.get_report()
        report["r1_equal_metrics"]=counter(equal)
    report["partial_interpolation"]="DEFERRED_NO_NATIVE_INTERMEDIATE_FOOTPRINT_CERTIFICATE"
    print("G2FV_R1_SUMMARY ",JSON.stringify({"equal":report.get("r1_equal_metrics",{}),
        "visible_pairs":photo_visible,"visibility_attempts":photo_attempts}))
    super.finish_real(reason)
