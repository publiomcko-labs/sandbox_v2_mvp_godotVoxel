extends SceneTree
# SCOUT4: replays recorded player edits (SCOUT_REPLAY_EDITS=<jsonl from scout3-visual>) against the
# graph-owned water mode, paced by simulated time. Telemetry comes from the runtime's own
# SCOUT_LIVE_LOG sampler. PROPOSED / NOT_AUTHORIZED; no acceptance claim.
var runtime: Node
var player: Node3D
var controller: Node
var edits: Array = []
var idx: int = 0
var sim_end: float = 200.0
var next_poll_ms: int = 0
var sim_s: float = 0.0
var wait_since_ms: int = 0

func _initialize() -> void:
    call_deferred("_start")

func _start() -> void:
    DisplayServer.window_set_size(Vector2i(1280, 720))
    root.size = Vector2i(1280, 720)
    var path := OS.get_environment("SCOUT_REPLAY_EDITS")
    var f := FileAccess.open(path, FileAccess.READ)
    if f == null:
        push_error("SCOUT_REPLAY_NO_EDITS " + path)
        quit(2)
        return
    while not f.eof_reached():
        var line := f.get_line().strip_edges()
        if line != "":
            edits.append(JSON.parse_string(line))
    var e := OS.get_environment("SCOUT_REPLAY_SIM_END")
    if e != "":
        sim_end = float(e)
    var scene: PackedScene = load("res://scenes/v3_rpl2_main.tscn")
    runtime = scene.instantiate()
    root.add_child(runtime)
    if not runtime.running:
        push_error("SCOUT_REPLAY_RUNTIME")
        quit(3)
        return
    player = runtime.world.get_node("Player")
    controller = runtime.world.get_node("EditController")
    for n: Node in [player, controller]:
        n.set_process(false)
        n.set_process_unhandled_input(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    print("SCOUT_REPLAY_START edits=", edits.size(), " sim_end=", sim_end)

func _process(_delta: float) -> bool:
    if runtime == null or not runtime.running:
        return false
    var now := Time.get_ticks_msec()
    if now >= next_poll_ms:
        next_poll_ms = now + 500
        var sn: Dictionary = runtime.session.scout_snapshot(runtime.world)
        sim_s = float(sn.get("sim_s", sim_s))
    if sim_s >= sim_end:
        print("SCOUT_REPLAY_DONE sim_s=", sim_s, " edits_applied=", idx)
        quit(0)
        return true
    if idx < edits.size():
        var ed: Dictionary = edits[idx]
        if sim_s >= float(ed.get("sim_s_est", 0.0)):
            var c: Array = ed.get("center", [])
            var where := Vector3(float(c[0]), float(c[1]), float(c[2]))
            if wait_since_ms == 0:
                wait_since_ms = now
            player.global_position = where + Vector3(0, 11, 7)
            if runtime.world.can_edit_sphere(where, float(ed.get("radius", 1.5))):
                controller.call("_do_edit", where, bool(ed.get("add", false)))
                print("SCOUT_REPLAY_EDIT n=", ed.get("n"), " sim_s=", sim_s, " result=", controller.get("last_edit_result"), " rev=", runtime.last_revision)
                idx += 1
                wait_since_ms = 0
            elif now - wait_since_ms > 20000:
                print("SCOUT_REPLAY_EDIT_SKIPPED n=", ed.get("n"))
                idx += 1
                wait_since_ms = 0
    return false
