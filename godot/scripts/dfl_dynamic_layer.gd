extends Node3D
# DFL3: transient visible representation of Core-owned link litres.
# Geometry, phase and ownership come from the revisioned native engine.
# No fluid simulation or terrain snapshot occurs in this renderer.
var _meshes: Dictionary = {}
var _receivers: Dictionary = {}
var _lake_fringes: Dictionary = {}
var _lake_fringe_versions: Dictionary = {}
var _lake_fringe_publications := 0
var _lake_fringe_unknown := 0
var _receiver_versions: Dictionary = {}
var _annex_views: Dictionary = {}
var _annex_versions: Dictionary = {}
var _annex_publications := 0
var _material: StandardMaterial3D
var _pub_us: Array[int] = []
var _packing_us: Array[int] = []
var _first_publish_us := -1
var _last_update_us := -1
var _source_accept_us := 0
var _published_surfaces := 0
var _receiver_publications := 0
var _worst_pub_us := 0

func configure(shared_lake_material: StandardMaterial3D = null) -> void:
    if shared_lake_material != null:
        _material=shared_lake_material
        return
    _material = StandardMaterial3D.new()
    _material.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
    _material.albedo_color = Color(0.02,0.57,0.91,0.89)
    _material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
    _material.cull_mode = BaseMaterial3D.CULL_DISABLED
    _material.roughness = 0.10

func _node_lateral(points: PackedVector3Array, i: int) -> Vector3:
    var prev: Vector3 = points[maxi(0,i-1)]
    var next: Vector3 = points[mini(points.size()-1,i+1)]
    var tangent := next-prev
    var lateral := tangent.cross(Vector3.UP)
    if lateral.length_squared()<0.0001:
        lateral=tangent.cross(Vector3.FORWARD)
    if lateral.length_squared()<0.0001:
        lateral=Vector3.RIGHT
    return lateral.normalized()

func _node_width(widths: PackedFloat32Array, node: int) -> float:
    if widths.is_empty():
        return 0.12
    var left := float(widths[maxi(0,node-1)])
    var right := float(widths[mini(widths.size()-1,node)])
    return clampf(minf(left,right),0.06,2.0)

# DFL4-D: neighbouring segments with real Core-owned FIFO litres
# share one continuous visible wet front. The Core's 0.08-per-segment
# timing envelope must not produce an artificial 0.17-length AIR GAP at
# every full transport section when both adjacent sections are wet.
# This is render geometry only; never change the Core, wet litres,
# parcel order or an empty section's visible range.
func _continuous_wet_spans(spans: PackedVector2Array,
        fractions: Array) -> PackedVector2Array:
    var joined:=spans.duplicate()
    var n:=mini(joined.size(),fractions.size())
    for i in range(n-1):
        var a:Vector2=joined[i]
        var b:Vector2=joined[i+1]
        if float(fractions[i])<=0.0 or float(fractions[i+1])<=0.0:
            continue
        if a.y-a.x<=0.0001 or b.y-b.x<=0.0001:
            continue
        a.y=1.0
        b.x=0.0
        joined[i]=a
        joined[i+1]=b
    return joined

