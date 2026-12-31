extends Node3D
# SCOUT R5: cosmetic ribbon for scout transfer links. Presentation only: it reads
# scout_snapshot (polyline, rate, state) and owns no mass, no collision, no SDF query.
# Disabled unless SCOUT_SUBSTITUTE=1. SCOUT_RIBBON=0 turns it off without touching the sim.
const PERIOD_S := 0.25
const MAX_LINKS := 32
const MAX_POINTS := 96
const LIFT_M := 0.04
var _session: Object
var _world: Node
var _material: StandardMaterial3D
var _nodes: Dictionary = {}   # mouth -> {mi: MeshInstance3D, key: String}
var _acc := 0.0
var _scroll := 0.0
var _last_links := 0
var _rebuilds := 0

func configure(session: Object, world: Node, shared_material: StandardMaterial3D = null) -> void:
    name = "ScoutRibbon"
    _session = session
    _world = world
    _material = _make_material(shared_material)

func _make_material(shared: StandardMaterial3D) -> StandardMaterial3D:
    var m := StandardMaterial3D.new()
    if shared != null:
        m.albedo_color = shared.albedo_color
    else:
        m.albedo_color = Color(0.10, 0.62, 0.95, 0.80)
    m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
    m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
    m.cull_mode = BaseMaterial3D.CULL_DISABLED
    var img := Image.create(16, 1, false, Image.FORMAT_RGBA8)
    for i in 16:
        var a := 0.55 + 0.45 * (0.5 + 0.5 * sin(TAU * float(i) / 16.0))
        img.set_pixel(i, 0, Color(1, 1, 1, a))
    var tex := ImageTexture.create_from_image(img)
    m.albedo_texture = tex
    m.texture_repeat = true
    return m

func stats() -> Dictionary:
    return {"links": _last_links, "meshes": _nodes.size(), "rebuilds": _rebuilds}

func tick(delta_s: float) -> void:
    if _session == null or _world == null:
        return
    _scroll = fposmod(_scroll + delta_s * 0.9, 1.0)
    _material.uv1_offset = Vector3(-_scroll, 0, 0)
    _acc += delta_s
    if _acc < PERIOD_S:
        return
    _acc = 0.0
    var snap: Dictionary = _session.scout_snapshot(_world)
    if not bool(snap.get("ok", false)):
        return
    var links: Array = snap.get("links", [])
    _last_links = links.size()
    var alive := {}
    var count := 0
    for l: Dictionary in links:
        if count >= MAX_LINKS:
            break
        var mouth := String(l.get("mouth", ""))
        var rate := maxf(float(l.get("rate_lps", 0.0)), float(l.get("flight_lps", 0.0)))
        var poly: PackedVector3Array = l.get("polyline", PackedVector3Array())
        if int(l.get("state", -1)) > 1 or rate < 1.0 or poly.size() < 2:
            continue
        # Submerged part of the ribbon is hidden: it stops where the path enters the receiver's water, and
        # the whole ribbon is hidden while the source exit itself is under that water. It comes back by itself when
        # the level drops (recv_y is read every tick), with no re-scout.
        if not mouth.begins_with("ghost:"):
            var recv_y := float(l.get("recv_y", -INF))
            if is_finite(recv_y) and absf(recv_y) < 1.0e6:
                var cut := poly.size()
                for k in range(poly.size()):
                    if poly[k].y < recv_y - 0.05:
                        cut = k
                        break
                if cut < 2:
                    continue
                if cut < poly.size():
                    poly = poly.slice(0, cut + 1)
                    var last := poly[poly.size() - 1]
                    poly[poly.size() - 1] = Vector3(last.x, maxf(last.y, recv_y), last.z)
        alive[mouth] = true
        count += 1
        var key := "%d:%d:%d" % [poly.size(), int(rate / 25.0), int(poly[poly.size() - 1].y * 4.0)]
        var entry: Dictionary = _nodes.get(mouth, {})
        if entry.is_empty():
            var mi := MeshInstance3D.new()
            mi.name = "Ribbon_" + str(_nodes.size())
            mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
            add_child(mi)
            entry = {"mi": mi, "key": ""}
            _nodes[mouth] = entry
        if String(entry["key"]) != key:
            entry["key"] = key
            (entry["mi"] as MeshInstance3D).mesh = _build_mesh(_anchor_to_surface(poly, float(l.get("sill_y", poly[0].y))), rate)
            _rebuilds += 1
    for mouth: String in _nodes.keys():
        if not alive.has(mouth):
            (_nodes[mouth]["mi"] as MeshInstance3D).queue_free()
            _nodes.erase(mouth)

# The ribbon leaves the reservoir at the exit level: the rim cell centre can sit up to half a cell above
# the certified sill, which drew the start of the ribbon in the air beside the pool.
func _anchor_to_surface(poly: PackedVector3Array, sill_y: float) -> PackedVector3Array:
    if absf(poly[0].y - sill_y) > 1.0:
        return poly
    var out := poly.duplicate()
    out[0] = Vector3(poly[0].x, sill_y, poly[0].z)
    return out

func _build_mesh(poly: PackedVector3Array, rate_lps: float) -> ArrayMesh:
    var width := clampf(0.18 + 0.05 * sqrt(rate_lps), 0.2, 1.4)
    var step := maxi(1, int(ceil(float(poly.size()) / float(MAX_POINTS))))
    var pts: Array[Vector3] = []
    var i := 0
    while i < poly.size():
        pts.append(poly[i])
        i += step
    if pts[pts.size() - 1] != poly[poly.size() - 1]:
        pts.append(poly[poly.size() - 1])
    var verts := PackedVector3Array()
    var uvs := PackedVector2Array()
    var idx := PackedInt32Array()
    var dist := 0.0
    for k in pts.size():
        var p := pts[k]
        var fwd := (pts[mini(k + 1, pts.size() - 1)] - pts[maxi(k - 1, 0)])
        fwd.y = 0.0
        if fwd.length() < 1e-5:
            fwd = Vector3.FORWARD
        var side := fwd.normalized().cross(Vector3.UP).normalized() * (width * 0.5)
        if k > 0:
            dist += (p - pts[k - 1]).length()
        var base := p + Vector3(0, LIFT_M, 0)
        verts.append(base - side)
        verts.append(base + side)
        uvs.append(Vector2(dist / 1.5, 0.0))
        uvs.append(Vector2(dist / 1.5, 1.0))
        if k > 0:
            var a := (k - 1) * 2
            idx.append_array(PackedInt32Array([a, a + 1, a + 2, a + 1, a + 3, a + 2]))
    var arrays := []
    arrays.resize(Mesh.ARRAY_MAX)
    arrays[Mesh.ARRAY_VERTEX] = verts
    arrays[Mesh.ARRAY_TEX_UV] = uvs
    arrays[Mesh.ARRAY_INDEX] = idx
    var mesh := ArrayMesh.new()
    mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
    mesh.surface_set_material(0, _material)
    return mesh
