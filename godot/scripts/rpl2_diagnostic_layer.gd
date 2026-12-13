extends Node3D
# RPL3: moving parcels are instanced; cold basins have cached SDF-clipped
# geometry using the same material as the source lake. Geometry owns no mass.
var parcel_instances: MultiMeshInstance3D
var _water: StandardMaterial3D
var _meshes: Dictionary = {}
var _last_parcels := 0
var _last_basins := 0
var _rebuilds := 0
var _sdf_queries := 0
var _triangles := 0
var _max_visual_head_error_m := 0.0
var _visual_head_samples := 0
# G2f-V is presentation-only; never writes a Native field.
var _visual_enabled := false
var _v_targets: Dictionary = {}
var _v_session: Object
var _v_world: Node
var _v_revision := -1
var _v_stats: Dictionary = {}
var _v_probe_us := 0
var _v_mesh_us := 0
var _v_frame_us := 0
var _v_frames := 0
var _v_max_frame_us := 0
var _v_residency_checks := 0
var _v_lattice_hits := 0
var _v_lattice_misses := 0
# R1: monotonic snapshot identity tokens, only compare full footprint at ingress.
var _v_identity_serial:=0
var _v_identity_us:=0
var _v_resident_us:=0
var _v_contour_us:=0
var _v_idle_hits:=0
var _v_stable_cells:=0
var _v_dynamic_cells:=0
const V_MAX_LAG := 0.02
const V_RATE := 0.24
const V_MAX_FRAME_DELTA := 0.004
const V_MAX_LATTICE := 8192
var _show_g20_cuts := false
var _g20_cut_mesh: MeshInstance3D
var _g20_label: Label3D
var _g20_cut_signature := ""
var _g20_interface_mesh: MeshInstance3D
var _g20_interface_signature := ""
var _g21_mouth_mesh: MeshInstance3D
var _g21_mouth_signature := ""

func g20_cuts_enabled() -> bool:
    return _show_g20_cuts

func configure(shared_material: StandardMaterial3D = null, visual_enabled: bool = false) -> void:
    _visual_enabled=visual_enabled
    _water=shared_material
    if _water==null:
        _water=StandardMaterial3D.new()
        _water.albedo_color=Color(0.04,0.58,0.92,0.82)
        _water.transparency=BaseMaterial3D.TRANSPARENCY_ALPHA
        _water.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
        _water.cull_mode=BaseMaterial3D.CULL_DISABLED
    parcel_instances=MultiMeshInstance3D.new()
    var ball:=SphereMesh.new()
    ball.radius=1.0
    ball.height=2.0
    ball.radial_segments=8
    ball.rings=4
    ball.material=_water
    var instances:=MultiMesh.new()
    instances.transform_format=MultiMesh.TRANSFORM_3D
    instances.mesh=ball
    instances.instance_count=0
    parcel_instances.multimesh=instances
    add_child(parcel_instances)

# Collect exactly the connected wet footprint cell centers and four corners.
# All probes retain UNKNOWN rather than inferring missing terrain from air.
func _gather_surface_sdf(session:Object,world:Node,
        centers:Array,head:float,spacing:float) -> Dictionary:
    var seen:Dictionary={}
    var positions:=PackedVector3Array()
    var half:float=spacing*0.5
    for center:Vector2 in centers:
        var points:Array=[
            Vector3(center.x,head,center.y),
            Vector3(center.x-half,head,center.y-half),
            Vector3(center.x+half,head,center.y-half),
            Vector3(center.x+half,head,center.y+half),
            Vector3(center.x-half,head,center.y+half)]
        for point:Vector3 in points:
            if not seen.has(point):
                seen[point]=true
                positions.append(point)
    var cache:Dictionary={}
    var offset:int=0
    while offset<positions.size():
        var count:int=mini(8192,positions.size()-offset)
        var subset:=PackedVector3Array()
        for i in range(count):
            subset.append(positions[offset+i])
        var probe_start:=Time.get_ticks_usec()
        var values:PackedFloat32Array=session.rpl3_batch_probe(world,subset)
        _v_probe_us+=Time.get_ticks_usec()-probe_start
        if values.size()!=subset.size():
            return {}
        for i in range(count):
            var value:float=values[i]
            var known:bool=not is_nan(value) and not is_inf(value)
            cache[subset[i]]={"known":known,
                "sdf":value if known else -1.0}
        _sdf_queries+=subset.size()
        offset+=count
    return cache

func _clip_cell(p:Vector2,h:float,size:float,
        cache:Dictionary, margin:float=0.02) -> Array:
    var middle:Dictionary=cache.get(
        Vector3(p.x,h,p.y),{})
    if not bool(middle.get("known",false)) or float(
            middle.get("sdf",-1.0))<=margin:
        return []
    var a:float=size*0.5
    var corners:Array=[
        Vector2(p.x-a,p.y-a),Vector2(p.x+a,p.y-a),
        Vector2(p.x+a,p.y+a),Vector2(p.x-a,p.y+a)]
    var distances:Array=[]
    for corner:Vector2 in corners:
        var q:Dictionary=cache.get(
            Vector3(corner.x,h,corner.y),{})
        if not bool(q.get("known",false)):
            return []
        distances.append(float(q.get("sdf",-1.0))-margin)
    var polygon:Array=[]
    for i in range(4):
        var n:int=(i+1)%4
        var inside:bool=float(distances[i])>0.0
        var neighbor:bool=float(distances[n])>0.0
        if inside:
            polygon.append(corners[i])
        if inside!=neighbor:
            var t:float=clampf(
                float(distances[i])/
                (float(distances[i])-float(distances[n])),0.0,1.0)
            polygon.append(corners[i].lerp(corners[n],t))
    return polygon