func _geometry(points: PackedVector3Array, spans: PackedVector2Array,
        half_widths: PackedFloat32Array) -> Array:
    var vertices := PackedVector3Array()
    var uvs := PackedVector2Array()
    var indices := PackedInt32Array()
    var n := mini(points.size()-1,spans.size())
    for i in range(n):
        var span: Vector2 = spans[i]
        if span.y-span.x<=0.0001:
            continue
        var t0:=clampf(span.x,0.0,1.0)
        var t1:=clampf(span.y,0.0,1.0)
        var a: Vector3 = points[i].lerp(points[i+1],t0)
        var b: Vector3 = points[i].lerp(points[i+1],t1)
        if (b-a).length_squared()<=0.0001:
            continue
        # G5/R6: a near-vertical physical gravity drop is a stream with
        # finite section area, not a horizontal two-triangle sheet rotated
        # through the air. The only cross-section width used here comes
        # from the SDF-certified FlowRuntime segments and owned FIFO span.
        # No new liquid volume, timestep or remote target is invented.
        var length_m:float=(b-a).length()
        var falling:bool=length_m>0.001 and absf(b.y-a.y)>length_m*0.55
        if falling:
            var axis:Vector3=(b-a)/length_m
            var transverse:Vector3=axis.cross(Vector3.UP)
            if transverse.length_squared()<0.0001:
                transverse=Vector3.RIGHT
            transverse=transverse.normalized()
            var other:Vector3=axis.cross(transverse).normalized()
            var bottom_radius:float=_node_width(half_widths,i)
            var top_radius:float=_node_width(half_widths,i+1)
            const FACES:=8
            var ring_start:int=vertices.size()
            for k in range(FACES):
                var angle:float=TAU*float(k)/float(FACES)
                var radial:Vector3=transverse*cos(angle)+other*sin(angle)
                vertices.append(a+radial*bottom_radius)
                vertices.append(b+radial*top_radius)
                uvs.append(Vector2(float(k)/float(FACES),0.0))
                uvs.append(Vector2(float(k)/float(FACES),1.0))
            for k in range(FACES):
                var next_face:int=(k+1)%FACES
                var v0:int=ring_start+k*2
                var v1:int=ring_start+next_face*2
                indices.append_array(PackedInt32Array([
                    v0,v1,v0+1,v1,v1+1,v0+1]))
            continue
        # Each node is matched with its adjacent segment's SDF-certified
        # width. Equal shared edges and continuous node tangents prevent
        # artificial cracks at bends without extending through a solid wall.
        var l0:=_node_lateral(points,i)
        var l1:=_node_lateral(points,i+1)
        var w0:=_node_width(half_widths,i)
        var w1:=_node_width(half_widths,i+1)
        var la: Vector3 = l0.lerp(l1,t0).normalized()
        var lb: Vector3 = l0.lerp(l1,t1).normalized()
        var wa:=lerpf(w0,w1,t0)
        var wb:=lerpf(w0,w1,t1)
        var at:=vertices.size()
        vertices.append_array(PackedVector3Array([
            a-la*wa,a+la*wa,b+lb*wb,b-lb*wb]))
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

func _receiver_surface(center: Vector3, head: float,
        litres: int, capacity_litres: int, certified_radius: float) -> Array:
    var vertices := PackedVector3Array()
    var indices := PackedInt32Array()
    var arrays: Array=[]
    arrays.resize(Mesh.ARRAY_MAX)
    if litres<=0 or capacity_litres<=0:
        arrays[Mesh.ARRAY_VERTEX]=vertices
        arrays[Mesh.ARRAY_INDEX]=indices
        return arrays
    # The capacity and visible footprint both originate from local SDF
    # sections, never a hard-coded 58k L cup or four-metre visual disc.
    var frac := clampf(float(litres)/float(capacity_litres),0.0,1.0)
    var radius := maxf(0.06,certified_radius*sqrt(frac))
    var middle := Vector3(center.x,head+0.035,center.z)
    vertices.append(middle)
    const EDGES := 24
    for i in range(EDGES+1):
        var angle := TAU*float(i)/float(EDGES)
        vertices.append(middle+Vector3(cos(angle)*radius,0.0,
            sin(angle)*radius))
    for i in range(1,EDGES+1):
        indices.append_array(PackedInt32Array([0,i,i+1]))
    arrays[Mesh.ARRAY_VERTEX]=vertices
    arrays[Mesh.ARRAY_INDEX]=indices
    return arrays

func _commit_surface(view: MeshInstance3D, arrays: Array) -> void:
    var mesh := ArrayMesh.new()
    mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays)
    mesh.surface_set_material(0,_material)
    view.mesh=mesh
    view.visible=true

