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
        cache:Dictionary) -> Array:
    var middle:Dictionary=cache.get(
        Vector3(p.x,h,p.y),{})
    if not bool(middle.get("known",false)) or float(
            middle.get("sdf",-1.0))<=0.02:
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
        distances.append(float(q.get("sdf",-1.0))-0.02)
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
    for center:Vector2 in cells:
        var polygon:Array=_clip_cell(center,head,size,cache)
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
    return {"revision":int(g.get("revision",-1)),"head":head}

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
    var existing:Dictionary={}
    for basin:Dictionary in basins:
        var id:String=String(basin.get("id",""))
        var head:float=float(basin.get("head_m",0.0))
        var revision:int=int(basin.get("revision",-1))
        existing[id]=true
        if not _meshes.has(id):
            var node:=MeshInstance3D.new()
            node.name="RPL3Surface_"+id.replace(":","_")
            add_child(node)
            _meshes[id]={"node":node,"revision":-1,"head":-1e10}
        var entry:Dictionary=_meshes[id]
        var target:MeshInstance3D=entry["node"]
        if session!=null and world!=null and (
                int(entry["revision"])!=revision or
                absf(float(entry["head"])-head)>=0.05):
            var new_entry:Dictionary=_build(id,target,session,world,head)
            new_entry["node"]=target
            _meshes[id]=new_entry
        elif target.mesh!=null:
            # Exact current head, no mesh rebuild for sub-5cm rise.
            target.position.y=head-float(entry["head"])
    for id:String in _meshes.keys():
        if not existing.has(id):
            var old:MeshInstance3D=_meshes[id]["node"]
            old.queue_free()
            _meshes.erase(id)
    _last_parcels=parcels.size()
    _last_basins=basins.size()

func get_report() -> Dictionary:
    return {"parcel_instances":_last_parcels,
        "basin_instances":_last_basins,
        "geometry":"connected_sdf_clipped_surface",
        "surface_rebuilds":_rebuilds,
        "surface_sdf_queries":_sdf_queries,
        "surface_triangles":_triangles,
        "mass_owner":"native_RPL"}
