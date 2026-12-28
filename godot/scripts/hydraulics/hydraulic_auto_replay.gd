extends RefCounted
# Fixed, natural-world regression corridor, not a synthetic reservoir.
# A (36.98,5.15,-52), B (65,1.87,-35), C (96,-1.01,-45)
# were observed in the R4 real run. Keep the original ballistic launch
# independent from the viewer used to stream the known corridor.
const SEED:=20261119
const SOURCE:="hydraulic_network_auto_20261228_123928_842"
const ORIGIN:=Vector3(34.92336,22.0,-51.77179)
const VELOCITY:=Vector3(0.381637,-5.975285,-0.387713)
const VIEWER_ANCHOR:=Vector3(66.0,10.0,-46.0)
const STABLE_MS:=2000

static func enabled(auto_mode: bool,fixture: bool,scenario: int,seed: String,flag: String) -> bool:
    return auto_mode and not fixture and scenario==0 and seed==str(SEED) and flag=="1"

static func launch_transform() -> Transform3D:
    return Transform3D(Basis.looking_at(VELOCITY.normalized(),Vector3.FORWARD),ORIGIN)

static func anchor(terrain: Node3D,viewer: Node3D) -> bool:
    if not is_instance_valid(terrain) or not is_instance_valid(viewer) or not terrain.is_inside_tree() or not viewer.is_inside_tree():
        return false
    viewer.global_position=terrain.to_global(VIEWER_ANCHOR)
    return viewer.global_position.is_equal_approx(terrain.to_global(VIEWER_ANCHOR))
