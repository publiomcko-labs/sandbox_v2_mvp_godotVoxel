extends SceneTree

const ORIGIN_SERIALIZED := [103.8071, -1.943323, 44.0974]
const DESTINATION_SERIALIZED := [103.4551, -1.942423, 43.46795]
const WET_CEILING := -1.94132284450419

var runtime: Variant
var player: Node3D
var controller: Node
var report: Dictionary = {
	"schema": "g21_wet_segment_focal_v1",
	"status": "BLOCKED",
	"reason": "unfinished",
	"edits": [],
	"residency_passes": [],
	"proof_passes": []
}

func _initialize() -> void:
	call_deferred("_run")

func _finish(code: int) -> void:
	var output_path := OS.get_environment("G21_WET_SEGMENT_OUTPUT")
	if not output_path.is_empty():
		var file := FileAccess.open(output_path, FileAccess.WRITE)
		if file != null:
			file.store_string(JSON.stringify(report, "\t"))
			file.close()
	print("G21_WET_SEGMENT_FOCAL status=", report.get("status", "BLOCKED"),
		" reason=", report.get("reason", "unknown"),
		" revision=", report.get("revision", -1),
		" output=", output_path)
	quit(code)

func _blocked(reason: String) -> void:
	report["status"] = "BLOCKED"
	report["reason"] = reason
	_finish(1)

func _vec3(values: Array) -> Vector3:
	return Vector3(float(values[0]), float(values[1]), float(values[2]))

func _origin_vector() -> Vector3:
	return _vec3(ORIGIN_SERIALIZED)

func _destination_vector() -> Vector3:
	return _vec3(DESTINATION_SERIALIZED)

func _wait_editable(at: Vector3, radius: float, timeout_ms: int) -> bool:
	var deadline := Time.get_ticks_msec() + timeout_ms
	while Time.get_ticks_msec() < deadline:
		if runtime != null and runtime.running:
			runtime.session.update_interest(player.global_position)
			if runtime.world.can_edit_sphere(at, radius):
				return true
		await process_frame
	return false

func _request_line_residency(stage: String) -> bool:
	var checks: Array = []
	var origin := _origin_vector()
	var destination := _destination_vector()
	for i in range(9):
		var t := float(i) / 8.0
		var at := origin.lerp(destination, t)
		player.global_position = at + Vector3(0.0, 11.0, 7.0)
		var ready := await _wait_editable(at, 1.5, 30000)
		checks.append({"order": i + 1, "t": t, "position_m": [at.x, at.y, at.z],
			"lod0_editable": ready})
		if not ready:
			report["residency_passes"].append({"stage": stage, "checks": checks})
			return false
	report["residency_passes"].append({"stage": stage, "checks": checks})
	return true

func _sdf_preflight() -> Array:
	var rows: Array = []
	var origin := _origin_vector()
	var destination := _destination_vector()
	for i in range(9):
		var t := float(i) / 8.0
		var at := origin.lerp(destination, t)
		var sample: Dictionary = runtime.session.rpl2_sdf_probe(runtime.world, at)
		rows.append({"order": i + 1, "t": t, "position_m": [at.x, at.y, at.z],
			"known": bool(sample.get("known", false)),
			"revision": int(sample.get("revision", -1)),
			"sdf_m": sample.get("sdf", null) if bool(sample.get("known", false)) else null})
	return rows

