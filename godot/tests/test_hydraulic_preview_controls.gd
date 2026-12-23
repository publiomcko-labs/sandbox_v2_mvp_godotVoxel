extends SceneTree
const PIPELINE = preload("res://scripts/hydraulics/hydraulic_preview_pipeline.gd")

func _initialize() -> void:
    var pipeline := PIPELINE.new()
    var ok := true
    pipeline._revision = 4
    pipeline._generation = 12
    pipeline._declaration_serial = 8
    pipeline._receipt = {"authorized":false,"certified":false,"source":{"local_basin":{"topology_version":3}}}
    var pts := PackedVector3Array([Vector3(0,2,0),Vector3(0,1.5,0),Vector3(1,1,0)])
    var proof := {"status":"VALIDATED","authorized":false,"certified":false,"full_geometry":false,"steps":2,"pieces":4,"roots":1,
        "physical_blocked_by_kind":Vector3i.ZERO,"physical_free_by_kind":Vector3i(0,2,2),"pieces_by_kind":Vector3i(0,2,2)}
    var ev := {"status":"COMPONENT_OVERLAP","authorized":false,"certified":false,"declaration_provenance":"PINNED_MOD_SNAPSHOT",
        "revision":4,"generation":12,"declarations":8,"topology_version":3,"rest_basin_capacity_ml":21000,
        "natural_storage":{"status":"NATURAL_STORAGE_WITNESS","shell":true,"capacity_ml":21000,"authorized":false,"certified":false}}
    var raw := {"status":"SPILL_REST_CANDIDATE","authorized":false,"certified":false,"trace":pts,"steps":2,
        "linear_proposal":pts.slice(0,2),"segment":{"to":pts[2],"rest":true},"route_certificate":proof,
        "collider_swept":{"raw_preclear":2,"raw_postclear":2,"ordered_steps":2},"continuous_evidence":ev}
    ok = ok and pipeline._join(raw) == "PROVISIONAL" and pipeline._receipt.destination.capacity_ml == 21000 and not pipeline._receipt.destination.first_destination_proven and pipeline._receipt.decision == "REST_ALTERNATIVE_EARLIER_STORAGE_UNRESOLVED"
    ev.status = "SINK_CANDIDATE"
    ev["sink"] = 17
    ok = ok and pipeline._join(raw) == "PROVISIONAL" and pipeline._receipt.destination.kind == "DECLARED_SINK" and pipeline._receipt.destination.sink == 17 and pipeline._receipt.destination.capacity_ml == 0
    ev.status = "COMPONENT_OVERLAP"
    ev.generation = 11
    ok = ok and pipeline._join(raw) == "INCONCLUSIVE" and pipeline._receipt.destination.kind == "NONE"
    ev.generation = 12
    ev.topology_version = 2
    ok = ok and pipeline._join(raw) == "INCONCLUSIVE"
    ev.topology_version = 3
    ev.rest_basin_capacity_ml = 1
    ok = ok and pipeline._join(raw) == "INCONCLUSIVE"
    ev.rest_basin_capacity_ml = 21000
    ev.natural_storage.status = "STALE"
    ok = ok and pipeline._join(raw) == "STALE"
    ev.natural_storage.status = "NATURAL_STORAGE_WITNESS"
    proof.physical_blocked_by_kind = Vector3i(0,0,1)
    ok = ok and pipeline._join(raw) == "INCONCLUSIVE"
    proof.physical_blocked_by_kind = Vector3i.ZERO
    raw.authorized = true
    ok = ok and pipeline._join(raw) == "INCONCLUSIVE"
    raw.authorized = false
    raw.status = "POSSIBLE_STORAGE"
    ok = ok and pipeline._join(raw) == "INCONCLUSIVE" and pipeline._receipt.destination.kind == "EARLIER_STORAGE"
    # No observation grants authority even if all synthetic fields match.
    ok = ok and not pipeline._receipt.authorized and not pipeline._receipt.certified
    print("HYD PREVIEW DECISION CONTROLS ", "PASS" if ok else "FAIL")
    quit(0 if ok else 1)