func _build(owner:String,node:MeshInstance3D,session:Object,
        world:Node,head:float) -> Dictionary:
    var g:Dictionary=session.rpl3_surface_cells(owner)
    if not bool(g.get("known",false)) or bool(g.get("truncated",false)):
        node.mesh=null
        return {"revision":-1,"head":head}
    var st:=SurfaceTool.new()
    st.begin(Mesh.PRIMITIVE_TRIANGLES)
    var size:float=float(g.get("spacing_m",0.75))
    var cells:Array=g.get("cells",[])
    var cache:Dictionary=_gather_surface_sdf(
        session,world,cells,head,size)
    if cache.is_empty() and not cells.is_empty():
        node.mesh=null
        return {"revision":-1,"head":head}
    var triangles:=0
    var area:=0.0
    # A physically shallow G20 waterline must not be clipped away by
    # the legacy 2cm visual clearance. Keep real SDF signs authoritative.
    var margin:float=0.0 if bool(g.get("g20_adaptive",false)) else 0.02
    for center:Vector2 in cells:
        var polygon:Array=_clip_cell(center,head,size,cache,margin)
        for j in range(1,polygon.size()-1):
            for vertex:Vector2 in [polygon[0],polygon[j+1],polygon[j]]:
                st.set_normal(Vector3.UP)
                st.add_vertex(Vector3(vertex.x,head,vertex.y))
            triangles+=1
            area+=absf((polygon[j]-polygon[0]).cross(polygon[j+1]-polygon[0]))*0.5
    var mesh_start:=Time.get_ticks_usec()
    if triangles>0:
        var mesh:ArrayMesh=st.commit()
        mesh.surface_set_material(0,_water)
        node.mesh=mesh
    else:
        node.mesh=null
    _v_mesh_us+=Time.get_ticks_usec()-mesh_start
    node.position.y=0.0
    _rebuilds+=1
    _triangles=triangles
    return {"revision":int(g.get("revision",-1)),"head":head,"area":area,"triangles":triangles,
        "knots":int(g.get("capacity_knots",0)),
        "generation":int(g.get("surface_generation",0))}

func update_snapshot(data:Dictionary,session:Object=null,
        world:Node=null, visual_dt:float=0.0) -> void:
    var update_start:=Time.get_ticks_usec()
    if parcel_instances==null:
        return
    var parcels:Array=data.get("parcels",[])
    var mm:=parcel_instances.multimesh
    if mm.instance_count!=parcels.size():
        mm.instance_count=parcels.size()
    for i in parcels.size():
        var p:Dictionary=parcels[i]
        var axes:Vector3=p.get("half_axes",Vector3.ONE*0.1)
        if String(p.get("phase","")) in ["UNKNOWN","TERRAIN_CONFLICT"]:
            axes*=0.96
        mm.set_instance_transform(i,Transform3D(
            Basis().scaled(Vector3(
                maxf(axes.x,0.02),maxf(axes.y,0.02),maxf(axes.z,0.02))),
            p.get("position",Vector3.ZERO)))
    var basins:Array=data.get("basins",[])
    if _visual_enabled:
        _v_set_targets(data,session,world)
        _v_present(visual_dt)
    else:
        # Native head is authoritative; presentation never writes it back.
        # No cross-generation or unproved interpolated geometry is introduced.
        var existing:Dictionary={}
        for basin:Dictionary in basins:
            var id:String=String(basin.get("id",""))
            var head:float=float(basin.get("head_m",0.0))
            var revision:int=int(basin.get("revision",-1))
            var knots:int=int(basin.get("g20_capacity_knots",0))
            var generation:int=int(basin.get("surface_generation",0))
            var threshold:float=0.005 if bool(basin.get("g20_adaptive",false)) else 0.05
            existing[id]=true
            if not _meshes.has(id):
                var node:=MeshInstance3D.new()
                node.name="RPL3Surface_"+id.replace(":","_")
                add_child(node)
                _meshes[id]={"node":node,"revision":-1,"head":-1e10}
            var entry:Dictionary=_meshes[id]
            var target:MeshInstance3D=entry["node"]
            if bool(basin.get("geometry_dirty",false)):
                _v_event(id,"dirty")
                target.mesh=null
                entry["revision"]=-1
                entry["area"]=0.0
                entry["triangles"]=0
                continue
            if session!=null and world!=null and (
                    int(entry.get("generation",-1))!=generation or
                    int(entry["revision"])!=revision or
                    int(entry.get("knots",0))!=knots or
                    absf(float(entry["head"])-head)>=threshold):
                var why:String="head"
                if int(entry.get("generation",-1))!=generation:
                    why="generation"
                elif int(entry["revision"])!=revision:
                    why="revision"
                elif int(entry.get("knots",0))!=knots:
                    why="knots"
                _v_event(id,why)
                var new_entry:Dictionary=_build(id,target,session,world,head)
                new_entry["node"]=target
                _meshes[id]=new_entry
            elif target.mesh!=null:
                # Exact current head, no mesh rebuild for sub-5cm rise.
                target.position.y=head-float(entry["head"])
            var rendered:Dictionary=_meshes[id]
            if target.mesh!=null:
                var visual_head:float=float(rendered["head"])+target.position.y
                _max_visual_head_error_m=maxf(_max_visual_head_error_m,absf(visual_head-head))
                _visual_head_samples+=1
        for id:String in _meshes.keys():
            if not existing.has(id):
                var old:MeshInstance3D=_meshes[id]["node"]
                old.visible=false
                old.queue_free()
                _meshes.erase(id)
    _last_parcels=parcels.size()
    _last_basins=basins.size()
    if _show_g20_cuts:
        _update_g20_cut(data.get("g20_last_cut",{}))
        _update_g20_interfaces(data.get("g20_virtual_interfaces",[]))
        _update_g21_mouths(data)
    _v_record_frame(Time.get_ticks_usec()-update_start)

