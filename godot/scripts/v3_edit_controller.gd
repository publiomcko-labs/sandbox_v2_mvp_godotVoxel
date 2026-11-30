extends "res://scripts/a3_edit_controller.gd"
# Reuses A5 raycast/input, but V3 never invokes the legacy brush path directly.
var coordinator: Node
# Readable by E2E; the normal controller remains the sole brush entrypoint.
var last_edit_result: String = ""

func _ready() -> void:
    _set_status("V3.1: G physical swim | F rock | LMB/RMB edit | Ctrl+S flush | close window to checkpoint")

func _do_edit(center: Vector3, add: bool) -> void:
    var result: String = coordinator.call("submit_brush", center, add, BRUSH_RADIUS_M)
    last_edit_result = result
    if result == "accepted":
        var selected: String = coordinator.call("selected_material_id")
        _set_status("V3 edit accepted | revision %d | %s | shoreline flow activates after SDF opens" % [coordinator.get("last_revision"), selected])
    else:
        var detail := ""
        var current_session = coordinator.get("session")
        if current_session != null:
            detail = String(current_session.get_last_error())
        if detail.is_empty():
            detail = "terrain not ready or current command rejected"
        _set_status("V3 edit " + result + ": " + detail)

func _save_requested() -> void:
    coordinator.call("request_flush")
