extends Node3D
# Presentation only. Append new terrain-cut triangles, never create a
# MultiMesh instance per volume cell. A final cap is a capacity preview,
# not a rendered volume of water from an external injection.
const CHUNK_VERTICES := 12288
var shell_count := 0
var top_count := 0
var _shell_tail := PackedVector3Array()
var _shell_tail_mesh: MeshInstance3D
var _top_nodes: Array[MeshInstance3D]=[]
var _shell_material: StandardMaterial3D
var _top_material: StandardMaterial3D
var _water_material: StandardMaterial3D
var _water_mesh: MeshInstance3D
var _search_visible:=true
var water_count:=0
var water_height:=0.0

func _ready() -> void:
    _shell_material=_material(Color(0.20,0.82,1.0,0.30))
    _top_material=_material(Color(0.23,0.76,1.0,0.20))
    _water_material=_material(Color(0.015,0.21,0.74,0.95))
    _shell_material.render_priority=-2
    _top_material.render_priority=-1
    _water_material.render_priority=2
    set_xray(true)

func _material(color: Color) -> StandardMaterial3D:
    var m:=StandardMaterial3D.new()
    m.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
    m.transparency=BaseMaterial3D.TRANSPARENCY_ALPHA
    m.cull_mode=BaseMaterial3D.CULL_DISABLED
    m.albedo_color=color
    return m

func set_xray(enabled: bool) -> void:
    if _shell_material!=null:
        _shell_material.no_depth_test=enabled
        _top_material.no_depth_test=enabled
        _water_material.no_depth_test=enabled

func _mesh(vertices: PackedVector3Array) -> ArrayMesh:
    var arrays: Array=[]
    arrays.resize(Mesh.ARRAY_MAX)
    arrays[Mesh.ARRAY_VERTEX]=vertices
    var result:=ArrayMesh.new()
    result.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays)
    return result

func _node(material: StandardMaterial3D) -> MeshInstance3D:
    var node:=MeshInstance3D.new()
    node.material_override=material
    node.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
    add_child(node)
    node.visible=_search_visible if material!=_water_material else true
    return node

func _valid(vertices: PackedVector3Array) -> bool:
    if vertices.size()%3!=0:
        return false
    for v in vertices:
        if not v.is_finite():
            return false
    return true

# Only the last incomplete mesh can be rebuilt, in a bounded chunk. All
# completed chunks persist unchanged. Local coordinates match terrain SDF.
func append_shell(vertices: PackedVector3Array) -> bool:
    if not _valid(vertices) or _shell_material==null:
        return false
    var offset:=0
    while offset<vertices.size():
        if _shell_tail_mesh==null:
            _shell_tail_mesh=_node(_shell_material)
        var take:=mini(CHUNK_VERTICES-_shell_tail.size(),vertices.size()-offset)
        _shell_tail.append_array(vertices.slice(offset,offset+take))
        _shell_tail_mesh.mesh=_mesh(_shell_tail)
        offset+=take
        shell_count+=take
        if _shell_tail.size()==CHUNK_VERTICES:
            _shell_tail=PackedVector3Array()
            _shell_tail_mesh=null
    return true

# Called once per bounded final page; already-rendered pages are immutable.
func append_top(vertices: PackedVector3Array, ceiling_ticks: int) -> bool:
    if vertices.is_empty() or vertices.size()>CHUNK_VERTICES or not _valid(vertices) or _top_material==null:
        return false
    for v in vertices:
        if absf(v.y-float(ceiling_ticks)/16.0)>0.0001:
            return false
    var node:=_node(_top_material)
    node.mesh=_mesh(vertices)
    _top_nodes.append(node)
    top_count+=vertices.size()
    return true


# Replace only the provisional cap; keep the retained bottom and real water.
func replace_top(vertices: PackedVector3Array,ceiling_ticks: int) -> bool:
    if vertices.is_empty() or not _valid(vertices) or _top_material==null:
        return false
    for v in vertices:
        if absf(v.y-float(ceiling_ticks)/16.0)>0.0001:
            return false
    for node in _top_nodes:
        node.visible=false
        node.queue_free()
    _top_nodes.clear()
    top_count=0
    for i in range(0,vertices.size(),CHUNK_VERTICES):
        if not append_top(vertices.slice(i,mini(i+CHUNK_VERTICES,vertices.size())),ceiling_ticks):
            return false
    return true

# Keep the light-blue search/maximum separate from the dark-blue water.
# C toggles only search geometry. Actual water is never hidden by this toggle.
func set_search_visible(enabled: bool) -> void:
    _search_visible=enabled
    for child in get_children():
        if child!=_water_mesh:
            child.visible=enabled

func set_water(vertices: PackedVector3Array,height: float) -> bool:
    if not is_finite(height) or not _valid(vertices) or _water_material==null:
        return false
    for v in vertices:
        if absf(v.y-height)>0.0002:
            return false
    if _water_mesh==null:
        _water_mesh=_node(_water_material)
    _water_mesh.mesh=null if vertices.is_empty() else _mesh(vertices)
    _water_mesh.visible=not vertices.is_empty()
    water_count=vertices.size()
    water_height=height
    return true
