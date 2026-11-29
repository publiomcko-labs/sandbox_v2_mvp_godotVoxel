extends Node3D
# DFL3: transient visible representation of Core-owned link litres.
# Geometry, phase and ownership come from the revisioned native engine.
# No fluid simulation or terrain snapshot occurs in this renderer.
var _meshes: Dictionary = {}
var _material: StandardMaterial3D
var _pub_us: Array[int] = []
var _first_publish_us := -1
var _last_update_us := -1
var _source_accept_us := 0
var _published_surfaces := 0
var _worst_pub_us := 0

func configure() -> void:
    _material = StandardMaterial3D.new()
    _material.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
    _material.albedo_color = Color(0.02,0.57,0.91,0.89)
    _material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
    _material.cull_mode = BaseMaterial3D.CULL_DISABLED
    _material.roughness = 0.10

func _geometry(points: PackedVector3Array, spans: PackedVector2Array) -> Array:
    var vertices := PackedVector3Array()
    var uvs := PackedVector2Array()
    var indices := PackedInt32Array()
    var n := mini(points.size()-1,spans.size())
    for i in range(n):
        var span: Vector2 = spans[i]
        if span.y-span.x<=0.0001:
            continue
        var a: Vector3 = points[i].lerp(points[i+1],clampf(span.x,0.0,1.0))
        var b: Vector3 = points[i].lerp(points[i+1],clampf(span.y,0.0,1.0))
        var delta := b-a
        if delta.length_squared()<=0.0001:
            continue
        var lateral := delta.cross(Vector3.UP)
        if lateral.length_squared()<0.0001:
            lateral = delta.cross(Vector3.FORWARD)
        lateral = lateral.normalized()*0.4
        var at := vertices.size()
        vertices.append_array(PackedVector3Array([
            a-lateral,a+lateral,b+lateral,b-lateral]))
        uvs.append_array(PackedVector2Array([
            Vector2(0,0),Vector2(1,0),Vector2(1,1),Vector2(0,1)]))
        indices.append_array(PackedInt32Array([
            at,at+1,at+2,at,at+2,at+3]))
    var arrays: Array=[]
    arrays.resize(Mesh.ARRAY_MAX)
    arrays[Mesh.ARRAY_VERTEX]=vertices
    arrays[Mesh.ARRAY_TEX_UV]=uvs
    arrays[Mesh.ARRAY_INDEX]=indices
    return arrays

func update_snapshot(snapshot: Dictionary) -> void:
    if _material==null or snapshot.get("routes",[]).is_empty():
        return
    if _last_update_us>0 and Time.get_ticks_usec()-_last_update_us<50000:
        return
    var routes: Array = snapshot.get("routes",[])
    for r in routes:
        var id := String(r["id"])
        var points: PackedVector3Array = r["points"]
        var spans: PackedVector2Array = r["wet_spans"]
        var arrays := _geometry(points,spans)
        var t0 := Time.get_ticks_usec()
        var view: MeshInstance3D
        if _meshes.has(id):
            view = _meshes[id]
        else:
            view = MeshInstance3D.new()
            view.name = "DFL3_%d" % _meshes.size()
            view.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
            add_child(view)
            _meshes[id]=view
        if (arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).is_empty():
            view.visible=false
            continue
        var mesh := ArrayMesh.new()
        mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays)
        mesh.surface_set_material(0,_material)
        view.mesh=mesh
        view.visible=true
        var elapsed := Time.get_ticks_usec()-t0
        _published_surfaces+=1
        _worst_pub_us=maxi(_worst_pub_us,elapsed)
        if _pub_us.size()<512:
            _pub_us.append(elapsed)
        if _first_publish_us<0:
            _first_publish_us=Time.get_ticks_usec()
            _source_accept_us=int(snapshot.get("accepted_usec",0))
            print("DFL3_FIRST_SEGMENT_PUBLISHED edit_to_mesh_ms=",
                float(_first_publish_us-_source_accept_us)/1000.0,
                " vertices=",(arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).size())
    _last_update_us=Time.get_ticks_usec()

func get_report() -> Dictionary:
    var p95 := -1.0
    if not _pub_us.is_empty():
        var sorted := _pub_us.duplicate()
        sorted.sort()
        p95=float(sorted[mini(sorted.size()-1,ceili(0.95*sorted.size())-1)])/1000.0
    return {
        "schema":"dfl3_render_1",
        "publication_p95_ms":p95,
        "publication_max_ms":float(_worst_pub_us)/1000.0,
        "published_surfaces":_published_surfaces,
        "first_publication_us":_first_publish_us,
        "edit_to_first_surface_ms":float(_first_publish_us-_source_accept_us)/1000.0 \
            if _first_publish_us>=0 and _source_accept_us>0 else -1.0,
        "active_meshes":_meshes.size()
    }