func update_snapshot(snapshot: Dictionary) -> void:
    if _material==null:
        return
    if _last_update_us>0 and Time.get_ticks_usec()-_last_update_us<50000:
        return
    # An empty route array is authoritative: it must evict obsolete ribbons
    # while detached finite owners may still have SDF-proved surfaces.
    var routes: Array = snapshot.get("routes",[])
    var route_observed:Dictionary={}
    var fringe_observed:Dictionary={}
    for r in routes:
        var id := String(r["id"])
        route_observed[id]=true
        var points: PackedVector3Array = r.get("visual_points",r["points"])
        var spans: PackedVector2Array = r["wet_spans"]
        var wet_fractions:Array=r.get("wet",[])
        spans=_continuous_wet_spans(spans,wet_fractions)
        var widths: PackedFloat32Array = r.get("segment_half_widths",PackedFloat32Array())
        var packing_t0 := Time.get_ticks_usec()
        var arrays := _geometry(points,spans,widths)
        if _packing_us.size()<512:
            _packing_us.append(Time.get_ticks_usec()-packing_t0)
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
        else:
            _commit_surface(view,arrays)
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
        if bool(snapshot.get("dfl4_domains",false)) and not bool(r.get("is_spill",false)):
            # A local SDF-certified connection between the inherited
            # lake mask and an edited opening, owned by the source lake.
            # Never create a second liquid volume or draw unknown SDF.
            fringe_observed[id]=true
            var shoreline:MeshInstance3D
            if _lake_fringes.has(id):
                shoreline=_lake_fringes[id]
            else:
                shoreline=MeshInstance3D.new()
                shoreline.name="DFL4_SourceFringe_%d" % _lake_fringes.size()
                shoreline.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
                add_child(shoreline)
                _lake_fringes[id]=shoreline
            var patch:PackedVector3Array=r.get(
                "lake_fringe_triangles",PackedVector3Array())
            if bool(r.get("lake_fringe_unknown",false)):
                _lake_fringe_unknown+=1
            if patch.size()<3:
                shoreline.visible=false
                _lake_fringe_versions.erase(id)
            else:
                var patch_revision:Vector2=Vector2(
                    float(r.get("lake_fringe_revision",0)),
                    float(r.get("lake_fringe_head_m",0)))
                if _lake_fringe_versions.get(id,Vector2(-1,-9999))                         !=patch_revision or not shoreline.visible:
                    var p0:=Time.get_ticks_usec()
                    var patch_arrays:Array=[]
                    patch_arrays.resize(Mesh.ARRAY_MAX)
                    patch_arrays[Mesh.ARRAY_VERTEX]=patch
                    var patch_indices:=PackedInt32Array()
                    patch_indices.resize(patch.size())
                    for index in range(patch.size()):
                        patch_indices[index]=index
                    patch_arrays[Mesh.ARRAY_INDEX]=patch_indices
                    if _packing_us.size()<512:
                        _packing_us.append(Time.get_ticks_usec()-p0)
                    var t_fringe:=Time.get_ticks_usec()
                    _commit_surface(shoreline,patch_arrays)
                    var elapsed_fringe:=Time.get_ticks_usec()-t_fringe
                    _lake_fringe_versions[id]=patch_revision
                    _lake_fringe_publications+=1
                    _worst_pub_us=maxi(_worst_pub_us,elapsed_fringe)
                    if _pub_us.size()<512:
                        _pub_us.append(elapsed_fringe)
        if bool(r.get("certified",false)) and not bool(snapshot.get("dfl4_domains",false)):
            var litres:=int(r.get("receiver_volume_litres",0))
            var owner_id:=String(r.get("receiver_id",id))
            var receiver_view: MeshInstance3D
            if _receivers.has(owner_id):
                receiver_view=_receivers[owner_id]
            else:
                receiver_view=MeshInstance3D.new()
                receiver_view.name="DFL4_Basin_%d" % _receivers.size()
                receiver_view.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
                add_child(receiver_view)
                _receivers[owner_id]=receiver_view
            if litres<=0:
                receiver_view.visible=false
            else:
                var pool_arrays: Array
                if bool(r.get("receiver_domain_mode",false)):
                    var triangles:PackedVector3Array=r.get(
                        "receiver_surface_triangles",PackedVector3Array())
                    pool_arrays=[]
                    pool_arrays.resize(Mesh.ARRAY_MAX)
                    pool_arrays[Mesh.ARRAY_VERTEX]=triangles
                    var indices:=PackedInt32Array()
                    indices.resize(triangles.size())
                    for i in range(triangles.size()):
                        indices[i]=i
                    pool_arrays[Mesh.ARRAY_INDEX]=indices
                else:
                    # DFL3.2 historical renderer only. DFL4 domain mode
                    # never substitutes a fabricated circular pond.
                    pool_arrays=_receiver_surface(
                        r["receiver_center"],float(r["receiver_head_m"]),
                        litres,int(r["receiver_capacity_litres"]),
                        float(r.get("receiver_radius_m",0.5)))
                if (pool_arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).is_empty():
                    receiver_view.visible=false
                else:
                    var pool_t0:=Time.get_ticks_usec()
                    _commit_surface(receiver_view,pool_arrays)
                    var pool_ms:=Time.get_ticks_usec()-pool_t0
                    _receiver_publications+=1
                    _worst_pub_us=maxi(_worst_pub_us,pool_ms)
                    if _pub_us.size()<512:
                        _pub_us.append(pool_ms)
    # The route set is an authoritative snapshot, not an append-only cache.
    # Old transport meshes must be removed after a split/merge/re-route,
    # including when the last route disappears. Never keep ghost water.
    for old_id in _meshes.keys():
        if route_observed.has(old_id):
            continue
        var stale_link:MeshInstance3D=_meshes[old_id]
        _meshes.erase(old_id)
        if is_instance_valid(stale_link):
            stale_link.queue_free()
    if bool(snapshot.get("dfl4_domains",false)):
        for old_fringe in _lake_fringes.keys():
            if fringe_observed.has(old_fringe):
                continue
            var obsolete_fringe:MeshInstance3D=_lake_fringes[old_fringe]
            _lake_fringes.erase(old_fringe)
            _lake_fringe_versions.erase(old_fringe)
            if is_instance_valid(obsolete_fringe):
                obsolete_fringe.queue_free()
        var observed:Dictionary={}
        # DFL4: exactly one render mesh per *owner*, not one disk per link.
        # The snapshot is authoritative for tombstones, merges and splits.
        # These meshes are geometry only and contain no litres.
        for body in snapshot.get("basins",[]):
            var owner_id:=String(body.get("id",""))
            if owner_id.is_empty():
                continue
            observed[owner_id]=true
            var view:MeshInstance3D
            if _receivers.has(owner_id):
                view=_receivers[owner_id]
            else:
                view=MeshInstance3D.new()
                view.name="DFL4_Basin_%d" % _receivers.size()
                view.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
                add_child(view)
                _receivers[owner_id]=view
            var amount:=int(body.get("litres",0))
            var triangles:PackedVector3Array=body.get(
                "surface_triangles",PackedVector3Array())
            if amount<=0 or triangles.size()<3:
                view.visible=false
                _receiver_versions.erase(owner_id)
                continue
            var key:Vector2=Vector2(
                float(body.get("revision",0)),
                float(body.get("surface_head_m",body.get("head_m",0))))
            if _receiver_versions.get(owner_id,Vector2(-1,-9999))==key                     and view.visible:
                continue
            var packing_started:=Time.get_ticks_usec()
            var arrays:Array=[]
            arrays.resize(Mesh.ARRAY_MAX)
            arrays[Mesh.ARRAY_VERTEX]=triangles
            var indices:=PackedInt32Array()
            indices.resize(triangles.size())
            for vertex_index in range(triangles.size()):
                indices[vertex_index]=vertex_index
            arrays[Mesh.ARRAY_INDEX]=indices
            if _packing_us.size()<512:
                _packing_us.append(Time.get_ticks_usec()-packing_started)
            var publish_started:=Time.get_ticks_usec()
            _commit_surface(view,arrays)
            _receiver_versions[owner_id]=key
            var publish_us:=Time.get_ticks_usec()-publish_started
            _receiver_publications+=1
            _worst_pub_us=maxi(_worst_pub_us,publish_us)
            if _pub_us.size()<512:
                _pub_us.append(publish_us)
        for old in _receivers.keys():
            if observed.has(old):
                continue
            var obsolete:MeshInstance3D=_receivers[old]
            _receivers.erase(old)
            _receiver_versions.erase(old)
            if is_instance_valid(obsolete):
                obsolete.queue_free()
    # G5: annex patches belong to the original lake's material/ledger.
    # They are SDF-probed mesh triangles, never additional water bodies.
    var annex_seen:Dictionary={}
    for body in snapshot.get("annexes",[]):
        var owner_id:=String(body.get("owner",""))
        if owner_id.is_empty():
            continue
        annex_seen[owner_id]=true
        var triangles:PackedVector3Array=body.get(
            "surface_triangles",PackedVector3Array())
        var annex_view:MeshInstance3D
        if _annex_views.has(owner_id):
            annex_view=_annex_views[owner_id]
        else:
            annex_view=MeshInstance3D.new()
            annex_view.name="DFL4R_ConnectedAnnex_%d" % _annex_views.size()
            annex_view.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
            add_child(annex_view)
            _annex_views[owner_id]=annex_view
        if triangles.size()<3:
            annex_view.visible=false
            _annex_versions.erase(owner_id)
            continue
        var key:=Vector2(float(body.get("revision",0)),
            float(body.get("head_m",0)))
        if _annex_versions.get(owner_id,Vector2(-1,-9999))==key                 and annex_view.visible:
            continue
        var arrays:Array=[]
        arrays.resize(Mesh.ARRAY_MAX)
        arrays[Mesh.ARRAY_VERTEX]=triangles
        var indices:=PackedInt32Array()
        indices.resize(triangles.size())
        for j in range(triangles.size()):
            indices[j]=j
        arrays[Mesh.ARRAY_INDEX]=indices
        _commit_surface(annex_view,arrays)
        _annex_versions[owner_id]=key
        _annex_publications+=1
    for old_id in _annex_views.keys():
        if annex_seen.has(old_id):
            continue
        var stale:MeshInstance3D=_annex_views[old_id]
        _annex_views.erase(old_id)
        _annex_versions.erase(old_id)
        if is_instance_valid(stale):
            stale.queue_free()
    _last_update_us=Time.get_ticks_usec()

