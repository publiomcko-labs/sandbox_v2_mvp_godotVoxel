extends Node3D
# Test-only sampled visualization. Never moves the streaming viewer.
var runtime: Node
var marker: MeshInstance3D
var camera: Camera3D
var trail: MeshInstance3D
var mesh := ImmediateMesh.new()
var points := PackedVector3Array()
var material := StandardMaterial3D.new()
var last_steps := -1
var samples := 0
var replaying := false
var overlay: Label
var phase := "SETUP / DOM / SCAN"
var sample_steps := PackedInt32Array()

func setup(target: Node) -> void:
    runtime = target
    material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
    material.no_depth_test = true
    material.albedo_color = Color.YELLOW
    marker = MeshInstance3D.new()
    var sphere := SphereMesh.new()
    sphere.radius = 0.12
    sphere.height = 0.24
    marker.mesh = sphere
    marker.material_override = material
    add_child(marker)
    marker.hide()
    trail = MeshInstance3D.new()
    trail.mesh = mesh
    add_child(trail)
    camera = Camera3D.new()
    add_child(camera)
    camera.rotation_degrees = Vector3(-35, 35, 0)
    camera.projection = Camera3D.PROJECTION_ORTHOGONAL
    camera.size = 8.0
    var layer := CanvasLayer.new()
    add_child(layer)
    overlay = Label.new()
    overlay.position = Vector2(20, 20)
    overlay.add_theme_font_size_override("font_size", 22)
    layer.add_child(overlay)

func _process(_delta: float) -> void:
    if replaying:
        return
    overlay.text = phase + " | samples: " + str(samples)
    if not is_instance_valid(runtime) or runtime.closing:
        return
    var state: Dictionary = runtime.session.inspect_scout_motion()
    if not state.get("valid", false):
        if samples > 0:
            var diag: Dictionary = runtime.geo7_session_diagnostics()
            var receipt: Dictionary = diag.get("observation", {})
            material.albedo_color = Color.GREEN if receipt.get("destination_id", 0) > 0 else (Color.ORANGE if int(diag.get("job", {}).get("waiting", 0)) > 0 or int(diag.get("recovery_phase", 0)) > 0 else Color.RED)
        return
    var pos: Vector3 = runtime.terrain.to_global(state["position"])
    marker.global_position = pos
    marker.show()
    material.albedo_color = Color.YELLOW
    _follow(pos)
    if not camera.current:
        camera.make_current()
    var steps: int = state["steps"]
    if steps < last_steps:
        points.clear()
        sample_steps.clear()
        mesh.clear_surfaces()
    last_steps = steps
    if points.is_empty() or points[-1].distance_squared_to(pos) > 0.000001:
        if points.size() >= 2048:
            points.remove_at(0)
            sample_steps.remove_at(0)
        points.append(pos)
        sample_steps.append(steps)
        samples += 1
        mesh.clear_surfaces()
        if points.size() > 1:
            mesh.surface_begin(Mesh.PRIMITIVE_LINE_STRIP, material)
            for point in points:
                mesh.surface_add_vertex(to_local(point))
            mesh.surface_end()

func _follow(pos: Vector3) -> void:
    camera.global_position = pos + Vector3(5, 4, 7)
    camera.look_at(pos, Vector3.UP)

func replay() -> bool:
    if points.size() < 2 or points.size() != sample_steps.size():
        return false
    replaying = true
    camera.make_current()
    marker.show()
    material.albedo_color = Color.CYAN
    var distance := 0.0
    for i in range(points.size()):
        if i > 0:
            distance += points[i-1].distance_to(points[i])
        marker.global_position = points[i]
        _follow(points[i])
        overlay.text = "REPLAY - recorded samples only\nSample %d/%d | step %d\nPosition %s | sampled distance %.3f m" % [i+1, points.size(), sample_steps[i], str(points[i]), distance]
        print("P_TRAJECTORY TRACE sample=", i, " step=", sample_steps[i], " position=", points[i])
        await get_tree().create_timer(8.0 / float(points.size())).timeout
    overlay.text += "\nReplay complete"
    await get_tree().create_timer(3.0).timeout
    return true