func toggle_g20_cuts() -> bool:
    _show_g20_cuts=not _show_g20_cuts
    _g20_cut_signature=""
    _g20_interface_signature=""
    _g21_mouth_signature=""
    if _g21_mouth_mesh!=null:
        _g21_mouth_mesh.visible=_show_g20_cuts
    if _g20_interface_mesh!=null:
        _g20_interface_mesh.visible=_show_g20_cuts
    if _g20_cut_mesh!=null:
        _g20_cut_mesh.visible=_show_g20_cuts
    if _g20_label!=null:
        _g20_label.visible=_show_g20_cuts
    return _show_g20_cuts

func _update_g20_cut(cut:Dictionary) -> void:
    if not bool(cut.get("initialized",false)):
        if _g20_cut_mesh!=null:
            _g20_cut_mesh.visible=false
        if _g20_label!=null:
            _g20_label.visible=false
        return
    var anchor:Vector3=cut.get("anchor",Vector3.ZERO)
    var radius:float=float(cut.get("rectangle_radius_m",0.0))
    var target:float=float(cut.get("target_m",anchor.y))
    var closed:float=float(cut.get("closed_m",anchor.y))
    var opened:float=float(cut.get("open_m",target))
    var has_open:bool=int(cut.get("open_cm",-1))>=0
    var signature:String=str(anchor,radius,target,closed,opened,cut.get("state"),
        cut.get("capacity_certified_litres",cut.get("capacity_litres")),
        cut.get("capacity_operational_litres"),cut.get("capacity_limit_state"),
        cut.get("physical_sill"),cut.get("sdf_queries"),cut.get("increment_cm"))
    if signature==_g20_cut_signature:
        return
    _g20_cut_signature=signature
    if _g20_cut_mesh==null:
        _g20_cut_mesh=MeshInstance3D.new()
        _g20_cut_mesh.name="G20CutSearchWindow_NOT_TERRAIN"
        var mat:=StandardMaterial3D.new()
        mat.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
        mat.vertex_color_use_as_albedo=true
        _g20_cut_mesh.material_override=mat
        add_child(_g20_cut_mesh)
        _g20_label=Label3D.new()
        _g20_label.billboard=BaseMaterial3D.BILLBOARD_ENABLED
        _g20_label.font_size=28
        _g20_label.pixel_size=0.007
        add_child(_g20_label)
    var mesh:=ImmediateMesh.new()
    mesh.surface_begin(Mesh.PRIMITIVE_LINES)
    # Window outlines are diagnostic work horizons, NOT walls or liquid.
    _append_cut_outline(mesh,anchor,target,radius,Color(1.0,0.8,0.15))
    if int(cut.get("closed_cm",0))>0:
        _append_cut_outline(mesh,anchor,closed,radius,Color(0.2,1.0,0.35))
    if int(cut.get("local_partition_cm",0))>0:
        var local_head:float=float(cut.get("floor_m",anchor.y))+0.01*float(cut.get("local_partition_cm",0))
        _append_cut_outline(mesh,anchor,local_head,radius,Color(0.1,0.8,1.0))
    if has_open:
        _append_cut_outline(mesh,anchor,opened,radius,Color(1.0,0.2,0.2))
    mesh.surface_end()
    _g20_cut_mesh.mesh=mesh
    _g20_cut_mesh.visible=true
    _g20_label.position=Vector3(anchor.x,target+0.45,anchor.z)
    var c_cert:int=int(cut.get("capacity_certified_litres",cut.get("capacity_litres",0)))
    var c_oper:int=int(cut.get("capacity_operational_litres",c_cert))
    var sill:String="unknown"
    if bool(cut.get("physical_sill",false)):
        sill="%.3f m" % float(cut.get("physical_sill_m",0.0))
    _g20_label.text="G20 %s | cut %d cm / step %d cm\nclosed %d cm / open %d cm\nCcert %d L / Coper %d L | %s | sill %s\n%d SDF | %.2f ms | window, not wall" % [
        String(cut.get("state","")),int(cut.get("target_cm",0)),
        int(cut.get("increment_cm",0)),int(cut.get("closed_cm",0)),
        int(cut.get("open_cm",-1)),c_cert,c_oper,
        String(cut.get("capacity_limit_state","PENDING_GEOMETRY")),sill,
        int(cut.get("sdf_queries",0)),float(cut.get("work_ms",0.0))]
    _g20_label.visible=true

