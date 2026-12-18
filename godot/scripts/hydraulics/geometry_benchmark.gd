extends RefCounted

const SPEED := 18.0
const TOTAL_TIME := 150.0

var enabled := false
var finished := false
var elapsed := 0.0
var origin := Vector3.ZERO
var player: Node3D
var coordinator: Node

func configure(
    target: Node3D,
    runtime: Node
) -> void:
    enabled = OS.get_environment("HYD_BENCHMARK") == "1"

    if not enabled:
        return

    player = target
    coordinator = runtime
    origin = player.global_position

    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)

    print("HYD_BENCH_START origin=", origin,
        " speed=", SPEED,
        " duration=", TOTAL_TIME)

func update(delta: float) -> void:
    if not enabled or finished:
        return

    elapsed += delta

    var distance := 0.0

    if elapsed < 30.0:
        distance = 0.0

    elif elapsed < 60.0:
        distance = (elapsed - 30.0) * SPEED

    elif elapsed < 90.0:
        distance = 30.0 * SPEED

    elif elapsed < 120.0:
        distance = (120.0 - elapsed) * SPEED

    else:
        distance = 0.0

    player.global_position = origin + Vector3(
        distance, 0.0, 0.0
    )

    if elapsed >= TOTAL_TIME:
        finished = true

        print("HYD_BENCH_COMPLETE elapsed=", elapsed,
            " position=", player.global_position)

        coordinator.call_deferred("request_close")
