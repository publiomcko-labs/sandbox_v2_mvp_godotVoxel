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

func configure(shared_material: StandardMaterial3D = null) -> void:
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
        var values:PackedFloat32Array=session.rpl3_batch_probe(world,subset)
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
    if triangles>0:
        var mesh:ArrayMesh=st.commit()
        mesh.surface_set_material(0,_water)
        node.mesh=mesh
    else:
        node.mesh=null
    node.position.y=0.0
    _rebuilds+=1
    _triangles=triangles
    return {"revision":int(g.get("revision",-1)),"head":head,
        "knots":int(g.get("capacity_knots",0)),
        "generation":int(g.get("surface_generation",0))}

func update_snapshot(data:Dictionary,session:Object=null,
        world:Node=null) -> void:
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
            target.mesh=null
            entry["revision"]=-1
            continue
        if session!=null and world!=null and (
                int(entry.get("generation",-1))!=generation or
                int(entry["revision"])!=revision or
                int(entry.get("knots",0))!=knots or
                absf(float(entry["head"])-head)>=threshold):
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
            old.queue_free()
            _meshes.erase(id)
    _last_parcels=parcels.size()
    _last_basins=basins.size()
    if _show_g20_cuts:
        _update_g20_cut(data.get("g20_last_cut",{}))
        _update_g20_interfaces(data.get("g20_virtual_interfaces",[]))
        _update_g21_mouths(data)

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

func get_report() -> Dictionary:
    return {"parcel_instances":_last_parcels,
        "basin_instances":_last_basins,
        "geometry":"connected_sdf_clipped_surface",
        "surface_rebuilds":_rebuilds,
        "surface_sdf_queries":_sdf_queries,
        "surface_triangles":_triangles,
        "visual_head_max_error_m":_max_visual_head_error_m,
        "visual_head_samples":_visual_head_samples,
        "physical_head_owner":"native_RPL",
        "g20_cut_overlay":_show_g20_cuts,
        "mass_owner":"native_RPL"}