# Cyan marks a real certified virtual connection, never physical geometry.
func _update_g20_interfaces(links:Array) -> void:
    var signature:String=str(links)
    if signature==_g20_interface_signature:
        return
    _g20_interface_signature=signature
    if _g20_interface_mesh==null:
        _g20_interface_mesh=MeshInstance3D.new()
        _g20_interface_mesh.name="G20VirtualSections_NOT_TERRAIN"
        var material:=StandardMaterial3D.new()
        material.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
        material.vertex_color_use_as_albedo=true
        _g20_interface_mesh.material_override=material
        add_child(_g20_interface_mesh)
    var mesh:=ImmediateMesh.new()
    var started:bool=false
    for link:Dictionary in links:
        if int(link.get("section_count",0))<=0 or float(link.get("wet_area_m2",0.0))<=0.0:
            continue
        if String(link.get("state","")) in ["PENDING_UNKNOWN","PENDING_EDIT_REMAP"]:
            continue
        if not started:
            mesh.surface_begin(Mesh.PRIMITIVE_LINES)
            started=true
        mesh.surface_set_color(Color(0.1,0.8,1.0))
        mesh.surface_add_vertex(link.get("section_from",Vector3.ZERO))
        mesh.surface_set_color(Color(0.1,0.8,1.0))
        mesh.surface_add_vertex(link.get("section_to",Vector3.ZERO))
    if started:
        mesh.surface_end()
        _g20_interface_mesh.mesh=mesh
        _g20_interface_mesh.visible=true
    else:
        _g20_interface_mesh.mesh=null

# Orange: certified external path; green: operational throat/exit;
# magenta: measured hydraulic crest; white: actual sampled relay birth.
# Draw only when F10 is enabled. No terrain probes or physics changes.
func _g21_line(mesh:ImmediateMesh,a:Vector3,b:Vector3,color:Color)->void:
    mesh.surface_set_color(color)
    mesh.surface_add_vertex(a)
    mesh.surface_set_color(color)
    mesh.surface_add_vertex(b)

func _update_g21_mouths(data:Dictionary)->void:
    var paths:Array=[]
    var crests:Array[Vector3]=[]
    var births:Array=[]
    var revision:int=int(data.get("revision",-1))
    for receipt:Dictionary in data.get("relay_births",[]):
        if int(receipt.get("revision",-2))==revision:
            births.append(receipt)
    for opening:Dictionary in data.get("openings",[]):
        if int(opening.get("revision",-2))!=revision:
            continue
        var path:Array=opening.get("certified_path",[])
        if path.size()>1:
            paths.append([opening.get("throat",Vector3.ZERO),opening.get("exit",Vector3.ZERO),path])
    for basin:Dictionary in data.get("basins",[]):
        for proof:Dictionary in basin.get("r14_sill_candidates",[]):
            if proof.has("crest_position"):
                crests.append(proof["crest_position"])
    var signature:String=str(paths,crests,births)
    if signature==_g21_mouth_signature:
        return
    _g21_mouth_signature=signature
    if _g21_mouth_mesh==null:
        _g21_mouth_mesh=MeshInstance3D.new()
        _g21_mouth_mesh.name="G21PhysicalMouthAndBirthWitnesses"
        var mat:=StandardMaterial3D.new()
        mat.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
        mat.vertex_color_use_as_albedo=true
        _g21_mouth_mesh.material_override=mat
        add_child(_g21_mouth_mesh)
    if paths.is_empty() and crests.is_empty() and births.is_empty():
        _g21_mouth_mesh.mesh=null
        return
    var mesh:=ImmediateMesh.new()
    mesh.surface_begin(Mesh.PRIMITIVE_LINES)
    for entry:Array in paths:
        var path:Array=entry[2]
        for i in range(1,path.size()):
            _g21_line(mesh,path[i-1],path[i],Color(1,.6,.1))
        _g21_line(mesh,entry[0],entry[1],Color(.1,1,.25))
    for at:Vector3 in crests:
        _g21_line(mesh,at-Vector3(.15,0,0),at+Vector3(.15,0,0),Color(1,.1,1))
        _g21_line(mesh,at-Vector3(0,0,.15),at+Vector3(0,0,.15),Color(1,.1,1))
    for receipt:Dictionary in births:
        if int(receipt.get("revision",-2))!=revision:
            continue
        var at:Vector3=receipt.get("birth",Vector3.ZERO)
        _g21_line(mesh,receipt.get("exit",at),at,Color.WHITE)
        _g21_line(mesh,at-Vector3(0,.1,0),at+Vector3(0,.1,0),Color.WHITE)
    mesh.surface_end()
    _g21_mouth_mesh.mesh=mesh
    _g21_mouth_mesh.visible=true

func _append_cut_outline(mesh:ImmediateMesh,anchor:Vector3,h:float,
        r:float,color:Color) -> void:
    var corners:Array[Vector3]=[
        Vector3(anchor.x-r,h,anchor.z-r),Vector3(anchor.x+r,h,anchor.z-r),
        Vector3(anchor.x+r,h,anchor.z+r),Vector3(anchor.x-r,h,anchor.z+r)]
    for i in range(4):
        mesh.surface_set_color(color)
        mesh.surface_add_vertex(corners[i])
        mesh.surface_set_color(color)
        mesh.surface_add_vertex(corners[(i+1)%4])
    mesh.surface_set_color(color)
    mesh.surface_add_vertex(Vector3(anchor.x-r,h,anchor.z))
    mesh.surface_set_color(color)
    mesh.surface_add_vertex(Vector3(anchor.x+r,h,anchor.z))
    mesh.surface_set_color(color)
    mesh.surface_add_vertex(Vector3(anchor.x,h,anchor.z-r))
    mesh.surface_set_color(color)
    mesh.surface_add_vertex(Vector3(anchor.x,h,anchor.z+r))