# Read-only proof of a real route-owned visible mesh, not the global
# publication counter and not the geometric centre of an empty reach.
func route_has_visible_water(id:String) -> bool:
    if not _meshes.has(id):
        return false
    var surface:MeshInstance3D=_meshes[id]
    return (is_instance_valid(surface) and surface.visible and
        surface.mesh != null and surface.mesh.get_surface_count()>0)

func get_report() -> Dictionary:
    var p95 := -1.0
    if not _pub_us.is_empty():
        var sorted := _pub_us.duplicate()
        sorted.sort()
        p95=float(sorted[mini(sorted.size()-1,ceili(0.95*sorted.size())-1)])/1000.0
    var packing_p95 := -1.0
    if not _packing_us.is_empty():
        var sorted_pack := _packing_us.duplicate()
        sorted_pack.sort()
        packing_p95=float(sorted_pack[mini(sorted_pack.size()-1,
            ceili(0.95*sorted_pack.size())-1)])/1000.0
    return {
        "packing_p95_ms":packing_p95,
        "schema":"dfl3_render_1",
        "publication_p95_ms":p95,
        "publication_max_ms":float(_worst_pub_us)/1000.0,
        "published_surfaces":_published_surfaces,
        "receiver_publications":_receiver_publications,
        "annex_publications":_annex_publications,
        "visible_annex_meshes":_annex_views.values().filter(
            func(v): return is_instance_valid(v) and v.visible).size(),
        "lake_fringe_publications":_lake_fringe_publications,
        "active_lake_fringe_meshes":_lake_fringes.values().filter(
            func(v): return is_instance_valid(v) and v.visible).size(),
        "lake_fringe_unknown_samples":_lake_fringe_unknown,
        "visible_receiver_pools":_receivers.values().filter(
            func(view): return is_instance_valid(view) and view.visible).size(),
        "first_publication_us":_first_publish_us,
        "edit_to_first_surface_ms":float(_first_publish_us-_source_accept_us)/1000.0 \
            if _first_publish_us>=0 and _source_accept_us>0 else -1.0,
        "active_meshes":_meshes.size()
    }
