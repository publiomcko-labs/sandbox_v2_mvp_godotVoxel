extends RefCounted
# Single opt-in producer for an experimental hydraulic connection proposal.
# No published domain, gameplay stock, transfer, sink execution or persisted water.
const OBSERVER = preload("res://scripts/hydraulics/domain_incremental_observer.gd")
const CURSOR = preload("res://scripts/hydraulics/spill_proposal_cursor.gd")
const MAX_TILES := 262144
const MOUTH_INVENTORY = preload("res://scripts/hydraulics/hydraulic_lab_mouth_inventory.gd")
const RIM = preload("res://scripts/hydraulics/hydraulic_lab_rim.gd")
const REQUEST = preload("res://scripts/hydraulics/hydraulic_procedural_request.gd")
var _host: Node
var _source: RefCounted
var _cursor: RefCounted
var _phase := "IDLE"
var _deadline := 0
var _stage_deadline := 0
var _revision := -1
var _generation := 0
var _declaration_serial := 0
var _source_id := 0
var _material := 0
var _seed := Vector3i.ZERO
var _ceiling := 0
var _index := 0
var _first_mouth: Dictionary = {}
var _first_mouth_index := -1
var _request: Dictionary = {}
var _receipt: Dictionary = {"status":"IDLE","authorized":false,"certified":false}
var _terminal := ""
var _owns_assessment := false
var _lab_groups := PackedInt32Array()
var _lab_candidate: Dictionary = {}
var _mouth_inventory: RefCounted
var _rim: RefCounted
var _rim_result: Dictionary={}
var _rim_cursor:=0
var _rim_best_dist:=INF
var _rim_best: Variant=null
var _rim_downstream_overlap:=false
var _surface_mode:=false
var _surface_expansions:=0
var _implicit_mode:=false
var _implicit_cursor:=0
var _implicit_shell:=PackedVector3Array()
var _implicit_top:=PackedVector3Array()
var _implicit_metrics: Dictionary={}
var _implicit_final:=false

func busy() -> bool:
    return _phase not in ["IDLE","READY"]

func owns_cursor(id: int) -> bool:
    return is_instance_valid(_cursor) and _cursor.get_instance_id() == id

func _epoch_current() -> bool:
    return is_instance_valid(_host) and not _host.closing and _host.geometry_query.revision == _revision and _host.geo7_observation_generation() == _generation and _generation > 0

func _live() -> bool:
    return _epoch_current() and _host.spill_assessment.declaration_serial == _declaration_serial and _host.spill_assessment.pinned_catalogue and _host.spill_assessment.complete_snapshot and _host.spill_assessment.declarations.is_empty()

func begin(host: Node, spec: Dictionary) -> bool:
    if busy() or not is_instance_valid(host) or not host.running or host.closing:
        return false
    # Only the R5 observational path is used by this integration. Never silently
    # fall back to the historical cast-only or unguarded controller.
    for flag in ["HYD_SCOUT_HYBRID_RUNTIME","HYD_SCOUT_DOM8C_COLLIDER_TRACE","HYD_SCOUT_DOM8C_ORDERED_TRACE","HYD_SCOUT_DOM8C_CERTIFIED_TRACE","HYD_SCOUT_DOM8C_RAW_MOTION","HYD_SCOUT_DOM8C_SKIN_PROXY","HYD_SCOUT_DOM8C_RECOVERY_SUPPORT"]:
        if OS.get_environment(flag) != "1":
            return false
    if not host._geo7_enabled or host._session_retiring or not host._retained_domains.is_empty() or not host._dom_dependency_lease.idle() or host._scout_owner != 0 or host._session_scan_owner != 0 or host._session_job_pending or host._scout_publication_live or host._scout_publication_pending or host._geo7_dom_draining or not host._geo7_dom_request.is_empty() or host._recovery_phase != 0 or is_instance_valid(host._hybrid_job) or host.spill_assessment._phase != "IDLE" or not host.geometry_query.ordered_idle():
        return false
    for key in ["seed","lo","hi","allowed_lo","allowed_hi","source_lo","source_hi"]:
        if typeof(spec.get(key)) != TYPE_VECTOR3I:
            return false
    if spec.has("exit_cell") and typeof(spec.exit_cell) != TYPE_VECTOR3I:
        return false
    if spec.has("procedural_source_only") or spec.has("procedural_mouth"):
        if OS.get_environment("HYD_PROCEDURAL_PREVIEW") != "1" or (spec.has("procedural_source_only") and typeof(spec.procedural_source_only) != TYPE_BOOL) or (spec.has("procedural_mouth") and typeof(spec.procedural_mouth) != TYPE_BOOL):
            return false
        if spec.get("procedural_mouth",false) and spec.has("exit_cell"):
            return false
    if spec.has("lab_visual_cells") and (OS.get_environment("HYD_SCOUT_VISUAL_LAB") != "1" or typeof(spec.lab_visual_cells) != TYPE_BOOL or not spec.get("procedural_source_only",false)):
        return false
    if spec.has("lab_implicit") and (typeof(spec.lab_implicit)!=TYPE_BOOL or not spec.get("lab_visual_cells",false) or not spec.has("lab_rim_rest") or OS.get_environment("HYD_SCOUT_VISUAL_LAB")!="1"):
        return false
    if spec.has("lab_merge_models") and (not spec.get("lab_implicit",false) or typeof(spec.lab_merge_models)!=TYPE_ARRAY or spec.lab_merge_models.size()!=2 or typeof(spec.get("lab_merge_upper"))!=TYPE_INT):
        return false
    if spec.has("lab_merge_upstream") and (not spec.has("lab_merge_models") or not is_instance_valid(spec.lab_merge_upstream) or typeof(spec.get("lab_merge_upstream_ceiling"))!=TYPE_INT):
        return false
    if spec.has("lab_geometric_seed") and (typeof(spec.lab_geometric_seed)!=TYPE_BOOL or not spec.lab_geometric_seed or not spec.get("lab_implicit",false) or OS.get_environment("HYD_LAB_GEOMETRIC_SCOUT")!="1"):
        return false
    if spec.has("lab_rim_rest") and (not spec.get("lab_visual_cells",false) or typeof(spec.lab_rim_rest)!=TYPE_VECTOR3 or not Vector3(spec.lab_rim_rest).is_finite()):
        return false
    if typeof(spec.get("ceiling")) != TYPE_INT or typeof(spec.get("material")) != TYPE_INT:
        return false
    var generation: int = host.geo7_observation_generation()
    var material: int = spec.material
    var fluid: Dictionary = host.session.get_fluid_properties(material)
    if generation <= 0 or material <= 0 or fluid.is_empty() or host.session.get_scout_session_state().get("accounts",-1) != 0:
        return false
    # Reuse the R5 diagnostic motion parameters. Viscosity supplies the
    # provisional drag; this is not a calibrated hydraulic discharge law.
    var drag := float(fluid.get("viscosity",-1.0))
    if not is_finite(drag) or drag < 0.0:
        return false
    if not host.session.get_spill_catalogue(host.geometry_query.revision,generation).get("valid",false) or not host.spill_assessment.set_pinned_catalogue():
        return false
    _host = host
    _request = spec.duplicate(true)
    _material = material
    _seed = spec.seed
    _ceiling = spec.ceiling
    _revision = host.geometry_query.revision
    _generation = generation
    _declaration_serial = host.spill_assessment.declaration_serial
    _source_id = 0
    _index = 0
    _first_mouth.clear()
    _first_mouth_index = -1
    _lab_groups=PackedInt32Array()
    _lab_candidate={}
    _rim=null
    _rim_result={}
    _surface_mode=false
    _surface_expansions=0
    _implicit_mode=spec.get("lab_implicit",false)
    _implicit_cursor=0
    _implicit_shell=PackedVector3Array()
    _implicit_top=PackedVector3Array()
    _implicit_metrics={}
    _implicit_final=false
    _rim_cursor=0
    _rim_best_dist=INF
    _rim_best=null
    _rim_downstream_overlap=false
    _terminal = ""
    _owns_assessment = false
    _source = OBSERVER.new()
    _cursor = null
    _deadline = Time.get_ticks_msec()+300000
    _receipt = {"status":"PENDING","authorized":false,"certified":false,"schema":1,
        "material":material,"motion_parameters":{"gravity":9.81,"drag":drag,"launch_speed":0.0},"revision":_revision,"generation":_generation,
        "declaration_serial":_declaration_serial,"source":{"seed":_seed,"ceiling_ticks":_ceiling},
        "joint_live_proof":false,"minimum_spill_proven":false,"earlier_storage_excluded":false,
        "transfer_authorized":false,"observation_only":true}
    if spec.has("lab_rim_rest"):
        _rim=RIM.new()
        if not _rim.begin(host.geometry_query,spec.lab_rim_rest,_revision,_generation,4,int(spec.get("lab_merge_upper",-2147483648)),spec.get("lab_merge_models",[]),spec.get("lab_merge_upstream"),int(spec.get("lab_merge_upstream_ceiling",2147483647))):
            _source=null
            return false
        _enter("LAB_RIM_SURVEY",120000)
    else:
        _enter("DISCOVERY_BEGIN",60000)
    return true