# Per-owner evidence; rebuild counts never stand for all active triangles.
func _v_event(id:String,reason:String) -> void:
    if not _v_stats.has(id):
        _v_stats[id]={"reasons":{},"max_error_m":0.0,"max_delta_m":0.0,
            "max_continuous_delta_m":0.0,"snaps":0,"samples":0}
    var reasons:Dictionary=_v_stats[id]["reasons"]
    reasons[reason]=int(reasons.get(reason,0))+1

func _v_record_frame(us:int) -> void:
    _v_frame_us+=us
    _v_frames+=1
    _v_max_frame_us=maxi(_v_max_frame_us,us)

# Invalidate synchronously on the coordinator's accepted terrain edit.
# No old snapshot can resurrect a mesh before a new Native snapshot.
func invalidate_visual_geometry() -> void:
    if not _visual_enabled:
        return
    _v_targets.clear()
    for id:String in _meshes:
        _v_clear(id,_meshes[id],"terrain_edit")

func _v_clear(id:String,entry:Dictionary,reason:String) -> void:
    var node:MeshInstance3D=entry["node"]
    node.mesh=null
    entry.erase("proof")
    entry.erase("polygons")
    entry.erase("cell_plan")
    entry.erase("present")
    entry.erase("shape_key")
    entry["area"]=0.0
    entry["triangles"]=0
    _v_event(id,reason)

func _v_set_targets(data:Dictionary,session:Object,world:Node) -> void:
    _v_session=session
    _v_world=world
    _v_revision=int(data.get("revision",-1))
    var next:Dictionary={}
    for basin:Dictionary in data.get("basins",[]):
        var id:String=String(basin.get("id",""))
        if not _meshes.has(id):
            var node:=MeshInstance3D.new()
            node.name="RPL3Surface_"+id.replace(":","_")
            add_child(node)
            _meshes[id]={"node":node,"head":0.0}
        var g:Dictionary={}
        if session!=null and world!=null and not bool(basin.get("geometry_dirty",false)):
            g=session.rpl3_surface_cells(id)
        next[id]=_v_prepare_target(id,basin,g,_v_targets.get(id,{}))
    for id:String in _meshes.keys():
        if not next.has(id):
            var old:MeshInstance3D=_meshes[id]["node"]
            old.visible=false
            old.mesh=null
            old.queue_free()
            _meshes.erase(id)
            _v_event(id,"removed")
    _v_targets=next

# Called only on snapshot ingress; no-tick presentation uses immutable target.
# The geometry dictionary is a fresh Native value; take only scalar basin fields.
func _v_prepare_target(id:String,basin:Dictionary,g:Dictionary,old:Dictionary)->Dictionary:
    var started:=Time.get_ticks_usec()
    var head:float=float(basin.get("head_m",NAN))
    var size:float=float(g.get("spacing_m",0.75))
    var margin:float=0.0 if bool(g.get("g20_adaptive",false)) else 0.02
    var cells:Array=g.get("cells",[])
    var valid:bool=_v_revision>=0 and is_finite(head) and bool(g.get("known",false)) and not bool(g.get("truncated",false)) and not bool(basin.get("geometry_dirty",false)) and int(g.get("revision",-1))==int(basin.get("revision",-2)) and int(g.get("surface_generation",-1))==int(basin.get("surface_generation",-2)) and int(g.get("capacity_knots",-1))==int(basin.get("g20_capacity_knots",-2)) and is_finite(float(g.get("head_m",NAN))) and absf(float(g.get("head_m",NAN))-head)<=0.000001 and not cells.is_empty() and is_finite(size) and size>0.0
    var identity:Array=[]
    var domain:Dictionary={}
    var key:Array=[]
    if valid:
        identity=[_v_revision,g["revision"],g["surface_generation"],g["capacity_knots"],size,margin,floori(head),cells]
        if old.get("valid",false) and old.get("identity",[])==identity:
            domain=old["domain"]
            key=old["key"]
            identity=old["identity"]
        else:
            domain=_v_domain(cells,size,head)
            _v_identity_serial+=1
            key=[_v_identity_serial]
    _v_identity_us+=Time.get_ticks_usec()-started
    return {"valid":valid,"head":head,"size":size,"margin":margin,"cells":cells,
        "identity":identity,"domain":domain,"key":key}

