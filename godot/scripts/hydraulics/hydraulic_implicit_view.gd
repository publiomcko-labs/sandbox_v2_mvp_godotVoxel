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

func _ready() -> void:
    _shell_material=_material(Color(0.06,0.78,0.87,0.55))
    _top_material=_material(Color(0.08,0.67,1.0,0.43))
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