func _enter(phase: String, milliseconds: int) -> void:
    _phase = phase
    _stage_deadline = _deadline if _request.has("lab_rim_rest") and phase in ["DISCOVERY","LEVEL","LAB_RIM_JOIN"] else mini(_deadline,Time.get_ticks_msec()+milliseconds)

func _stop(status: String) -> void:
    if _request.get("procedural_source_only",false) or _request.get("procedural_mouth",false):
        _receipt["stop_phase"] = _phase
    _mouth_inventory=null
    _terminal = status if status in ["PROVISIONAL","INCONCLUSIVE","STALE","UNKNOWN","CANCELLED","TIMEOUT","RESOURCE_LIMIT","INVALID"] else "INCONCLUSIVE"
    if is_instance_valid(_cursor):
        _cursor.cancel()
    if _owns_assessment:
        _host.spill_assessment.cancel(status if status in ["STALE","UNKNOWN"] else "CANCELLED")
    if is_instance_valid(_source):
        _source.cancel()
    _phase = "DRAIN"

func cancel() -> void:
    if busy() and _phase != "DRAIN":
        _stop("CANCELLED")
    elif _phase == "READY":
        _receipt = {"status":"CANCELLED","authorized":false,"certified":false}

func _observation_current() -> bool:
    return _live() and is_instance_valid(_source) and _source.spill_observation_valid(_revision,_generation,_source_id)

# The final receipt is explicitly a historical observation, not a retained
# proof handle. Do not reuse even a provisional preview after epoch change.
func receipt_current() -> bool:
    if _phase != "READY" or _receipt.get("status") not in ["PROVISIONAL","INCONCLUSIVE"] or not _live():
        return false
    var topology: int = int(_receipt.get("source",{}).get("local_basin",{}).get("topology_version",0))
    if topology > 0:
        var gate: Dictionary = _host.session.inspect_unpublished_spill_segment(Vector3.ZERO,Vector3.ZERO,_revision,_generation)
        if int(gate.get("topology_version",0)) != topology:
            return false
    return true

func result() -> Dictionary:
    if _phase == "READY" and _receipt.get("status") in ["PROVISIONAL","INCONCLUSIVE"] and not receipt_current():
        return {"status":"STALE","authorized":false,"certified":false,"transfer_authorized":false}
    if _phase == "READY" or _phase == "IDLE":
        return _receipt.duplicate(true)
    var pending := {"status":"PENDING","phase":_phase,"authorized":false,"certified":false}
    if _phase=="LAB_RIM_SURVEY" and is_instance_valid(_rim):
        pending["survey_progress"]=_rim.progress()
    if _implicit_mode:
        if not _rim_result.is_empty() and _request.get("lab_geometric_seed",false):
            pending["observed_rim"]=_rim_result.duplicate(true)
            pending["observed_dom_seed"]=(Vector3(_seed)+Vector3.ONE*0.5)/16.0
        pending["implicit_progress"]=_implicit_metrics
        pending["implicit_parts_exported"]=_implicit_cursor
    return pending

func _accept_growth(r: Dictionary) -> bool:
    return r.get("status") == "SPILL_LEVEL_READY" and r.get("revision",-1) == _revision and r.get("generation",0) == _generation and not r.get("authorized",true) and not r.get("containment_certified",true) and int(r.get("capacity_ml",0)) > 0

func _piece_clear(raw: Dictionary) -> bool:
    var proof: Dictionary = raw.get("route_certificate",{})
    var stats: Dictionary = raw.get("collider_swept",{})
    var n: int = int(raw.get("steps",0))
    var points: PackedVector3Array = raw.get("trace",PackedVector3Array())
    return n > 0 and points.size() == n+1 and proof.get("status") == "VALIDATED" and not proof.get("authorized",true) and not proof.get("certified",true) and int(proof.get("steps",-1)) == n and int(proof.get("pieces",0)) > 0 and int(proof.get("roots",0)) > 0 and proof.get("physical_blocked_by_kind",Vector3i.ONE) == Vector3i.ZERO and proof.get("physical_free_by_kind",Vector3i.ZERO) == proof.get("pieces_by_kind",Vector3i.ONE) and int(stats.get("raw_preclear",-1)) == n and int(stats.get("raw_postclear",-1)) == n and int(stats.get("ordered_steps",-1)) == n