# The Native sampler is trilinear over integer voxel samples, not assumed
# 1-Lipschitz. Enclose EVERY footprint cell, and validate the additional
# +1 lattice neighbor needed by the Native integer-point sampling API.
func _v_domain(cells:Array,size:float,head:float) -> Dictionary:
    if cells.is_empty() or not is_finite(head) or not is_finite(size) or size<=0.0:
        return {}
    var low:Vector2=cells[0]
    var high:Vector2=low
    for center:Vector2 in cells:
        if not center.is_finite():
            return {}
        low=low.min(center)
        high=high.max(center)
    var half:float=size*0.5
    var y:int=floori(head)
    var lo:=Vector3i(floori(low.x-half),y,floori(low.y-half))
    var hi:=Vector3i(floori(high.x+half)+1,y+1,floori(high.y+half)+1)
    var count:int=(hi.x-lo.x+1)*(hi.z-lo.z+1)*2
    if count<=0 or count>V_MAX_LATTICE:
        return {}
    return {"lo":lo,"hi":hi,
        "roi":AABB(Vector3(lo),Vector3(hi-lo+Vector3i(2,2,2)))}

func _v_resident(domain:Dictionary) -> bool:
    if domain.is_empty() or not is_instance_valid(_v_world):
        return false
    if not _v_world.has_method("is_voxel_ready") or not bool(_v_world.call("is_voxel_ready")):
        return false
    var terrain:Node=_v_world.get_node_or_null("Terrain")
    if terrain==null or not terrain.has_method("get_voxel_tool"):
        return false
    var tool:Object=terrain.call("get_voxel_tool")
    if tool==null or not tool.has_method("is_area_editable"):
        return false
    _v_residency_checks+=1
    var started:=Time.get_ticks_usec()
    var resident:bool=bool(tool.call("is_area_editable",domain["roi"]))
    _v_resident_us+=Time.get_ticks_usec()-started
    return resident

func _v_proof(id:String,entry:Dictionary,key:Array,domain:Dictionary,margin:float) -> Dictionary:
    if not _v_resident(domain):
        entry.erase("proof")
        entry.erase("cell_plan")
        _v_event(id,"residency_or_budget_fallback")
        return {}
    var old:Dictionary=entry.get("proof",{})
    if not old.is_empty() and old["key"]==key:
        _v_lattice_hits+=1
        return old
    entry.erase("proof")
    entry.erase("cell_plan")
    _v_lattice_misses+=1
    var lo:Vector3i=domain["lo"]
    var hi:Vector3i=domain["hi"]
    var points:=PackedVector3Array()
    for z in range(lo.z,hi.z+1):
        for y in range(lo.y,hi.y+1):
            for x in range(lo.x,hi.x+1):
                points.append(Vector3(x,y,z))
    var probe_start:=Time.get_ticks_usec()
    var values:PackedFloat32Array=_v_session.rpl3_batch_probe(_v_world,points)
    _v_probe_us+=Time.get_ticks_usec()-probe_start
    _sdf_queries+=points.size()
    if values.size()!=points.size():
        _v_event(id,"probe_contract_fallback")
        return {}
    var lattice:Dictionary={}
    var full:=true
    for i in range(points.size()):
        var value:float=values[i]
        if not is_finite(value):
            _v_event(id,"unknown_fallback")
            return {}
        full=full and value>margin+0.00001
        lattice[Vector3i(points[i])]=value
    var proof:Dictionary={"key":key,"lattice":lattice,
        "full":full,"lo":lo,"hi":hi}
    entry["proof"]=proof
    return proof

func _v_interpolated(p:Vector3,lattice:Dictionary) -> float:
    var i:=Vector3i(floori(p.x),floori(p.y),floori(p.z))
    var fx:float=p.x-i.x
    var fy:float=p.y-i.y
    var fz:float=p.z-i.z
    # At the upper endpoint use the preceding cell, without extrapolation.
    if not lattice.has(i+Vector3i(0,1,0)) and fy==0.0:
        i.y-=1
        fy=1.0
    var c00:float=lerpf(float(lattice[i]),float(lattice[i+Vector3i(1,0,0)]),fx)
    var c10:float=lerpf(float(lattice[i+Vector3i(0,1,0)]),float(lattice[i+Vector3i(1,1,0)]),fx)
    var c01:float=lerpf(float(lattice[i+Vector3i(0,0,1)]),float(lattice[i+Vector3i(1,0,1)]),fx)
    var c11:float=lerpf(float(lattice[i+Vector3i(0,1,1)]),float(lattice[i+Vector3i(1,1,1)]),fx)
    # Match the float32 result of rpl3_batch_probe.
    var rounded:=PackedFloat32Array([lerpf(lerpf(c00,c10,fy),lerpf(c01,c11,fy),fz)])
    return rounded[0]

func _v_polygons(cells:Array,size:float,head:float,margin:float,proof:Dictionary) -> Array:
    var cache:Dictionary={}
    if proof.is_empty():
        cache=_gather_surface_sdf(_v_session,_v_world,cells,head,size)
    elif bool(proof["full"]):
        var rectangles:Array=[]
        var a:float=size*0.5
        for c:Vector2 in cells:
            rectangles.append([Vector2(c.x-a,c.y-a),Vector2(c.x+a,c.y-a),
                Vector2(c.x+a,c.y+a),Vector2(c.x-a,c.y+a)])
        return rectangles
    else:
        var half:float=size*0.5
        var lattice:Dictionary=proof["lattice"]
        for center:Vector2 in cells:
            for q:Vector2 in [center,Vector2(center.x-half,center.y-half),
                    Vector2(center.x+half,center.y-half),Vector2(center.x+half,center.y+half),
                    Vector2(center.x-half,center.y+half)]:
                var point:=Vector3(q.x,head,q.y)
                if not cache.has(point):
                    cache[point]={"known":true,"sdf":_v_interpolated(point,lattice)}
    var polygons:Array=[]
    for center:Vector2 in cells:
        polygons.append(_clip_cell(center,head,size,cache,margin))
    return polygons

