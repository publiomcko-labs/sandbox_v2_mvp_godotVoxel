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

func setup(target: Node) -> void:
    runtime = target
    material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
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
    camera.rotation_degrees = Vector3(-90, 0, 0)
    camera.projection = Camera3D.PROJECTION_ORTHOGONAL
    camera.size = 12.0

func _process(_delta: float) -> void:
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
    camera.global_position = pos + Vector3(0, 10, 0)
    if not camera.current:
        camera.make_current()
    var steps: int = state["steps"]
    if steps < last_steps:
        points.clear()
        mesh.clear_surfaces()
    last_steps = steps
    if points.is_empty() or points[-1].distance_squared_to(pos) > 0.000001:
        if points.size() >= 2048:
            points.remove_at(0)
        points.append(pos)
        samples += 1
        mesh.clear_surfaces()
        if points.size() > 1:
            mesh.surface_begin(Mesh.PRIMITIVE_LINE_STRIP, material)
            for point in points:
                mesh.surface_add_vertex(to_local(point))
            mesh.surface_end()