# Classify only what the existing producers actually observed. Possible
# earlier storage is never excluded by a positive final rest witness.
func _join(raw: Dictionary) -> String:
    var ev: Dictionary = raw.get("continuous_evidence",{})
    var proof: Dictionary = raw.get("route_certificate",{}).duplicate(true)
    proof.erase("replay_sdf16")
    var points: PackedVector3Array = raw.get("trace",PackedVector3Array())
    var prefix: PackedVector3Array = raw.get("linear_proposal",PackedVector3Array())
    var segment: Dictionary = raw.get("segment",{})
    _receipt["route"] = {"status":raw.get("status","UNKNOWN"),"trace":points,"strict_prefix":prefix,
        "steps":int(raw.get("steps",0)),"contact_nominations":raw.get("spill_contacts",[]),
        "nominations_overflow":raw.get("spill_contacts_overflow",false),"rest_segment":segment,
        "certificate":proof,"contact_evidence":ev,"physical_clear":_piece_clear(raw)}
    var destination := {"status":"INCONCLUSIVE","kind":"NONE","capacity_ml":0}
    _receipt["destination"] = destination
    _receipt["decision"] = "UNRESOLVED"
    if raw.get("authorized",true) or raw.get("certified",true):
        return "INCONCLUSIVE"
    if raw.get("status") in ["STALE","UNKNOWN","CANCELLED","TIMEOUT","RESOURCE_LIMIT"]:
        return str(raw.status)
    if ev.get("status") in ["STALE","UNKNOWN","CANCELLED","TIMEOUT","INVALID","RESOURCE_LIMIT"] or ev.get("natural_storage",{}).get("status") == "STALE":
        return str(ev.get("status")) if ev.get("natural_storage",{}).get("status") != "STALE" else "STALE"
    if ev.get("authorized",true) or ev.get("certified",true) or ev.get("declaration_provenance") != "PINNED_MOD_SNAPSHOT" or ev.get("revision",-1) != _revision or ev.get("generation",0) != _generation or ev.get("declarations",-1) != _declaration_serial or ev.get("topology_version",-1) != _receipt.source.local_basin.get("topology_version",0):
        return "INCONCLUSIVE"
    if ev.get("status") == "SINK_CANDIDATE" and int(ev.get("sink",0)) > 0 and prefix.size() >= 2:
        destination.merge({"status":"OBSERVED_CANDIDATE","kind":"DECLARED_SINK","sink":ev.sink},true)
        _receipt["decision"] = "EARLIER_SINK_CANDIDATE"
        return "PROVISIONAL"
    if raw.get("status") == "POSSIBLE_STORAGE":
        destination.merge({"status":"POSSIBLE_STORAGE","kind":"EARLIER_STORAGE","position":segment.get("to")},true)
        _receipt["decision"] = "STOPPED_AT_POSSIBLE_STORAGE"
        return "INCONCLUSIVE"
    var natural: Dictionary = ev.get("natural_storage",{})
    if raw.get("status") != "SPILL_REST_CANDIDATE" or not segment.get("rest",false) or not _piece_clear(raw) or points.is_empty() or points[points.size()-1] != segment.get("to"):
        return "INCONCLUSIVE"
    if natural.get("status") == "NATURAL_STORAGE_WITNESS" and natural.get("shell",false) and not natural.get("authorized",true) and not natural.get("certified",true) and int(natural.get("capacity_ml",0)) > 0 and int(ev.get("rest_basin_capacity_ml",-1)) == int(natural.capacity_ml):
        var rest_seed := Vector3i((Vector3(segment.to)*16.0).floor())+Vector3i(0,2,0)
        var rest_root := Vector3i((Vector3(rest_seed)/16.0).floor())
        destination.merge({"status":"LOCAL_STORAGE_WITNESS","kind":"NATURAL_REST","position":segment.to,
            "seed":rest_seed,"ceiling_ticks":(rest_root.y+1)*16,"capacity_ml":natural.capacity_ml,
            "native_agreement":true,"first_destination_proven":false},true)
        var profile: Dictionary = ev.get("rest_profile",{})
        if _profile_matches(profile,destination):
            destination["profile"] = profile
        _receipt["decision"] = "REST_ALTERNATIVE_EARLIER_STORAGE_UNRESOLVED"
        return "PROVISIONAL"
    return "INCONCLUSIVE"

func _profile_matches(profile: Dictionary, owner: Dictionary) -> bool:
    return profile.get("status") == "OBSERVED_PROFILE" and not profile.get("authorized",true) and not profile.get("certified",true) and profile.get("revision",-1) == _revision and profile.get("generation",0) == _generation and profile.get("capacity_ml",0) == owner.get("capacity_ml",-1) and profile.get("ceiling_ticks") == owner.get("ceiling_ticks")

func _link_geometry() -> void:
    var route: Dictionary = _receipt.route
    var src: Dictionary = _receipt.source
    var dst: Dictionary = _receipt.destination
    _receipt["link_geometry"] = {"status":"INCONCLUSIVE","authorized":false,"certified":false}
    if not _profile_matches(src.get("profile",{}),src) or not _profile_matches(dst.get("profile",{}),dst):
        return
    var prefix: PackedVector3Array = route.strict_prefix
    var trace: PackedVector3Array = route.trace
    if prefix.size() < 8 or trace.size() > 20001 or not _host.terrain.global_transform.basis.is_equal_approx(Basis.IDENTITY):
        return
    var n := mini(15,prefix.size()-2)
    var delta := prefix[n+1]-prefix[n]
    var axis := delta.abs().max_axis_index()
    if delta.length_squared() <= 0.0:
        return
    var anchor := Vector3i((prefix[n]*16.0).floor())
    var root := Vector3i((Vector3(anchor)/16.0).floor())
    var capture: Dictionary = _host.geometry_query.capture_field(root-Vector3i.ONE,Vector3i(4,4,4))
    if not capture.get("available",false) or capture.get("generation",0) != _generation or capture.get("revision",-1) != _revision or not _source._native.has_method("preview_section"):
        return
    var section: Dictionary = _source._native.preview_section(capture.bytes,capture.origin,capture.size,anchor,axis,_revision,_generation)
    if section.get("status") != "LOCAL_AXIAL_SECTION" or not _observation_current():
        return
    var length := 0.0
    for i in range(1,trace.size()):
        length += trace[i-1].distance_to(trace[i])
    if not is_finite(length) or length <= 0.0:
        return
    _receipt["link_geometry"] = {"status":"OBSERVED_APERTURE","authorized":false,"certified":false,
        "section":section,"section_tiles":section.tiles,"mouth_tiles":1,"steps":route.steps,
        "length_m":length,"gravity":_receipt.motion_parameters.gravity,"global_bottleneck_proven":false}

# Heuristic proposal only for the procedural UI: preferentially use a
# lateral FREE exterior face at the trial ceiling, not a proved lowest rim.
# Keep the original fixed-mouth and enumerated-mouth modes unchanged.
func _choose_mouth(index: int, tile: Dictionary, selection: String) -> void:
    _index = index
    _receipt["mouth"] = {"index":index,"tile":tile,"minimum_proven":false,"selection":selection}
    _enter("CHAIN",30000)