# Per slab cell plan: a vertical line in one voxel slab is affine.
# Positive center/corners at both endpoints certify a constant rectangle
# in the discrete reference; negative center or all negative corners
# certify empty. Borderline/other cells use original exact clipping.
func _v_cell_plan(cells:Array,size:float,margin:float,proof:Dictionary)->Array:
    var result:Array=[]
    var half:float=size*0.5
    var lattice:Dictionary=proof["lattice"]
    var lo:Vector3i=proof["lo"]
    var hi:Vector3i=proof["hi"]
    for center:Vector2 in cells:
        var corners:Array=[Vector2(center.x-half,center.y-half),Vector2(center.x+half,center.y-half),
            Vector2(center.x+half,center.y+half),Vector2(center.x-half,center.y+half)]
        var points:Array=[center]
        points.append_array(corners)
        var mins:Array=[]
        var maxs:Array=[]
        for q:Vector2 in points:
            var a:float=_v_interpolated(Vector3(q.x,lo.y,q.y),lattice)-margin
            var b:float=_v_interpolated(Vector3(q.x,hi.y,q.y),lattice)-margin
            mins.append(minf(a,b))
            maxs.append(maxf(a,b))
        var full:bool=true
        var empty:bool=float(maxs[0])< -0.00001
        var corners_empty:bool=true
        for i in range(5):
            full=full and float(mins[i])>0.00001
            if i>0:
                corners_empty=corners_empty and float(maxs[i])< -0.00001
        if full:
            result.append({"stable":true,"polygon":corners})
        elif empty or corners_empty:
            result.append({"stable":true,"polygon":[]})
        else:
            result.append({"stable":false,"points":points})
    return result

func _v_local_polygons(entry:Dictionary,cells:Array,size:float,head:float,margin:float,proof:Dictionary)->Array:
    var started:=Time.get_ticks_usec()
    if proof.is_empty() or bool(proof["full"]):
        var ordinary:Array=_v_polygons(cells,size,head,margin,proof)
        _v_contour_us+=Time.get_ticks_usec()-started
        return ordinary
    if not entry.has("cell_plan"):
        entry["cell_plan"]=_v_cell_plan(cells,size,margin,proof)
    var plan:Array=entry["cell_plan"]
    var lattice:Dictionary=proof["lattice"]
    var cache:Dictionary={}
    var polygons:Array=[]
    for i in range(cells.size()):
        var cell:Dictionary=plan[i]
        if bool(cell["stable"]):
            polygons.append(cell["polygon"])
            _v_stable_cells+=1
        else:
            for q:Vector2 in cell["points"]:
                var p:=Vector3(q.x,head,q.y)
                if not cache.has(p):
                    cache[p]={"known":true,"sdf":_v_interpolated(p,lattice)}
            polygons.append(_clip_cell(cells[i],head,size,cache,margin))
            _v_dynamic_cells+=1
    _v_contour_us+=Time.get_ticks_usec()-started
    return polygons

func _v_upload(entry:Dictionary,polygons:Array,head:float) -> void:
    var st:=SurfaceTool.new()
    st.begin(Mesh.PRIMITIVE_TRIANGLES)
    var triangles:=0
    var area:=0.0
    for polygon:Array in polygons:
        for j in range(1,polygon.size()-1):
            for vertex:Vector2 in [polygon[0],polygon[j+1],polygon[j]]:
                st.set_normal(Vector3.UP)
                st.add_vertex(Vector3(vertex.x,head,vertex.y))
            triangles+=1
            area+=absf((polygon[j]-polygon[0]).cross(polygon[j+1]-polygon[0]))*0.5
    var node:MeshInstance3D=entry["node"]
    var started:=Time.get_ticks_usec()
    if triangles>0:
        var mesh:ArrayMesh=st.commit()
        mesh.surface_set_material(0,_water)
        node.mesh=mesh
    else:
        node.mesh=null
    _v_mesh_us+=Time.get_ticks_usec()-started
    node.position.y=0.0
    entry["head"]=head
    entry["polygons"]=polygons
    entry["area"]=area
    entry["triangles"]=triangles
    _rebuilds+=1
    _triangles=triangles

