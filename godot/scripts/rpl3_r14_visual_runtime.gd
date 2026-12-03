extends "res://scripts/v3_runtime.gd"
# Read-only G19 inspection. Never changes SDF, reservoir ownership or flow.
# The native snapshot exports the actual height, but the saved rectangle
# radius can be stale after an upgrade. The outline is an approximate
# registered survey window, NOT an exact flood contour or physical wall.
var _cut_root: Node3D
var _cut_visible := false
var _cut_refresh := 0.0

func _input(event: InputEvent) -> void:
    if running and not closing and event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_F10:
        _cut_visible = not _cut_visible
        if _cut_visible:
            _refresh_cuts()
            _set_status("F10: cortes ON | verde=soleira, laranja=limite provisório, roxo=fechado | F9 relatório")
        else:
            if is_instance_valid(_cut_root):
                _cut_root.hide()
            _set_status("F10: cortes OFF | F9 relatório")
        get_viewport().set_input_as_handled()
        return
    super._input(event)

func _process(delta: float) -> void:
    super._process(delta)
    if not running or closing or not _cut_visible:
        return
    _cut_refresh += delta
    if _cut_refresh >= 1.0:
        _refresh_cuts()

func _cut_material(color: Color, through_rock: bool) -> StandardMaterial3D:
    var mat := StandardMaterial3D.new()
    mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
    mat.cull_mode = BaseMaterial3D.CULL_DISABLED
    mat.no_depth_test = through_rock
    mat.albedo_color = color
    if color.a < 1.0:
        mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
    return mat

func _cut_label(at: Vector3, value: String, color: Color) -> void:
    var tag := Label3D.new()
    tag.text = value
    tag.modulate = color
    tag.font_size = 30
    tag.outline_size = 8
    tag.pixel_size = 0.018
    tag.billboard = BaseMaterial3D.BILLBOARD_ENABLED
    tag.no_depth_test = true
    _cut_root.add_child(tag)
    tag.position = at

func _cut_plane(center: Vector3, radius: float, height: float, color: Color) -> void:
    var p := Vector3(center.x, height, center.z)
    var corners: Array[Vector3] = [
        p + Vector3(-radius,0,-radius), p + Vector3(radius,0,-radius),
        p + Vector3(radius,0,radius), p + Vector3(-radius,0,radius)]
    var mesh := ImmediateMesh.new()
    # Depth-tested translucent plane shows the terrain intersection.
    mesh.surface_begin(Mesh.PRIMITIVE_TRIANGLES, _cut_material(Color(color.r,color.g,color.b,0.16), false))
    for i in [0,1,2,0,2,3]:
        mesh.surface_add_vertex(corners[i])
    mesh.surface_end()
    # X-ray outline/grid: only reference for the saved survey window.
    mesh.surface_begin(Mesh.PRIMITIVE_LINES, _cut_material(color, true))
    for i in range(4):
        mesh.surface_add_vertex(corners[i])
        mesh.surface_add_vertex(corners[(i+1)%4])
    for i in range(1,8):
        var offset: float = -radius + 2.0*radius*float(i)/8.0
        mesh.surface_add_vertex(p+Vector3(offset,0,-radius))
        mesh.surface_add_vertex(p+Vector3(offset,0,radius))
        mesh.surface_add_vertex(p+Vector3(-radius,0,offset))
        mesh.surface_add_vertex(p+Vector3(radius,0,offset))
    mesh.surface_end()
    var node := MeshInstance3D.new()
    node.mesh = mesh
    node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
    _cut_root.add_child(node)

func _cut_marker(at: Vector3, color: Color, caption: String) -> void:
    var marker := MeshInstance3D.new()
    var shape := SphereMesh.new()
    shape.radius = 0.17
    shape.height = 0.34
    shape.radial_segments = 8
    shape.rings = 4
    shape.material = _cut_material(color, true)
    marker.mesh = shape
    marker.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
    _cut_root.add_child(marker)
    marker.position = at
    _cut_label(at + Vector3(0,0.42,0),caption,color)

func _refresh_cuts() -> void:
    _cut_refresh = 0.0
    if not is_instance_valid(world) or session == null:
        return
    if not is_instance_valid(_cut_root):
        _cut_root = Node3D.new()
        _cut_root.name = "R14DiagnosticCuts"
        world.add_child(_cut_root)
    for child in _cut_root.get_children():
        _cut_root.remove_child(child)
        child.queue_free()
    _cut_root.show()
    var snap: Dictionary = session.rpl2_snapshot()
    for basin: Dictionary in snap.get("basins",[]):
        var id: String = str(basin.get("id",""))
        var center: Vector3 = basin.get("center",Vector3.ZERO)
        var state: String = str(basin.get("r14_certification_state","UNKNOWN"))
        var is_sill: bool = state == "SPILL_CERTIFIED"
        var is_closed: bool = state == "CLOSED"
        var height: float = float(basin.get("spill_m",0.0)) if is_sill else float(basin.get("maximum_head_m",0.0))
        var color := Color(1.0,0.62,0.12)
        var kind := "LIMITE PROVISÓRIO (não é soleira)"
        if is_sill:
            color = Color(0.25,1.0,0.35)
            kind = "SOLEIRA CERTIFICADA"
        elif is_closed:
            color = Color(0.77,0.55,1.0)
            kind = "DOMÍNIO FECHADO"
        elif state == "PENDING_EDIT_REMAP":
            kind = "COTA ANTERIOR - REMAPEAMENTO PENDENTE"
        var radius: float = float(basin.get("r14_rectangle_radius_cells",0))*float(basin.get("r14_rectangle_spacing_m",0.75))
        if radius > 0.0:
            _cut_plane(center,radius,height,color)
        var head: float = float(basin.get("head_m",0.0))
        var litres: int = int(basin.get("litres",0))
        var cap: int = int(basin.get("capacity_litres",0))
        var capacity_note: String = " | SATURADO" if litres >= cap and cap > 0 else ""
        _cut_label(Vector3(center.x,height+0.65,center.z),
            "%s | %s\n%s\ncota %.3f m | água %.3f m\n%d / %d L%s\njanela registrada aproximada" % [id,kind,state,height,head,litres,cap,capacity_note],color)
        # Only accepted exterior witnesses, not a fabricated path between them.
        if is_sill:
            for candidate: Dictionary in basin.get("r14_sill_candidates",[]):
                if bool(candidate.get("accepted",false)):
                    var witness: Vector3 = candidate.get("exit",Vector3.ZERO)
                    _cut_marker(witness,Color(0.2,0.9,1.0),
                        "Testemunho exterior | %.3f m" % float(candidate.get("sill_m",0.0)))
            for mouth: Dictionary in snap.get("openings",[]):
                if str(mouth.get("source","")) == id:
                    var throat: Vector3 = mouth.get("throat",Vector3.ZERO)
                    _cut_marker(throat,Color(1.0,0.35,0.75),
                        "Boca física | %.3f m\n%s | %d L emitidos" % [throat.y,str(mouth.get("reason","")),int(mouth.get("emitted_litres",0))])