# Shared geometry frame budget worker. Callers do not step independent
# producers or wait on GPU/builds from this state machine.
func work(ops: int, us: int) -> int:
    if not busy() or ops < 1 or us < 300:
        return 0
    if _phase == "DRAIN":
        if _owns_assessment and _host.spill_assessment.idle():
            _host.spill_assessment.take()
            _owns_assessment = false
        if _owns_assessment or _host.spill_assessment._phase != "IDLE" or not _host.geometry_query.ordered_idle() or is_instance_valid(_host._hybrid_job):
            return 0
        if is_instance_valid(_source):
            var cleanup: Dictionary = _source.drain(mini(ops,256),mini(us,1000))
            if cleanup.get("status") != "IDLE":
                return mini(ops,256)
        _source = null
        _rim = null
        _cursor = null
        _receipt["status"] = _terminal if _terminal not in ["PROVISIONAL","INCONCLUSIVE"] or _live() else "STALE"
        if _receipt.status in ["STALE","UNKNOWN","CANCELLED"]:
            _receipt = {"status":_receipt.status,"authorized":false,"certified":false,"transfer_authorized":false}
        _receipt["proof_retired"] = true
        _phase = "READY"
        return 1
    if not _live():
        _stop("STALE")
        return 1
    if Time.get_ticks_msec() > _stage_deadline:
        if _request.has("lab_rim_rest") and _phase in ["DISCOVERY","LEVEL"]:
            _receipt.source["rim_join_reason"]="DOM_NO_PROGRESS_TIMEOUT"
        _stop("TIMEOUT")
        return 1
    if _source_id > 0 and not _observation_current():
        _stop("STALE")
        return 1
    match _phase:
        "LAB_RIM_SURVEY":
            var survey: Dictionary=_rim.work(mini(ops,256),mini(us,1500))
            if survey.get("status")=="PENDING":
                return clampi(int(survey.get("operations",1)),1,ops)
            _receipt.source["rim_survey"]=survey
            if survey.get("status")!="RIM_CANDIDATE" or survey.get("authorized",true) or survey.get("certified",true) or survey.get("revision")!=_revision or survey.get("generation")!=_generation or not _rim.current():
                _stop("STALE" if survey.get("status")=="STALE" else "RESOURCE_LIMIT" if survey.get("status")=="RESOURCE_LIMIT" else "INCONCLUSIVE")
                return 1
            _rim_result=survey
            _ceiling=int(survey.ceiling_ticks)
            if survey.get("relocated",false):
                # The surface search can continue down a connected sublevel
                # when physical inertia died early. Its new seed is NOT a
                # second physical rest or a certified motion trajectory.
                var nomination := REQUEST.from_rest(_host,Vector3(survey.source_surface)+Vector3.UP*0.05,32,2,_material)
                if nomination.get("status")!="NOMINATED" or nomination.get("revision")!=_revision or nomination.get("generation")!=_generation:
                    _receipt.source["rim_join_reason"]="LOWER_SURFACE_SEED_UNAVAILABLE"
                    _stop("INCONCLUSIVE")
                    return 1
                _seed=nomination.request.seed
                _request.seed=_seed
                _receipt.source["seed"]=_seed
                _receipt.source["seed_provenance"]="OBSERVED_SUBLEVEL_DESCENT_FROM_GEOMETRIC_SEED" if _request.get("lab_geometric_seed",false) else "OBSERVED_SUBLEVEL_DESCENT_FROM_ACTUAL_REST"
                _receipt.source["geometric_seed" if _request.get("lab_geometric_seed",false) else "actual_scout_rest"]=_request.lab_rim_rest
                print("HYD_LAB SURFACE_DESCENT_NOMINATION rest=",_request.lab_rim_rest," bottom=",survey.source_surface," points=",survey.descent_path.size()," physical_route=false")
            else:
                _receipt.source["seed_provenance"]="GEOMETRIC_SEED" if _request.get("lab_geometric_seed",false) else "ACTUAL_SCOUT_REST"
            if _ceiling<=_seed.y:
                _receipt.source["rim_join_reason"]="RIM_BELOW_FREE_SEED"
                _stop("INCONCLUSIVE")
                return 1
            var root:=Vector3i((Vector3(_seed)/16.0).floor())
            var upper:=maxi(root.y,floori(float(_ceiling-1)/16.0))
            var low: Vector2i=survey.surface_min
            var high: Vector2i=survey.surface_max
            # Surface exploration itself is not constrained to this envelope.
            # Size the existing 3D snapshot from the real visited sublevel;
            # if it would exceed the native capture contract, say so explicitly.
            var allowed_lo:=Vector3i(mini(root.x,floori(float(low.x)/2.0)-2),root.y-2,mini(root.z,floori(float(low.y)/2.0)-2))
            var allowed_hi:=Vector3i(maxi(root.x,floori(float(high.x)/2.0)+2),upper+1,maxi(root.z,floori(float(high.y)/2.0)+2))
            var capture_size:=allowed_hi-allowed_lo+Vector3i(2,2,2)
            _receipt.source["required_envelope"]={"lo":allowed_lo,"hi":allowed_hi,"samples":capture_size,"sample_limit":OBSERVER.MAX_LAB_SNAPSHOT_SAMPLES}
            if not _implicit_mode and not OBSERVER.capture_extent_allowed(allowed_lo,allowed_hi,true):
                _receipt.source["rim_join_reason"]="DOM_SNAPSHOT_SAMPLE_BUDGET_AFTER_RIM_FOUND"
                _stop("RESOURCE_LIMIT")
                return 1
            _request.lo=root
            _request.hi=Vector3i(root.x,upper,root.z)
            _request.allowed_lo=allowed_lo
            _request.allowed_hi=allowed_hi
            _request.source_lo=allowed_lo
            _request.source_hi=allowed_hi
            _receipt.source["ceiling_ticks"]=_ceiling
            print("HYD_LAB RIM_NOMINATED reason=",survey.get("reason")," crest=",survey.crest," approach=",survey.approach," downstream=",survey.downstream," ceiling_ticks=",_ceiling," explored_radius=",survey.radius," tiles=",survey.tiles," snapshot_size=",capture_size)
            _enter("DISCOVERY_BEGIN",60000)
            return 1
        "DISCOVERY_BEGIN":
            var r: Dictionary
            if _implicit_mode:
                r=_source.begin_implicit(_host.geometry_query,_seed,_request.allowed_lo,_request.allowed_hi,_ceiling,_generation)
                _receipt.source["discovery_capture_policy"]="IMPLICIT_SDF_AFFINE"
                if r.get("status")!="PENDING":
                    _receipt.source["rim_join_reason"]=r.get("status","UNKNOWN")
            elif _request.has("lab_rim_rest") and OS.get_environment("HYD_LAB_VOLUME_DOM")!="1":
                _surface_mode=true
                r=_source.begin_surface(_host.geometry_query,_seed,_request.allowed_lo,_request.allowed_hi,_ceiling)
                _receipt.source["discovery_capture_policy"]="SURFACE_12_5CM"
                if r.get("status")!="PENDING":
                    _receipt.source["rim_join_reason"]=r.get("status","UNKNOWN")
            elif _request.has("lab_rim_rest"):
                # The rim survey already nominated a bounded envelope. When
                # all its bytes are live, settle connected low levels across
                # the WHOLE envelope before climbing, without rescanning
                # concentric captures. Missing data is never treated as solid.
                r=_source.begin(_host.geometry_query,_seed,_request.allowed_lo,_request.allowed_hi,_ceiling,false,true,_request.allowed_lo,_request.allowed_hi,true,true,true)
                _receipt.source["discovery_capture_policy"]="COMPACT_FULL_RIM_SNAPSHOT"
                if r.get("status")=="UNKNOWN" and _live():
                    r=_source.begin(_host.geometry_query,_seed,_request.lo,_request.hi,_ceiling,false,true,_request.allowed_lo,_request.allowed_hi,true,true)
                    _receipt.source["discovery_capture_policy"]="DEMAND_FRONTIER"
            else:
                r=_source.begin(_host.geometry_query,_seed,_request.lo,_request.hi,_ceiling,false,true,_request.allowed_lo,_request.allowed_hi,true,false)
            if r.get("status") == "PENDING":
                _enter("DISCOVERY",60000)
            else:
                _stop(str(r.get("status","UNKNOWN")))
            return 1
        "DISCOVERY":
            if ops < 2:
                return 0
            var discovery_ops := mini(ops,256) # Same scheduler budget in the lab and normal preview.
            if _implicit_mode:
                if _implicit_cursor<int(_implicit_metrics.get("admitted",0)):
                    if not _export_implicit_page(mini(ops,256)):
                        _receipt.source["rim_join_reason"]="IMPLICIT_GEOMETRY_EXPORT_FAILED"
                        _stop("INCONCLUSIVE")
                    return mini(ops,256)
                var progress: Dictionary=_source.advance_implicit(discovery_ops,mini(us,2000))
                _implicit_metrics=progress
                _receipt.source["discovery_work"]=progress
                if progress.get("status") not in ["PENDING","READY"]:
                    _receipt.source["rim_join_reason"]="IMPLICIT_"+str(progress.get("status","UNKNOWN"))
                    print("HYD_LAB IMPLICIT_STOP status=",progress.get("status")," target=",progress.get("capture_boundary",Vector3i.ZERO)," roots=",progress.get("roots",0)," admitted=",progress.get("admitted",0))
                    _stop(str(progress.get("status","INCONCLUSIVE")))
                    return 1
                if int(progress.get("operations",0))>0 or progress.get("capture_extended",false):
                    _deadline=Time.get_ticks_msec()+300000
                    _stage_deadline=_deadline
                if progress.get("status")=="READY":
                    _implicit_final=true
                    _enter("LAB_IMPLICIT_EXPORT",300000)
                # Export the settled prefix separately from search work;
                # avoid repeatedly converting the entire component.
                return maxi(1,mini(ops,int(progress.get("operations",1))))
            if _surface_mode:
                var surface: Dictionary=_source.advance_surface(mini(ops,1024),mini(us,2000))
                _receipt.source["discovery_work"]=surface
                if int(surface.get("operations",0))>0:
                    _deadline=Time.get_ticks_msec()+300000
                    _stage_deadline=_deadline
                if surface.get("status")=="READY":
                    var profile: Dictionary=_source.surface_cells(true)
                    if profile.get("status")!="OBSERVED_PROFILE" or profile.get("authorized",true) or profile.get("certified",true) or profile.get("ceiling_ticks")!=_ceiling:
                        _receipt.source["rim_join_reason"]="SURFACE_PROFILE_UNAVAILABLE"
                        _stop("INCONCLUSIVE")
                        return 1
                    var count:=int(profile.cells.size()/6.0)
                    _receipt.source["capacity_ml"]=profile.capacity_ml
                    _receipt.source["capacity_kind"]="OBSERVED_SURFACE_COLUMNS_AT_TRIAL_CEILING"
                    _receipt.source["containment_certified"]=false
                    _receipt.source["growth"]={"status":"SURFACE_PROFILE_READY","authorized":false,"containment_certified":false,"boundary_at_level":false,"leaves":count,"capacity_ml":profile.capacity_ml}
                    _receipt.source["profile_diagnostic"]={"capture":"CURRENT","status":"OBSERVED_PROFILE","expected_leaves":count,"cells":count,"capacity_ml":profile.capacity_ml,"matches":true}
                    _receipt.source["profile"]=profile
                    _receipt["decision"]="SOURCE_PROFILE_ONLY_NO_DESTINATION"
                    _enter("LAB_RIM_JOIN",30000)
                elif surface.get("status")=="SEARCH_LIMIT":
                    # The capture edge is not a mouth. Extend only the touched
                    # side while its exact terrain bytes are available.
                    var axis:=int(surface.get("edge_axis",-1))
                    var direction:=int(surface.get("edge_direction",0))
                    var lo: Vector3i=_request.allowed_lo
                    var hi: Vector3i=_request.allowed_hi
                    if axis not in [0,2] or direction not in [-1,1]:
                        _stop("INVALID")
                        return 1
                    if direction<0:
                        lo[axis]-=8
                    else:
                        hi[axis]+=8
                    if not OBSERVER.capture_extent_allowed(lo,hi,true):
                        _receipt.source["rim_join_reason"]="SURFACE_SNAPSHOT_SAMPLE_LIMIT"
                        _stop("RESOURCE_LIMIT")
                        return 1
                    _request.allowed_lo=lo
                    _request.allowed_hi=hi
                    _surface_expansions+=1
                    _receipt.source["surface_expansions"]=_surface_expansions
                    _receipt.source["required_envelope"]={"lo":lo,"hi":hi,"samples":hi-lo+Vector3i(2,2,2),"sample_limit":OBSERVER.MAX_LAB_SNAPSHOT_SAMPLES}
                    var next: Dictionary=_source.begin_surface(_host.geometry_query,_seed,lo,hi,_ceiling)
                    if next.get("status")!="PENDING":
                        _receipt.source["rim_join_reason"]="SURFACE_EXPANSION_"+str(next.get("status","UNKNOWN"))
                        _stop(str(next.get("status","UNKNOWN")))
                elif surface.get("status")!="PENDING":
                    _receipt.source["discovery_failure"]=surface
                    _receipt.source["rim_join_reason"]=surface.get("status","UNKNOWN")
                    _stop(str(surface.get("status","UNKNOWN")))
                return maxi(1,int(surface.get("operations",0)))
            var r: Dictionary = _source.advance(discovery_ops,mini(us,2000))
            if _request.has("lab_rim_rest"):
                # The fixed lab has finite geometry/record bounds. Do not
                # abort a progressing bounded search because of wall time.
                # A capture-only PENDING without native work never renews it.
                if int(r.get("operations",0))>0 or r.get("capture_requested",false):
                    _deadline=Time.get_ticks_msec()+300000
                    _stage_deadline=_deadline
                if r.has("queue_pops"):
                    _receipt.source["discovery_work"]={"admitted":r.get("admitted_count",0),"records":r.get("seen_count",0),"face_patches":r.get("face_tiles",0),"queue_pops":r.get("queue_pops",0),"classifications":r.get("classifications",0),"activation_rewinds":r.get("activation_rewinds",-1),"adaptive_leaf_frontier":r.get("adaptive_leaf_frontier",false),"compact_lab":r.get("compact_lab",false)}
                elif r.has("capture_us"):
                    _receipt.source["capture_wait_us"]=r.capture_us
            if _accept_growth(r):
                _receipt.source["growth"] = r
                _receipt.source["capacity_ml"] = int(r.capacity_ml)
                _receipt.source["capacity_kind"] = "OBSERVED_COMPONENT_AT_CEILING"
                _receipt.source["containment_certified"] = false
                _enter("LEVEL",60000)
            elif r.get("status") != "PENDING":
                if _request.get("procedural_mouth",false) or _request.get("procedural_source_only",false):
                    _receipt.source["discovery_failure"] = r.duplicate(true)
                _stop(str(r.get("status","UNKNOWN")))
            return discovery_ops
        "LEVEL":
            var r: Dictionary = _source.advance_spill_level(mini(ops,256))
            # A valid native PENDING here always consumes a bounded scan
            # batch (or moves from boundary to mouth scan).
            if _request.has("lab_rim_rest") and r.get("status")=="PENDING":
                _deadline=Time.get_ticks_msec()+300000
                _stage_deadline=_deadline
            if r.get("status") == "READY":
                _source_id = _source.spill_observation_id()
                if _source_id <= 0 or r.get("ceiling") != _ceiling or not _observation_current():
                    _stop("STALE")
                else:
                    _receipt.source["observation_id"] = _source_id
                    _receipt.source["level"] = r
                    _enter("PROFILE" if OS.get_environment("HYD_HYDRAULIC_LINK_PREVIEW") == "1" else "SOURCE_BASIN_BEGIN",60000)
            elif r.get("status") != "PENDING":
                _receipt.source["level_failure"]=r.duplicate(true)
                _stop(str(r.get("status","UNKNOWN")))
            return mini(ops,256)
        "LAB_IMPLICIT_EXPORT":
            if not _implicit_final or not _source.implicit_current(_request.has("lab_merge_models")):
                _stop("STALE")
                return 1
            if _implicit_cursor<int(_implicit_metrics.get("admitted",0)):
                if not _export_implicit_page(mini(ops,256)):
                    _receipt.source["rim_join_reason"]="IMPLICIT_GEOMETRY_EXPORT_FAILED"
                    _stop("INCONCLUSIVE")
                return mini(ops,256)
            var profile: Dictionary=_source.implicit_profile()
            _receipt.source["profile_diagnostic"]={"status":profile.get("status","MISSING"),"reason":profile.get("profile_reason","PROFILE_OR_GEOMETRY_MISMATCH"),"parts":profile.get("parts",-1),"exported_parts":_implicit_cursor,"shell_triangles":int(_implicit_shell.size()/3.0),"top_triangles":int(_implicit_top.size()/3.0),"capacity_ml":profile.get("capacity_ml",-1)}
            if profile.get("status")!="OBSERVED_PROFILE" or profile.get("authorized",true) or profile.get("certified",true) or profile.get("revision")!=_revision or profile.get("generation")!=_generation or profile.get("ceiling_ticks")!=_ceiling or profile.get("parts")!=_implicit_cursor or int(profile.get("capacity_ml",0))<=0 or _implicit_shell.is_empty() or _implicit_top.is_empty():
                _receipt.source["rim_join_reason"]=str(profile.get("profile_reason","IMPLICIT_PROFILE_OR_SURFACE_UNAVAILABLE"))
                _stop("INCONCLUSIVE")
                return 1
            _receipt.source["profile"]=profile
            _receipt.source["capacity_ml"]=profile.capacity_ml
            _receipt.source["capacity_kind"]="IMPLICIT_CONNECTED_SUBLEVEL_AT_TRIAL_CEILING"
            _receipt.source["containment_certified"]=false
            _receipt.source["growth"]={"status":"IMPLICIT_PROFILE_READY","authorized":false,"containment_certified":false,"boundary_at_level":false,"leaves":_implicit_cursor,"capacity_ml":profile.capacity_ml}
            _receipt.source["profile_diagnostic"]={"status":"OBSERVED_PROFILE","parts":_implicit_cursor,"shell_triangles":int(_implicit_shell.size()/3.0),"top_triangles":int(_implicit_top.size()/3.0),"capacity_ml":profile.capacity_ml,"matches":true}
            _receipt.source["implicit_geometry"]={"shell":_implicit_shell,"top":_implicit_top,"parts":_implicit_cursor,"ceiling_ticks":_ceiling}
            # Detach a read-only shape, not the active search or proof handle.
            # Both volumes and sections use the same settled affine pieces.
            var water: RefCounted=_source._native.implicit_editable_model(_revision,_generation) if OS.get_environment("HYD_LAB_STORAGE_REVISION")=="1" else _source._native.implicit_water_model(_revision,_generation)
            if not is_instance_valid(water) or not _source.implicit_current():
                _receipt.source["rim_join_reason"]="IMPLICIT_WATER_MODEL_UNAVAILABLE"
                _stop("INCONCLUSIVE")
                return 1
            _receipt.source["water_model"]=water
            # Exact point supplied to native begin_implicit, including any
            # relocation by the survey. Keep route rest separate from this seed.
            if _request.get("lab_geometric_seed",false):
                _receipt.source["implicit_dom_seed"]=(Vector3(_seed)+Vector3.ONE*0.5)/16.0
            _receipt.source["rim_join_reason"]="TRIAL_CEILING_ONLY_MOUTH_NOT_QUALIFIED"
            # The surveyed route is known in the pinned snapshot. Join the
            # approach to the actual connected 3D section, reject downstream
            # already in that section. Still only a local observed rim.
            var crest: Vector3=_rim_result.crest
            var approach: Vector3=_rim_result.approach
            var downstream: Vector3=_rim_result.downstream
            var path: PackedVector3Array=_rim_result.path
            var upstream_contact: bool=_rim_result.get("upstream_contact",false)
            var upstream: RefCounted=_request.get("lab_merge_upstream")
            var drop_ok: bool=crest.y-downstream.y>=0.20
            if upstream_contact:
                drop_ok=is_instance_valid(upstream) and downstream.y<float(_ceiling)/16.0-0.00001 and upstream.water_covers(_revision,_generation,downstream) and _ceiling==int(_request.get("lab_merge_upstream_ceiling"))
            var approach_covered: bool=approach.is_finite() and water.water_covers(_revision,_generation,approach)
            var downstream_covered: bool=downstream.is_finite() and water.water_covers(_revision,_generation,downstream)
            _receipt.source["mouth_diagnostic"]={"crest":crest,"approach":approach,"downstream":downstream,"drop_ok":drop_ok,"approach_covered":approach_covered,"downstream_covered":downstream_covered,"ceiling_ticks":_ceiling}
            if crest.is_finite() and approach.is_finite() and downstream.is_finite() and drop_ok and crest.y>=float(_ceiling)/16.0 and crest.y-float(_ceiling)/16.0<=0.06251 and _rim.current() and _source.implicit_current() and approach_covered and not downstream_covered:
                var crest_index:=path.find(crest)
                if crest_index>0 and crest_index<path.size()-1:
                    _receipt.source["lab_rim_witness"]={"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"minimum_proven":false,"position":crest,"approach":approach,"downstream":downstream,"launch_direction":path[crest_index+1]-crest,"launch_path":path.slice(crest_index),"activation_ticks":_ceiling,"revision":_revision,"generation":_generation,"upstream_contact":upstream_contact}
                    _receipt.source["rim_join_reason"]="IMPLICIT_KNOWN_UPSTREAM_CONTACT" if upstream_contact else "IMPLICIT_APPROACH_AND_SEPARATE_DOWNSTREAM"
            if OS.get_environment("HYD_LAB_NETWORK")=="1":
                _mouth_inventory=MOUTH_INVENTORY.new()
                _mouth_inventory.begin(_rim,water,_implicit_top,_receipt.source.get("lab_rim_witness",{}),_revision,_generation,_ceiling,OS.get_environment("HYD_LAB_PHYSICAL_RATING")=="1")
                _enter("LAB_IMPLICIT_MOUTHS",300000)
                return 1
            _receipt["decision"]="IMPLICIT_PROFILE_ONLY_TRIAL_CEILING"
            _stop("INCONCLUSIVE")
            return 1
        "LAB_IMPLICIT_MOUTHS":
            if not _live() or not _source.implicit_current():
                _stop("STALE")
                return 1
            if not _mouth_inventory.work(mini(ops,128),mini(us,1500)):
                return mini(ops,128)
            if not _rim.current():
                _stop("STALE")
                return 1
            var inventory: Dictionary=_mouth_inventory.result()
            _receipt.source["lab_mouth_inventory"]=inventory
            _mouth_inventory=null
            _receipt["decision"]="IMPLICIT_PROFILE_ONLY_TRIAL_CEILING"
            _stop("INCONCLUSIVE")
            return 1
        "PROFILE":
            var capture_status: String = _source.spill_capture_status()
            var diagnostic := {"capture":capture_status,"status":"NOT_ATTEMPTED","expected_leaves":_receipt.source.get("growth",{}).get("leaves",-1)}
            if _source._native.has_method("spill_preview_profile") and capture_status == "CURRENT":
                var profile: Dictionary = _source._native.spill_preview_profile(_revision,_generation)
                var count := int(profile.get("cells",PackedInt32Array()).size()/float(profile.get("cell_stride",4)))
                diagnostic["status"] = profile.get("status","MISSING")
                diagnostic["cells"] = count
                diagnostic["capacity_ml"] = profile.get("capacity_ml",-1)
                var matches: bool = _profile_matches(profile,_receipt.source)
                if _request.get("lab_visual_cells",false):
                    matches = matches and count == int(diagnostic.expected_leaves)
                diagnostic["matches"] = matches
                if matches:
                    _receipt.source["profile"] = profile
            if _request.get("lab_visual_cells",false):
                _receipt.source["profile_diagnostic"] = diagnostic
            if _request.get("procedural_source_only",false):
                _receipt["decision"] = "SOURCE_PROFILE_ONLY_NO_DESTINATION"
                _receipt.source["local_basin"] = {"status":"NOT_ASSESSED","authorized":false,"certified":false}
                if _request.has("lab_rim_rest") and diagnostic.get("matches",false):
                    _enter("LAB_RIM_JOIN",30000)
                elif _request.get("lab_visual_cells",false) and diagnostic.get("matches",false):
                    _enter("LAB_MOUTHS",30000)
                else:
                    _stop("INCONCLUSIVE")
            else:
                _enter("SOURCE_BASIN_BEGIN",60000)
            return 1
        "LAB_RIM_JOIN":
            # The surveyed path is not a 3D route certificate. Require the
            # actual source component to approach its interior crest and
            # not already include the nominated downstream column.
            var growth: Dictionary=_receipt.source.growth
            if growth.get("boundary_at_level",true) or not is_instance_valid(_rim):
                _receipt.source["rim_join_reason"]="DOM_SEARCH_BOUNDARY_NOT_OUTLET"
                _stop("INCONCLUSIVE")
                return 1
            var cells: PackedInt32Array=_receipt.source.profile.cells
            var approach: Vector3=_rim_result.approach
            var crest: Vector3=_rim_result.crest
            var downstream: Vector3=_rim_result.downstream
            var stride:=int(_receipt.source.profile.get("cell_stride",4))
            var used:=0
            var started:=Time.get_ticks_usec()
            while _rim_cursor<cells.size() and used<mini(ops,256) and Time.get_ticks_usec()-started<mini(us,1500):
                var lo:=Vector3i(cells[_rim_cursor],cells[_rim_cursor+1],cells[_rim_cursor+2])
                var edge:=cells[_rim_cursor+3]
                var height:=cells[_rim_cursor+4] if stride>=5 else edge
                var depth:=cells[_rim_cursor+5] if stride==6 else edge
                _rim_cursor+=stride
                used+=1
                var min_x:=float(lo.x)/16.0
                var max_x:=float(lo.x+edge)/16.0
                var min_z:=float(lo.z)/16.0
                var max_z:=float(lo.z+depth)/16.0
                if downstream.x>=min_x and downstream.x<max_x and downstream.z>=min_z and downstream.z<max_z:
                    _rim_downstream_overlap=true
                if lo.y+height!=_ceiling:
                    continue
                var dx:=maxf(0.0,maxf(min_x-crest.x,crest.x-max_x))
                var dz:=maxf(0.0,maxf(min_z-crest.z,crest.z-max_z))
                var ax:=maxf(0.0,maxf(min_x-approach.x,approach.x-max_x))
                var az:=maxf(0.0,maxf(min_z-approach.z,approach.z-max_z))
                var dist:=dx*dx+dz*dz
                if dist<=1.0 and ax*ax+az*az<=0.75*0.75 and dist<_rim_best_dist:
                    _rim_best_dist=dist
                    _rim_best=Vector3i(clampi(floori(crest.x*16.0),lo.x,lo.x+edge-1),lo.y+height-1,clampi(floori(crest.z*16.0),lo.z,lo.z+depth-1))
            if _rim_cursor==cells.size():
                var chain: Dictionary={}
                if _rim_best!=null and not _rim_downstream_overlap and _rim.current():
                    if _surface_mode:
                        if _source.surface_current(true) and _source._native.surface_contains(_rim_best,_revision,_generation):
                            chain={"status":"CONNECTED","authorized":false,"certified":false,"ceiling":_ceiling,"kind":"SURFACE_COLUMNS_12_5CM"}
                    elif _source.spill_capture_status()=="CURRENT":
                        chain=_source.spill_chain(_rim_best)
                if chain.get("status")=="CONNECTED" and not chain.get("authorized",true) and chain.get("ceiling")==_ceiling and (_source.surface_current() if _surface_mode else _observation_current()):
                    _receipt.source["lab_rim_witness"]={"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"minimum_proven":false,"revision":_revision,"generation":_generation,"activation_ticks":_ceiling,"position":crest,"downstream":downstream,"approach":approach,"inside_cell":_rim_best,"chain":chain,"grid_m":_rim_result.grid_m}
                    _receipt.source["rim_join_reason"]="SOURCE_APPROACH_AND_SEPARATE_DOWNSTREAM"
                    print("HYD_LAB RIM_JOIN PASS crest=",crest," water_ceiling=",float(_ceiling)/16.0," approach_distance_m=",sqrt(_rim_best_dist)," downstream=",downstream)
                else:
                    _receipt.source["rim_join_reason"]="DOM_NO_APPROACH_OR_DOWNSTREAM_ALREADY_CONNECTED"
                    print("HYD_LAB RIM_JOIN INCONCLUSIVE approach=",_rim_best," downstream_overlap=",_rim_downstream_overlap," chain=",chain.get("status"))
                _stop("INCONCLUSIVE")
            return maxi(1,used)
        "LAB_MOUTHS":
            # Bounded pages of the already complete MouthScan and boundary.
            # Validate the exact retained capture at admission and consumption.
            if not _source._native.has_method("spill_preview_mouths") or (_index==0 and _source.spill_capture_status()!="CURRENT"):
                _stop("INCONCLUSIVE")
                return 1
            var budget:=mini(ops,256)
            var page: Dictionary=_source._native.spill_preview_mouths(_revision,_generation,_index,budget)
            var used:=int(page.get("operations",-1))
            if page.get("status") not in ["PENDING","OBSERVED_MOUTHS"] or page.get("authorized",true) or page.get("certified",true) or page.get("revision")!=_revision or page.get("generation")!=_generation or page.get("count",-1)!=_receipt.source.level.get("mouths",-2) or used<0 or used>budget or page.get("cursor")!=_index+used or (used==0 and page.get("status")=="PENDING"):
                _stop("INCONCLUSIVE")
                return 1
            _index+=used
            _lab_groups.append_array(page.groups)
            var tile: Dictionary=page.get("selected",{})
            if not tile.is_empty() and (_lab_candidate.is_empty() or tile.activation_ticks<_lab_candidate.activation_ticks):
                _lab_candidate=tile
            if page.status=="OBSERVED_MOUTHS":
                if _lab_groups.size()==int(page.count)*8 and _source.spill_capture_status()=="CURRENT":
                    page["groups"]=_lab_groups
                    page["selected"]=_lab_candidate
                    if not _lab_candidate.is_empty():
                        var chain: Dictionary=_source.spill_chain(_lab_candidate.inside_cell)
                        if chain.get("status")=="CONNECTED" and not chain.get("authorized",true) and chain.get("ceiling")==_ceiling:
                            page["selected_chain"]=chain
                        else:
                            page["selected"]={}
                    if _observation_current():
                        _receipt.source["lab_mouths"]=page
                _stop("INCONCLUSIVE")
            return maxi(1,used)
        "SOURCE_BASIN_BEGIN":
            if _request.get("procedural_mouth",false):
                var before: Dictionary = _host.session.get_scout_session_state()
                var prepared: bool = _host.session.has_method("prepare_empty_hydraulic_preview_epoch") and _host.session.prepare_empty_hydraulic_preview_epoch(_revision,_generation)
                var after: Dictionary = _host.session.get_scout_session_state()
                _receipt.source["preview_epoch"] = {"prepared":prepared,"before":before,"after":after,"revision":_revision,"generation":_generation}
                print("HYD_PROC EPOCH ",_receipt.source.preview_epoch)
                if not prepared:
                    _receipt.source["local_basin"] = {"status":"NOT_ADMITTED","reason":"EMPTY_PREVIEW_EPOCH_REJECTED","authorized":false,"certified":false}
                    _stop("INCONCLUSIVE")
                    return 1
            _owns_assessment = _host.spill_assessment.begin_source_basin(_host,_source,_seed,_request.source_lo,_request.source_hi,_ceiling,_material)
            if _owns_assessment:
                _enter("SOURCE_BASIN",60000)
            else:
                if _request.get("procedural_mouth",false):
                    _receipt.source["local_basin"] = {"status":"NOT_ADMITTED","reason":_host.spill_assessment.last_begin_failure,"authorized":false,"certified":false}
                _stop("INCONCLUSIVE")
            return 1
        "SOURCE_BASIN":
            if not _host.spill_assessment.idle():
                return 0
            var r: Dictionary = _host.spill_assessment.take()
            _owns_assessment = false
            _receipt.source["local_basin"] = r
            if r.get("status") not in ["INCONCLUSIVE","LOCAL_SOURCE_MEMBER"]:
                _stop(str(r.get("status","UNKNOWN")))
            elif r.get("authorized",true) or r.get("certified",true) or r.get("declaration_provenance") != "PINNED_MOD_SNAPSHOT" or r.get("revision",-1) != _revision or r.get("generation",0) != _generation or r.get("declarations",-1) != _declaration_serial:
                _stop("INCONCLUSIVE")
            else:
                _enter("MOUTH",30000)
            return 1
        "MOUTH":
            var started := Time.get_ticks_usec()
            var used := 0
            var procedural: bool = _request.get("procedural_mouth",false)
            while used < ops and _index < MAX_TILES and Time.get_ticks_usec()-started < mini(us,1000):
                var tile: Dictionary = _source.spill_candidate(_index)
                used += 1
                if tile.get("status") not in ["SKIP","CANDIDATE"]:
                    if procedural and tile.get("status") == "EXHAUSTED" and _first_mouth_index >= 0:
                        _choose_mouth(_first_mouth_index,_first_mouth,"PROCEDURAL_FIRST_EXTERIOR_FALLBACK")
                    else:
                        _stop(str(tile.get("status","UNKNOWN")))
                    break
                if tile.get("status") == "CANDIDATE":
                    if procedural:
                        if _first_mouth_index < 0:
                            _first_mouth_index = _index
                            _first_mouth = tile
                        if int(tile.get("axis",1)) != 1 and Vector3i(tile.inside_cell).y+1 == _ceiling:
                            _choose_mouth(_index,tile,"PROCEDURAL_LATERAL_AT_TRIAL_LEVEL")
                            break
                    elif not _request.has("exit_cell") or tile.get("outside_cell") == _request.exit_cell:
                        _choose_mouth(_index,tile,"REQUESTED_CELL" if _request.has("exit_cell") else "FIRST_ENUMERATED_CANDIDATE")
                        break
                _index += 1
            if _index >= MAX_TILES:
                _stop("INCONCLUSIVE")
            return used
        "CHAIN":
            var chain: Dictionary = _source.spill_chain(_receipt.mouth.tile.inside_cell)
            _receipt.source["mouth_chain"] = chain
            if chain.get("status") != "CONNECTED" or chain.get("authorized",true):
                _stop("INCONCLUSIVE")
                return 1
            _cursor = CURSOR.new()
            if not _cursor.begin(_host,_source,_index+1,9.81,_receipt.motion_parameters.drag,0.0) or not _cursor.enable_evidence(_material):
                _stop("INCONCLUSIVE")
                return 1
            _cursor.cursor = _index
            _cursor.allow_partial_nominations = true
            _enter("ROUTE",180000)
            return 1
        "ROUTE":
            # After motion's terminal receipt, let its owned native ledger
            # drain before the basin worker reserves the next budget slot.
            if _cursor.active and is_instance_valid(_host._hybrid_job) and _host._hybrid_job.result.get("status") != "PENDING" and not _host.geometry_query.ordered_idle():
                return 0
            if _cursor.active and not _host.spill_assessment.idle():
                return 0
            var r: Dictionary = _cursor.advance()
            if r.get("status") == "PENDING":
                return 1
            if r.get("status") != "PROPOSAL" or r.get("tile_index",-1) != _index or not _observation_current():
                _stop(str(r.get("status","UNKNOWN")) if r.get("status") != "PROPOSAL" else "STALE")
                return 1
            var raw: Dictionary = r.get("observation",{})
            var joined := _join(raw)
            if joined == "PROVISIONAL" and _receipt.destination.get("kind") == "NATURAL_REST" and OS.get_environment("HYD_HYDRAULIC_LINK_PREVIEW") == "1":
                _enter("SECTION",30000)
            else:
                _stop(joined)
            return 1
        "SECTION":
            _link_geometry()
            _stop("PROVISIONAL")
            return 1
    return 0


func lab_discovery_cells() -> Dictionary:
    if not _request.get("lab_visual_cells",false) or not _live() or not is_instance_valid(_source) or _phase not in ["DISCOVERY","LEVEL","PROFILE","LAB_RIM_JOIN"]:
        return {}
    if _implicit_mode:
        return {}
    if _surface_mode:
        return _source.surface_cells()
    return _source.preview_discovery_cells()


# Bounded, append-only pages. Native pieces are stable throughout capture
# expansion. Presentation retains only true SDF cut and trial-plane triangles.
func _export_implicit_page(budget: int) -> bool:
    var page: Dictionary=_source.implicit_page(_implicit_cursor,budget)
    if page.get("status")!="OBSERVED_GEOMETRY" or page.get("authorized",true) or page.get("certified",true) or page.get("revision")!=_revision or page.get("generation")!=_generation or page.get("ceiling_ticks")!=_ceiling:
        return false
    var next:=int(page.get("cursor",-1))
    if next<=_implicit_cursor or next-_implicit_cursor>budget or next>int(page.get("total",-1)):
        return false
    var shell: PackedVector3Array=page.get("shell",PackedVector3Array())
    var top: PackedVector3Array=page.get("top",PackedVector3Array())
    if shell.size()%3!=0 or top.size()%3!=0:
        return false
    _implicit_shell.append_array(shell)
    _implicit_top.append_array(top)
    _implicit_cursor=next
    return true

# Render cursor is independent from solver work. Only new triangles are
# copied during live search; no artificial delay or per-frame full rebuild.
func lab_implicit_geometry(cursor: int) -> Dictionary:
    if not _implicit_mode or not _live() or cursor<0 or cursor>_implicit_shell.size() or cursor%3!=0 or _phase not in ["DISCOVERY","LAB_IMPLICIT_EXPORT","DRAIN"]:
        return {}
    var end:=mini(_implicit_shell.size(),cursor+12288)
    return {"status":"OBSERVED_GEOMETRY","authorized":false,"certified":false,"revision":_revision,"generation":_generation,"cursor":end,"total":_implicit_shell.size(),"parts":_implicit_cursor,"shell":_implicit_shell.slice(cursor,end),"level_m":_implicit_metrics.get("level_m",0.0),"ceiling_ticks":_ceiling}