func _v_present(dt:float) -> void:
    for id:String in _v_targets:
        var target:Dictionary=_v_targets[id]
        var entry:Dictionary=_meshes[id]
        var head:float=float(target["head"])
        if not bool(target["valid"]):
            _v_clear(id,entry,"invalid_geometry")
            continue
        if not is_instance_valid(_v_session) or not is_instance_valid(_v_world) or not _v_world.has_method("is_voxel_ready") or not bool(_v_world.call("is_voxel_ready")):
            _v_clear(id,entry,"world_not_ready")
            continue
        var cells:Array=target["cells"]
        var size:float=target["size"]
        var margin:float=target["margin"]
        var domain:Dictionary=target["domain"]
        var key:Array=target["key"]
        # A settled plane still needs a fresh residency witness on EVERY
        # frame. No key/footprint scan, probe, clipping or mesh assignment.
        var retained:Dictionary=entry.get("proof",{})
        if not retained.is_empty() and retained["key"]==key and entry.get("shape_key",[])==key and entry.has("present") and float(entry["present"])==head and _v_resident(domain):
            _v_idle_hits+=1
            _v_lattice_hits+=1
            _v_event(id,"stationary_resident_reuse")
            continue
        var same_shape:bool=entry.get("shape_key",[])==key
        var had_proof:bool=not entry.get("proof",{}).is_empty()
        var proof:Dictionary=_v_proof(id,entry,key,domain,margin)
        var full:bool=not proof.is_empty() and bool(proof["full"])
        var had_present:bool=entry.has("present")
        var previous:float=float(entry.get("present",head))
        var presented:float=head
        var snap:bool=true
        if same_shape and had_proof and full and bool(entry.get("full",false)) and had_present and previous<=head and previous>=float(domain["lo"].y):
            # A rise can lag only inside a completely free current footprint.
            # Descents and invalidations snap rather than show water above head.
            var limit:float=minf(V_MAX_FRAME_DELTA,V_RATE*maxf(0.0,dt))
            presented=maxf(head-V_MAX_LAG,move_toward(previous,head,limit))
            snap=absf(presented-previous)>limit+0.000001
        var node:MeshInstance3D=entry["node"]
        var reuse_full:bool=same_shape and had_proof and full and bool(entry.get("full",false)) and node.mesh!=null
        var reuse_plane:bool=same_shape and had_proof and not proof.is_empty() and not full and node.mesh!=null and presented==previous and had_present
        if reuse_full or reuse_plane:
            node.position.y=presented-float(entry["head"])
            _v_event(id,"mesh_reused")
        else:
            var polygons:Array=_v_local_polygons(entry,cells,size,presented,margin,proof)
            # After fresh proof/reclip only exactly identical XZ polygons can
            # retain the old vertex buffer. No height tolerance is involved.
            if entry.has("polygons") and entry["polygons"]==polygons and node.mesh!=null:
                node.position.y=presented-float(entry["head"])
                _v_event(id,"mesh_revalidated")
            else:
                _v_upload(entry,polygons,presented)
                _v_event(id,"rebuild_shape" if not same_shape else "rebuild_contour")
        entry["shape_key"]=key
        entry["full"]=full
        entry["present"]=presented
        if node.mesh!=null:
            _v_event(id,"presented")
            var stats:Dictionary=_v_stats[id]
            var visual_head:float=float(entry["head"])+node.position.y
            var error:float=absf(head-visual_head)
            _max_visual_head_error_m=maxf(_max_visual_head_error_m,error)
            _visual_head_samples+=1
            stats["samples"]=int(stats["samples"])+1
            stats["max_error_m"]=maxf(float(stats["max_error_m"]),error)
            if had_present:
                var change:float=absf(visual_head-previous)
                stats["max_delta_m"]=maxf(float(stats["max_delta_m"]),change)
                if snap and change>0.000001:
                    stats["snaps"]=int(stats["snaps"])+1
                    _v_event(id,"safety_or_lag_snap")
                elif not snap:
                    stats["max_continuous_delta_m"]=maxf(float(stats["max_continuous_delta_m"]),change)

func advance_visual(dt:float) -> void:
    if not _visual_enabled:
        return
    var started:=Time.get_ticks_usec()
    _v_present(dt)
    _v_record_frame(Time.get_ticks_usec()-started)

func _v_report() -> Dictionary:
    var active:Dictionary={}
    var total_triangles:=0
    var total_area:=0.0
    for id:String in _meshes:
        var e:Dictionary=_meshes[id]
        var node:MeshInstance3D=e["node"]
        var triangles:int=int(e.get("triangles",0)) if node.mesh!=null else 0
        var area:float=float(e.get("area",0.0)) if node.mesh!=null else 0.0
        active[id]={"triangles":triangles,"area_m2":area,
            "visible":node.mesh!=null,
            "visual_head_m":float(e.get("head",0.0))+node.position.y}
        total_triangles+=triangles
        total_area+=area
    return {"enabled":_visual_enabled,"frames":_v_frames,"cpu_update_us":_v_frame_us,
        "max_frame_us":_v_max_frame_us,"probe_us":_v_probe_us,"mesh_submit_us":_v_mesh_us,
        "residency_checks":_v_residency_checks,"lattice_hits":_v_lattice_hits,
        "lattice_misses":_v_lattice_misses,"owners":_v_stats,"active":active,
        "r1_identity_us":_v_identity_us,"r1_resident_us":_v_resident_us,"r1_contour_us":_v_contour_us,
        "r1_idle_hits":_v_idle_hits,"r1_stable_cells":_v_stable_cells,"r1_dynamic_cells":_v_dynamic_cells,
        "total_triangles":total_triangles,"total_area_m2":total_area}

func get_report() -> Dictionary:
    return {"parcel_instances":_last_parcels,
        "basin_instances":_last_basins,
        "geometry":"connected_sdf_clipped_surface",
        "surface_rebuilds":_rebuilds,
        "surface_sdf_queries":_sdf_queries,
        "surface_triangles":_triangles,
        "visual_g2fv":_v_report(),
        "visual_head_max_error_m":_max_visual_head_error_m,
        "visual_head_samples":_visual_head_samples,
        "physical_head_owner":"native_RPL",
        "g20_cut_overlay":_show_g20_cuts,
        "mass_owner":"native_RPL"}
