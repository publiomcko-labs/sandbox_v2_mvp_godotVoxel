extends SceneTree
# Smoke test for the cosmetic scout ribbon: mock session, no native code, no terrain.
const RIBBON := preload("res://scripts/scout_ribbon.gd")

class MockSession:
    extends RefCounted
    var rate := 400.0
    var state := 0
    func scout_snapshot(_world: Object) -> Dictionary:
        var poly := PackedVector3Array()
        for i in 30:
            poly.append(Vector3(float(i) * 0.7, -0.05 * float(i), 2.0 * sin(float(i) * 0.2)))
        return {"ok": true, "links": [
            {"mouth": "m1", "state": state, "rate_lps": rate, "polyline": poly},
            {"mouth": "m2", "state": 3, "rate_lps": 100.0, "polyline": poly},      # unresolved: no ribbon
            {"mouth": "m3", "state": 0, "rate_lps": 0.2, "polyline": poly},        # dry: no ribbon
            {"mouth": "m4", "state": 0, "rate_lps": 50.0, "polyline": PackedVector3Array([Vector3.ZERO])}]}  # 1 point

func _initialize() -> void:
    var world := Node3D.new()
    root.add_child(world)
    var session := MockSession.new()
    var ribbon: Node3D = RIBBON.new()
    ribbon.configure(session, world)
    world.add_child(ribbon)
    ribbon.tick(0.3)
    var s: Dictionary = ribbon.stats()
    var ok := int(s["meshes"]) == 1 and int(s["links"]) == 4 and int(s["rebuilds"]) == 1
    var mi := ribbon.get_child(0) as MeshInstance3D
    var mesh := mi.mesh as ArrayMesh
    ok = ok and mesh != null and mesh.get_surface_count() == 1
    var verts: PackedVector3Array = mesh.surface_get_arrays(0)[Mesh.ARRAY_VERTEX]
    ok = ok and verts.size() == 60
    # same rate bucket -> no rebuild; big change -> rebuild; dry -> removed
    ribbon.tick(0.3)
    ok = ok and int(ribbon.stats()["rebuilds"]) == 1
    session.rate = 900.0
    ribbon.tick(0.3)
    ok = ok and int(ribbon.stats()["rebuilds"]) == 2
    session.rate = 0.0
    ribbon.tick(0.3)
    await process_frame
    ok = ok and ribbon.get_child_count() == 0 or int(ribbon.stats()["meshes"]) == 0
    print("SCOUT_RIBBON_SMOKE ", "PASS" if ok else "FAIL", " ", s)
    quit(0 if ok else 1)