func _run() -> void:
	if DisplayServer.get_name() != "headless":
		_blocked("HEADLESS_REQUIRED")
		return
	var fixture_path := OS.get_environment("G21_WET_SEGMENT_FIXTURE")
	if fixture_path.is_empty() or not FileAccess.file_exists(fixture_path):
		_blocked("FIXTURE_MISSING")
		return
	var fixture_bytes := FileAccess.get_file_as_bytes(fixture_path)
	var fixture_hash := HashingContext.new()
	fixture_hash.start(HashingContext.HASH_SHA256)
	fixture_hash.update(fixture_bytes)
	var fixture_sha256 := fixture_hash.finish().hex_encode().to_upper()
	var fixture: Variant = JSON.parse_string(fixture_bytes.get_string_from_utf8())
	if not fixture is Dictionary or fixture.get("schema", "") != "rpl3_human_edit_replay_v1" or \
		int(fixture.get("seed", 0)) != 20261119 or fixture.get("edits", []).size() != 37:
		_blocked("FIXTURE_CONTRACT")
		return
	report["fixture"] = {"path": fixture_path, "sha256": fixture_sha256,
		"seed": 20261119, "edits": 37, "replay_horizon_s": fixture.get("horizon_sim_s"),
		"method": "fresh geometry world; apply all original edits in order; stop before hydraulic horizon"}
	report["segment_input"] = {"serialized_origin_m": ORIGIN_SERIALIZED,
		"serialized_destination_m": DESTINATION_SERIALIZED,
		"native_probe_endpoints_use_decimal_values": true,
		"wet_ceiling_m": WET_CEILING, "margin_m": 0.001,
		"source_sample_sim_s": 247.600000000022, "source_revision": 37,
		"source_generations": [7, 9], "source_focus_cursor": 0,
		"source_focus_count": 17, "source_endpoints_selected": true}

	var packed: PackedScene = load("res://scenes/v3_rpl2_main.tscn") as PackedScene
	if packed == null:
		_blocked("RPL2_SCENE_MISSING")
		return
	runtime = packed.instantiate()
	root.add_child(runtime)
	var ready_deadline := Time.get_ticks_msec() + 60000
	while Time.get_ticks_msec() < ready_deadline and not runtime.running:
		await process_frame
	if not runtime.running or not runtime.session.rpl2_enabled():
		_blocked("HEADLESS_RUNTIME_INIT:" + String(runtime.session.get_last_error()))
		return
	if not runtime.session.has_method("rpl2_g21_wet_segment_probe"):
		_blocked("NATIVE_DIAGNOSTIC_METHOD_MISSING")
		return
	player = runtime.world.get_node("Player") as Node3D
	controller = runtime.world.get_node("EditController")
	player.set_process(false)
	player.set_physics_process(false)
	player.set_process_input(false)
	player.set_process_unhandled_input(false)
	controller.set_process(false)
	controller.set_process_unhandled_input(false)

	var edits: Array = fixture.get("edits", [])
	for edit: Dictionary in edits:
		var center := _vec3(edit.get("center", []))
		var revision := int(edit.get("revision", -1))
		var radius := float(edit.get("radius_m", 0.0))
		if revision != report["edits"].size() + 1 or bool(edit.get("add", true)) or \
			not is_equal_approx(radius, 1.5):
			_blocked("EDIT_FIXTURE_CONTRACT_AT_" + str(revision))
			return
		player.global_position = center + Vector3(0.0, 11.0, 7.0)
		var edit_region_ready: bool = await _wait_editable(center, radius, 30000)
		if not edit_region_ready:
			report["failed_edit"] = {"revision": revision, "center_m": [center.x, center.y, center.z],
				"reason": "LOD0_NOT_RESIDENT"}
			_blocked("LOD0_NOT_RESIDENT_AT_EDIT_" + str(revision))
			return
		var before: int = int(runtime.last_revision)
		controller.call("_do_edit", center, false)
		var edit_result := String(controller.get("last_edit_result"))
		if edit_result != "accepted" or runtime.last_revision != before + 1:
			report["failed_edit"] = {"revision": revision, "result": edit_result,
				"last_error": runtime.session.get_last_error(), "observed_revision": runtime.last_revision}
			_blocked("EDIT_REPLAY_DIVERGED_AT_" + str(revision))
			return
		report["edits"].append({"revision": revision, "accepted": true})
		await process_frame
	if runtime.last_revision != 37 or int(runtime.session.get_state().get("terrain_revision", -1)) != 37:
		_blocked("REVISION_NOT_37_AFTER_FIXTURE")
		return
	report["revision"] = runtime.last_revision
	report["terrain_settings"] = {"seed": OS.get_environment("V3_WORLD_SEED"),
		"world_id": OS.get_environment("V3_WORLD_ID"),
		"geology_profile": OS.get_environment("V3_GEOLOGY_PROFILE"),
		"cave_profile": OS.get_environment("V3_CAVE_PROFILE"),
		"stress_scale": OS.get_environment("RPL3_STRESS_SCALE"),
		"world_path": runtime.session.get_world_path(),
		"rpl2_enabled": runtime.session.rpl2_enabled(),
		"terrain_revision": runtime.session.get_state().get("terrain_revision", -1)}
	# Freeze the hydraulic scheduler; keep Voxel Tools streaming available.
	runtime.set_process(false)
	report["hydraulic_runtime_paused_before_segment"] = not runtime.is_processing()

	var segment_region_ready: bool = await _request_line_residency("initial_residency")
	if not segment_region_ready:
		_blocked("SEGMENT_REGION_NOT_RESIDENT")
		return
	var preflight := _sdf_preflight()
	report["preflight_sdf"] = preflight
	var endpoints := PackedFloat64Array([float(ORIGIN_SERIALIZED[0]),
		float(ORIGIN_SERIALIZED[1]), float(ORIGIN_SERIALIZED[2]),
		float(DESTINATION_SERIALIZED[0]), float(DESTINATION_SERIALIZED[1]),
		float(DESTINATION_SERIALIZED[2])])
	var proof: Dictionary = runtime.session.rpl2_g21_wet_segment_probe(
		runtime.world, endpoints, WET_CEILING, 37)
	report["proof_passes"].append({"stage": "initial_resident_pass", "result": proof})
	if String(proof.get("state", "")) == "UNKNOWN" and int(proof.get("unavailable_probe_count", 0)) > 0:
		var retry_region_ready: bool = await _request_line_residency("after_unknown_region_load")
		if retry_region_ready:
			var retry: Dictionary = runtime.session.rpl2_g21_wet_segment_probe(
				runtime.world, endpoints, WET_CEILING, 37)
			report["proof_passes"].append({"stage": "after_normal_region_load", "result": retry})
			proof = retry
		else:
			report["normal_region_load"] = "LOD0_NOT_RESIDENT_AFTER_WAIT"

	report["conclusion_scope"] = "single selected segment only; this does not prove owner-domain membership or basin connection"
	if String(proof.get("state", "")) == "FREE":
		report["status"] = "SEGMENT_PROOF_PASS"
		report["reason"] = "PRODUCTION_G21_WET_SEGMENT_REACHED_DESTINATION_WITH_CLEARANCE"
	elif String(proof.get("state", "")) == "BLOCKED":
		report["status"] = "SEGMENT_PROOF_BLOCKED"
		report["reason"] = String(proof.get("termination_reason", "BLOCKED"))
	elif String(proof.get("state", "")) == "UNKNOWN":
		report["status"] = "SEGMENT_PROOF_UNKNOWN"
		report["reason"] = String(proof.get("termination_reason", "UNKNOWN"))
	else:
		report["status"] = "SEGMENT_PROOF_PENDING"
		report["reason"] = String(proof.get("termination_reason", "PENDING"))
	_finish(0)
