extends SceneTree
# Isolated visual lab: actual Scout, implicit DOM and serial overflow.
# No production publication. Synthetic terrain/automation require explicit opt-in.
const CAMERA_CONTROL:=preload("res://scripts/hydraulics/hydraulic_scout_camera.gd")
const BACKEND := preload("res://scripts/scout_native_backend.gd")
const JOB := preload("res://scripts/hydraulics/hybrid_scout_job.gd")
const RIM := preload("res://scripts/hydraulics/hydraulic_lab_rim.gd")
const REQUEST := preload("res://scripts/hydraulics/hydraulic_procedural_request.gd")
const IMPLICIT_VIEW := preload("res://scripts/hydraulics/hydraulic_implicit_view.gd")
const GEOMETRIC_SCOUT := preload("res://scripts/hydraulics/hydraulic_geometric_scout.gd")
const OVERFLOW := preload("res://scripts/hydraulics/hydraulic_overflow_launch.gd")
const FIXTURE := preload("res://scripts/hydraulics/hydraulic_network_fixture.gd")
const MERGE_FIXTURE := preload("res://scripts/hydraulics/hydraulic_network_merge_fixture.gd")
const MULTILINK_FIXTURE := preload("res://scripts/hydraulics/hydraulic_network_multilink_fixture.gd")
const SURCHARGE := preload("res://scripts/hydraulics/hydraulic_surcharge.gd")
const SHORELINE := preload("res://scripts/hydraulics/hydraulic_expanded_shoreline.gd")
const DYNAMIC_FIXTURE := preload("res://scripts/hydraulics/hydraulic_dynamic_fixture.gd")
const DYNAMIC_GEOMETRY := preload("res://scripts/hydraulics/hydraulic_dynamic_geometry.gd")
const DYNAMIC_CONTROL := preload("res://scripts/hydraulics/hydraulic_dynamic_control.gd")
const BACKWATER_FIXTURE := preload("res://scripts/hydraulics/hydraulic_backwater_fixture.gd")
const BACKWATER_GEOMETRY := preload("res://scripts/hydraulics/hydraulic_backwater_geometry.gd")
const BACKWATER_CONTROL := preload("res://scripts/hydraulics/hydraulic_backwater_control.gd")
const HEAD_SWEEP := preload("res://scripts/hydraulics/hydraulic_head_sweep.gd")
const RATING := preload("res://scripts/hydraulics/hydraulic_mouth_rating.gd")
const VARIABLE := preload("res://scripts/hydraulics/hydraulic_variable_discharge.gd")
const AUTO_SESSION := preload("res://scripts/hydraulics/hydraulic_auto_session.gd")
const AUTO_REPLAY := preload("res://scripts/hydraulics/hydraulic_auto_replay.gd")
const STORAGE_CONTROL := preload("res://scripts/hydraulics/hydraulic_storage_control.gd")
const LOCAL_MOUTH := preload("res://scripts/hydraulics/hydraulic_local_mouth.gd")
const ADAPTIVE_MOUTH := preload("res://scripts/hydraulics/hydraulic_adaptive_mouth.gd")
const MERGE := preload("res://scripts/hydraulics/hydraulic_merge_nomination.gd")
var runtime: Node
var original_camera: Camera3D
var inspection: Camera3D
var material := 0
var _mode := "EXPLORAR"
var _rise_ticks := 32 # seed nomination allowance only; not volume ceiling
var _radius := 2 # seed nomination envelope only
var _surface_marker: MeshInstance3D
var _surface_trail: MeshInstance3D
var _surface_path := PackedVector3Array()
var _hud: Label
var _crosshair: Control
var _player_locked := false
var _replay_corridor:=false
var _saved: Dictionary={}
var _stable_generation := 0
var _stable_since := 0
var _deadline := 0
var _launch_transform := Transform3D.IDENTITY
var _launch_revision := -1
var _launch_generation := 0
var _last_frame := 0
var _last_draw := 0
var _last_steps := -1
var _last_phase := ""
var _last_cells := PackedInt32Array()
var _last_stride := 4
var _last_total := -1
var _cell_snapshots := 0
var _cell_changes := 0
var _rest := Vector3.ZERO
var _marker: MeshInstance3D
var _trail: MeshInstance3D
var _cubes: MultiMeshInstance3D
var _wire: ArrayMesh
var _trail_material: StandardMaterial3D
var _cube_material: StandardMaterial3D
var _marker_material: StandardMaterial3D
var _xray := true
var _camera_moved := false
var _motion_observed := false
var _dynamics_observed := false
var _rest_observed := false
var _dom_final := false
var _dom_progress := false
var _scenario := 0
var _last_trace := PackedVector3Array()
var _message := ""
var _previous_camera := Transform3D.IDENTITY
var _fill_visual: Node3D
var _mouth_marks: MultiMeshInstance3D
var _selected_mark: MeshInstance3D
var _selected_material: StandardMaterial3D
var _mouth_material: StandardMaterial3D
var _fill_button: Button
var _less_button: Button
var _more_button: Button
var _dose_l := 100
var _fill_limit := 0
var _fill_command := 0
var _fill_due := 0
var _pause_tick := -1
var _pause_since := 0
var _selected: Dictionary = {}
var _mouth_count := 0
var _stage1_pass := false
var _stage2_pass := false
var _surface_relocated := false
var _surface_scenario_pass := false
var _surface_pause_pass := false
var _fill_exercised := false
var _show_cubes := true
var _implicit_view: Node3D
var _implicit_cursor:=0
var _implicit_mode:=false
var _network:=false
var _fixture:=false
var _fixture_auto:=false
var _fixture_merge:=false
var _fixture_multilink:=false
var _rating_mode:=false
var _variable_mode:=false
var _auto_mode:=false
var _auto: RefCounted
var _auto_key:=Vector2i(-1,-1)
var _geometric_job: RefCounted
var _geometric_candidate:=false
var _geometric_force_gravity:=false
var _auto_due:=0
# A second *serial* observational slice during a DOM, never during
# physical/ordered Scout work. The observed source remains frozen.
var _auto_background_due:=0
var _auto_background_calls:=0
var _auto_background_us:=0
var _auto_background_peak_us:=0
var _auto_background_attempts:=0
var _auto_background_seen: Dictionary={}
var _auto_dom_phase:=""
var _auto_dom_phase_ms:=0
var _auto_dom_phase_tick:=0
var _auto_last_log:=0
var _auto_saved:=false
var _variable: RefCounted
var _variable_streams: Array[MeshInstance3D]=[]
var _variable_seen:=0
var _variable_due:=0
var _variable_speed:=1
var _variable_flow:=false
var _variable_head:=false
var _variable_edit:=false
var _variable_equilibrium:=false
var _variable_equil_ticks:=0
var _variable_last_level:=NAN
var _variable_last_q:=0.0
var _variable_last_revision:=-1
var _variable_before: Dictionary={}
var _variable_edit_event: Dictionary={}
var _variable_draw_level:=NAN
var _variable_draw_revision:=-1
var _variable_log_tick:=0
var _variable_base_fill:=false
var _variable_base_cap:=false
var _variable_last_fault:=""
var _scout_started:=0
var _last_scout_dwell: Dictionary={}
var _storage_mode:=false
var _storage_control: RefCounted
var _storage_section: Dictionary={}
var _storage_fault: String=""
var _storage_visual_pending:=false
var _storage_render_revision:=-1
var _storage_render_generation:=-1
var _storage_render_level:=NAN
var _storage_source:=false
var _storage_qin:=1000.0
var _storage_next:=0
var _storage_changed:=false
var _storage_initial:=0
var _storage_patch_started:=0
var _storage_edited_bounds: Array[AABB]=[]
var _local_mode:=false
var _local_jobs: Dictionary={}
var _local_locked_log: Dictionary={}
var _local_initial_auto:=false
var _local_level:=0.0
var _local_events: Array=[]
var _local_reference:=PackedVector3Array()
var _local_water: MeshInstance3D
var _local_label: Label3D
var _local_water_kind:="PLANO FIXO"
var _local_bounds:=AABB()
var _local_running:=true
var _local_export_ml:=0
var _local_remainder:=0.0
var _local_before: Dictionary={}
var _local_control_before: Dictionary={}
var _local_receipt:=false
var _local_rate_step:=false
var _local_last_tick:=0
var _local_hud_due:=0
var _local_changed_reference:=false
var _adaptive_mode:=false
var _adaptive_job: RefCounted
var _adaptive_mouths: Array[Dictionary]=[]
var _adaptive_index:=0
var _adaptive_head:=0.25
var _adaptive_mesh: MeshInstance3D
var _adaptive_wet: MeshInstance3D
var _adaptive_last: Dictionary={}
var _adaptive_previous: Dictionary={}
var _adaptive_low: Dictionary={}
var _adaptive_extended:=false
var _adaptive_baseline:=false
var _adaptive_after_edit:=false
var _adaptive_last_draw:=0
var _adaptive_rechecks:=0
var _surcharge_mode:=false
var _physical_network_mode:=false
var _head_sweep_mode:=false
var _shoreline_mode:=false
var _dynamic_mode:=false
var _dynamic_control: RefCounted
var _dynamic_search:=false
var _dynamic_before: Dictionary={}
var _dynamic_frontier: Dictionary={}
var _dynamic_frontier_mark: MeshInstance3D
var _dynamic_sections: Array[Dictionary]=[]
var _dynamic_source_identity:=0
var _dynamic_source_group:=0
var _dynamic_phase:=0
var _dynamic_hold:=0
var _dynamic_append_input:=0
var _dynamic_merge_input:=0
var _dynamic_refill:=0
var _dynamic_last_log:=0
var _dynamic_received:=false
var _backwater_mode:=false
var _backwater_models: Array[RefCounted]=[]
var _backwater_views: Array[Node3D]=[]
var _backwater: RefCounted
var _backwater_source_on:=true
var _backwater_free:=false
var _backwater_submerged:=false
var _backwater_peak:=0.0
var _backwater_hold:=0
var _backwater_last_log:=0
var _shoreline_area:=0.0
var _shoreline_base_area:=0.0
var _head_sweep_rise: Array[Dictionary]=[]
var _head_sweep_fall: Array[Dictionary]=[]
var _head_sweep_sections: Array[Dictionary]=[]
var _head_sweep_hold_until:=0
var _head_sweep_gauge: MeshInstance3D
var _physical_edges:=PackedInt32Array()
var _physical_seen_transit:=false
var _physical_seen_receivers:=false
var _surcharge: RefCounted
var _surcharge_base: Dictionary={}
var _surcharge_stage:=0
var _surcharge_peak:=0.0
var _surcharge_log_tick:=0
const RATING_GRAVITY:=9.81
const RATING_DENSITY:=1000.0 # matches this lab's registered material
const RATING_CD:=1.0 # ideal critical section; not calibrated
var _fixture_definition: GDScript=FIXTURE
var _fixture_merge_stage:=0
var _fixture_merge_full: Dictionary={}
var _fixture_ids: Array[int]=[]
var _fixture_started:=0
var _fixture_generation:=0
var _fixture_stable:=0
var _fixture_next:=0
var _fixture_camera:=false
var _fixture_result:=false
var _fixture_split:=false
var _fixture_join:=false
var _fixture_reused:=false
var _network_from:=0
var _network_index:=0
var _network_inventory: Array=[]
var _network_used: Array=[]
var _network_markers: Array=[]
var _network_rest: Array[Vector3]=[]
var _network_current: Array=[]
var _network_partial:=false
var _implicit_pass:=false
var _implicit_final_shell:=PackedVector3Array()
var _implicit_final_top:=PackedVector3Array()
var _implicit_final_ceiling:=0
var _implicit_final_capacity:=0
var _implicit_flow: RefCounted
var _implicit_views: Array[Node3D]=[]
var _implicit_models: Array[RefCounted]=[]
var _implicit_marks: Array[MeshInstance3D]=[]
var _implicit_mouths: Array[Dictionary]=[]
var _implicit_merge_search:=false
var _implicit_merge_upper:=0
var _implicit_merge_pending_fill:=false
var _implicit_merge_before: Dictionary={}
var _implicit_merge_pair:=Vector2i(-1,-1)
var _implicit_edge_mouths: Array[Dictionary]=[]
var _implicit_routes: Array[PackedVector3Array]=[]
var _implicit_link_nodes: Array[MeshInstance3D]=[]
var _implicit_current_model: RefCounted
var _implicit_control_seed: Variant=null
var _implicit_mouth: Dictionary={}
var _implicit_current_mouth: Dictionary={}
var _implicit_receiver:=false
var _implicit_pause_seen:=false
var _implicit_source_ready:=false
var _implicit_route_steps:=0
var _implicit_route_length:=0.0
var _implicit_route:=PackedVector3Array()
var _implicit_packets: MultiMeshInstance3D
var _implicit_flow_pass:=false
var _implicit_cascade_pass:=false
var _implicit_all_live:=true
var _implicit_water_seen:=false
var _implicit_speed:=10
var _overflow_plans: Array[Dictionary]=[]
var _overflow_attempt:=0
var _overflow_plan: Dictionary={}
var _overflow_note: String=""
var _overflow_before: Dictionary={}
var _retained_reuse_checked:=false
var _ci_replay_started:=0
var _ci_replay_ms:=0
var _ci_replay_ticks:=0
var _ci_replay_checkpoints: Dictionary={}

func _initialize() -> void:
    call_deferred("_focal" if OS.get_environment("HYD_LAB_FOCAL")=="1" else "_start")

func _start() -> void:
    _implicit_mode=OS.get_environment("HYD_LAB_BASIN_PRODUCER")=="implicit"
    _network=_implicit_mode and OS.get_environment("HYD_LAB_NETWORK")=="1"
    _variable_mode=_network and OS.get_environment("HYD_LAB_VARIABLE_DISCHARGE")=="1"
    _auto_mode=_variable_mode and OS.get_environment("HYD_LAB_AUTO_NETWORK")=="1"
    _storage_mode=_network and (_variable_mode or OS.get_environment("HYD_LAB_STORAGE_REVISION")=="1")
    _local_mode=_network and (_storage_mode or OS.get_environment("HYD_LAB_LOCAL_MOUTH")=="1")
    _adaptive_mode=_network and (_local_mode or OS.get_environment("HYD_LAB_ADAPTIVE_MOUTH")=="1")
    _rating_mode=_network and not _adaptive_mode and OS.get_environment("HYD_LAB_PHYSICAL_RATING")=="1"
    _fixture=_network and OS.get_environment("HYD_LAB_NETWORK_FIXTURE")=="1"
    _fixture_merge=_fixture and OS.get_environment("HYD_LAB_NETWORK_MERGE_FIXTURE")=="1"
    _fixture_multilink=_fixture_merge and OS.get_environment("HYD_LAB_NETWORK_MULTILINK_FIXTURE")=="1"
    _fixture_definition=MULTILINK_FIXTURE if _fixture_multilink else MERGE_FIXTURE if _fixture_merge else FIXTURE
    _fixture_auto=_fixture and OS.get_environment("HYD_LAB_NETWORK_AUTORUN")=="1"
    _surcharge_mode=_rating_mode and _fixture_auto and _fixture_merge and not _fixture_multilink and OS.get_environment("HYD_LAB_PHYSICAL_SURCHARGE")=="1"
    _physical_network_mode=_surcharge_mode and OS.get_environment("HYD_LAB_PHYSICAL_NETWORK")=="1"
    _head_sweep_mode=_physical_network_mode and OS.get_environment("HYD_LAB_PHYSICAL_HEAD_SWEEP")=="1"
    _shoreline_mode=_head_sweep_mode and OS.get_environment("HYD_LAB_EXPANDED_SHORELINE")=="1"
    _backwater_mode=_shoreline_mode and OS.get_environment("HYD_LAB_BACKWATER")=="1"
    _dynamic_mode=_backwater_mode and OS.get_environment("HYD_LAB_DYNAMIC_NETWORK")=="1"
    if _backwater_mode:
        _fixture_definition=DYNAMIC_FIXTURE if _dynamic_mode else BACKWATER_FIXTURE
    var base:=ProjectSettings.globalize_path("user://hyd_scout_lab_"+str(Time.get_ticks_usec()))
    var mod:=base.path_join("mods/preview")
    if DirAccess.make_dir_recursive_absolute(mod.path_join("content"))!=OK:
        quit(1)
        return
    var manifest:=FileAccess.open(mod.path_join("manifest.json"),FileAccess.WRITE)
    var fluid:=FileAccess.open(mod.path_join("content/water.json"),FileAccess.WRITE)
    if manifest==null or fluid==null:
        quit(1)
        return
    manifest.store_string(JSON.stringify({"mod_id":"preview","version":"1.0.0","schema_version":1,"script_policy":"data_only","dependencies":[],"content_roots":["content"]}))
    manifest.close()
    fluid.store_string(JSON.stringify({"id":"preview:water","type":"liquid","data":{"density":1000.0,"viscosity":0.2}}))
    fluid.close()
    OS.set_environment("V3_MOD_ROOT",base.path_join("mods"))
    OS.set_environment("V3_WORLD_ROOT",base.path_join("worlds"))
    OS.set_environment("V3_WORLD_ID","scout_lab")
    var seed_text:=OS.get_environment("HYD_PROCEDURAL_WORLD_SEED")
    OS.set_environment("V3_WORLD_SEED",seed_text if seed_text.is_valid_int() else "20261119")
    OS.set_environment("HYD_SCOUT_V7_FIXTURE","0")
    OS.set_environment("HYD_SCOUT_HYBRID_BASIN","0")
    for flag in ["HYD_SCOUT_VISUAL_LAB","HYD_PROCEDURAL_PREVIEW","HYD_HYDRAULIC_PREVIEW","HYD_HYDRAULIC_LINK_PREVIEW","HYD_SCOUT_DOM8C_COLLIDER_TRACE","HYD_SCOUT_DOM8C_ORDERED_TRACE","HYD_SCOUT_DOM8C_CERTIFIED_TRACE","HYD_SCOUT_DOM8C_RAW_MOTION","HYD_SCOUT_DOM8C_SKIN_PROXY","HYD_SCOUT_DOM8C_RECOVERY_SUPPORT","HYD_SCOUT_HYBRID_RUNTIME","HYD_GEO7","HYD_SCOUT_SESSION","HYD_GEO7_E9"]:
        OS.set_environment(flag,"1")
    var scene: PackedScene=load("res://scenes/v3_main.tscn")
    runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running:
        quit(1)
        return
    material=runtime.session.get_fluid_id("preview:water")
    original_camera=runtime.player.get_node("Camera3D")
    if material<=0 or not runtime.terrain.get("graph_ready"):
        runtime.request_close()
        return
    if _local_mode:
        runtime.terrain_edited.connect(_local_on_edit)
    _build_hud()
    root.window_input.connect(_on_input)
    root.close_requested.connect(_session_summary)
    process_frame.connect(_on_frame)
    Input.mouse_mode=Input.MOUSE_MODE_CAPTURED
    if _fixture:
        _dose_l=20000 if _fixture_merge else 5000
        _implicit_speed=10
        _fixture_started=Time.get_ticks_msec()
        print("HYD_LAB WORLD_SYNTHETIC PASS fixture=","DYNAMIC_NETWORK" if _dynamic_mode else "BACKWATER" if _backwater_mode else "MULTILINK_DIAMOND" if _fixture_multilink else "MERGE_DIAMOND" if _fixture_merge else "DIAMOND"," world=",base," auto=",_fixture_auto)
    else:
        print("HYD_LAB WORLD_NORMAL PASS seed=",OS.get_environment("V3_WORLD_SEED")," fixture=",OS.get_environment("HYD_SCOUT_V7_FIXTURE")," world=",base)
    print("HYD_LAB BASIN_PRODUCER ","IMPLICIT_SDF_AFFINE" if _implicit_mode else "LEGACY_EXPLICIT")
    if _network:
        print("HYD_LAB NETWORK_MODE PROVISIONAL")
    print("HYD_LAB READY")
    if _auto_mode and not _fixture and OS.get_environment("HYD_LAB_VARIABLE_REPLAY_LAST")=="1":
        _ci_replay_ms=clampi(OS.get_environment("HYD_LAB_CI_REPLAY_MS").to_int(),0,1800000)
        _ci_replay_ticks=maxi(0,OS.get_environment("HYD_LAB_CI_REPLAY_TICKS").to_int())
        _ci_replay_started=Time.get_ticks_msec()
    if AUTO_REPLAY.enabled(_auto_mode,_fixture,_scenario,OS.get_environment("V3_WORLD_SEED"),OS.get_environment("HYD_LAB_VARIABLE_REPLAY_LAST")):
        # Auto-start once, with ordinary controls for source and free camera.
        _start_inspection()
    else:
        _show("Explore, mire na direcao desejada e lance com F9.")

func _build_hud() -> void:
    var layer:=CanvasLayer.new()
    layer.layer=20
    root.add_child(layer)
    var panel:=PanelContainer.new()
    panel.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT)
    panel.offset_left=12
    panel.offset_right=700
    panel.offset_top=-240
    panel.grow_vertical=Control.GROW_DIRECTION_BEGIN
    panel.offset_bottom=-12
    panel.mouse_filter=Control.MOUSE_FILTER_IGNORE
    var style:=StyleBoxFlat.new()
    style.bg_color=Color(0.035,0.065,0.1,0.90)
    style.set_corner_radius_all(8)
    style.set_content_margin_all(10)
    panel.add_theme_stylebox_override("panel",style)
    layer.add_child(panel)
    var column:=VBoxContainer.new()
    panel.add_child(column)
    _hud=Label.new()
    _hud.mouse_filter=Control.MOUSE_FILTER_IGNORE
    _hud.add_theme_font_size_override("font_size",15)
    column.add_child(_hud)
    var row:=HBoxContainer.new()
    column.add_child(row)
    _fill_button=Button.new()
    _fill_button.text="Encher (P)"
    _fill_button.pressed.connect(_toggle_fill)
    row.add_child(_fill_button)
    _less_button=Button.new()
    _less_button.text="-100 L"
    _less_button.pressed.connect(func(): _adjust_dose(-100))
    row.add_child(_less_button)
    _more_button=Button.new()
    _more_button.text="+100 L"
    _more_button.pressed.connect(func(): _adjust_dose(100))
    row.add_child(_more_button)
    for b in [_fill_button,_less_button,_more_button]:
        b.focus_mode=Control.FOCUS_NONE
        b.disabled=true
    if _implicit_mode:
        _dose_l=1000
        _less_button.text="-100 L/s"
        _more_button.text="+100 L/s"
    _crosshair=Control.new()
    _crosshair.set_anchors_and_offsets_preset(Control.PRESET_CENTER)
    _crosshair.mouse_filter=Control.MOUSE_FILTER_IGNORE
    layer.add_child(_crosshair)
    for rect in [Rect2(-8,-1,16,2),Rect2(-1,-8,2,16)]:
        var line:=ColorRect.new()
        line.color=Color(1.0,1.0,1.0,0.85)
        line.position=rect.position
        line.size=rect.size
        line.mouse_filter=Control.MOUSE_FILTER_IGNORE
        _crosshair.add_child(line)

func _show(message: String) -> void:
    _message=message
    if not is_instance_valid(_hud):
        return
    if is_instance_valid(_fill_button):
        var ready:=_mode in ["PRONTO","ENCHENDO","PAUSADO","IMPLICIT_PRONTO","IMPLICIT_ENCHENDO","IMPLICIT_PAUSADO","IMPLICIT_BOCA_PAUSADA","IMPLICIT_FLUXO","IMPLICIT_FLUXO_PAUSADO"]
        _fill_button.disabled=not ready
        _fill_button.text="Observar vazamento (P)" if _mode=="IMPLICIT_BOCA_PAUSADA" else "Pausar (P)" if _mode in ["ENCHENDO","IMPLICIT_ENCHENDO","IMPLICIT_FLUXO"] else "Encher/retomar (P)"
        _less_button.disabled=not ready or _dose_l<=100
        _more_button.disabled=not ready or _dose_l>=100000
        if _variable_mode and is_instance_valid(_variable):
            var source_ready: bool=_variable.can_toggle_source()
            _fill_button.disabled=not source_ready
            _fill_button.text="Desligar fonte (P)" if _variable.source_on else "Ligar fonte (P)"
            _less_button.disabled=not source_ready or _variable.source_lps<=0.0
            _more_button.disabled=not source_ready or _variable.source_lps>=100000.0
    if _auto_mode:
        if is_instance_valid(_auto):
            _fill_button.disabled=_auto.replay_source_pending
            _fill_button.text="Fonte: aguardando A-B-C" if _auto.replay_source_pending else "Desligar fonte (P)" if _auto.source_on else "Ligar fonte (P)"
            _less_button.disabled=_auto.replay_source_pending or _auto.source_lps<=0
            _more_button.disabled=_auto.replay_source_pending or _auto.source_lps>=100000
        var discovery: String=_auto.status_line()+"\n" if is_instance_valid(_auto) else ""
        _hud.text="SCOUT + REDE AUTOMATICA | PROVISORIA | "+_mode+"\n"+discovery+message+"\nF9 Scout inicial | F10 voltar | WASD/EQ + mouse | Esc cursor\nP fonte liga/desliga | +/- 100 L/s | F8 1x/10x | R repetir bocas pendentes\nAzul claro = bacia definida; escuro = agua; rosa = boca medida. C busca | X raio-X."
        return
    if _variable_mode:
        _hud.text="SCOUT + DESCARGA VARIAVEL | SAIDA LIVRE | "+_mode+"\n"+message+"\nF9 Scout | F10 voltar | WASD/EQ + mouse | Esc cursor\nP fonte liga/desliga | +/- 100 L/s | F8 1x/10x | N boca | R remede\nJ/K escava/eleva boca | LMB/RMB mira na boca\nAzul escuro = estoque; filete azul = descarga local contabilizada."
        return
    if _storage_mode:
        _hud.text="SCOUT + ESTOQUE LOCAL | PROVISORIO | "+_mode+"\n"+message+"\nF9 Scout | F10 voltar | WASD/EQ + mouse | Esc cursor\nP fonte liga/desliga | +/- 100 L/s | N boca | R remede\nLMB/RMB escava/eleva (mire no interior da bacia) | C referencia\nAzul escuro = estoque; rosa = secao; limite observado, sem extrapolar."
        return
    if _local_mode:
        _hud.text="SCOUT + BOCA LOCAL | SAIDA LIVRE | "+_mode+"\n"+message+"\nF9 Scout | F10 voltar | WASD/EQ + mouse | Esc cursor\n+/- nivel absoluto 25cm | N boca | J/K escava/eleva | LMB/RMB mira\nP pausa descarga | R remede | C referencia | X raio-X\nAzul = plano de agua; rosa = secao; laranja = boca candidata"
        return
    if _adaptive_mode:
        _hud.text="SCOUT + BOCA ADAPTATIVA | OBSERVACAO | "+_mode+"\n"+message+"\nF9 Scout | F10 voltar | WASD/EQ + mouse | Esc cursor\n+/- carga 25cm | N boca | J/K edita soleira | LMB/RMB edita na mira\nR repetir busca | X raio-X | Rosa = terreno; azul = secao hipotetica."
        return
    if _implicit_mode:
        _hud.text="SCOUT + DOM IMPLICITO | PROVISORIO | "+_mode+"\n"+message+"\nF9 lancar | F10 cancelar/voltar | WASD/EQ + mouse | Esc liberar/capturar\nX raio-X: %s | C busca | P encher/pausar | F8 velocidade\nAzul claro = busca/limite; azul escuro = agua do ledger."%["sim" if _xray else "nao"]
    else:
        _hud.text="SCOUT + DOM | OBSERVACAO PROVISORIA | "+_mode+"\n"+message+"\nF9 lancar | F10 cancelar/voltar | WASD/EQ + mouse | Esc liberar/capturar\nSoleira automatica | busca ate terreno desconhecido | X raio-X: %s\nP encher/pausar | +/- dose | C cubos | camera sempre livre."%["sim" if _xray else "nao"]

func _lock_player() -> void:
    if _player_locked:
        return
    var p: Node=runtime.player
    var editor: Node=runtime.world.get_node("EditController")
    _saved={"player_process":p.is_processing(),"player_physics":p.is_physics_processing(),"player_input":p.is_processing_unhandled_input(),"player_raw_input":p.is_processing_input(),"edit":editor.is_processing(),"edit_input":editor.is_processing_input(),"edit_unhandled":editor.is_processing_unhandled_input(),"rocks":runtime.rocks.is_processing(),"rocks_input":runtime.rocks.is_processing_unhandled_input(),"rocks_raw_input":runtime.rocks.is_processing_input()}
    p.set_process(false)
    p.set_physics_process(false)
    p.set_process_unhandled_input(false)
    p.set_process_input(false)
    editor.set_process(false)
    editor.set_process_input(false)
    editor.set_process_unhandled_input(false)
    runtime.rocks.set_process(false)
    runtime.rocks.set_process_unhandled_input(false)
    runtime.rocks.set_process_input(false)
    _player_locked=true
    Input.mouse_mode=Input.MOUSE_MODE_CAPTURED

func _unlock_player() -> void:
    if not _player_locked:
        return
    var p: Node=runtime.player
    if _saved.has("replay_viewer_transform"):
        var viewer:=p.get_node_or_null("VoxelViewer") as Node3D
        if is_instance_valid(viewer):
            viewer.transform=_saved.replay_viewer_transform
        _replay_corridor=false
    p.set_process(bool(_saved.player_process))
    p.set_physics_process(bool(_saved.player_physics))
    p.set_process_unhandled_input(bool(_saved.player_input))
    p.set_process_input(bool(_saved.player_raw_input))
    runtime.world.get_node("EditController").set_process(bool(_saved.edit))
    runtime.world.get_node("EditController").set_process_input(bool(_saved.edit_input))
    runtime.world.get_node("EditController").set_process_unhandled_input(bool(_saved.edit_unhandled))
    runtime.rocks.set_process(bool(_saved.rocks))
    runtime.rocks.set_process_unhandled_input(bool(_saved.rocks_input))
    runtime.rocks.set_process_input(bool(_saved.rocks_raw_input))
    _player_locked=false

func _material_for(color: Color) -> StandardMaterial3D:
    var m:=StandardMaterial3D.new()
    m.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
    m.albedo_color=color
    m.no_depth_test=_xray
    return m

func _create_visuals() -> void:
    _marker_material=_material_for(Color(1,0.72,0.08))
    _trail_material=_material_for(Color(1,0.87,0.25))
    _cube_material=_material_for(Color(0.1,0.95,1.0))
    _marker=MeshInstance3D.new()
    var sphere:=SphereMesh.new()
    sphere.radius=0.12
    sphere.height=0.24
    _marker.mesh=sphere
    _marker.material_override=_marker_material
    runtime.terrain.add_child(_marker)
    _marker.position=runtime.terrain.to_local(_launch_transform.origin)
    _trail=MeshInstance3D.new()
    _trail.material_override=_trail_material
    runtime.terrain.add_child(_trail)
    _cubes=MultiMeshInstance3D.new()
    _cubes.material_override=_cube_material
    runtime.terrain.add_child(_cubes)
    var vertices:=PackedVector3Array()
    for i in range(8):
        var a:=Vector3(float(i&1),float((i>>1)&1),float((i>>2)&1))
        for axis in range(3):
            if (i&(1<<axis))==0:
                var b:=a
                b[axis]+=1.0
                vertices.append(a)
                vertices.append(b)
    var arrays: Array=[]
    arrays.resize(Mesh.ARRAY_MAX)
    arrays[Mesh.ARRAY_VERTEX]=vertices
    _wire=ArrayMesh.new()
    _wire.add_surface_from_arrays(Mesh.PRIMITIVE_LINES,arrays)

func _draw_trace(points: PackedVector3Array) -> void:
    if not is_instance_valid(_marker) or points.is_empty():
        return
    _marker.position=points[-1]
    _last_trace=points
    if points.size()<2:
        return
    var mesh:=ImmediateMesh.new()
    mesh.surface_begin(Mesh.PRIMITIVE_LINE_STRIP)
    var stride:=maxi(1,ceili(float(points.size())/768.0)) if _auto_mode and _mode=="VOO" and OS.get_environment("HYD_SCOUT_PACING") in ["turbo","batch"] else 1
    for i in range(0,points.size()-1,stride):
        mesh.surface_add_vertex(points[i])
    mesh.surface_add_vertex(points[-1])
    mesh.surface_end()
    _trail.mesh=mesh

# Distinct from the yellow physical trajectory. This violet marker shows
# observed topographic continuation, not a simulated/collision-checked move.
func _draw_surface_scout(path: PackedVector3Array) -> void:
    if path.is_empty() or path==_surface_path:
        return
    _surface_path=path
    if not is_instance_valid(_surface_marker):
        _surface_marker=MeshInstance3D.new()
        var sphere:=SphereMesh.new()
        sphere.radius=0.12
        sphere.height=0.24
        _surface_marker.mesh=sphere
        _surface_marker.material_override=_material_for(Color(0.95,0.3,1.0))
        runtime.terrain.add_child(_surface_marker)
        _surface_trail=MeshInstance3D.new()
        _surface_trail.material_override=_surface_marker.material_override
        runtime.terrain.add_child(_surface_trail)
    _surface_marker.position=path[-1]+Vector3.UP*0.08
    if path.size()>1:
        var mesh:=ImmediateMesh.new()
        mesh.surface_begin(Mesh.PRIMITIVE_LINE_STRIP)
        for point in path:
            mesh.surface_add_vertex(point+Vector3.UP*0.08)
        mesh.surface_end()
        _surface_trail.mesh=mesh

func _cell_transform(cells: PackedInt32Array,i: int) -> Transform3D:
    var lo:=Vector3(cells[i*4],cells[i*4+1],cells[i*4+2])/16.0
    var edge:=float(cells[i*4+3])/16.0
    return Transform3D(Basis.from_scale(Vector3.ONE*edge),lo)

func _cell_buffer(cells: PackedInt32Array,stride: int = 4) -> PackedFloat32Array:
    if stride not in [4,5,6] or cells.is_empty() or cells.size()%stride!=0 or cells.size()>262144*stride:
        return PackedFloat32Array()
    var transforms:=PackedFloat32Array()
    transforms.resize(int(cells.size()/stride)*12)
    for i in range(int(cells.size()/stride)):
        var edge:=float(cells[i*stride+3])/16.0
        var height:=float(cells[i*stride+4])/16.0 if stride>=5 else edge
        var depth:=float(cells[i*stride+5])/16.0 if stride==6 else edge
        if edge<=0.0 or edge>(8.0 if stride>=5 else 1.0) or height<=0.0 or (stride!=6 and height>edge) or depth<edge:
            return PackedFloat32Array()
        # Godot MultiMesh 3D buffer layout: three rows of basis + origin.
        var b:=i*12
        transforms[b]=edge
        transforms[b+3]=float(cells[i*stride])/16.0
        transforms[b+5]=height
        transforms[b+7]=float(cells[i*stride+1])/16.0
        transforms[b+10]=depth
        transforms[b+11]=float(cells[i*stride+2])/16.0
    return transforms

func _draw_cells(cells: PackedInt32Array,stride: int = 4) -> bool:
    if not is_instance_valid(_cubes):
        return false
    var transforms:=_cell_buffer(cells,stride)
    if transforms.is_empty():
        return false
    var mm:=MultiMesh.new()
    mm.transform_format=MultiMesh.TRANSFORM_3D
    mm.mesh=_wire
    mm.instance_count=cells.size()/stride
    mm.buffer=transforms
    _cubes.multimesh=mm
    return true

func _clear_visuals() -> void:
    _geometric_job=null
    _geometric_candidate=false
    _geometric_force_gravity=false
    if is_instance_valid(_auto):
        _auto_archive()
        _auto.close()
    _auto=null
    _auto_key=Vector2i(-1,-1)
    _auto_due=0
    _auto_background_due=0
    _auto_background_calls=0
    _auto_background_us=0
    _auto_background_peak_us=0
    _auto_background_attempts=0
    _auto_background_seen.clear()
    _auto_dom_phase=""
    _auto_last_log=0
    _auto_saved=false
    for stream in _variable_streams:
        if is_instance_valid(stream):
            stream.queue_free()
    _variable_streams.clear()
    _variable=null
    _variable_seen=0
    _variable_due=0
    _variable_speed=1
    _variable_flow=false
    _variable_head=false
    _variable_edit=false
    _variable_equilibrium=false
    _variable_equil_ticks=0
    _variable_last_level=NAN
    _variable_last_revision=-1
    _variable_last_q=0.0
    _variable_before={}
    _variable_edit_event={}
    _variable_draw_level=NAN
    _variable_draw_revision=-1
    _variable_log_tick=0
    _variable_base_fill=false
    _variable_base_cap=false
    _variable_last_fault=""
    _storage_control=null
    _storage_section={}
    _storage_fault=""
    _storage_visual_pending=false
    _storage_render_revision=-1
    _storage_render_generation=-1
    _storage_render_level=NAN
    _storage_source=false
    _storage_qin=1000.0
    _storage_next=0
    _storage_initial=0
    _storage_changed=false
    _storage_patch_started=0
    _storage_edited_bounds.clear()
    _local_reference.clear()
    _local_events.clear()
    _local_before={}
    _local_control_before={}
    _local_receipt=false
    _local_rate_step=false
    _local_changed_reference=false
    _local_export_ml=0
    _local_remainder=0.0
    _local_running=true
    _local_last_tick=0
    if is_instance_valid(_local_water):
        _local_water.queue_free()
    _local_water=null
    _local_jobs.clear()
    _local_locked_log.clear()
    _local_initial_auto=false
    if is_instance_valid(_local_label):
        _local_label.queue_free()
    _local_label=null
    _adaptive_job=null
    _adaptive_mouths.clear()
    _adaptive_last={}
    _adaptive_low={}
    _adaptive_index=0
    _adaptive_extended=false
    for item in [_adaptive_mesh,_adaptive_wet]:
        if is_instance_valid(item) and not item.is_queued_for_deletion():
            item.queue_free()
    _adaptive_mesh=null
    _adaptive_wet=null
    _dynamic_control=null
    _dynamic_search=false
    _dynamic_before={}
    _dynamic_frontier={}
    _dynamic_frontier_mark=null
    _dynamic_sections.clear()
    _dynamic_source_identity=0
    _dynamic_source_group=0
    _dynamic_phase=0
    _dynamic_hold=0
    _dynamic_append_input=0
    _dynamic_merge_input=0
    _dynamic_refill=0
    _dynamic_last_log=0
    _dynamic_received=false
    for view in _backwater_views:
        if is_instance_valid(view) and not view.is_queued_for_deletion():
            view.queue_free()
    _backwater_views.clear()
    _backwater_models.clear()
    _backwater=null
    _backwater_source_on=true
    _backwater_free=false
    _backwater_submerged=false
    _backwater_peak=0.0
    _backwater_hold=0
    _backwater_last_log=0
    _head_sweep_rise.clear()
    _head_sweep_fall.clear()
    _head_sweep_sections.clear()
    _head_sweep_hold_until=0
    if is_instance_valid(_head_sweep_gauge):
        _head_sweep_gauge.queue_free()
    _head_sweep_gauge=null
    _physical_edges.clear()
    _physical_seen_transit=false
    _physical_seen_receivers=false
    _surcharge=null
    _surcharge_base={}
    _surcharge_stage=0
    _surcharge_peak=0.0
    _surcharge_log_tick=0
    for marks: Array in _network_markers:
        for mark: MeshInstance3D in marks:
            if is_instance_valid(mark) and not mark.is_queued_for_deletion():
                mark.queue_free()
    _fixture_ids.clear()
    _network_inventory.clear()
    _network_used.clear()
    _network_markers.clear()
    _network_rest.clear()
    _network_current.clear()
    _network_from=0
    _network_index=0
    for collection in [_implicit_views,_implicit_marks,_implicit_link_nodes]:
        for item in collection:
            if is_instance_valid(item) and not item.is_queued_for_deletion():
                item.queue_free()
    _implicit_views.clear()
    _implicit_models.clear()
    _implicit_marks.clear()
    _implicit_mouths.clear()
    _implicit_routes.clear()
    _implicit_edge_mouths.clear()
    _implicit_link_nodes.clear()
    for item in [_marker,_trail,_cubes,_fill_visual,_mouth_marks,_selected_mark,_surface_marker,_surface_trail,_implicit_view,_implicit_packets]:
        if is_instance_valid(item) and not item.is_queued_for_deletion():
            item.queue_free()
    _marker=null
    _trail=null
    _cubes=null
    _fill_visual=null
    _mouth_marks=null
    _selected_mark=null
    _surface_marker=null
    _surface_trail=null
    _surface_path=PackedVector3Array()
    _implicit_view=null
    _implicit_current_model=null
    _implicit_control_seed=null
    _implicit_packets=null
    _implicit_cursor=0
    _implicit_final_shell=PackedVector3Array()
    _implicit_final_top=PackedVector3Array()

func _start_inspection(relaunch: bool=false) -> void:
    if not relaunch:
        _launch_transform=original_camera.global_transform
        _replay_corridor=AUTO_REPLAY.enabled(_auto_mode,_fixture,_scenario,OS.get_environment("V3_WORLD_SEED"),OS.get_environment("HYD_LAB_VARIABLE_REPLAY_LAST"))
        if _variable_mode and not _fixture and _scenario==0 and OS.get_environment("HYD_LAB_VARIABLE_REPLAY_LAST")=="1" and OS.get_environment("V3_WORLD_SEED")=="20261119":
            # Replay the reported natural-world launch, not a synthetic lake.
            if _auto_mode:
                _launch_transform=AUTO_REPLAY.launch_transform()
                print("HYD_LAB AUTO_REPLAY last_reported_launch=true source=",AUTO_REPLAY.SOURCE," automatic=true origin=",AUTO_REPLAY.ORIGIN," velocity=",AUTO_REPLAY.VELOCITY)
            else:
                _launch_transform=Transform3D(Basis.looking_at(Vector3(-0.307897,-5.975285,0.448517).normalized(),Vector3.FORWARD),Vector3(-23.99223,22.0,-30.35883))
                print("HYD_LAB VARIABLE_REPLAY last_reported_launch=true")
        _adaptive_previous={}
        _adaptive_head=0.25
        _adaptive_baseline=false
        _adaptive_after_edit=false
        _adaptive_rechecks=0
    if _fixture:
        _launch_transform=Transform3D(Basis.looking_at(Vector3(0.035,-1.0,0.02),Vector3.FORWARD),Vector3(0,17,-8))
        _fixture_started=Time.get_ticks_msec()
        _fixture_result=false
        _fixture_merge_stage=0
        _fixture_merge_full={}
        _fixture_split=false
        _fixture_join=false
        _fixture_reused=false
        _fixture_camera=false
        _fixture_ids.clear()
    _lock_player()
    if _replay_corridor and not relaunch:
        var viewer:=runtime.player.get_node_or_null("VoxelViewer") as Node3D
        if not is_instance_valid(viewer):
            _unlock_player()
            _replay_corridor=false
            _show("Replay indisponivel: VoxelViewer nao encontrado.")
            print("HYD_LAB AUTO_REPLAY_STREAM INCONCLUSIVE reason=MISSING_VIEWER")
            return
        _saved["replay_viewer_transform"]=viewer.transform
        var previous:=viewer.global_position
        if not AUTO_REPLAY.anchor(runtime.terrain,viewer):
            _unlock_player()
            _show("Replay indisponivel: ancora de streaming recusada.")
            print("HYD_LAB AUTO_REPLAY_STREAM INCONCLUSIVE reason=ANCHOR")
            return
        print("HYD_LAB AUTO_REPLAY_STREAM PASS previous=",previous," viewer=",viewer.global_position," anchor_local=",AUTO_REPLAY.VIEWER_ANCHOR," lod_distance=",runtime.terrain.get("lod_distance")," fixed_before_epoch=true")
    if not relaunch:
        inspection=Camera3D.new()
        root.add_child(inspection)
        inspection.rotation_order=EULER_ORDER_YXZ
        inspection.global_transform=CAMERA_CONTROL.view_transform(_launch_transform)
        if _fixture:
            inspection.position=Vector3(0,47,38)
            inspection.look_at(Vector3(0,8,1))
        inspection.fov=original_camera.fov
        inspection.near=original_camera.near
        inspection.far=original_camera.far
        inspection.make_current()
    _previous_camera=inspection.global_transform
    Input.mouse_mode=Input.MOUSE_MODE_CAPTURED
    _create_visuals()
    _scenario+=1
    _implicit_mode=OS.get_environment("HYD_LAB_BASIN_PRODUCER")=="implicit"
    _implicit_pass=false
    _implicit_flow=null
    _implicit_receiver=false
    _overflow_plans.clear()
    _overflow_plan={}
    _overflow_attempt=0
    _overflow_note=""
    _overflow_before={}
    _implicit_pause_seen=false
    _implicit_source_ready=false
    _implicit_flow_pass=false
    _implicit_cascade_pass=false
    _implicit_merge_search=false
    _implicit_merge_pending_fill=false
    _implicit_merge_before={}
    _implicit_all_live=true
    _implicit_water_seen=false
    _implicit_mouth={}
    _implicit_current_mouth={}
    _implicit_route=PackedVector3Array()
    _implicit_route_steps=0
    _implicit_route_length=0.0
    _implicit_cursor=0
    _implicit_final_shell=PackedVector3Array()
    _implicit_final_top=PackedVector3Array()
    _show_cubes=true
    if _implicit_mode:
        _implicit_view=IMPLICIT_VIEW.new()
        runtime.terrain.add_child(_implicit_view)
        _implicit_view.set_xray(_xray)
        _implicit_view.set_search_visible(_show_cubes)
    _camera_moved=false
    _motion_observed=false
    _dynamics_observed=false
    _rest_observed=false
    _dom_final=false
    _dom_progress=false
    _stage1_pass=false
    _stage2_pass=false
    _surface_relocated=false
    _surface_scenario_pass=false
    _surface_pause_pass=false
    _fill_exercised=false
    _fill_limit=0
    _fill_command=0
    _pause_tick=-1
    _pause_since=0
    _selected={}
    _mouth_count=0
    _show_cubes=true
    _stable_generation=0
    _stable_since=Time.get_ticks_msec()
    _deadline=_stable_since+(60000 if _fixture or _adaptive_mode else 10000)
    _last_steps=-1
    _last_draw=0
    _last_phase=""
    _last_total=-1
    _cell_snapshots=0
    _cell_changes=0
    _last_cells=PackedInt32Array()
    _last_stride=4
    _last_trace=PackedVector3Array()
    _launch_revision=-1
    _launch_generation=0
    _mode="ESTABILIZAR"
    _show("Replay automatico: carregando corredor A-B-C; camera livre." if _replay_corridor else "Aguardando dados atuais; camera ja livre. Lancamento fixado no instante F9.")

func _free_camera(delta: float) -> void:
    if not is_instance_valid(inspection) or Input.mouse_mode!=Input.MOUSE_MODE_CAPTURED:
        return
    var direction:=Vector3.ZERO
    var b:=inspection.global_transform.basis
    if Input.is_physical_key_pressed(KEY_W): direction-=b.z
    if Input.is_physical_key_pressed(KEY_S): direction+=b.z
    if Input.is_physical_key_pressed(KEY_D): direction+=b.x
    if Input.is_physical_key_pressed(KEY_A): direction-=b.x
    if Input.is_physical_key_pressed(KEY_E): direction+=Vector3.UP
    if Input.is_physical_key_pressed(KEY_Q): direction-=Vector3.UP
    if direction.length_squared()>0.0:
        inspection.global_position+=direction.normalized()*delta*(16.0 if Input.is_physical_key_pressed(KEY_SHIFT) else 5.0)

func _on_input(event: InputEvent) -> void:
    if not is_instance_valid(runtime) or runtime.closing:
        return
    if is_instance_valid(inspection) and event is InputEventMouseMotion and Input.mouse_mode==Input.MOUSE_MODE_CAPTURED:
        inspection.rotation=CAMERA_CONTROL.mouse_rotation(inspection.rotation,event.relative)
        root.set_input_as_handled()
        return
    if _adaptive_mode and is_instance_valid(inspection) and event is InputEventMouseButton and event.pressed and Input.mouse_mode==Input.MOUSE_MODE_CAPTURED and event.button_index in [MOUSE_BUTTON_LEFT,MOUSE_BUTTON_RIGHT]:
        if _auto_mode and is_instance_valid(_auto):
            _adaptive_edit_aim(event.button_index==MOUSE_BUTTON_RIGHT)
            root.set_input_as_handled()
            return
        if _mode=="IMPLICIT_ADAPTIVE_READY" or (_local_mode and _mode=="IMPLICIT_ADAPTIVE_UNAVAILABLE"):
            _adaptive_edit_aim(event.button_index==MOUSE_BUTTON_RIGHT)
        root.set_input_as_handled()
        return
    if not event is InputEventKey or not event.pressed or event.echo:
        return
    if is_instance_valid(inspection):
        if _auto_mode and is_instance_valid(_auto) and event.keycode in [KEY_P,KEY_EQUAL,KEY_PLUS,KEY_KP_ADD,KEY_MINUS,KEY_KP_SUBTRACT,KEY_F8,KEY_R,KEY_J,KEY_K,KEY_N]:
            match event.keycode:
                KEY_P:
                    _auto.toggle_source()
                KEY_EQUAL,KEY_PLUS,KEY_KP_ADD,KEY_MINUS,KEY_KP_SUBTRACT:
                    _adjust_dose(100 if event.keycode in [KEY_EQUAL,KEY_PLUS,KEY_KP_ADD] else -100)
                KEY_F8:
                    if not _auto.replay_source_pending:
                        _auto.speed=10 if _auto.speed==1 else 1
                KEY_R:
                    if _auto_key.x<0:
                        _auto.retry_pending()
                KEY_J,KEY_K:
                    _show("Mire na boca e use LMB/RMB; a edicao encaminha a revisao local.")
            root.set_input_as_handled()
            return
        if _variable_mode and is_instance_valid(_variable) and event.keycode in [KEY_C,KEY_N,KEY_EQUAL,KEY_PLUS,KEY_KP_ADD,KEY_MINUS,KEY_KP_SUBTRACT,KEY_J,KEY_K,KEY_R,KEY_P,KEY_F8]:
            match event.keycode:
                KEY_N:
                    _adaptive_index=(_adaptive_index+1)%_variable.jobs.size() if not _variable.jobs.is_empty() else 0
                    if _variable.status=="READY":
                        for i in _variable.jobs.size():
                            if _variable.canonical_index(_adaptive_index)==_adaptive_index:
                                break
                            _adaptive_index=(_adaptive_index+1)%_variable.jobs.size()
                    _variable_select()
                KEY_EQUAL, KEY_PLUS, KEY_KP_ADD, KEY_MINUS, KEY_KP_SUBTRACT:
                    _variable.source_lps=clampf(_variable.source_lps+(100.0 if event.keycode in [KEY_EQUAL,KEY_PLUS,KEY_KP_ADD] else -100.0),0.0,100000.0)
                    _variable_equil_ticks=0
                KEY_P:
                    _variable_toggle_source()
                KEY_J, KEY_K:
                    if _variable.status=="READY":
                        _adaptive_edit(event.keycode==KEY_K)
                KEY_F8:
                    _variable_speed=10 if _variable_speed==1 else 1
                KEY_R:
                    if _variable.retry_base():
                        print("HYD_LAB VARIABLE_RETRY scenario=",_scenario," stock_ml=",_variable.stock_ml," scout_relaunches=0")
                    else:
                        _show("R remede bocas com a bacia original valida; se revisao indisponivel F10.")
            root.set_input_as_handled()
            return
        if _local_mode and _mode in ["IMPLICIT_ADAPTIVE_READY","IMPLICIT_ADAPTIVE_SCAN","IMPLICIT_ADAPTIVE_UNAVAILABLE"]:
            match event.keycode:
                KEY_N:
                    _local_initial_auto=false
                    if not _storage_mode or (_local_events.is_empty() and _storage_fault.is_empty()):
                        _local_select((_adaptive_index+1)%maxi(1,_adaptive_mouths.size()))
                KEY_EQUAL, KEY_PLUS, KEY_KP_ADD, KEY_MINUS, KEY_KP_SUBTRACT:
                    _local_initial_auto=false
                    if _storage_mode:
                        _storage_qin=clampf(_storage_qin+(100.0 if event.keycode in [KEY_EQUAL,KEY_PLUS,KEY_KP_ADD] else -100.0),0.0,100000.0)
                        root.set_input_as_handled()
                        return
                    _local_control_before=_adaptive_last.duplicate(true)
                    _local_level+=0.25 if event.keycode in [KEY_EQUAL,KEY_PLUS,KEY_KP_ADD] else -0.25
                    _local_before={}
                    _local_request()
                KEY_J, KEY_K:
                    _local_initial_auto=false
                    if _storage_mode:
                        _show("Mire dentro da bacia e use LMB/RMB; alteracao de soleira pode exigir nova topologia.")
                    elif _mode in ["IMPLICIT_ADAPTIVE_READY","IMPLICIT_ADAPTIVE_UNAVAILABLE"]:
                        _adaptive_edit(event.keycode==KEY_K)
                KEY_R:
                    _local_initial_auto=false
                    if is_instance_valid(_adaptive_job):
                        _local_request()
                    else:
                        _local_select(_adaptive_index)
                KEY_P:
                    _local_initial_auto=false
                    if _storage_mode:
                        if is_instance_valid(_storage_control) and _storage_control.partitioned():
                            _show("Divisao: fonte e descarga suspensas; edicoes continuam habilitadas.")
                            root.set_input_as_handled()
                            return
                        _storage_source=not _storage_source
                        _storage_next=0
                        root.set_input_as_handled()
                        return
                    _local_running=not _local_running
                    _local_last_tick=0
                _:
                    pass
            if event.keycode in [KEY_N,KEY_EQUAL,KEY_PLUS,KEY_KP_ADD,KEY_MINUS,KEY_KP_SUBTRACT,KEY_J,KEY_K,KEY_R,KEY_P]:
                root.set_input_as_handled()
                return
        if _adaptive_mode:
            match event.keycode:
                KEY_N:
                    if _mode in ["IMPLICIT_ADAPTIVE_READY","IMPLICIT_ADAPTIVE_SCAN","IMPLICIT_ADAPTIVE_UNAVAILABLE"]:
                        _adaptive_select((_adaptive_index+1)%maxi(1,_adaptive_mouths.size()))
                    root.set_input_as_handled()
                    return
                KEY_EQUAL, KEY_PLUS, KEY_KP_ADD, KEY_MINUS, KEY_KP_SUBTRACT:
                    if _mode in ["IMPLICIT_ADAPTIVE_READY","IMPLICIT_ADAPTIVE_SCAN","IMPLICIT_ADAPTIVE_UNAVAILABLE"] and is_instance_valid(_adaptive_job):
                        _adaptive_request(maxf(0.0,_adaptive_head+(0.25 if event.keycode in [KEY_EQUAL,KEY_PLUS,KEY_KP_ADD] else -0.25)))
                    root.set_input_as_handled()
                    return
                KEY_J, KEY_K:
                    if _mode=="IMPLICIT_ADAPTIVE_READY":
                        _adaptive_edit(event.keycode==KEY_K)
                    root.set_input_as_handled()
                    return
                KEY_R:
                    if _mode in ["IMPLICIT_ADAPTIVE_READY","IMPLICIT_ADAPTIVE_UNAVAILABLE","IMPLICIT_ADAPTIVE_SCAN","INCONCLUSIVO"]:
                        if not _local_mode:
                            _adaptive_restart("MANUAL_REOBSERVE")
                    root.set_input_as_handled()
                    return
                KEY_P:
                    root.set_input_as_handled()
                    return
        match event.keycode:
            KEY_ESCAPE:
                Input.mouse_mode=Input.MOUSE_MODE_VISIBLE if Input.mouse_mode==Input.MOUSE_MODE_CAPTURED else Input.MOUSE_MODE_CAPTURED
            KEY_X:
                _xray=not _xray
                for m in [_marker_material,_trail_material,_cube_material]:
                    m.no_depth_test=_xray
                if is_instance_valid(_fill_visual):
                    _fill_visual.set_xray(_xray)
                if is_instance_valid(_implicit_view):
                    _implicit_view.set_xray(_xray)
                if is_instance_valid(_auto):
                    _auto.set_xray(_xray)
                for view in _implicit_views+_backwater_views:
                    if is_instance_valid(view):
                        view.set_xray(_xray)
                for mark in _implicit_marks:
                    if is_instance_valid(mark):
                        mark.material_override.no_depth_test=_xray
                for marks: Array in _network_markers:
                    for mark: MeshInstance3D in marks:
                        if is_instance_valid(mark):
                            mark.material_override.no_depth_test=_xray
                if is_instance_valid(_implicit_packets):
                    _implicit_packets.material_override.no_depth_test=_xray
                if is_instance_valid(_head_sweep_gauge):
                    _head_sweep_gauge.material_override.no_depth_test=_xray
                for visual in [_adaptive_mesh,_adaptive_wet]:
                    if is_instance_valid(visual):
                        visual.material_override.no_depth_test=_xray
                for m in [_mouth_material,_selected_material]:
                    if is_instance_valid(m):
                        m.no_depth_test=_xray
                if _local_mode and is_instance_valid(_selected_material):
                    _selected_material.no_depth_test=true
                _show(_message)
            KEY_N:
                if _network and _mode=="IMPLICIT_BOCA_PAUSADA":
                    _network_select(true)
                    _implicit_fill_hud()
            KEY_ENTER, KEY_KP_ENTER:
                if _network and not _physical_network_mode and _mode=="IMPLICIT_BOCA_PAUSADA" and is_instance_valid(_implicit_flow) and not _implicit_flow.state().full:
                    _mode="IMPLICIT_FLUXO"
                    _fill_due=Time.get_ticks_msec()
                    _implicit_fill_hud()
            KEY_P: _toggle_fill()
            KEY_F8:
                if _implicit_mode:
                    _implicit_speed=10 if _implicit_speed==1 else 100 if _implicit_speed==10 else 1
                    if _mode in ["IMPLICIT_DYNAMIC","IMPLICIT_DYNAMIC_FRONTIER"] and is_instance_valid(_dynamic_control):
                        _dynamic_hud(_dynamic_control.state())
                    elif _mode=="IMPLICIT_BACKWATER" and is_instance_valid(_backwater):
                        _backwater_hud(_backwater.state())
                    elif _mode=="IMPLICIT_SOBRECARGA" and is_instance_valid(_surcharge):
                        _surcharge_hud(_surcharge.state())
                    elif is_instance_valid(_implicit_flow) and _mode.begins_with("IMPLICIT_"):
                        _implicit_fill_hud()
            KEY_EQUAL, KEY_PLUS, KEY_KP_ADD: _adjust_dose(100)
            KEY_MINUS, KEY_KP_SUBTRACT: _adjust_dose(-100)
            KEY_C:
                _show_cubes=not _show_cubes
                if is_instance_valid(_cubes):
                    _cubes.visible=_show_cubes
                if is_instance_valid(_implicit_view):
                    _implicit_view.set_search_visible(_show_cubes)
                if is_instance_valid(_auto):
                    _auto.set_search_visible(_show_cubes)
                for view in _implicit_views+_backwater_views:
                    if is_instance_valid(view):
                        view.set_search_visible(_show_cubes)
            KEY_F10:
                _retire()
            _: return
        root.set_input_as_handled()
        return
    if _mode!="EXPLORAR":
        return
    match event.keycode:
        KEY_F9:
            if not runtime.hydraulic_preview_idle() or not runtime.geometry_query.ordered_idle():
                _show("Aguarde a liberacao do cenario anterior.")
            else:
                _start_inspection()
            root.set_input_as_handled()
            return
        _: return
    root.set_input_as_handled()
    _show("Mire e lance com F9.")

func _retire() -> void:
    if _mode=="DRENAR":
        return
    _end_fill()
    runtime.hybrid_cancel_observation()
    runtime.hydraulic_preview_cancel()
    _clear_visuals()
    _mode="DRENAR"
    if _fixture:
        _fixture_auto=false
    _show("Cancelando e drenando; camera continua livre.")

func _inconclusive(reason: String, hide: bool=false) -> void:
    if _auto_mode and is_instance_valid(_auto):
        if _auto_key.x>=0:
            _auto_abort(reason)
        else:
            _auto.fault=reason
            _mode="AUTO_NETWORK"
            _show("Rede suspensa: "+reason+" | estoque preservado")
        return
    if hide:
        _clear_visuals()
        _dom_final=false
    _end_fill()
    runtime.hybrid_cancel_observation()
    runtime.hydraulic_preview_cancel()
    _mode="INCONCLUSIVO"
    _show(reason+" | F10 volta a exploracao")
    print("HYD_LAB INCONCLUSIVE scenario=",_scenario," reason=",reason)
    if _fixture and not _fixture_result:
        _fixture_result=true
        print("HYD_LAB NETWORK_SYNTHETIC INCONCLUSIVE scenario=",_scenario," reason=",reason)

func _epoch_current() -> bool:
    return _launch_generation>0 and runtime.geo7_observation_generation()==_launch_generation and runtime.geometry_query.revision==_launch_revision

func _on_frame() -> void:
    if not is_instance_valid(runtime) or runtime.closing:
        return
    var now:=Time.get_ticks_msec()
    if _ci_replay_ms>0:
        var tick:int=_auto.ledger.tick if is_instance_valid(_auto) else 0
        var done:bool=_ci_replay_ticks>0 and tick>=_ci_replay_ticks
        for checkpoint in [420000,660000]:
            if now-_ci_replay_started>=checkpoint and not _ci_replay_checkpoints.has(checkpoint):
                _ci_replay_checkpoints[checkpoint]=true
                print("HYD_LAB CI_REPLAY_CHECKPOINT requested_ms=",checkpoint," elapsed_ms=",now-_ci_replay_started," tick=",tick)
        if done or now-_ci_replay_started>=_ci_replay_ms:
            print("HYD_LAB CI_REPLAY_END elapsed_ms=",now-_ci_replay_started," tick=",tick," target_reached=",done)
            _ci_replay_ms=0
            _session_summary()
            runtime.request_close()
            return
    var delta:=minf(float(now-_last_frame)/1000.0,0.05) if _last_frame>0 else 0.0
    _last_frame=now
    _free_camera(delta)
    if _fixture:
        _fixture_drive(now)
    var camera_changed:=false
    if is_instance_valid(inspection):
        camera_changed=not inspection.global_transform.is_equal_approx(_previous_camera)
        _previous_camera=inspection.global_transform
    if _auto_mode and is_instance_valid(_auto):
        _auto_frame(now)
        if _mode=="AUTO_NETWORK":
            return
    if _local_mode and _mode in ["IMPLICIT_ADAPTIVE_READY","IMPLICIT_ADAPTIVE_SCAN","IMPLICIT_ADAPTIVE_UNAVAILABLE"]:
        _local_frame(now)
        return
    if _adaptive_mode and _mode in ["IMPLICIT_ADAPTIVE_READY","IMPLICIT_ADAPTIVE_SCAN","IMPLICIT_ADAPTIVE_UNAVAILABLE"] and not _epoch_current():
        _adaptive_restart("EPOCH_CHANGED")
        return
    if _mode=="INCONCLUSIVO" and _launch_generation>0 and not _epoch_current() and is_instance_valid(_marker):
        _clear_visuals()
    if _mode in ["GEOMETRIC_SCOUT","VOO","REPOUSO","DOM","PRONTO","ENCHENDO","PAUSADO","BOCA_PAUSADA","LIMITE_OBSERVADO","IMPLICIT_FINAL_DRAW","IMPLICIT_PRONTO","IMPLICIT_ENCHENDO","IMPLICIT_PAUSADO","IMPLICIT_BOCA_PAUSADA","IMPLICIT_LIMITE","IMPLICIT_FLUXO","IMPLICIT_FLUXO_PAUSADO","IMPLICIT_DESTINO_CHEIO","IMPLICIT_OVERFLOW_RETRY","IMPLICIT_SOBRECARGA","IMPLICIT_BACKWATER","IMPLICIT_DYNAMIC","IMPLICIT_DYNAMIC_FRONTIER"] and not _epoch_current():
        _inconclusive("STALE: terreno/streaming mudou",true)
        return
    if (_mode in ["GEOMETRIC_SCOUT","VOO","REPOUSO","DOM"] or (_implicit_mode and _mode.begins_with("IMPLICIT_"))) and not _camera_moved and is_instance_valid(inspection) and _epoch_current() and camera_changed:
        _camera_moved=true
        print("HYD_LAB CAMERA_FREE PASS scenario=",_scenario," generation=",_launch_generation)
    match _mode:
        "ESTABILIZAR":
            var generation: int=runtime.geo7_observation_generation()
            if now>_deadline:
                _inconclusive("Streaming nao estabilizou")
                return
            if generation<=0 or generation!=_stable_generation:
                _stable_generation=generation
                _stable_since=now
                return
            if now-_stable_since<(AUTO_REPLAY.STABLE_MS if _replay_corridor else 250):
                return
            if _replay_corridor:
                var viewer:=runtime.player.get_node_or_null("VoxelViewer") as Node3D
                if not is_instance_valid(viewer) or not viewer.global_position.is_equal_approx(runtime.terrain.to_global(AUTO_REPLAY.VIEWER_ANCHOR)):
                    _inconclusive("Replay: ancora de streaming mudou")
                    return
                if int(runtime.geometry_query.sample(_launch_transform.origin).get("state",0))!=2:
                    # Remain in the bounded stabilization phase, do not submit
                    # an observation until the real starting data is available.
                    return
            _launch_revision=runtime.geometry_query.revision
            _launch_generation=generation
            if not runtime.hybrid_submit_seed_observation(_launch_transform.origin,-_launch_transform.basis.z,material):
                _inconclusive("Lancamento recusado: dados/epoch/slot nao disponiveis")
                return
            _mode="VOO"
            _scout_started=Time.get_ticks_msec()
            _last_scout_dwell={}
            print("HYD_LAB LAUNCH PASS scenario=",_scenario," origin=",_launch_transform.origin," velocity=",-_launch_transform.basis.z.normalized()*6.0," generation=",generation)
            _show("Scout em voo; amarelo = caminho observado. Despacho com orcamento por quadro." if _implicit_mode else "Scout em voo; amarelo = posicao e caminho realmente observados.")
        "IMPLICIT_OVERFLOW_RETRY":
            if now>_deadline:
                _pause_overflow("Liberacao do Scout expirou")
            elif runtime.geometry_query.ordered_idle() and runtime.hydraulic_preview_idle() and not is_instance_valid(runtime._hybrid_job):
                _start_overflow_attempt()
        "GEOMETRIC_SCOUT":
            _geometric_frame(now)
        "VOO":
            var job: Node=runtime._hybrid_job
            if is_instance_valid(job):
                if is_instance_valid(job.body):
                    _marker.position=runtime.terrain.to_local(job.body.global_position)
                var draw_interval:=150 if _auto_mode and OS.get_environment("HYD_SCOUT_PACING")=="batch" else 60
                if job.steps!=_last_steps and now-_last_draw>=draw_interval:
                    _last_draw=now
                    _last_steps=job.steps
                    _draw_trace(job.trace)
                    if job.steps>1 and not _motion_observed:
                        _motion_observed=true
                        print("HYD_LAB MOTION_OBSERVED PASS scenario=",_scenario," steps=",job.steps)
                    var scout_status: String="Scout: %d passos | %.2f m/s | camera livre"%[job.steps,job.body.motion_velocity.length() if is_instance_valid(job.body) else 0.0]
                    if is_instance_valid(job.body):
                        var dwell: Dictionary=job.body.lab_rest_diagnostics()
                        _last_scout_dwell={"steps":job.steps,"position":_marker.position,"mps":job.body.motion_velocity.length(),"dwell":dwell}
                        var bounded: Dictionary=dwell.bounded_oscillation
                        scout_status+="\nRepouso rapido: %d/%d | %s\nOscilacao confinada: %d/%d | raio %.3f m | apoio %d | %s"%[dwell.steps,dwell.required,dwell.last_reject,bounded.steps,bounded.required,bounded.radius_m,bounded.support,bounded.last_reject]
                    _show(scout_status)
            var result: Dictionary=runtime.hybrid_observation_result()
            if result.get("status")=="PENDING":
                return
            result=runtime.hybrid_take_observation()
            if _implicit_mode:
                print("HYD_LAB SCOUT_SPEED scenario=",_scenario," target=",runtime._hybrid_lab_dispatch_limit()," peak_dispatches=",runtime._hybrid_lab_peak_dispatches," peak_completed_per_frame=",runtime._hybrid_lab_peak_steps," steps_per_real_s=",float(result.get("steps",0))*1000.0/maxi(1,now-_scout_started)," dt=1/120 mode=",OS.get_environment("HYD_SCOUT_PACING")," elapsed_ms=",now-_scout_started," budget_us=",runtime._hybrid_turbo_us if OS.get_environment("HYD_SCOUT_PACING") in ["turbo","batch"] else -1)
            var points: PackedVector3Array=result.get("trace",PackedVector3Array())
            _draw_trace(points)
            var segment: Dictionary=result.get("segment",{})
            var proof: Dictionary=result.get("route_certificate",{})
            var dynamics: Dictionary=result.get("lab_motion",{})
            var incoming:=float(dynamics.get("first_impact_in_mps",0.0))
            _dynamics_observed=int(dynamics.get("verified_contacts",0))>0 and incoming>0.0 and float(dynamics.get("first_impact_out_mps",INF))<=incoming*BACKEND.LAB_IMPACT_RETENTION+0.0001 and (OS.get_environment("HYD_SCOUT_PACING") in ["normal","turbo","batch"] or float(dynamics.get("peak_support_mps",INF))<=BACKEND.LAB_SUPPORT_SPEED+0.0001) and int(dynamics.get("uphill_energy_violations",-1))==0 and int(dynamics.get("contact_energy_violations",-1))==0
            print("HYD_LAB DYNAMICS scenario=",_scenario," ",dynamics)
            print("HYD_LAB DISSIPATION ", "PASS" if _dynamics_observed else "INCONCLUSIVE"," scenario=",_scenario)
            if result.has("lab_stage_us"):
                print("HYD_LAB SCOUT_COST steps=",result.get("steps",0)," stage_us=",result.lab_stage_us)
            print("HYD_LAB SCOUT_MOTION_STATS scenario=",_scenario," ",result.get("collider_swept",{}))
            print("HYD_LAB SCOUT_RESULT scenario=",_scenario," status=",result.get("status")," steps=",result.get("steps")," proof=",proof," failure=",result.get("failure",{}))
            if result.get("status")!="SPILL_REST_CANDIDATE" or not segment.get("rest",false) or not segment.get("terrain_hit",false) or proof.get("status")!="VALIDATED" or Vector3i(proof.get("physical_blocked_by_kind",Vector3i(-1,-1,-1))).z!=0 or result.get("authorized",true) or result.get("certified",true):
                print("HYD_LAB SCOUT_FAILURE scenario=",_scenario," status=",result.get("status")," steps=",result.get("steps")," chunks=",result.get("lab_chunks",[]).size()," failure=",result.get("failure",{})," proof_status=",proof.get("status")," blocked=",proof.get("physical_blocked_by_kind")," last=",points[-1] if not points.is_empty() else Vector3.ZERO)
                var reason: String="Scout: "+str(result.get("status","UNKNOWN"))+" / "+str(result.get("failure",{}).get("stage","sem repouso observado"))
                if _implicit_mode and _implicit_receiver and not _overflow_plan.is_empty() and _epoch_current():
                    # An unobserved/stalled attempt cannot define a receiver.
                    # Retry a different already-observed launch, not a skipped
                    # collision or a fabricated rest point.
                    if _auto_mode and result.get("status")=="TIMEOUT" and result.get("failure",{}).get("stage") in ["AUTO_SCOUT_COLLIDER_WAIT","AUTO_SCOUT_NO_PROGRESS"]:
                        _retry_overflow(reason,result.get("failure",{}))
                    else:
                        _pause_overflow(reason)
                else:
                    _inconclusive(reason)
                return
            if not _dynamics_observed:
                if _implicit_mode and _implicit_receiver and not _overflow_plan.is_empty():
                    _pause_overflow("Resposta dissipativa nao observada")
                else:
                    _inconclusive("Resposta dissipativa nao observada")
                return
            print("HYD_LAB SCOUT_REST_ACCEPTED scenario=",_scenario," steps=",result.get("steps")," method=",segment.get("rest_reason","LEGACY")," dwell=",segment.get("spatial_rest",{}))
            if _implicit_mode and _implicit_receiver:
                _implicit_route=points
                _implicit_route_steps=int(result.get("steps",0))
                _implicit_route_length=0.0
                for i in range(1,points.size()):
                    _implicit_route_length+=points[i-1].distance_to(points[i])
                if _implicit_route_steps<=0 or points.size()!=_implicit_route_steps+1 or _implicit_route_length<=0.0:
                    _pause_overflow("Rota de transbordamento incompleta")
                    return
                var departure_model: RefCounted
                if _auto_mode and is_instance_valid(_auto) and _auto_key.x>=0:
                    departure_model=_auto.nodes[_auto_key.x].model
                else:
                    departure_model=_backwater_models[0] if _dynamic_search else _implicit_models[_network_from if _network else _implicit_models.size()-1]
                var departure: Dictionary=OVERFLOW.departure(_overflow_plan,points,segment.to,departure_model,_launch_revision,_launch_generation)
                if not departure.ok:
                    _retry_overflow(str(departure.reason),departure)
                    return
                print("HYD_LAB IMPLICIT_OVERFLOW_DEPARTURE PASS scenario=",_scenario," basin=",_implicit_models.size()," attempt=",_overflow_attempt," peak_m=",departure.peak_m," outside=",departure.outside)
                print("HYD_LAB IMPLICIT_OVERFLOW_ROUTE PASS scenario=",_scenario," steps=",_implicit_route_steps," length_m=",_implicit_route_length)
            _rest=segment.to
            _rest_observed=true
            print("HYD_LAB REST_CANDIDATE PASS scenario=",_scenario," rest=",_rest," full_geometry=",proof.get("full_geometry",false))
            _mode="REPOUSO"
            _deadline=now+60000
            _show("Repouso candidato; liberando o Scout antes da busca.")
        "REPOUSO":
            if now>_deadline:
                if not _geometric_fallback("RELEASE_TIMEOUT"):
                    _inconclusive("Liberacao do Scout expirou")
                return
            if not runtime.geometry_query.ordered_idle():
                return
            if _backwater_mode and not _dynamic_mode and _implicit_receiver:
                _backwater_receiver_ready(now)
                return
            if _auto_mode and is_instance_valid(_auto) and _auto_key.x>=0:
                if _auto_existing_receiver():
                    return
            elif _network and _implicit_receiver and not _dynamic_mode and _network_existing_receiver():
                return
            var nomination:=REQUEST.from_rest(runtime,_rest,_rise_ticks,_radius,material)
            if nomination.get("status")!="NOMINATED":
                var reason: String="Busca DOM recusada: "+str(nomination.get("status"))
                if not _geometric_fallback(reason):
                    _inconclusive(reason)
                return
            if _implicit_mode:
                nomination.request["lab_implicit"]=true
            if _geometric_candidate:
                nomination.request["lab_geometric_seed"]=true
            if not runtime.hydraulic_preview_begin(nomination.request):
                if not _geometric_fallback("DOM_BEGIN_REJECTED"):
                    _inconclusive("Busca de soleira/DOM recusada")
                return
            print("HYD_LAB REST_NOMINATION scenario=",_scenario," ",nomination)
            _mode="DOM"
            _last_draw=0
            _show("Buscando soleira a partir do fundo geometrico; sem cota fixa." if _geometric_candidate else "Buscando soleira natural a partir do repouso real; sem cota fixa.")
        "DOM":
            var result: Dictionary=runtime.hydraulic_preview_result()
            if _implicit_mode:
                _implicit_frame(result,now)
                return
            if result.get("status")=="PENDING":
                var phase_changed: bool=result.get("phase")!=_last_phase
                if phase_changed:
                    _last_phase=result.get("phase","")
                    print("HYD_LAB DOM_PHASE scenario=",_scenario," phase=",_last_phase)
                # Decouple actual native work from debug mesh refresh.
                # Never truncate; the final profile is always redrawn exactly.
                if phase_changed or now-_last_draw>=(250 if _last_total>10000 else 100):
                    _last_draw=now
                    var live: Dictionary={}
                    if _last_phase=="DISCOVERY" or phase_changed:
                        live=runtime._hydraulic_preview.lab_discovery_cells()
                    if live.get("status")=="OBSERVED_CELLS" and not live.get("authorized",true) and not live.get("certified",true) and live.get("revision")==_launch_revision and live.get("generation")==_launch_generation:
                        var cells: PackedInt32Array=live.cells
                        var stride:=int(live.get("cell_stride",4))
                        if stride not in [4,5,6] or live.get("truncated",true) or cells.size()!=int(live.get("total",-1))*stride:
                            _inconclusive("DOM: visualizacao incompleta")
                            return
                        var rendered: PackedInt32Array=live.get("render_boxes",cells)
                        var render_stride:=int(live.get("render_stride",stride))
                        if not cells.is_empty() and (cells!=_last_cells or stride!=_last_stride) and _draw_cells(rendered,render_stride):
                            _last_cells=cells
                            _last_stride=stride
                            _cell_snapshots+=1
                            var admitted:=int(live.get("admitted_columns",live.total))
                            if admitted!=_last_total:
                                _cell_changes+=1
                            _dom_progress=_cell_changes>=2 or (_last_stride in [5,6] and _cell_changes>=1)
                            _last_total=admitted
                            print("HYD_LAB DOM_CELLS scenario=",_scenario," admitted=",_last_total," visible=",rendered.size()/render_stride," truncated=",live.truncated)
                    if _last_phase=="LAB_RIM_SURVEY":
                        var survey: Dictionary=result.get("survey_progress",{})
                        _draw_surface_scout(survey.get("descent_path",PackedVector3Array()))
                        _show("Scout de superficie (roxo): %d m explorados | %d colunas | %d blocos SDF | camera livre"%[int(survey.get("radius",0)),int(survey.get("columns",0)),int(survey.get("tiles",0))])
                    else:
                        _show(("DOM 12.5 cm: %s | %d colunas | %d linhas de perimetro" if _last_stride==6 else "DOM: %s | %d celulas admitidas | %d visiveis")%[_last_phase,maxi(0,_last_total),_cubes.multimesh.instance_count if is_instance_valid(_cubes.multimesh) else 0])
                return
            _dom_progress=_cell_changes>=2 or (_last_stride in [5,6] and _cell_changes>=1)
            print("HYD_LAB DOM_PROGRESS ", "PASS" if _dom_progress else "INCONCLUSIVE"," scenario=",_scenario," snapshots=",_cell_snapshots," distinct_counts=",_cell_changes)
            var source: Dictionary=result.get("source",{})
            print("HYD_LAB DOM_SEARCH_METRICS scenario=",_scenario," capture=",source.get("discovery_capture_policy","NONE")," work=",source.get("discovery_work",{})," capture_wait_us=",source.get("capture_wait_us",0))
            _draw_surface_scout(source.get("rim_survey",{}).get("descent_path",PackedVector3Array()))
            print("HYD_LAB DOM_PROFILE_DIAGNOSTIC scenario=",_scenario," status=",result.get("status")," stop_phase=",result.get("stop_phase")," growth_leaves=",source.get("growth",{}).get("leaves")," profile=",source.get("profile_diagnostic",{}))
            var profile: Dictionary=source.get("profile",{})
            var cells: PackedInt32Array=profile.get("cells",PackedInt32Array())
            var stride:=int(profile.get("cell_stride",4))
            var rendered: PackedInt32Array=profile.get("render_boxes",cells)
            var render_stride:=int(profile.get("render_stride",stride))
            if result.get("status")!="INCONCLUSIVE" or profile.get("status")!="OBSERVED_PROFILE" or result.get("authorized",true) or result.get("certified",true) or cells.size()!=int(source.get("growth",{}).get("leaves",-1))*stride or not _draw_cells(rendered,render_stride):
                _inconclusive("DOM: "+str(result.get("status"))+" / "+str(source.get("discovery_failure",{}).get("resource_reason",source.get("level_failure",{}).get("resource_reason",source.get("rim_join_reason",source.get("rim_survey",{}).get("reason","sem perfil utilizavel"))))))
                print("HYD_LAB RIM_DIAGNOSTIC scenario=",_scenario," survey=",source.get("rim_survey",{})," join=",source.get("rim_join_reason")," growth=",source.get("discovery_failure",{})," level=",source.get("level_failure",{})," envelope=",source.get("required_envelope",{}))
                return
            if stride==6 and not _dom_progress:
                # The native search can finish between render frames. The
                # final exact profile is still visible, not a live animation.
                print("HYD_LAB SURFACE_COMPLETED_BETWEEN_FRAMES")
            _dom_final=true
            _surface_relocated=source.get("seed_provenance") in ["OBSERVED_SUBLEVEL_DESCENT_FROM_ACTUAL_REST","OBSERVED_SUBLEVEL_DESCENT_FROM_GEOMETRIC_SEED"]
            if _surface_relocated:
                print("HYD_LAB SURFACE_SEED observed_only=true physical_rest_at_seed=false")
            print("HYD_LAB DOM_FINAL PASS scenario=",_scenario," capacity_ml=",profile.get("capacity_ml")," cells=",cells.size()/stride," render_boxes=",rendered.size()/render_stride," containment_certified=false")
            _mode="PRONTO"
            _report()
            if not _begin_fill(result):
                print("HYD_LAB RIM_DIAGNOSTIC scenario=",_scenario," survey=",source.get("rim_survey",{})," join=",source.get("rim_join_reason"))
                _inconclusive("Sem soleira local unida ao DOM: "+str(source.get("rim_join_reason","perfil preservado")))
                return
            _fill_hud()
        "IMPLICIT_ADAPTIVE_DRAIN":
            if now>_deadline:
                _inconclusive("Boca: liberacao da pesquisa anterior expirou")
            elif runtime.hydraulic_preview_idle() and runtime.geometry_query.ordered_idle() and not is_instance_valid(runtime._hybrid_job):
                _start_inspection(true)
        "IMPLICIT_ADAPTIVE_SCAN":
            _adaptive_advance(now)
        "IMPLICIT_SOBRECARGA":
            _advance_surcharge(now)
        "IMPLICIT_BACKWATER":
            _advance_backwater(now)
        "IMPLICIT_DYNAMIC":
            _advance_dynamic(now)
        "IMPLICIT_DYNAMIC_FRONTIER":
            if now>=_dynamic_hold:
                _launch_dynamic_frontier(now)
        "IMPLICIT_FINAL_DRAW":
            _draw_implicit_final()
        "IMPLICIT_PRONTO","IMPLICIT_ENCHENDO","IMPLICIT_PAUSADO","IMPLICIT_BOCA_PAUSADA","IMPLICIT_LIMITE","IMPLICIT_FLUXO","IMPLICIT_FLUXO_PAUSADO","IMPLICIT_DESTINO_CHEIO":
            _advance_implicit_fill(now)
        "PRONTO","ENCHENDO","PAUSADO","BOCA_PAUSADA","LIMITE_OBSERVADO":
            _advance_fill(now)
        "DRENAR":
            if runtime.hydraulic_preview_idle() and runtime.geometry_query.ordered_idle() and not is_instance_valid(runtime._hybrid_job):
                _report()
                original_camera.make_current()
                inspection.queue_free()
                inspection=null
                _unlock_player()
                Input.mouse_mode=Input.MOUSE_MODE_CAPTURED
                _mode="EXPLORAR"
                _show("Explore e lance outro Scout com F9.")

# Live provisional shell: native geometry is exported in bounded append-only
# pages. The final plane appears only after the complete capture/profile.
# Wall-time residence in each candidate phase; not a claim of CPU time.
func _auto_dom_timing(next: String,now: int) -> void:
    if not is_instance_valid(_auto) or _auto_key.x<0 or next==_auto_dom_phase:
        return
    if not _auto_dom_phase.is_empty():
        print("HYD_LAB AUTO_DOM_TIMING basin=",_auto_key.x+1," port=",_auto_key.y+1," phase=",_auto_dom_phase," elapsed_ms=",now-_auto_dom_phase_ms," tick_from=",_auto_dom_phase_tick," tick_to=",_auto.ledger.tick," next=",next)
    _auto_dom_phase=next if next not in ["FINISHED","CLOSE"] else ""
    _auto_dom_phase_ms=now
    _auto_dom_phase_tick=_auto.ledger.tick

func _implicit_frame(result: Dictionary,now: int) -> void:
    if not is_instance_valid(_implicit_view):
        _inconclusive("Visual implicito indisponivel",true)
        return
    if result.get("status")=="PENDING":
        if _auto_mode and _geometric_candidate and is_instance_valid(_auto) and _auto_key.x>=0 and result.has("observed_rim") and not _retained_reuse_checked:
            _retained_reuse_checked=true
            if _auto.reuse_retained_dom(_auto_key,_overflow_plan,_implicit_route,_rest,result.observed_rim,result.observed_dom_seed):
                runtime.hydraulic_preview_cancel()
                _auto_finish_candidate()
                return
        var phase:=str(result.get("phase",""))
        _auto_dom_timing(phase,now)
        if phase!=_last_phase:
            _last_phase=phase
            print("HYD_LAB DOM_PHASE scenario=",_scenario," phase=",phase)
        if phase=="LAB_IMPLICIT_MOUTHS":
            _show("Perfil definido; inventariando bocas na margem, sem preencher cubos.")
            return
        if phase=="LAB_RIM_SURVEY":
            if now-_last_draw>=100:
                _last_draw=now
                var survey: Dictionary=result.get("survey_progress",{})
                _draw_surface_scout(survey.get("descent_path",PackedVector3Array()))
                _show(("FUSAO: buscando nova soleira conjunta" if _implicit_merge_search else "Buscando cota de escape")+": %d m | %d colunas"%[int(survey.get("radius",0)),int(survey.get("columns",0))])
            return
        if now-_last_draw<80:
            return
        _last_draw=now
        var page: Dictionary=runtime._hydraulic_preview.lab_implicit_geometry(_implicit_cursor)
        if page.get("status")=="OBSERVED_GEOMETRY":
            var shell: PackedVector3Array=page.get("shell",PackedVector3Array())
            if page.get("authorized",true) or page.get("certified",true) or page.get("revision")!=_launch_revision or page.get("generation")!=_launch_generation or page.get("cursor")!=_implicit_cursor+shell.size() or not _implicit_view.append_shell(shell):
                _inconclusive("Pagina visual invalida",true)
                return
            _implicit_cursor=int(page.cursor)
            if not shell.is_empty():
                _cell_snapshots+=1
                _cell_changes+=1
                _dom_progress=true
            _last_total=int(page.parts)
            var stats: Dictionary=result.get("implicit_progress",{})
            _show("Busca: %.2f m | cota candidata %.2f m\n%d blocos SDF | %d fragmentos | %d triangulos"%[float(page.level_m),float(page.ceiling_ticks)/16.0,int(stats.get("roots",0)),_last_total,int(_implicit_cursor/3.0)])
        return
    var source: Dictionary=result.get("source",{})
    var profile: Dictionary=source.get("profile",{})
    var geometry: Dictionary=source.get("implicit_geometry",{})
    print("HYD_LAB DOM_SEARCH_METRICS scenario=",_scenario," capture=",source.get("discovery_capture_policy","NONE")," work=",source.get("discovery_work",{}))
    print("HYD_LAB IMPLICIT_PROFILE_DIAGNOSTIC scenario=",_scenario," profile=",source.get("profile_diagnostic",{})," mouth=",source.get("mouth_diagnostic",{}))
    if result.get("status")!="INCONCLUSIVE" or result.get("decision")!="IMPLICIT_PROFILE_ONLY_TRIAL_CEILING" or result.get("authorized",true) or result.get("certified",true) or result.get("transfer_authorized",true) or not result.get("proof_retired",false) or profile.get("status")!="OBSERVED_PROFILE" or not profile.get("implicit_sdf",false) or profile.get("revision")!=_launch_revision or profile.get("generation")!=_launch_generation or profile.get("parts")!=geometry.get("parts") or profile.get("ceiling_ticks")!=geometry.get("ceiling_ticks"):
        var reason: String="DOM implicito: "+str(result.get("status"))+" / "+str(source.get("rim_join_reason",source.get("rim_survey",{}).get("reason","sem perfil")))
        if _implicit_merge_search and _epoch_current() and not result.get("authorized",true) and not result.get("certified",true) and not result.get("transfer_authorized",true):
            _pause_merge(reason)
        elif _implicit_receiver and not _overflow_plan.is_empty() and _epoch_current() and not result.get("authorized",true) and not result.get("certified",true) and not result.get("transfer_authorized",true):
            _pause_overflow(reason)
        else:
            _inconclusive(reason)
        return
    _implicit_final_shell=geometry.get("shell",PackedVector3Array())
    _implicit_final_top=geometry.get("top",PackedVector3Array())
    _implicit_final_ceiling=int(profile.ceiling_ticks)
    _implicit_final_capacity=int(profile.capacity_ml)
    _implicit_current_model=source.get("water_model")
    _implicit_current_mouth=source.get("lab_rim_witness",{})
    if _network:
        var inventory: Dictionary=source.get("lab_mouth_inventory",{})
        _network_current=inventory.get("mouths",[]).duplicate(true)
        _network_partial=inventory.get("partial",true)
        if _network_current.is_empty() and not _implicit_current_mouth.is_empty():
            _network_current=[_implicit_current_mouth]
        print("HYD_LAB NETWORK_MOUTHS scenario=",_scenario," count=",_network_current.size()," samples=",inventory.get("samples",0)," crest_samples=",inventory.get("crest_samples",0)," partial=",_network_partial," certified=false")
    if _geometric_candidate and source.get("seed_provenance") not in ["GEOMETRIC_SEED","OBSERVED_SUBLEVEL_DESCENT_FROM_GEOMETRIC_SEED"]:
        _inconclusive("DOM: proveniencia geometrica ausente",true)
        return
    if not is_instance_valid(_implicit_current_model):
        if not _geometric_fallback("DOM_MODEL_UNAVAILABLE"):
            _inconclusive("Modelo de agua implicito indisponivel",true)
        return
    _implicit_control_seed=null
    if _geometric_candidate:
        var dom_seed: Variant=source.get("implicit_dom_seed")
        if typeof(dom_seed)!=TYPE_VECTOR3 or not Vector3(dom_seed).is_finite() or not _implicit_current_model.water_contains(_launch_revision,_launch_generation,dom_seed):
            if not _geometric_fallback("DOM_CONTROL_SEED_UNAVAILABLE"):
                _auto_abort("DOM_CONTROL_SEED_UNAVAILABLE")
            return
        _implicit_control_seed=dom_seed
        if _auto_mode and _implicit_receiver and not _implicit_current_model.water_contains(_launch_revision,_launch_generation,_rest):
            var joined:=OVERFLOW.geometric_dom_tail(_implicit_route,_rest,source.get("rim_survey",{}),dom_seed,_implicit_current_model,_auto.nodes[_auto_key.x].model,_launch_revision,_launch_generation)
            if not joined.is_empty():
                var old_rest:=_rest
                _implicit_route=joined
                _rest=joined[-1]
                _implicit_route_steps=joined.size()-1
                _implicit_route_length=0.0
                for k in range(1,joined.size()):
                    _implicit_route_length+=joined[k-1].distance_to(joined[k])
                print("HYD_LAB GEOMETRIC_DOM_TAIL PASS old_rest=",old_rest," receiver_rest=",_rest," points=",joined.size()," physical_route=false")
            else:
                print("HYD_LAB GEOMETRIC_DOM_TAIL INCONCLUSIVE reason=DESCENT_CONNECTION_NOT_OBSERVED rest=",_rest," native_seed=",dom_seed)
    if _auto_mode:
        var survey_receipt: Dictionary=source.get("rim_survey",{})
        print("HYD_LAB AUTO_CANDIDATE_RIM rest=",_rest," scout_method=","GEOMETRIC" if _geometric_candidate else "GRAVITY"," cap_m=",float(_implicit_final_ceiling)/16.0," survey_crest=",survey_receipt.get("crest",Vector3.INF)," survey_downstream=",survey_receipt.get("downstream",Vector3.INF)," mouth_count=",_network_current.size()," partial=",_network_partial," minimum_proven=false")
        for i in _network_current.size():
            var mouth: Dictionary=_network_current[i]
            print("HYD_LAB AUTO_CANDIDATE_MOUTH index=",i+1," crest=",mouth.get("position",Vector3.INF)," approach=",mouth.get("approach",Vector3.INF)," downstream=",mouth.get("downstream",Vector3.INF)," activation_ticks=",mouth.get("activation_ticks",-1)," provisional=true")
    _last_total=int(profile.parts)
    _surface_relocated=source.get("seed_provenance") in ["OBSERVED_SUBLEVEL_DESCENT_FROM_ACTUAL_REST","OBSERVED_SUBLEVEL_DESCENT_FROM_GEOMETRIC_SEED"]
    _draw_surface_scout(source.get("rim_survey",{}).get("descent_path",PackedVector3Array()))
    # Distinct marker for the terrain survey's candidate. Only the joined
    # local rim witness can pause fill and launch the overflow Scout.
    var survey: Dictionary=source.get("rim_survey",{})
    if typeof(survey.get("crest"))==TYPE_VECTOR3:
        _selected_material=_material_for(Color(1.0,0.58,0.09))
        _selected_mark=MeshInstance3D.new()
        var sphere:=SphereMesh.new()
        sphere.radius=0.18
        sphere.height=0.36
        _selected_mark.mesh=sphere
        _selected_mark.material_override=_selected_material
        runtime.terrain.add_child(_selected_mark)
        _selected_mark.position=survey.crest
    if _implicit_cursor>_implicit_final_shell.size() or _implicit_final_capacity<=0:
        _inconclusive("DOM implicito: perfil inconsistente",true)
        return
    _mode="IMPLICIT_FINAL_DRAW"
    _show("Perfil observado; finalizando a malha externa.")

func _draw_implicit_final() -> void:
    if _implicit_cursor<_implicit_final_shell.size():
        var end:=mini(_implicit_final_shell.size(),_implicit_cursor+IMPLICIT_VIEW.CHUNK_VERTICES)
        if not _implicit_view.append_shell(_implicit_final_shell.slice(_implicit_cursor,end)):
            _inconclusive("Malha final invalida",true)
            return
        _implicit_cursor=end
        return
    if _implicit_view.top_count<_implicit_final_top.size():
        var start: int=_implicit_view.top_count
        var end:=mini(_implicit_final_top.size(),start+IMPLICIT_VIEW.CHUNK_VERTICES)
        if not _implicit_view.append_top(_implicit_final_top.slice(start,end),_implicit_final_ceiling):
            _inconclusive("Recorte final invalido",true)
        return
    if _implicit_view.top_count==0:
        _inconclusive("Recorte final vazio",true)
        return
    _dom_final=true
    _mode="IMPLICIT_PRONTO"
    _show("%.3f L | cota %.3f m | %d fragmentos"%[float(_implicit_final_capacity)/1000.0,float(_implicit_final_ceiling)/16.0,_last_total])
    print("HYD_LAB IMPLICIT_FINAL PASS scenario=",_scenario," capacity_ml=",_implicit_final_capacity," parts=",_last_total," shell_triangles=",int(_implicit_view.shell_count/3.0)," top_triangles=",int(_implicit_view.top_count/3.0)," live_pages=",_cell_snapshots," containment_certified=false")
    if _local_mode:
        _local_reference=_implicit_final_top.duplicate()
        _local_bounds=AABB(_local_reference[0],Vector3.ZERO)
        for v in _local_reference:
            _local_bounds=_local_bounds.expand(v)
        # Include the entire observed vertical shell, not only the cap.
        for v in _implicit_final_shell:
            _local_bounds=_local_bounds.expand(v)
    _implicit_final_shell=PackedVector3Array()
    _implicit_final_top=PackedVector3Array()
    if _adaptive_mode:
        _adaptive_ready()
        return
    if _dynamic_mode and _implicit_receiver:
        _dynamic_receiver_ready(Time.get_ticks_msec())
        return
    if _implicit_merge_search:
        _commit_implicit_merge()
        return
    if not _implicit_receiver:
        _report()
    _implicit_fill_ready()

# Separate read-only real-world mouth lab. It never creates an above-crest
# water account or transfers a trial discharge into a reservoir.
func _adaptive_ready() -> void:
    if not _no_authority() or not _epoch_current() or not ((_rest_observed and _dynamics_observed) or (_auto_mode and _implicit_receiver and _geometric_candidate)):
        _inconclusive("Boca: observacao da bacia incompleta",true)
        return
    _adaptive_mouths.clear()
    for mouth: Dictionary in _network_current:
        if mouth.get("status")=="OBSERVED_LOCAL_RIM" and mouth.get("revision")==_launch_revision and mouth.get("generation")==_launch_generation:
            _adaptive_mouths.append(mouth.duplicate(true))
    if _adaptive_mouths.is_empty() and not _auto_mode:
        _inconclusive("Nenhuma soleira local observada; tente outra bacia.")
        return
    print("HYD_LAB ADAPTIVE_INVENTORY scenario=",_scenario," mouths=",_adaptive_mouths.size()," partial=",_network_partial," revision=",_launch_revision," generation=",_launch_generation)
    if _auto_mode:
        _auto_admit()
        return
    if _variable_mode:
        var profile: Dictionary=_implicit_current_model.storage_profile(_launch_revision,_launch_generation)
        _storage_initial=roundi(float(profile.get("capacity_ml",0))*0.85)
        _variable=VARIABLE.new()
        if not _variable.open(runtime.geometry_query,profile,_adaptive_mouths,_rest,_storage_initial,_implicit_current_model):
            _inconclusive("Descarga: "+_variable.reason,true)
            return
        _variable.source_lps=1000.0
        _adaptive_index=0
        _adaptive_job=_variable.jobs[0]
        _local_water=MeshInstance3D.new()
        var water_mat:=_material_for(STORAGE_CONTROL.CURRENT_COLOR)
        water_mat.no_depth_test=false
        water_mat.cull_mode=BaseMaterial3D.CULL_DISABLED
        _local_water.material_override=water_mat
        runtime.terrain.add_child(_local_water)
        var section: Dictionary=_implicit_current_model.storage_section(_launch_revision,_launch_generation,_variable.level())
        if section.get("status")!="OBSERVED_STORAGE_SECTION" or not STORAGE_CONTROL.commit_surface(_local_water,section.get("vertices",PackedVector3Array()),_storage_initial):
            _inconclusive("Descarga: superficie inicial indisponivel",true)
            return
        _show_cubes=false
        _implicit_view.set_search_visible(false)
        _variable_select()
        _mode="IMPLICIT_ADAPTIVE_SCAN"
        return
    if _local_mode:
        # Start at the actual nominated sill, not an unmeasured head. The
        # next + tests the new bank extent at absolute H + 25 cm.
        _local_level=float(_adaptive_mouths[0].position.y)
        if _storage_mode:
            var profile: Dictionary=_implicit_current_model.storage_profile(_launch_revision,_launch_generation)
            _storage_control=STORAGE_CONTROL.new()
            _storage_initial=roundi(float(profile.get("capacity_ml",0))*0.85)
            if not _storage_control.open(profile,_storage_initial):
                _inconclusive("Estoque: curva nativa inicial indisponivel",true)
                return
            _local_level=_storage_control.level()
            print("HYD_LAB STORAGE_READY PASS scenario=",_scenario," revision=",_launch_revision," capacity_ml=",profile.capacity_ml," initial_ml=",_storage_initial," level_m=",_local_level," parts=",profile.parts," floor_ticks=",profile.floor_ticks," hydraulic_anchor=",profile.hydraulic_anchor)
        _local_initial_auto=true
        # Retire the visible volumetric discovery shell and old top before
        # presenting the single water plane. C can deliberately show it.
        _show_cubes=false
        _implicit_view.set_search_visible(false)
        _local_select(0)
    else:
        _adaptive_select(0)

# Local edit boundary experiment. The original native DOM is retired only
# as an *authority*; the immutable drawn footprint remains a reference.
# No old native profile is passed off as current after any terrain edit.
func _local_anchor_visual(state: String,center: Vector3=Vector3.INF) -> void:
    if _adaptive_mouths.is_empty() or _adaptive_index>=_adaptive_mouths.size():
        return
    var anchor: Vector3=_adaptive_mouths[_adaptive_index].position
    var job: RefCounted=_local_jobs.get(_adaptive_index)
    if is_instance_valid(job):
        anchor=job.anchor_position()
    var base:=center if center.is_finite() else anchor
    if not is_instance_valid(_selected_mark):
        _selected_material=_material_for(Color(1.0,0.58,0.09))
        _selected_mark=MeshInstance3D.new()
        var sphere:=SphereMesh.new()
        sphere.radius=0.20
        sphere.height=0.40
        _selected_mark.mesh=sphere
        _selected_mark.material_override=_selected_material
        runtime.terrain.add_child(_selected_mark)
    _selected_material.no_depth_test=true
    _selected_material.albedo_color=Color(1.0,0.08,0.04) if state=="MEDIDA" else Color(1.0,0.58,0.09)
    _selected_mark.position=base+Vector3.UP*0.20
    _selected_mark.visible=true
    if not is_instance_valid(_local_label):
        _local_label=Label3D.new()
        _local_label.billboard=BaseMaterial3D.BILLBOARD_ENABLED
        _local_label.no_depth_test=true
        _local_label.font_size=36
        _local_label.pixel_size=0.0075
        _local_label.outline_size=8
        runtime.terrain.add_child(_local_label)
    _local_label.position=base+Vector3.UP*0.80
    _local_label.text="Boca %d/%d | %s"%[_adaptive_index+1,_adaptive_mouths.size(),state]
    _local_label.modulate=_selected_material.albedo_color
    _local_label.visible=true

func _local_select(index: int) -> void:
    if _adaptive_mouths.is_empty() or runtime.geo7_observation_generation()<=0:
        return
    _adaptive_index=index
    _local_anchor_visual("CANDIDATA")
    _local_before={}
    _local_control_before={}
    _adaptive_last={}
    _local_events.clear()
    _adaptive_clear_mesh()
    var revision: int=runtime.geometry_query.revision
    var generation: int=runtime.geo7_observation_generation()
    _adaptive_job=_local_jobs.get(index)
    if is_instance_valid(_adaptive_job):
        # An inactive mouth's edit history may be incomplete. Recapture its
        # section on a new epoch, preserving the already locked geometry.
        if not _adaptive_job.current():
            _adaptive_job.apply_epoch(revision,generation,[])
    else:
        _adaptive_job=LOCAL_MOUTH.new()
        if not _adaptive_job.open_anchor(runtime.geometry_query,_adaptive_mouths[index],revision,generation,true):
            _adaptive_job=null
            _mode="IMPLICIT_ADAPTIVE_UNAVAILABLE"
            _show("Boca local indisponivel; R remede ou N outra.")
            return
        _local_jobs[index]=_adaptive_job
    _local_request()

func _local_request() -> void:
    _adaptive_clear_mesh()
    _local_anchor_visual("MEDINDO")
    _adaptive_last={}
    _local_last_tick=0
    _local_draw_water()
    if is_instance_valid(_adaptive_job) and _adaptive_job.request_absolute(_storage_measure_level()):
        _mode="IMPLICIT_ADAPTIVE_SCAN"
        var state: Dictionary=_adaptive_job.result()
        _local_anchor_visual("MEDINDO" if state.anchor_locked else "AJUSTANDO CORTE")
        _show("Boca %d/%d | nivel %.3f m | %s..."%[_adaptive_index+1,_adaptive_mouths.size(),_local_level,"medindo secao local" if state.anchor_locked else "ajustando o corte na soleira"])
    else:
        _mode="IMPLICIT_ADAPTIVE_UNAVAILABLE"
        _local_anchor_visual("PENDENTE")
        _show("Boca %d/%d | nivel %.3f m | secao sem epoca valida; descarga suspensa."%[_adaptive_index+1,_adaptive_mouths.size(),_local_level])

func _storage_measure_level() -> float:
    return float(_storage_control.profile.ceiling_ticks)/16.0 if _storage_mode and is_instance_valid(_storage_control) else _local_level

func _storage_mark_pending() -> void:
    var retained:=STORAGE_CONTROL.surface_reference(_local_water,true)
    _local_water_kind="ULTIMA SUPERFICIE VALIDADA (referencia)"
    if not _storage_visual_pending:
        print("HYD_LAB STORAGE_SURFACE_PENDING scenario=",_scenario," revision=",runtime.geometry_query.revision," reference_visible=",retained," dark_blue_retained=",retained," stock_ml=",_storage_control.stock_ml if is_instance_valid(_storage_control) else 0)
    _storage_visual_pending=true

func _local_draw_water() -> void:
    if _local_reference.is_empty():
        return
    var vertices:=_local_reference.duplicate()
    _local_water_kind="PLANO FIXO (margem de referencia)"
    # Native section only below original cap, only while original epoch
    # is still current. No stale native storage model after terrain edit.
    if not _storage_mode and _epoch_current() and is_instance_valid(_implicit_current_model) and _local_level<=float(_implicit_final_ceiling)/16.0:
        var section: Dictionary=_implicit_current_model.water_section(_launch_revision,_launch_generation,_local_level)
        if section.get("status")=="OBSERVED_WATER_SECTION" and not section.get("authorized",true) and not section.get("certified",true) and section.get("revision")==_launch_revision and section.get("generation")==_launch_generation:
            vertices=section.get("vertices",PackedVector3Array())
            _local_water_kind="SECAO NATIVA"
    if _storage_mode:
        # Mouth remeasurement can request the same draw repeatedly. Keep
        # the exact already published mesh until revision or level changes.
        if not _storage_visual_pending and _storage_fault.is_empty() and is_instance_valid(_local_water) and _storage_render_revision==runtime.geometry_query.revision and _storage_render_generation==runtime.geo7_observation_generation() and _storage_render_level==_local_level:
            return
        vertices=PackedVector3Array()
        _local_water_kind="SECAO NATIVA ATUALIZADA"
        if is_instance_valid(_storage_control) and _storage_fault.is_empty():
            var current: Dictionary=_implicit_current_model.storage_section(runtime.geometry_query.revision,runtime.geo7_observation_generation(),_local_level)
            if current.get("status")=="OBSERVED_STORAGE_SECTION" and current.get("revision")==runtime.geometry_query.revision and current.get("generation")==runtime.geo7_observation_generation():
                vertices=current.vertices
            else:
                _storage_mark_pending()
                return
        else:
            _storage_mark_pending()
            return
    else:
        vertices=LOCAL_MOUTH.flat_preview(vertices,_local_level)
    if _storage_mode:
        if not is_instance_valid(_local_water):
            _local_water=MeshInstance3D.new()
            var storage_mat:=_material_for(STORAGE_CONTROL.CURRENT_COLOR)
            storage_mat.no_depth_test=false
            storage_mat.cull_mode=BaseMaterial3D.CULL_DISABLED
            _local_water.material_override=storage_mat
            _local_water.visible=false
            runtime.terrain.add_child(_local_water)
        if not STORAGE_CONTROL.commit_surface(_local_water,vertices,_storage_control.stock_ml):
            _storage_mark_pending()
            return
        if _storage_visual_pending:
            print("HYD_LAB STORAGE_SURFACE_RESTORED PASS scenario=",_scenario," revision=",runtime.geometry_query.revision," vertices=",vertices.size()," level_m=",_local_level," atomic_dark_blue=true")
        _storage_visual_pending=false
        _storage_render_revision=runtime.geometry_query.revision
        _storage_render_generation=runtime.geo7_observation_generation()
        _storage_render_level=_local_level
        return
    if vertices.is_empty():
        if is_instance_valid(_local_water):
            _local_water.visible=false
        return
    var arrays: Array=[]
    arrays.resize(Mesh.ARRAY_MAX)
    arrays[Mesh.ARRAY_VERTEX]=vertices
    var mesh:=ArrayMesh.new()
    mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays)
    if not is_instance_valid(_local_water):
        _local_water=MeshInstance3D.new()
        var mat:=_material_for(Color(0.015,0.21,0.74,1.0))
        mat.no_depth_test=false
        mat.cull_mode=BaseMaterial3D.CULL_DISABLED
        _local_water.material_override=mat
        runtime.terrain.add_child(_local_water)
    _local_water.mesh=mesh
    _local_water.visible=true

func _local_on_edit(bounds: AABB,revision: int,command: int) -> void:
    if _auto_mode and is_instance_valid(_auto):
        if _auto_key.x>=0:
            _auto_abort("UNPUBLISHED_SCOUT_EDIT_EPOCH")
        _auto.terrain_edit(bounds,revision,command)
        return
    if _variable_mode and is_instance_valid(_variable):
        if _variable.status=="READY":
            _variable_before={"stock":_variable.stock_ml,"level":_variable.level(),"section":_variable.sections[_adaptive_index].duplicate(true),"index":_adaptive_index,"revision":_variable.revision}
        _variable_hide_streams()
        _variable_equil_ticks=0
        _variable_edit_event={"bounds":bounds,"revision":revision,"command":command,"started":Time.get_ticks_msec()}
        _mode="IMPLICIT_ADAPTIVE_SCAN"
        print("HYD_LAB VARIABLE_EDIT_PENDING scenario=",_scenario," revision=",revision," stock_ml=",_variable.stock_ml," dark_blue_retained=",_local_water.visible if is_instance_valid(_local_water) else false)
        return
    if not is_instance_valid(_adaptive_job) or _local_reference.is_empty():
        return
    _local_initial_auto=false
    if _local_events.is_empty() and not _adaptive_last.is_empty():
        _local_before=_adaptive_last.duplicate(true)
    _local_events.append({"bounds":bounds,"revision":revision,"command":command})
    if _storage_mode:
        _storage_section={}
        _storage_next=0
        _storage_patch_started=Time.get_ticks_msec()
        _storage_mark_pending()
    if _local_bounds.grow(1.0).intersects(bounds.grow(1.0)):
        _local_changed_reference=true
    _local_last_tick=0
    _adaptive_clear_mesh()
    _local_anchor_visual("EDITADA")
    # The old native section must become a reference plane immediately.
    if _local_water_kind=="SECAO NATIVA":
        _local_draw_water()
    print("HYD_LAB LOCAL_EDIT_EVENT scenario=",_scenario," mouth=",_adaptive_index+1," revision=",revision," command=",command," bounds=",bounds," reference_hit=",_local_changed_reference)

func _local_frame(now: int) -> void:
    if _variable_mode:
        _variable_frame(now)
        return
    if not is_instance_valid(_adaptive_job) or not _no_authority():
        return
    var revision: int=runtime.geometry_query.revision
    var generation: int=runtime.geo7_observation_generation()
    if generation<=0:
        _local_last_tick=0
        if _storage_mode:
            _storage_mark_pending()
        _adaptive_clear_mesh()
        _local_anchor_visual("PENDENTE")
        _mode="IMPLICIT_ADAPTIVE_SCAN"
        if _local_water_kind=="SECAO NATIVA":
            _local_draw_water()
        _show(("Boca %d/%d | streaming pendente; descarga suspensa, bacia mantida."%[_adaptive_index+1,_adaptive_mouths.size()])+("\nAzul escuro mantido; geometria anterior ate validacao." if _storage_mode else ""))
        return
    if _storage_mode and not _storage_update(now,revision,generation):
        return
    if _storage_mode and _storage_control.partitioned():
        # Only the finite stock/geometry transaction is qualified here.
        # Mouth flow needs independent ownership for every wet component.
        _storage_source=false
        if not _local_events.is_empty() or not _adaptive_last.is_empty() or _mode!="IMPLICIT_ADAPTIVE_READY":
            _local_events.clear()
            _adaptive_last={}
            _adaptive_clear_mesh()
            _local_anchor_visual("VAZAO SUSPENSA")
            _mode="IMPLICIT_ADAPTIVE_READY"
        if now>=_local_hud_due:
            _local_hud_due=now+200
            var levels: PackedFloat64Array=_storage_control.profile.pool_levels_m
            var stocks: PackedInt64Array=_storage_control.profile.pool_stock_ml
            var lines: PackedStringArray=[]
            for i in mini(levels.size(),4):
                lines.append("%d: %.3f m / %.1f L"%[i+1,levels[i],float(stocks[i])/1000.0])
            _show("Rev %d | %d componentes | estoque %.1f L\n"%[revision,levels.size(),float(_storage_control.stock_ml)/1000.0]+" | ".join(lines)+"\nFonte/descarga suspensas; edicoes habilitadas.\nAzul escuro: superficies validadas; massa conservada.")
        return
    if not _adaptive_job.current() or not _local_events.is_empty():
        var had_edit:=not _local_events.is_empty()
        var policy: String=_adaptive_job.apply_epoch(revision,generation,_local_events)
        _local_events.clear()
        _local_last_tick=0
        _adaptive_last={}
        print("HYD_LAB LOCAL_INVALIDATION scenario=",_scenario," mouth=",_adaptive_index+1," revision=",revision," policy=",policy," edit=",had_edit," scout_relaunches=0")
        if policy=="UNAVAILABLE":
            _mode="IMPLICIT_ADAPTIVE_UNAVAILABLE"
            return
        if absf(float(_adaptive_job.result().level_m)-_storage_measure_level())>0.00001:
            _adaptive_job.request_absolute(_storage_measure_level())
        _mode="IMPLICIT_ADAPTIVE_SCAN"
        _adaptive_clear_mesh()
        _local_anchor_visual("MEDINDO")
        if _local_water_kind=="SECAO NATIVA" and not _epoch_current():
            _local_draw_water()
    if _mode=="IMPLICIT_ADAPTIVE_SCAN":
        if not _adaptive_job.work(24,2000):
            if now>=_local_hud_due:
                _local_hud_due=now+200
                var partial: Dictionary=_adaptive_job.result()
                _local_anchor_visual("MEDINDO" if partial.anchor_locked else "AJUSTANDO CORTE")
                _show("Boca %d/%d | nivel %.3f m | %s\n%d orientacoes testadas | vazao suspensa"%[_adaptive_index+1,_adaptive_mouths.size(),_local_level,"medindo secao" if partial.anchor_locked else "busca local do corte",partial.calibration_trials])
            return
        var section: Dictionary=_adaptive_job.result()
        if section.anchor_locked and not _local_locked_log.has(_adaptive_index):
            _local_locked_log[_adaptive_index]=true
            print("HYD_LAB LOCAL_CUT_LOCKED PASS scenario=",_scenario," mouth=",_adaptive_index+1," nomination=",section.nomination," anchor=",section.anchor," forward=",section.forward," normal=",section.normal," calibration=",section.calibration," trials=",section.calibration_trials," revision=",revision)
        var q: Dictionary=_adaptive_job.wet_estimate()
        if _storage_mode and q.status=="OBSERVED_LOCAL_ESTIMATE":
            _storage_section=section.duplicate(true)
            _local_draw_water()
            q=STORAGE_CONTROL.rate(_storage_section,_local_level)
            q["head_m"]=_local_level-float(section.sill_m)
        if q.status!="OBSERVED_LOCAL_ESTIMATE" or not _adaptive_visual(section,q):
            _mode="IMPLICIT_ADAPTIVE_UNAVAILABLE"
            _adaptive_clear_mesh()
            _local_anchor_visual("INCONCLUSIVA",section.get("center_observed",Vector3.INF))
            print("HYD_LAB LOCAL_SECTION_INCONCLUSIVE scenario=",_scenario," mouth=",_adaptive_index+1," revision=",revision," generation=",generation," anchor=",section.anchor," level_m=",_local_level," reason=",section.reason," column_xz=",section.column_failure," capture_origin=",section.capture_failure," capture_size=",section.capture_size," left_span_m=",section.left_span_m," right_span_m=",section.right_span_m," reads=",section.new_reads," anchor_locked=",section.anchor_locked," trials=",section.calibration_trials," unknown_columns=",section.calibration_unknown)
            # Before any initial measured outlet/control/brush action,
            # try the next already nominated mouth. Never rotate or move
            # a measured cut to make a later edit appear successful.
            if _local_initial_auto and _adaptive_index+1<mini(3,_adaptive_mouths.size()) and section.reason in ["NO_LOCAL_SADDLE_CUT","NO_DRY_BANK_WITHIN_LOCAL_32M","SECTION_SPLIT_NEEDS_TOPOLOGY"]:
                var next:=_adaptive_index+1
                if not _storage_mode:
                    _local_level=float(_adaptive_mouths[next].position.y)
                print("HYD_LAB LOCAL_INITIAL_FALLBACK scenario=",_scenario," rejected_mouth=",_adaptive_index+1," next_mouth=",next+1," reason=",section.reason," initial_level=",_local_level)
                _local_select(next)
                return
            _local_initial_auto=false
            _show("Boca %d/%d | nivel %.3f m | vazao suspensa\n%s | %.2f / %.2f m observados\n%s | R remede; N outra boca."%[_adaptive_index+1,_adaptive_mouths.size(),_local_level,str(section.reason),section.left_span_m,section.right_span_m,_local_water_kind])
            return
        _local_initial_auto=false
        var previous:=_local_before
        _adaptive_last={"revision":revision,"generation":generation,"crest":section.crest,"anchor":section.anchor,"normal":section.normal,"level":_local_level,"sill":section.sill_m,"q":q.free_lps,"width":q.width_m,"area":q.area_m2}
        _local_anchor_visual("MEDIDA",section.crest)
        print("HYD_LAB LOCAL_SECTION PASS scenario=",_scenario," mouth=",_adaptive_index+1," revision=",revision," anchor=",section.anchor," sill_m=",section.sill_m," level_m=",_local_level," width_m=",q.width_m," area_m2=",q.area_m2," q_lps=",q.free_lps," reads=",section.new_reads)
        if not previous.is_empty() and revision>int(previous.revision) and previous.anchor==section.anchor and previous.normal==section.normal and absf(previous.level-_local_level)<0.00001:
            var changed: bool=absf(previous.sill-section.sill_m)>0.001 or absf(previous.width-q.width_m)>0.001 or absf(previous.area-q.area_m2)>0.0001
            if changed:
                _local_receipt=true
                print("HYD_LAB LOCAL_EDIT_SECTION PASS scenario=",_scenario," mouth=",_adaptive_index+1," old_revision=",previous.revision," revision=",revision," anchor=",section.anchor," old_sill=",previous.sill," sill=",section.sill_m," level_m=",_local_level," old_q=",previous.q," new_q=",q.free_lps," same_level=true same_anchor=true scout_relaunches=0")
            _local_before={}
        if not _local_control_before.is_empty():
            var old:=_local_control_before
            if old.revision==revision and old.generation==generation and old.anchor==section.anchor and old.level!=_local_level and absf(q.free_lps-old.q)>0.001 and (q.free_lps-old.q)*(_local_level-old.level)>0.0:
                _local_rate_step=true
                print("HYD_LAB LOCAL_LEVEL_RESPONSE PASS scenario=",_scenario," mouth=",_adaptive_index+1," revision=",revision," old_level=",old.level," level=",_local_level," old_q=",old.q," new_q=",q.free_lps)
            _local_control_before={}
        _mode="IMPLICIT_ADAPTIVE_READY"
    if _mode!="IMPLICIT_ADAPTIVE_READY" or _adaptive_last.is_empty():
        _local_last_tick=0
        return
    if _storage_mode:
        _storage_tick(now)
        return
    if _local_running and _local_last_tick>0:
        # Maintained-level boundary: an ideal supply replaces exactly the
        # counted export. No native water stock or receiver is invented.
        var amount:=_local_remainder+float(_adaptive_last.q)*minf(float(now-_local_last_tick),100.0)
        var whole:=floori(amount)
        _local_export_ml+=whole
        _local_remainder=amount-float(whole)
    _local_last_tick=now
    if now>=_local_hud_due:
        _local_hud_due=now+200
        _show("Bacia %d | boca %d/%d | rev %d | nivel %.3f m\nSoleira %.3f m | carga %.3f m | largura %.3f m | area %.3f m2\nVazao livre estimada %.2f L/s | %s | exportado %.1f L\n%s; sem estoque fisico, destino infinito."%[_scenario,_adaptive_index+1,_adaptive_mouths.size(),revision,_local_level,_adaptive_last.sill,_local_level-_adaptive_last.sill,_adaptive_last.width,_adaptive_last.area,_adaptive_last.q,"ativa" if _local_running else "pausada",float(_local_export_ml)/1000.0,_local_water_kind+(" | referencia editada" if _local_changed_reference else "")])

func _storage_update(now: int,revision: int,generation: int) -> bool:
    if not is_instance_valid(_storage_control):
        return false
    if _storage_fault.is_empty() and generation!=int(_storage_control.profile.generation):
        _storage_fault="STREAMING_EPOCH_CHANGED"
    if _storage_fault.is_empty() and revision!=int(_storage_control.profile.revision):
        if _local_events.size()!=1 or int(_local_events[0].revision)!=revision:
            _storage_fault="EDIT_HISTORY_GAP"
        else:
            var old_level: float=_storage_control.level()
            var stock: int=_storage_control.stock_ml
            var receipt: Dictionary=STORAGE_CONTROL.patch_model(_implicit_current_model,runtime.geometry_query,_storage_control.profile,_local_events[0],generation,stock)
            if receipt.status=="PENDING" and now-_storage_patch_started<5000:
                if receipt.get("reason")=="RECONCILE_EXPAND":
                    print("HYD_LAB STORAGE_RECONCILE_EXPAND scenario=",_scenario," revision=",revision," frontier=",receipt.frontier," attempt=",receipt.expansions," origin=",receipt.next_origin," size=",receipt.next_size," lower_growth=",receipt.get("lower_growth",false))
                elif receipt.get("reason")=="LOWER_ENVELOPE_SLAB_REQUIRED":
                    print("HYD_LAB STORAGE_LOWER_SLAB_REQUEST scenario=",_scenario," revision=",revision," origin=",receipt.slab_origin," size=",receipt.slab_size)
                _show("Reconciliando regiao editada; estoque mantido %.1f L.\nAzul escuro mantido; geometria anterior ate validacao."%(float(stock)/1000.0))
                return false
            if receipt.status!="PATCHED":
                _storage_fault=str(receipt.get("reason",receipt.status))
                print("HYD_LAB STORAGE_PATCH_INCONCLUSIVE scenario=",_scenario," revision=",revision," bounds=",_local_events[0].bounds," receipt=",receipt)
            else:
                var updated: Dictionary=_implicit_current_model.storage_profile(revision,generation)
                if not _storage_control.rebind(updated) or not _storage_control.conserved() or _storage_control.stock_ml!=stock:
                    _storage_fault="STORAGE_COMMIT_MISMATCH"
                else:
                    _local_level=_storage_control.level()
                    _local_draw_water()
                    _storage_changed=_storage_changed or int(receipt.new_ml)!=int(receipt.old_ml)
                    if receipt.reason in ["LOCAL_EQUIVALENT_BOUNDARY","LOCAL_ROOTED_RECONCILE","LOCAL_LOWER_ENVELOPE_EXTENDED"]:
                        _storage_edited_bounds.append(_local_events[0].bounds)
                    _storage_section={}
                    _storage_next=0
                    print("HYD_LAB STORAGE_PATCH PASS scenario=",_scenario," revision=",revision," reason=",receipt.reason," roots=",receipt.roots," reused=",receipt.reused," old_capacity_ml=",receipt.old_ml," capacity_ml=",receipt.new_ml," stock_before_ml=",stock," stock_after_ml=",_storage_control.stock_ml," old_level_m=",old_level," level_m=",_local_level," excess_ml=",_storage_control.excess_ml()," conserved=true scout_relaunches=0 changed_samples=",receipt.get("changed_samples",0)," retained_boundary_samples=",receipt.get("retained_boundary_samples",0)," exterior_checked=",receipt.get("exterior_checked",0)," exterior_relabelled=",receipt.get("exterior_relabelled",0)," new_connected=",receipt.get("newly_connected",0)," expansions=",receipt.get("expansions",0)," lower_added_m=",receipt.get("lower_added_m",0)," added_samples=",receipt.get("added_samples",0)," anchor_changed=",receipt.get("anchor_changed",false)," old_floor_ticks=",receipt.get("old_floor_ticks",_storage_control.profile.floor_ticks)," new_floor_ticks=",receipt.get("new_floor_ticks",_storage_control.profile.floor_ticks))
                    if updated.capacity_samples_ml.size()>512:
                        print("HYD_LAB STORAGE_DEEP_PROFILE PASS scenario=",_scenario," revision=",revision," samples=",updated.capacity_samples_ml.size()," floor_ticks=",updated.floor_ticks," ceiling_ticks=",updated.ceiling_ticks," stock_ml=",stock," conserved=true scout_relaunches=0")
                    if _storage_control.partitioned():
                        _storage_source=false
                        print("HYD_LAB STORAGE_WET_PARTITION PASS scenario=",_scenario," revision=",revision," pools=",updated.pool_stock_ml.size()," stock_ml=",stock," levels=",updated.pool_levels_m," stocks_ml=",updated.pool_stock_ml," visits=",receipt.get("partition_visits",0)," conserved=true scout_relaunches=0")
                    if receipt.get("anchor_changed",false):
                        print("HYD_LAB STORAGE_LOWEST_ANCHOR PASS scenario=",_scenario," revision=",revision," old_anchor=",receipt.anchor_before," anchor=",receipt.anchor_after," old_floor_ticks=",receipt.old_floor_ticks," floor_ticks=",receipt.new_floor_ticks," stock_ml=",stock," scout_relaunches=0")
    if not _storage_fault.is_empty():
        _storage_source=false
        _storage_section={}
        _storage_mark_pending()
        _adaptive_clear_mesh()
        _local_anchor_visual("PENDENTE")
        _mode="IMPLICIT_ADAPTIVE_UNAVAILABLE"
        _show("Geometria pendente: "+_storage_fault+("\nDivisao: estoque preservado, particao ainda nao resolvida." if _storage_fault=="WET_SPLIT_REQUIRES_STOCK_PARTITION" else "")+"\nEstoque contabilizado %.1f L; sem nova descarga ou Scout.\nAzul escuro mantido; geometria anterior ate validacao."%(float(_storage_control.stock_ml)/1000.0))
        return false
    if _storage_visual_pending:
        _local_draw_water()
    if _storage_visual_pending:
        _show("Superficie atual indisponivel; estoque mantido.\nAzul escuro mantido; geometria anterior ate validacao.")
        return false
    return true

func _storage_tick(now: int) -> void:
    if not is_instance_valid(_storage_control):
        return
    var estimate:=STORAGE_CONTROL.rate(_storage_section,_storage_control.level())
    if estimate.status!="OBSERVED_LOCAL_ESTIMATE":
        _storage_source=false
        _show("Boca nao disponivel nesta altura; estoque mantido. R remede.")
        return
    var q: float=estimate.free_lps
    # The local cross-section alone is not a post-edit longitudinal route
    # certificate. An edited approach/outlet is reserved for topology work.
    var mouth: Vector3=_storage_section.anchor
    for bounds in _storage_edited_bounds:
        if bounds.grow(4.0).has_point(mouth):
            _storage_source=false
            _show("Secao medida; trajeto da boca tocado pela edicao. Descarga suspensa; estoque mantido %.1f L."%(float(_storage_control.stock_ml)/1000.0))
            return
    var level: float=_storage_control.level()
    if _storage_control.excess_ml()==0 and now>=_storage_next:
        _storage_next=now+100
        var input: float=_storage_qin if _storage_source else 0.0
        if (input>0.0 or q>0.0) and _storage_control.step(input,q):
            _local_level=_storage_control.level()
            if _local_level!=level:
                _local_draw_water()
                _adaptive_visual(_storage_section,estimate)
            if _storage_control.ticks%10==0 or _storage_control.excess_ml()>0:
                print("HYD_LAB STORAGE_BALANCE PASS scenario=",_scenario," revision=",_storage_control.profile.revision," stock_ml=",_storage_control.stock_ml," input_ml=",_storage_control.input_ml," export_ml=",_storage_control.export_ml," level_m=",_local_level," qin_lps=",input," qout_lps=",q," excess_ml=",_storage_control.excess_ml()," conserved=",_storage_control.conserved())
    if _storage_control.excess_ml()>0:
        _storage_source=false
    if now>=_local_hud_due:
        _local_hud_due=now+200
        _show("Bacia %d | rev %d | nivel %.3f m | fundo %.3f m\nEstoque %.1f / %.1f L | excedente %.1f L\nEntrada %.1f L/s | boca selecionada %.2f L/s (ideal)\nEntrada total %.1f L | exportado %.1f L | %s"%[_scenario,_storage_control.profile.revision,_local_level,float(_storage_control.profile.floor_ticks)/16.0,float(_storage_control.stock_ml)/1000.0,float(_storage_control.profile.capacity_ml)/1000.0,float(_storage_control.excess_ml())/1000.0,_storage_qin if _storage_source else 0.0,q,float(_storage_control.input_ml)/1000.0,float(_storage_control.export_ml)/1000.0,"LIMITE OBSERVADO; estoque preservado" if _storage_control.excess_ml()>0 else "massa conservada; saida livre parcial"])

func _adaptive_select(index: int) -> void:
    if not _epoch_current() or _adaptive_mouths.is_empty():
        return
    _adaptive_index=index
    _adaptive_low={}
    _adaptive_extended=false
    _adaptive_last={}
    _adaptive_clear_mesh()
    var mouth: Dictionary=_adaptive_mouths[index]
    if is_instance_valid(_selected_mark):
        _selected_mark.position=mouth.position
        _selected_mark.visible=true
    _adaptive_job=ADAPTIVE_MOUTH.new()
    if not _adaptive_job.begin(runtime.geometry_query,mouth,_launch_revision,_launch_generation):
        _mode="IMPLICIT_ADAPTIVE_UNAVAILABLE"
        var result: Dictionary=_adaptive_job.result()
        print("HYD_LAB ADAPTIVE_INCONCLUSIVE scenario=",_scenario," mouth=",index+1," reason=",result.reason)
        _show("Boca %d/%d: %s | N outra boca; R refazer"%[index+1,_adaptive_mouths.size(),result.reason])
        return
    _adaptive_request(_adaptive_head)

func _adaptive_clear_mesh() -> void:
    for node in [_adaptive_mesh,_adaptive_wet]:
        if is_instance_valid(node):
            node.visible=false

func _adaptive_request(head: float) -> void:
    if not _epoch_current() or not is_instance_valid(_adaptive_job) or _adaptive_index>=_adaptive_mouths.size() or not is_finite(head):
        return
    _adaptive_head=head
    _adaptive_last={}
    _adaptive_clear_mesh()
    var crest: Vector3=_adaptive_mouths[_adaptive_index].position
    if not _adaptive_job.request(crest.y+head):
        _mode="IMPLICIT_ADAPTIVE_UNAVAILABLE"
        _show("Carga nao observada; R refazer ou N outra boca.")
        return
    _mode="IMPLICIT_ADAPTIVE_SCAN"
    _show("Boca %d/%d | carga de teste +%.2f m | consultando SDF..."%[_adaptive_index+1,_adaptive_mouths.size(),head])

func _adaptive_visual(section: Dictionary,estimate: Dictionary) -> bool:
    var points: PackedVector3Array=section.points
    if points.size()<3 or (not _adaptive_job.current() if _local_mode else not _epoch_current()):
        return false
    var mesh:=ImmediateMesh.new()
    mesh.surface_begin(Mesh.PRIMITIVE_LINE_STRIP)
    for point in points:
        mesh.surface_add_vertex(point+Vector3.UP*0.035)
    mesh.surface_end()
    if not is_instance_valid(_adaptive_mesh):
        _adaptive_mesh=MeshInstance3D.new()
        _adaptive_mesh.material_override=_material_for(Color(1.0,0.24,0.82))
        runtime.terrain.add_child(_adaptive_mesh)
    _adaptive_mesh.mesh=mesh
    _adaptive_mesh.visible=true
    # Fill the *vertical section*, not the water surface of the basin.
    # Clip each segment to the first dry bank on each side.
    var center: Vector3=section.crest
    var level: float=_local_level if _local_mode else center.y+_adaptive_head
    var normal: Vector2=section.normal
    var wet:=ImmediateMesh.new()
    var triangles:=PackedVector3Array()
    for side: int in [-1,1]:
        var hs: PackedFloat64Array=section.left if side<0 else section.right
        for i in range(hs.size()-1):
            if hs[i]>=level and not _local_mode:
                break
            var a:=center+Vector3(normal.x*i*section.step_m*side,hs[i]-center.y,normal.y*i*section.step_m*side)
            var b:=center+Vector3(normal.x*(i+1)*section.step_m*side,hs[i+1]-center.y,normal.y*(i+1)*section.step_m*side)
            if a.y>=level and b.y>=level:
                continue
            if a.y>=level:
                a=b.lerp(a,(level-b.y)/(a.y-b.y))
            var dry:=b.y>=level
            if dry:
                b=a.lerp(b,(level-a.y)/(b.y-a.y))
            var ta:=Vector3(a.x,level,a.z)
            var tb:=Vector3(b.x,level,b.z)
            triangles.append_array(PackedVector3Array([a,b,ta,b,tb,ta]))
            if dry and not _local_mode:
                break
    if not is_instance_valid(_adaptive_wet):
        _adaptive_wet=MeshInstance3D.new()
        var m:=_material_for(Color(1.0,0.24,0.62,0.58) if _local_mode else Color(0.06,0.52,1.0,0.65))
        m.transparency=BaseMaterial3D.TRANSPARENCY_ALPHA
        m.cull_mode=BaseMaterial3D.CULL_DISABLED
        _adaptive_wet.material_override=m
        runtime.terrain.add_child(_adaptive_wet)
    if not triangles.is_empty():
        wet.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
        for v in triangles:
            wet.surface_add_vertex(v)
        wet.surface_end()
    _adaptive_wet.mesh=wet
    _adaptive_wet.visible=not triangles.is_empty()
    return estimate.width_m>=0.0

func _adaptive_advance(now: int) -> void:
    if not _no_authority() or not _epoch_current():
        _adaptive_restart("EPOCH_CHANGED")
        return
    if not _adaptive_job.work(16,2000):
        if now-_adaptive_last_draw>=250:
            _adaptive_last_draw=now
            var progress: Dictionary=_adaptive_job.result()
            _show("Boca %d/%d | +%.2f m | %d amostras, %d leituras SDF"%[_adaptive_index+1,_adaptive_mouths.size(),_adaptive_head,progress.samples,progress.reads])
        return
    var section: Dictionary=_adaptive_job.result()
    var q: Dictionary=_adaptive_job.evaluate(section.crest.y+_adaptive_head,section.crest.y)
    if section.get("status")!="OBSERVED_ADAPTIVE_SECTION" or q.get("status")!="OBSERVED_LOCAL_ESTIMATE" or not _adaptive_visual(section,q):
        _mode="IMPLICIT_ADAPTIVE_UNAVAILABLE"
        _adaptive_clear_mesh()
        var reason: String=str(section.get("reason",q.get("reason","INVALID_VISUAL")))
        print("HYD_LAB ADAPTIVE_INCONCLUSIVE scenario=",_scenario," mouth=",_adaptive_index+1," head_m=",_adaptive_head," reason=",reason)
        _show("Abertura inconclusiva: "+reason+" | reduza a carga, N outra boca ou R.")
        return
    _mode="IMPLICIT_ADAPTIVE_READY"
    _adaptive_last={"scenario":_scenario,"revision":_launch_revision,"generation":_launch_generation,"mouth":_adaptive_index+1,"crest":section.crest,"head":_adaptive_head,"width":q.width_m,"area":q.area_m2,"q":q.free_lps,"lower":q.lower_transverse,"normal":section.normal}
    print("HYD_LAB ADAPTIVE_SECTION PASS scenario=",_scenario," mouth=",_adaptive_index+1," revision=",_launch_revision," generation=",_launch_generation," crest=",section.crest," normal=",section.normal," head_m=",_adaptive_head," width_m=",q.width_m," area_m2=",q.area_m2," q_lps=",q.free_lps," samples=",section.samples," sdf_reads=",section.reads," new_reads=",section.new_reads," lower_transverse=",q.lower_transverse," hypothetical=true no_authority=true")
    if _adaptive_head>0.0 and _adaptive_head<=0.5 and q.width_m>0 and q.free_lps>0:
        _adaptive_low=_adaptive_last.duplicate(true)
    if not _adaptive_extended and not _adaptive_low.is_empty() and _adaptive_head>0.5 and q.width_m>=_adaptive_low.width-0.00001 and q.area_m2>_adaptive_low.area and q.free_lps>_adaptive_low.q:
        _adaptive_extended=true
        _adaptive_baseline=true
        print("HYD_LAB ADAPTIVE_EXTENSION PASS scenario=",_scenario," mouth=",_adaptive_index+1," revision=",_launch_revision," old_head=",_adaptive_low.head," new_head=",_adaptive_head," old_width=",_adaptive_low.width," new_width=",q.width_m," old_q=",_adaptive_low.q," new_q=",q.free_lps)
    if not _adaptive_previous.is_empty() and _launch_revision>int(_adaptive_previous.revision) and _scenario>int(_adaptive_previous.scenario) and _adaptive_previous.get("edit_accepted",false) and not _adaptive_after_edit and q.width_m>0 and q.free_lps>0:
        # The old and new witness must be compared at the same relative
        # head. A new revision alone is not evidence of geometric change.
        var same_head:=absf(_adaptive_head-float(_adaptive_previous.head))<0.00001
        var changed: bool=section.crest.distance_to(_adaptive_previous.crest)>0.001 or absf(q.width_m-float(_adaptive_previous.width))>0.001 or absf(q.area_m2-float(_adaptive_previous.area))>0.0001
        if same_head:
            print("HYD_LAB ADAPTIVE_EDIT_REOBSERVED ","PASS" if changed else "UNCHANGED"," scenario=",_scenario," prior_scenario=",_adaptive_previous.scenario," old_revision=",_adaptive_previous.revision," revision=",_launch_revision," old_crest=",_adaptive_previous.crest," crest=",section.crest," head_m=",_adaptive_head," old_width=",_adaptive_previous.width," new_width=",q.width_m," old_area=",_adaptive_previous.area," new_area=",q.area_m2," old_q=",_adaptive_previous.q," new_q=",q.free_lps," stale_retired=true fresh_scout=true no_authority=true")
            _adaptive_after_edit=changed
    var note: String=" | transversal desce: controle nao certificado" if q.lower_transverse else ""
    _show("Boca %d/%d | revisao %d | carga de teste +%.2f m\nLargura %.3f m | area %.3f m2 | vazao livre ESTIMADA %.1f L/s%s\n%d amostras / %d leituras SDF | %s"%[_adaptive_index+1,_adaptive_mouths.size(),_launch_revision,_adaptive_head,q.width_m,q.area_m2,q.free_lps,note,section.samples,section.reads,"edicao reobservada" if _adaptive_after_edit else "J/K edita esta soleira (raio 1.5 m)"])

func _adaptive_edit(add: bool) -> void:
    if _local_mode:
        var center: Vector3=Vector3.INF
        if is_instance_valid(_adaptive_job) and _adaptive_job.current():
            center=_adaptive_job.result().get("center_observed",Vector3.INF)
        if not center.is_finite():
            _show("Centro da boca nao observado nesta revisao. Mire no terreno para editar ou R remede.")
            return
        _adaptive_edit_at(runtime.terrain.to_global(center),add)
        return
    if _adaptive_last.is_empty():
        return
    _adaptive_edit_at(runtime.terrain.to_global(_adaptive_last.crest),add)

func _adaptive_edit_aim(add: bool) -> void:
    var tool = runtime.terrain.get_voxel_tool()
    if tool==null:
        return
    var direction: Vector3=-inspection.global_transform.basis.z.normalized()
    var origin: Vector3=inspection.global_position
    var hit = tool.raycast(origin,direction,36.0)
    if hit==null:
        _show("Sem terreno na mira em 36m; aproxime ou J/K na boca.")
        return
    var contact: Vector3=origin+direction*hit.distance
    _adaptive_edit_at(contact+direction*(1.5*(-0.55 if add else 0.55)),add)

func _adaptive_edit_at(center: Vector3,add: bool) -> void:
    if not _no_authority():
        return
    if _auto_mode and is_instance_valid(_auto):
        if not _auto.edit_event.is_empty():
            _show("Aguarde o recibo da edicao anterior.")
            return
        var edit_status: String=runtime.submit_brush(center,add,1.5)
        print("HYD_LAB AUTO_BRUSH status=",edit_status," center=",center)
        return
    if _variable_mode:
        if not is_instance_valid(_variable) or _variable.status!="READY" or not _variable_edit_event.is_empty():
            _show("Aguarde geometria antes de editar.")
            return
        var anchor: Vector3=_variable.sections[_adaptive_index].center_observed
        if runtime.terrain.to_local(center).distance_to(anchor)>3.0:
            _show("Nesta entrega edite apenas a boca selecionada (J/K).")
            return
        var edit_status: String=runtime.submit_brush(center,add,1.5)
        print("HYD_LAB VARIABLE_BRUSH scenario=",_scenario," status=",edit_status," center=",center)
        return
    if _local_mode:
        if _storage_mode and (not _storage_fault.is_empty() or not _local_events.is_empty()):
            _show("Aguarde revisao do estoque; topologia pendente nao aceita nova edicao neste teste.")
            return
        var partition_current: bool=_storage_mode and is_instance_valid(_storage_control) and _storage_control.partitioned() and not _storage_visual_pending and int(_storage_control.profile.revision)==runtime.geometry_query.revision and int(_storage_control.profile.generation)==runtime.geo7_observation_generation()
        if not partition_current and (not is_instance_valid(_adaptive_job) or not _adaptive_job.current()):
            _show("Aguarde captura valida antes de editar.")
            return
    elif not _epoch_current() or _adaptive_last.is_empty():
        return
    var before:=_adaptive_last.duplicate(true)
    var before_revision: int=runtime.geometry_query.revision
    # Same V3 coordinator, transaction, radius and SDF revision as the game
    # editor. Explicit key/mouse edits actual game terrain, not a fixture.
    var status: String=runtime.submit_brush(center,add,1.5)
    if status!="accepted":
        _show("Edicao "+status+"; nao houve revisao aceita. J/K tenta novamente.")
        return
    if _local_mode:
        var receipt:=LOCAL_MOUTH.edit_receipt(before_revision,runtime.geometry_query.revision,before)
        print("HYD_LAB LOCAL_EDIT_ACCEPTED PASS scenario=",_scenario," mouth=",_adaptive_index+1," old_revision=",receipt.old_revision," revision=",receipt.revision," center=",center," radius=1.5"," measured_before=",receipt.measured_before)
        return
    before["edit_accepted"]=true
    _adaptive_previous=before
    _adaptive_after_edit=false
    print("HYD_LAB ADAPTIVE_EDIT_ACCEPTED PASS scenario=",_scenario," old_revision=",before.revision," revision=",runtime.geometry_query.revision," operation=","ADD" if add else "CARVE"," center=",center," radius=1.5")
    _adaptive_restart("PLAYER_EDIT")

func _adaptive_restart(reason: String) -> void:
    if not is_instance_valid(inspection) or _mode=="IMPLICIT_ADAPTIVE_DRAIN":
        return
    var previous_revision:=_launch_revision
    var previous_generation:=_launch_generation
    _adaptive_clear_mesh()
    _end_fill()
    runtime.hybrid_cancel_observation()
    runtime.hydraulic_preview_cancel()
    _clear_visuals()
    _adaptive_rechecks+=1
    _dom_final=false
    _mode="IMPLICIT_ADAPTIVE_DRAIN"
    _deadline=Time.get_ticks_msec()+60000
    print("HYD_LAB ADAPTIVE_RETIRED PASS scenario=",_scenario," reason=",reason," old_revision=",previous_revision," revision=",runtime.geometry_query.revision," old_generation=",previous_generation," generation=",runtime.geo7_observation_generation()," no_transfer=true")
    _show("Medicao aposentada: "+reason+" | nova busca do Scout a partir do lancamento original.")

# One detached experimental ledger owns water throughout the entire scenario.
# The active Scout/DOM owner is independent; no production accounts are used.
func _implicit_fill_ready() -> void:
    if not _epoch_current() or not _no_authority():
        _inconclusive("Epoch de agua invalido",true)
        return
    if not _dynamics_observed or not _rest_observed or not _dom_final:
        _inconclusive("Observacao da bacia incompleta")
        return
    # A tiny basin can finish between drawn frames. Keep the functional
    # cascade available, but require actual live observation for its PASS.
    print("HYD_LAB IMPLICIT_BASIN_VIEW scenario=",_scenario," basin=",_implicit_views.size()+1," motion=",_motion_observed," live_shell=",_dom_progress)
    var fixture_id: int=-1
    if _fixture:
        fixture_id=_fixture_identity(_implicit_current_model)
        var expected: int=_fixture_definition.outlet_target(_fixture_ids[_network_from],_implicit_mouth.position) if _implicit_receiver else 0
        if fixture_id!=expected or fixture_id<0 or fixture_id in _fixture_ids:
            _inconclusive("Fixture: receptor observado nao corresponde ao ramal esperado")
            return
    if not _implicit_receiver:
        _implicit_source_ready=true
        _implicit_flow=ClassDB.instantiate("HydraulicLinkPreview") as RefCounted
        if not is_instance_valid(_implicit_flow) or not _implicit_flow.configure_implicit_cascade(_implicit_current_model,material):
            _inconclusive("Ledger de cascata recusado")
            return
        _mode="IMPLICIT_PRONTO"
        _fill_command=0
        print("HYD_LAB IMPLICIT_FILL_READY PASS scenario=",_scenario," capacity_ml=",_implicit_final_capacity," local_rim=",not _implicit_current_mouth.is_empty())
    else:
        # The native single ledger checks against ALL admitted shapes and
        # rejects overlap, uphill ceiling, invalid epoch or a non-full tail.
        if not _overflow_stock_unchanged():
            _inconclusive("Ledger alterado antes da admissao",true)
            return
        var accepted:=false
        if is_instance_valid(_implicit_flow):
            accepted=_implicit_flow.append_implicit_branch(_network_from,_implicit_current_model,_implicit_route_steps,_implicit_route_length,1 if _physical_network_mode else _dose_l*100) if _network else _implicit_flow.append_implicit_cascade(_implicit_current_model,_implicit_route_steps,_implicit_route_length,_dose_l*100)
        if not accepted:
            _retry_overflow("Receptor sobreposto, cota superior ou link recusado",{})
            return
        if not _implicit_marks.is_empty():
            var old_mark: MeshInstance3D=_implicit_marks[_network_from if _network else _implicit_marks.size()-1]
            if is_instance_valid(old_mark):
                old_mark.material_override.albedo_color=Color(1.0,0.58,0.09)
                old_mark.scale=Vector3.ONE
        if _network:
            _network_used[_network_from][_network_index]=true
            print("HYD_LAB NETWORK_LINK PASS scenario=",_scenario," from=",_network_from+1," to=",_implicit_models.size()+1," mouth=",_network_index+1," existing=false")
        _overflow_plans.clear()
        _overflow_plan={}
        _overflow_note=""
        _overflow_before={}
        _implicit_routes.append(_implicit_route)
        _implicit_edge_mouths.append(_implicit_mouth.duplicate(true))
        var link_node:=MeshInstance3D.new()
        link_node.mesh=_trail.mesh
        link_node.material_override=_trail_material
        runtime.terrain.add_child(link_node)
        _implicit_link_nodes.append(link_node)
        _mode="IMPLICIT_FLUXO"
        _fill_due=Time.get_ticks_msec()
        print("HYD_LAB IMPLICIT_LINK_READY PASS scenario=",_scenario," link=",_implicit_routes.size()," destination_ml=",_implicit_final_capacity," steps=",_implicit_route_steps," rate_model=","PHYSICAL_PENDING" if _physical_network_mode else "DECLARED_LAB_RATE")
    _implicit_all_live=_implicit_all_live and _motion_observed and _dom_progress
    _implicit_views.append(_implicit_view)
    _implicit_models.append(_implicit_current_model)
    _implicit_marks.append(_selected_mark)
    _implicit_mouths.append(_implicit_current_mouth.duplicate(true))
    _implicit_mouth=_implicit_current_mouth
    _implicit_pause_seen=false
    if _fixture:
        _fixture_ids.append(fixture_id)
        print("HYD_LAB SYNTHETIC_BASIN ",_fixture_definition.NAMES[fixture_id]," index=",_implicit_models.size()," capacity_ml=",_implicit_final_capacity)
    if _network:
        _network_store()
        if _physical_network_mode and _implicit_receiver:
            if _implicit_models.size()==3:
                _start_physical_network()
                return
            if not _network_select(false):
                _inconclusive("Rede fisica: segundo ramal ausente",true)
                return
            _mode="IMPLICIT_BOCA_PAUSADA"
            _implicit_pause_seen=true
        elif _implicit_receiver and _network_select(false):
            _mode="IMPLICIT_BOCA_PAUSADA"
            _implicit_pause_seen=true
    _implicit_fill_hud()

# Network inventory uses per-basin indices, with stable group identities in
# the native ledger. No speculative duplicate storage is admitted.
func _network_store(index_to_replace: int=-1) -> void:
    var mouths:=_network_current.duplicate(true)
    var used: Array[bool]=[]
    var marks: Array[MeshInstance3D]=[]
    for index in range(mouths.size()):
        used.append(false)
        var mark:=MeshInstance3D.new()
        var sphere:=SphereMesh.new()
        sphere.radius=0.16
        sphere.height=0.32
        mark.mesh=sphere
        mark.material_override=_material_for(Color(1.0,0.58,0.09))
        runtime.terrain.add_child(mark)
        mark.position=mouths[index].position
        if _rating_mode:
            var section: Dictionary=mouths[index].get("rating_section",{})
            if section.get("status")=="OBSERVED_SECTION":
                var points: PackedVector3Array=section.points
                var mesh:=ImmediateMesh.new()
                mesh.surface_begin(Mesh.PRIMITIVE_LINE_STRIP)
                for point in points:
                    mesh.surface_add_vertex(point-mark.position+Vector3.UP*0.06)
                mesh.surface_end()
                var line:=MeshInstance3D.new()
                line.name="RatingSection"
                line.mesh=mesh
                line.material_override=_material_for(Color(1.0,0.25,0.95))
                line.material_override.no_depth_test=true
                mark.add_child(line)
            _log_rating(mouths[index],index)
        marks.append(mark)
    if index_to_replace<0:
        _network_inventory.append(mouths)
        _network_used.append(used)
        _network_markers.append(marks)
        _network_rest.append(_rest)
    else:
        _network_inventory[index_to_replace]=mouths
        _network_used[index_to_replace]=used
        _network_markers[index_to_replace]=marks
        _network_rest[index_to_replace]=_rest
    if is_instance_valid(_selected_mark):
        _selected_mark.visible=false

func _rating_at(mouth: Dictionary,head: float) -> Dictionary:
    var crest: Vector3=mouth.get("position",Vector3.INF)
    return RATING.evaluate(mouth.get("rating_section",{}),crest.y+head,crest.y,RATING_GRAVITY,RATING_DENSITY,RATING_CD,_launch_revision,_launch_generation)

func _log_rating(mouth: Dictionary,index: int) -> void:
    var small_head:=_rating_at(mouth,0.10)
    var large_head:=_rating_at(mouth,0.25)
    var section: Dictionary=mouth.get("rating_section",{})
    if small_head.get("status")!="ESTIMATED_FREE_DISCHARGE" or large_head.get("status")!="ESTIMATED_FREE_DISCHARGE":
        print("HYD_LAB MOUTH_RATING INCONCLUSIVE scenario=",_scenario," mouth=",index+1," reason=",section.get("reason",small_head.get("reason","UNKNOWN")))
        return
    print("HYD_LAB MOUTH_RATING PASS scenario=",_scenario," mouth=",index+1," crest=",mouth.position," width_25cm_m=",large_head.width_m," q_10cm_lps=",small_head.q_l_s," q_25cm_lps=",large_head.q_l_s," model=IDEAL_CRITICAL_FREE_OVERFLOW hypothetical=true authorized=false")

func _rating_hud(state: Dictionary) -> String:
    if not _epoch_current() or _implicit_mouth.is_empty():
        return "Vazao: secao indisponivel ou antiga."
    var a:=_rating_at(_implicit_mouth,0.10)
    var b:=_rating_at(_implicit_mouth,0.25)
    if a.get("status")!="ESTIMATED_FREE_DISCHARGE" or b.get("status")!="ESTIMATED_FREE_DISCHARGE":
        return "Vazao: secao inconclusiva (sem taxa inventada)."
    var crest: Vector3=_implicit_mouth.position
    var level: float=state.basins[_network_from].height_m
    var actual: String="0 (sem sobrecarga)" if level<=crest.y else "nao acoplada"
    return "Secao rosa | largura a +25 cm: %.2f m | Q ideal +10 cm: %.2f L/s; +25 cm: %.2f L/s\nNivel %.3f m | soleira %.3f m | Q atual: %s. N alterna bocas."%[b.width_m,a.q_l_s,b.q_l_s,level,crest.y,actual]

func _network_select(cycle: bool) -> bool:
    var state: Dictionary=_implicit_flow.state()
    var choices: Array[Vector2i]=[]
    var order:=range(_network_inventory.size()) if _fixture_merge else range(_network_inventory.size()-1,-1,-1)
    if _fixture_merge:
        order.sort_custom(func(a: int,b: int) -> bool: return _fixture_ids[a]<_fixture_ids[b])
    for b in order:
        if state.basins[b].stock_ml!=state.basins[b].capacity_ml:
            continue
        for m in range(_network_inventory[b].size()):
            if not _network_used[b][m]:
                if _fixture:
                    var target: int=_fixture_definition.outlet_target(_fixture_ids[b],_network_inventory[b][m].position)
                    if target<0 or _fixture_edge_exists(state,b,target):
                        continue
                if not state.full and MERGE.classify_network(_implicit_models,state,_implicit_routes,_implicit_edge_mouths,b,_network_inventory[b][m],_launch_revision,_launch_generation).kind=="WAIT":
                    continue
                choices.append(Vector2i(b,m))
    if choices.is_empty():
        return false
    var current:=choices.find(Vector2i(_network_from,_network_index))
    var selected: Vector2i=choices[(current+1)%choices.size()] if cycle and current>=0 else choices[0]
    _network_from=selected.x
    _network_index=selected.y
    _implicit_mouth=_network_inventory[_network_from][_network_index]
    _overflow_note=""
    for b in range(_network_markers.size()):
        for m in range(_network_markers[b].size()):
            var mark: MeshInstance3D=_network_markers[b][m]
            var active:=b==_network_from and m==_network_index
            mark.material_override.albedo_color=Color(1,0.04,0.02) if active else Color(0.45,0.45,0.45) if _network_used[b][m] else Color(1,0.58,0.09)
            mark.scale=Vector3.ONE*1.6 if active else Vector3.ONE
    return true

func _network_has_water() -> bool:
    for view: Node3D in _implicit_views:
        if view.water_count<=0:
            return false
    return true

func _network_existing_receiver() -> bool:
    if not _overflow_stock_unchanged():
        return false
    var candidates: Array[int]=[]
    for i in range(_implicit_models.size()):
        if i==_network_from:
            continue
        var model: RefCounted=_implicit_models[i]
        if model.water_contains(_launch_revision,_launch_generation,_rest):
            candidates.append(i)
    if candidates.is_empty():
        return false
    if _physical_network_mode:
        _inconclusive("Rede fisica: receptor nao distinto",true)
        return true
    if candidates.size()!=1:
        _pause_overflow("Receptor existente ambiguo")
        return true
    var to:=candidates[0]
    if _fixture and _fixture_ids[to]!=_fixture_definition.outlet_target(_fixture_ids[_network_from],_implicit_mouth.position):
        _pause_overflow("Fixture: receptor existente nao corresponde ao ramal esperado")
        return true
    if not _implicit_flow.connect_implicit_receiver(_network_from,to,_implicit_route_steps,_implicit_route_length,_dose_l*100,_launch_revision,_launch_generation,_rest):
        _pause_overflow("Retorno de mesma cota, ciclo ou link repetido: exige arbitragem de fusao")
        return true
    _network_used[_network_from][_network_index]=true
    if _fixture:
        _fixture_reused=true
    print("HYD_LAB NETWORK_LINK PASS scenario=",_scenario," from=",_network_from+1," to=",to+1," mouth=",_network_index+1," existing=true")
    _implicit_routes.append(_implicit_route)
    _implicit_edge_mouths.append(_implicit_mouth.duplicate(true))
    var link_node:=MeshInstance3D.new()
    link_node.mesh=_trail.mesh
    link_node.material_override=_trail_material
    runtime.terrain.add_child(link_node)
    _implicit_link_nodes.append(link_node)
    _discard_overflow_candidate()
    _overflow_plans.clear()
    _overflow_plan={}
    _overflow_before={}
    _overflow_note=""
    _implicit_pause_seen=true
    if _network_select(false):
        _mode="IMPLICIT_BOCA_PAUSADA"
    elif _implicit_flow.state().full:
        _mode="IMPLICIT_LIMITE"
        _implicit_mouth={}
    else:
        _mode="IMPLICIT_FLUXO"
        _fill_due=Time.get_ticks_msec()
    _implicit_fill_hud()
    return true

func _implicit_fill_hud() -> void:
    if not is_instance_valid(_implicit_flow):
        return
    var state: Dictionary=_implicit_flow.state()
    var basins: Array=state.get("basins",[])
    if basins.is_empty():
        return
    var tail: Dictionary=basins[-1]
    var source: Dictionary=basins[0]
    var note:="Soleira local observada; minimo global nao provado." if not _implicit_mouth.is_empty() else "Sem boca unida; parada na cota observada."
    if _mode=="IMPLICIT_BOCA_PAUSADA":
        var crest: Vector3=_implicit_mouth.get("position",Vector3.ZERO)
        note=("P: buscar fusao na boca compartilhada" if _shared_tail_rim() else "P: emitir Scout da boca vermelha")+" | bacia %d | (%.1f, %.1f, %.1f)"%[_network_from+1 if _network else basins.size(),crest.x,crest.y,crest.z]
        if _network:
            note+="\nN: outra boca | Enter: iniciar fluxo" if not state.full else "\nN: alternar bocas livres | cinza: explorada"
        if not _overflow_note.is_empty():
            note=_overflow_note+" | P tenta novamente; agua preservada."
    elif _mode in ["IMPLICIT_FLUXO","IMPLICIT_FLUXO_PAUSADO","IMPLICIT_DESTINO_CHEIO"]:
        note="Cascata: cada link tem atraso; somente a bacia 1 recebe fonte externa."
    if _fixture and _fixture_result and _mode=="IMPLICIT_LIMITE":
        note="Fixture MULTILINK: 3 fusoes, 2 links internos retirados, nova bacia | teste concluido. Feche para registrar." if _fixture_multilink else "Fixture FUSAO: 2 fusoes, 2 bacias, 2 links | teste concluido. Feche para registrar." if _fixture_merge else "Fixture DIAMANTE: 4 bacias, 4 links | teste concluido. Feche para registrar."
    if _physical_network_mode and is_instance_valid(_surcharge) and _mode=="IMPLICIT_BOCA_PAUSADA":
        note="Rede fisica: Scout descobrindo receptores; fonte em pausa. "+("receptores iniciais" if _dynamic_mode else str(_implicit_models.size()-1)+"/2 ramais.")
    elif _rating_mode and _mode=="IMPLICIT_BOCA_PAUSADA":
        note=("Teste de secao concluido. Feche para salvar. " if _fixture_result else "Medicao provisoria, sem emissao. ")+_rating_hud(state)
    var tail_text: String="Ultima %d: %.1f / %.1f L | nivel %.3f m\n"%[basins.size(),float(tail.stock_ml)/1000.0,float(tail.capacity_ml)/1000.0,float(tail.height_m)] if basins.size()>1 else ""
    _show("%s\nBacia 1: %.1f / %.1f L | nivel %.3f m\n%s%d bacias | %d links | total %.1f L\nTransito %.1f L | pendente %.1f L\nDose %d L/s | tempo %dx | massa %s"%[note,float(source.stock_ml)/1000.0,float(source.capacity_ml)/1000.0,float(source.height_m),tail_text,basins.size(),int(state.link_count),float(state.total_ml)/1000.0,float(state.transit_ml)/1000.0,float(state.pending_ml)/1000.0,_dose_l,_implicit_speed,"conservada" if state.conserved else "INVALIDA"])

func _toggle_implicit_fill() -> void:
    if _mode in ["IMPLICIT_SOBRECARGA","IMPLICIT_BACKWATER","IMPLICIT_DYNAMIC","IMPLICIT_DYNAMIC_FRONTIER"]:
        return
    print("HYD_LAB IMPLICIT_MOUTH_ACTION scenario=",_scenario," mode=",_mode," basin=",_implicit_models.size())
    if _mode=="IMPLICIT_BOCA_PAUSADA":
        _launch_implicit_overflow()
        return
    if _mode in ["IMPLICIT_PRONTO","IMPLICIT_PAUSADO"]:
        _mode="IMPLICIT_ENCHENDO"
        _fill_due=Time.get_ticks_msec()
    elif _mode=="IMPLICIT_ENCHENDO":
        _mode="IMPLICIT_PAUSADO"
    elif _mode=="IMPLICIT_FLUXO":
        _mode="IMPLICIT_FLUXO_PAUSADO"
    elif _mode=="IMPLICIT_FLUXO_PAUSADO":
        _mode="IMPLICIT_FLUXO"
        _fill_due=Time.get_ticks_msec()
    else:
        return
    _implicit_fill_hud()

func _launch_implicit_overflow() -> void:
    if _backwater_mode and _backwater_models.size()==2 and is_instance_valid(_backwater_models[0]) and is_instance_valid(_backwater_models[1]):
        _inconclusive("Remanso: as duas interfaces ja foram observadas",true)
        return
    if _physical_network_mode and (_network_from!=0 or _implicit_models.size()>=3 or not is_instance_valid(_surcharge)):
        _inconclusive("Rede fisica: somente as duas bocas da fonte",true)
        return
    if _rating_mode and not _physical_network_mode:
        _show("Curva hipotetica; transferencia bloqueada nesta entrega. N alterna bocas, F9 nova busca.")
        return
    if not is_instance_valid(_implicit_flow) or not _implicit_pause_seen or not _epoch_current() or _implicit_mouth.is_empty():
        print("HYD_LAB IMPLICIT_MOUTH_ACTION_REJECT scenario=",_scenario," reason=NO_CURRENT_PAUSED_MOUTH")
        _show("P recusado: boca ou snapshot nao atual. F10 volta a exploracao.")
        return
    var state: Dictionary=_implicit_flow.state()
    var ready: bool=state.full
    if _network and _network_from<state.basins.size():
        ready=state.basins[_network_from].stock_ml==state.basins[_network_from].capacity_ml
    if not state.conserved or not ready or state.pending_ml!=0 or state.transit_ml!=0:
        _inconclusive("Pausa de transbordamento invalida")
        return
    var target:=_tail_outlet()
    if _physical_network_mode and target.kind!="NEW_RECEIVER":
        _inconclusive("Rede fisica: topologia fora do ensaio",true)
        return
    if target.kind=="MERGE_CANDIDATE":
        print("HYD_LAB IMPLICIT_MERGE_NOMINATED PASS scenario=",_scenario," from_basin=",target.tail," into_basin=",target.receiver," ceiling_ticks=",target.ceiling_ticks," mouth_distance_m=",target.mouth_distance_m," reciprocal_coverage=",target.reciprocal_coverage," reason=",target.reason)
        _begin_implicit_merge()
        return
    _overflow_before=state.duplicate(true)
    if target.kind!="NEW_RECEIVER":
        _pause_overflow("Retorno sem fusao comprovavel: "+str(target.reason))
        return
    _overflow_plans=OVERFLOW.plans(_implicit_mouth)
    _overflow_attempt=0
    _overflow_note=""
    if _overflow_plans.is_empty():
        _pause_overflow("Soleira sem direcao jusante utilizavel")
        return
    _mode="IMPLICIT_OVERFLOW_RETRY"
    _deadline=Time.get_ticks_msec()+60000
    _show("Preparando Scout na soleira; sem nova entrada de agua.")

# Discard only the provisional receiver. Admitted basin views, marks,
# routes and the detached ledger retain their identities and stock.
func _discard_overflow_candidate() -> void:
    _retained_reuse_checked=false
    _geometric_job=null
    _geometric_candidate=false
    if is_instance_valid(_implicit_view) and not _implicit_views.has(_implicit_view):
        _implicit_view.queue_free()
    if is_instance_valid(_selected_mark) and not _implicit_marks.has(_selected_mark):
        _selected_mark.queue_free()
    _implicit_view=null
    _selected_mark=null
    _selected_material=null
    _implicit_current_model=null
    _implicit_control_seed=null
    _implicit_current_mouth={}
    _implicit_final_shell=PackedVector3Array()
    _implicit_final_top=PackedVector3Array()
    _implicit_route=PackedVector3Array()
    _implicit_route_steps=0
    _implicit_route_length=0.0
    _implicit_cursor=0

func _overflow_stock_unchanged() -> bool:
    if _auto_mode and is_instance_valid(_auto):
        # The network remains live while the massless scout is running.
        return _auto_key.x>=0 and _auto.current() and _auto.ledger.conserved() and _no_authority()
    if _dynamic_search:
        return _epoch_current() and _no_authority() and is_instance_valid(_dynamic_control) and not _dynamic_before.is_empty() and _dynamic_control.state()==_dynamic_before
    if not _epoch_current() or not is_instance_valid(_implicit_flow) or not _no_authority():
        return false
    var state: Dictionary=_implicit_flow.state()
    return (OVERFLOW.same_idle_stock(_overflow_before,state) if _network else OVERFLOW.same_full_stock(_overflow_before,state)) and int(state.get("link_count",-1))==_implicit_routes.size() and state.get("basins",[]).size()==_implicit_views.size()

func _pause_overflow(reason: String) -> void:
    if _auto_mode and is_instance_valid(_auto):
        if not _geometric_fallback(reason):
            _auto_abort(reason)
        return
    if _dynamic_search:
        var unchanged:=_overflow_stock_unchanged()
        _discard_overflow_candidate()
        _inconclusive("Scout D: "+reason+" | estoque preservado="+str(unchanged),not unchanged)
        return
    if not _epoch_current() or not is_instance_valid(_implicit_flow):
        _inconclusive(reason,true)
        return
    var state: Dictionary=_implicit_flow.state()
    if not _overflow_stock_unchanged():
        _inconclusive("Ledger alterado durante tentativa",true)
        return
    runtime.hybrid_cancel_observation()
    runtime.hydraulic_preview_cancel()
    _discard_overflow_candidate()
    _overflow_plans.clear()
    _overflow_plan={}
    _overflow_note=reason
    _implicit_pause_seen=true
    _mode="IMPLICIT_BOCA_PAUSADA"
    print("HYD_LAB IMPLICIT_OVERFLOW_PAUSED scenario=",_scenario," basin=",_implicit_models.size()," reason=",reason," total_ml=",state.total_ml," input_ml=",state.input_ml," conserved=",state.conserved)
    _implicit_fill_hud()

func _retry_overflow(reason: String, diagnostic: Dictionary) -> void:
    print("HYD_LAB IMPLICIT_OVERFLOW_REJECT scenario=",_scenario," basin=",_implicit_models.size()," attempt=",_overflow_attempt," reason=",reason," witness=",diagnostic," auto_key=",_auto_key)
    if not _overflow_stock_unchanged() or _overflow_attempt>=_overflow_plans.size():
        _pause_overflow(reason)
        return
    _discard_overflow_candidate()
    _mode="IMPLICIT_OVERFLOW_RETRY"
    _deadline=Time.get_ticks_msec()+60000
    _show("Saida nao confirmada. Nova tentativa fisica; agua preservada.")

func _start_overflow_attempt() -> void:
    if _overflow_attempt>=_overflow_plans.size() or not _overflow_stock_unchanged():
        _pause_overflow("Tentativas da soleira esgotadas")
        return
    _overflow_plan=_overflow_plans[_overflow_attempt].duplicate(true)
    _overflow_attempt+=1
    var start: Vector3=_overflow_plan.start
    var direction: Vector3=_overflow_plan.direction
    var speed: float=_overflow_plan.speed
    _geometric_job=null
    _geometric_candidate=false
    var use_geometry:=_auto_mode and not _fixture and OS.get_environment("HYD_LAB_GEOMETRIC_SCOUT")=="1" and not _geometric_force_gravity and _overflow_plan.has("seed_bed")
    _geometric_force_gravity=false
    if use_geometry:
        _geometric_job=GEOMETRIC_SCOUT.new()
        if not _geometric_job.begin(runtime.geometry_query,start,_launch_revision,_launch_generation):
            _geometric_job=null
            print("HYD_LAB GEOMETRIC_SCOUT_FALLBACK reason=BEGIN_REJECTED basin=",_auto_key.x+1," port=",_auto_key.y+1)
    if not is_instance_valid(_geometric_job) and not runtime.hybrid_submit_seed_observation(runtime.terrain.to_global(start),direction,material,speed):
        if _auto_mode:
            print("HYD_LAB AUTO_SCOUT_LAUNCH_REJECT basin=",_auto_key.x+1," port=",_auto_key.y+1," attempt=",_overflow_attempt," start=",start," direction=",direction," speed=",speed)
            _retry_overflow("LAUNCH_REJECTED",{"start":start,"direction":direction,"speed":speed})
        else:
            _pause_overflow("Scout de transbordamento recusado na soleira")
        return
    if _auto_mode and not is_instance_valid(_geometric_job):
        print("HYD_LAB AUTO_SCOUT_LAUNCHED basin=",_auto_key.x+1," port=",_auto_key.y+1," early=",_auto.is_early(_auto_key)," attempt=",_overflow_attempt," start=",start," direction=",direction," speed=",speed," cut=",_overflow_plan.get("cut",Vector3.INF)," crest=",_overflow_plan.crest," downstream_bed=",_overflow_plan.get("seed_bed",Vector3.INF)," prefix_samples=",_overflow_plan.get("prefix",PackedVector3Array()).size())
    _implicit_receiver=true
    _selected_mark=null
    _selected_material=null
    _implicit_view=IMPLICIT_VIEW.new()
    runtime.terrain.add_child(_implicit_view)
    _implicit_view.set_xray(_xray)
    _implicit_view.set_search_visible(_show_cubes)
    _implicit_cursor=0
    _implicit_final_shell=PackedVector3Array()
    _implicit_final_top=PackedVector3Array()
    _implicit_current_model=null
    _implicit_control_seed=null
    _implicit_current_mouth={}
    _last_total=-1
    _cell_snapshots=0
    _cell_changes=0
    _dom_final=false
    _dom_progress=false
    _motion_observed=false
    _dynamics_observed=false
    _rest_observed=false
    _last_steps=-1
    _last_phase=""
    _last_draw=0
    _marker.position=start
    _trail.mesh=null
    _draw_trace(PackedVector3Array([start]))
    _mode="GEOMETRIC_SCOUT" if is_instance_valid(_geometric_job) else "VOO"
    _scout_started=Time.get_ticks_msec()
    _last_scout_dwell={}
    if is_instance_valid(_geometric_job):
        print("HYD_LAB GEOMETRIC_SCOUT_START basin=",_auto_key.x+1," port=",_auto_key.y+1," start=",start," revision=",_launch_revision," generation=",_launch_generation," budget_us=3000")
        _show("Scout geometrico: descida SDF (roxo), sem simulacao de voo.")
        return
    print("HYD_LAB IMPLICIT_OVERFLOW_LAUNCH PASS scenario=",_scenario," from_basin=",_network_from+1 if _network else _implicit_views.size()," start=",start," direction=",direction.normalized()," speed=",speed," attempt=",_overflow_attempt)
    _show("Scout antecipado da bacia %d boca %d; agua segue nos links ja observados."%[_auto_key.x+1,_auto_key.y+1] if _auto_mode else "Scout da boca %d em voo; bacias anteriores cheias, sem nova transferencia ate receptor."%_implicit_views.size())

# An unconfirmed geometric candidate never debits the ledger. Retry the
# identical downstream plan with the original gravity Scout, after draining DOM.
func _geometric_fallback(reason: String) -> bool:
    if not (_geometric_candidate or is_instance_valid(_geometric_job)) or not _auto_mode or not _epoch_current() or not _overflow_stock_unchanged():
        return false
    print("HYD_LAB GEOMETRIC_SCOUT_FALLBACK basin=",_auto_key.x+1," port=",_auto_key.y+1," attempt=",_overflow_attempt," reason=",reason)
    runtime.hydraulic_preview_cancel()
    if is_instance_valid(_surface_marker):
        _surface_marker.queue_free()
    if is_instance_valid(_surface_trail):
        _surface_trail.queue_free()
    _surface_marker=null
    _surface_trail=null
    _surface_path=PackedVector3Array()
    _discard_overflow_candidate()
    _overflow_attempt=maxi(0,_overflow_attempt-1)
    _geometric_force_gravity=true
    _mode="IMPLICIT_OVERFLOW_RETRY"
    _deadline=Time.get_ticks_msec()+60000
    _show("Candidato geometrico nao confirmado; repetindo a mesma boca com Scout gravitacional.")
    return true

func _geometric_frame(now: int) -> void:
    if not is_instance_valid(_geometric_job):
        _auto_abort("GEOMETRIC_JOB_MISSING")
        return
    var result: Dictionary=_geometric_job.work(4,3000)
    if now-_last_draw>=150 or result.status!="PENDING":
        _last_draw=now
        _draw_surface_scout(result.get("trace",PackedVector3Array()))
        _marker.position=result.get("rest",_overflow_plan.start)
        _show("Scout geometrico | %d avancos | %d amostras SDF | camera livre"%[int(result.get("moves",0)),int(result.get("samples",0))])
    if result.status=="PENDING":
        return
    print("HYD_LAB GEOMETRIC_SCOUT_RESULT status=",result.status," reason=",result.reason," basin=",_auto_key.x+1," port=",_auto_key.y+1," rest=",result.rest," moves=",result.moves," samples=",result.samples," captures=",result.captures," tiles=",result.tiles," elapsed_ms=",result.elapsed_ms," peak_work_us=",result.peak_work_us," physical_route=false")
    if result.get("physical_route",true) or result.get("authorized",true) or result.get("certified",true) or result.revision!=_launch_revision or result.generation!=_launch_generation or not _epoch_current():
        _auto_abort("GEOMETRIC_EPOCH_OR_PROVENANCE_REJECTED")
        return
    if result.status!="OBSERVED_GEOMETRIC_DESCENT":
        if not _geometric_fallback(str(result.reason)):
            _auto_abort("GEOMETRIC_REJECTED")
        return
    var points: PackedVector3Array=result.trace
    var departure: Dictionary=OVERFLOW.departure(_overflow_plan,points,result.rest,_auto.nodes[_auto_key.x].model,_launch_revision,_launch_generation)
    if not departure.ok:
        if not _geometric_fallback(str(departure.reason)):
            _auto_abort(str(departure.reason))
        return
    _geometric_candidate=true
    _geometric_job=null
    _overflow_plan["scout_method"]="GEOMETRIC"
    _implicit_route=points
    _implicit_route_steps=points.size()-1
    _implicit_route_length=0.0
    for i in range(1,points.size()):
        _implicit_route_length+=points[i-1].distance_to(points[i])
    _rest=result.rest
    _mode="REPOUSO"
    _deadline=now+60000
    print("HYD_LAB GEOMETRIC_DEPARTURE PASS basin=",_auto_key.x+1," port=",_auto_key.y+1," rest=",_rest," path_m=",_implicit_route_length," physical_route=false")
    _show("Fundo geometrico candidato; aguardando confirmacao DOM.")

# Equal-head return into the already linked predecessor nominates a
# combined search, even at separate points along a wide or curved sill.
# Native still proves the connected union and accounts before any commit.
func _tail_outlet() -> Dictionary:
    if not _epoch_current():
        return {"kind":"INVALID","reason":"STALE"}
    if _network:
        var state: Dictionary=_implicit_flow.state()
        return MERGE.classify_network(_implicit_models,state,_implicit_routes,_implicit_edge_mouths,_network_from,_implicit_mouth,_launch_revision,_launch_generation)
    return MERGE.classify(_implicit_models,_implicit_mouths,_implicit_routes,_launch_revision,_launch_generation)

func _shared_tail_rim() -> bool:
    return _tail_outlet().kind=="MERGE_CANDIDATE"

func _pause_merge(reason: String) -> void:
    if not _epoch_current() or not is_instance_valid(_implicit_flow) or not _no_authority() or not OVERFLOW.same_full_stock(_implicit_merge_before,_implicit_flow.state()):
        _inconclusive("Fusao: estado/epoch invalido: "+reason,true)
        return
    var state: Dictionary=_implicit_flow.state()
    runtime.hydraulic_preview_cancel()
    _discard_overflow_candidate()
    _implicit_merge_search=false
    _implicit_merge_before={}
    _overflow_note="Fusao nao confirmada: "+reason
    _implicit_pause_seen=true
    _mode="IMPLICIT_BOCA_PAUSADA"
    print("HYD_LAB IMPLICIT_MERGE_PAUSED scenario=",_scenario," basins=",state.basin_count," links=",state.link_count," total_ml=",state.total_ml," input_ml=",state.input_ml," conserved=",state.conserved," reason=",reason)
    _implicit_fill_hud()

func _begin_implicit_merge() -> void:
    if not _shared_tail_rim() or not runtime.hydraulic_preview_idle() or not _epoch_current():
        return
    var target:=_tail_outlet()
    var parent:=int(target.receiver)-1
    var child:=int(target.tail)-1
    _implicit_merge_pair=Vector2i(parent,child)
    if _network:
        _rest=_network_rest[child]
    _implicit_merge_before=_implicit_flow.state().duplicate(true)
    _overflow_note=""
    var nomination:=REQUEST.from_rest(runtime,_rest,_rise_ticks,_radius,material)
    if nomination.get("status")!="NOMINATED":
        _pause_merge("Seed de fusao indisponivel")
        return
    _implicit_merge_upper=int(_implicit_mouth.activation_ticks)+1
    nomination.request["lab_implicit"]=true
    nomination.request["lab_merge_upper"]=_implicit_merge_upper
    nomination.request["lab_merge_models"]=[_implicit_models[parent],_implicit_models[child]]
    # Bound the union by the lowest still-external incoming account.
    # Several incoming routes may share one upstream account.
    var upstream:=-1
    var upstream_ceiling:=2147483647
    for link: Dictionary in _implicit_merge_before.links:
        var from:=int(link.from)
        if from in [parent,child] or int(link.to) not in [parent,child]:
            continue
        var profile: Dictionary=_implicit_models[from].water_profile(_launch_revision,_launch_generation)
        if profile.get("status")!="OBSERVED_PROFILE":
            _pause_merge("Perfil de entrada externa indisponivel")
            return
        if int(profile.ceiling_ticks)<upstream_ceiling:
            upstream=from
            upstream_ceiling=int(profile.ceiling_ticks)
    if upstream>=0:
        nomination.request["lab_merge_upstream"]=_implicit_models[upstream]
        nomination.request["lab_merge_upstream_ceiling"]=upstream_ceiling
        print("HYD_LAB IMPLICIT_MERGE_UPSTREAM_BOUND scenario=",_scenario," basin=",upstream+1," ceiling_ticks=",upstream_ceiling)
    if not runtime.hydraulic_preview_begin(nomination.request):
        _pause_merge("Busca conjunta recusada")
        return
    _implicit_merge_search=true
    _implicit_view=IMPLICIT_VIEW.new()
    runtime.terrain.add_child(_implicit_view)
    _implicit_view.set_xray(_xray)
    _implicit_view.set_search_visible(_show_cubes)
    _selected_mark=null
    _selected_material=null
    _implicit_cursor=0
    _implicit_final_shell=PackedVector3Array()
    _implicit_final_top=PackedVector3Array()
    _implicit_current_model=null
    _implicit_control_seed=null
    _implicit_current_mouth={}
    _cell_snapshots=0
    _cell_changes=0
    _dom_progress=false
    _dom_final=false
    _last_draw=0
    _last_phase=""
    _mode="DOM"
    print("HYD_LAB IMPLICIT_MERGE_BEGIN scenario=",_scenario," basins=",_implicit_models.size()," crossing_upper_ticks=",_implicit_merge_upper," crest=",_implicit_mouth.position)
    _show("Verificando conexao e nova soleira. Agua antiga preservada.")

func _commit_implicit_merge() -> void:
    if not _epoch_current() or not _no_authority() or not _shared_tail_rim() or _implicit_current_mouth.is_empty() or _implicit_final_ceiling<_implicit_merge_upper:
        _pause_merge("Nova soleira/epoch nao observada")
        return
    var before: Dictionary=_implicit_flow.state()
    if not OVERFLOW.same_full_stock(_implicit_merge_before,before):
        _inconclusive("Fusao: ledger alterado durante busca",true)
        return
    var parent:=_implicit_merge_pair.x
    var child:=_implicit_merge_pair.y
    var target:=_tail_outlet()
    if int(target.get("receiver",0))-1!=parent or int(target.get("tail",0))-1!=child:
        _pause_merge("Identidade da fusao mudou")
        return
    var joined: RefCounted=_implicit_flow.merge_implicit_pair(parent,child,_implicit_current_model,_implicit_merge_upper)
    if not is_instance_valid(joined):
        _pause_merge(str(_implicit_flow.state().get("merge_reason","UNKNOWN")))
        return
    var after: Dictionary=_implicit_flow.state()
    var audit:=MERGE.audit_pair(before,after,parent,child)
    if audit.is_empty():
        _inconclusive("Fusao: auditoria de grupos e links invalidos",true)
        return
    var tail: Dictionary=after.basins[int(audit.joined)]
    if not _implicit_water_sync(_implicit_view,joined,int(tail.stock_ml),float(tail.height_m)):
        _inconclusive("Fusao: recorte de agua indisponivel",true)
        return
    for i in [parent,child]:
        _implicit_views[i].queue_free()
        var old_mark: MeshInstance3D=_implicit_marks[i]
        if is_instance_valid(old_mark):
            old_mark.queue_free()
        if _network:
            for mark: MeshInstance3D in _network_markers[i]:
                if is_instance_valid(mark) and not mark.is_queued_for_deletion():
                    mark.queue_free()
    _implicit_views[parent]=_implicit_view
    _implicit_models[parent]=joined
    _implicit_marks[parent]=_selected_mark
    _implicit_mouths[parent]=_implicit_current_mouth.duplicate(true)
    if _network:
        _network_store(parent)
    for collection in [_implicit_views,_implicit_models,_implicit_marks,_implicit_mouths]:
        collection.remove_at(child)
    if _network:
        for collection in [_network_markers,_network_inventory,_network_used,_network_rest]:
            collection.remove_at(child)
        _network_from=int(audit.joined)
        _network_index=0
    if _fixture_merge:
        var left:=_fixture_ids[parent]
        var right:=_fixture_ids[child]
        _fixture_ids[parent]=4 if left==1 and right==3 else 5 if left==2 and right==4 else 6 if _fixture_multilink and left==0 and right==5 else -1
        _fixture_ids.remove_at(child)
        if -1 in _fixture_ids:
            _inconclusive("Fixture: fusao fora da ordem das soleiras",true)
            return
    # Native stable link IDs determine the compaction, not tail position.
    var next_routes: Array[PackedVector3Array]=[]
    var next_nodes: Array[MeshInstance3D]=[]
    var next_mouths: Array[Dictionary]=[]
    for i: int in audit.retained:
        next_routes.append(_implicit_routes[i])
        next_nodes.append(_implicit_link_nodes[i])
        next_mouths.append(_implicit_edge_mouths[i])
    for i: int in audit.removed_indices:
        _implicit_link_nodes[i].queue_free()
    _implicit_routes=next_routes
    _implicit_link_nodes=next_nodes
    _implicit_edge_mouths=next_mouths
    if is_instance_valid(_implicit_packets):
        _implicit_packets.multimesh=null
    _trail.mesh=null
    if _network:
        print("HYD_LAB NETWORK_MERGE_REMAP PASS scenario=",_scenario," retained=",after.link_count," internal_removed=",audit.removed_indices.size()," joined_index=",int(audit.joined)+1," stable_ids=true stock=true")
    _implicit_mouth=_implicit_current_mouth
    _implicit_current_model=joined
    _implicit_merge_search=false
    _implicit_merge_before={}
    _overflow_note=""
    _implicit_merge_pending_fill=true
    _implicit_pause_seen=false
    _mode="IMPLICIT_FLUXO_PAUSADO"
    print("HYD_LAB IMPLICIT_MERGE_HIERARCHY scenario=",_scenario," source_identity=",after.source_identity," source_group=",after.source_group," merge_count=",after.merge_count," parent=",after.last_merge.group," children=",after.last_merge.left,",",after.last_merge.right," ceiling_ticks=",after.last_merge.ceiling_ticks)
    print("HYD_LAB IMPLICIT_MERGE_COMMIT PASS scenario=",_scenario," old_basins=",before.basin_count," basins=",after.basin_count," links=",after.link_count," total_ml=",after.total_ml," input_ml=",after.input_ml," stock_ml=",tail.stock_ml," ceiling_ticks=",_implicit_final_ceiling," conserved=true no_authority=true")
    _implicit_fill_hud()
    _show("FUSAO CONFIRMADA | %.1f L na bacia unificada. P retoma enchimento; nova soleira externa."%(float(tail.stock_ml)/1000.0))

func _implicit_water_sync(view: Node3D,model: RefCounted,volume: int,height: float) -> bool:
    if not is_instance_valid(view) or not is_instance_valid(model):
        return false
    if volume==0:
        return view.set_water(PackedVector3Array(),height)
    if view.water_count>0 and is_equal_approx(view.water_height,height):
        return true
    var section: Dictionary=model.water_section(_launch_revision,_launch_generation,height)
    if section.get("status")!="OBSERVED_WATER_SECTION" or section.get("authorized",true) or section.get("certified",true) or section.get("revision")!=_launch_revision or section.get("generation")!=_launch_generation:
        return false
    return view.set_water(section.vertices,height)

func _draw_implicit_packets(state: Dictionary) -> void:
    if _implicit_routes.is_empty():
        return
    if not is_instance_valid(_implicit_packets):
        _implicit_packets=MultiMeshInstance3D.new()
        runtime.terrain.add_child(_implicit_packets)
        _implicit_packets.material_override=_material_for(Color(0.025,0.28,0.95))
    _implicit_packets.material_override.no_depth_test=_xray
    var packets: Array=_implicit_flow.packets()
    var mm:=MultiMesh.new()
    mm.transform_format=MultiMesh.TRANSFORM_3D
    var ball:=SphereMesh.new()
    ball.radius=0.08
    ball.height=0.16
    mm.mesh=ball
    mm.instance_count=packets.size()
    for i in range(packets.size()):
        var packet: Dictionary=packets[i]
        var edge:=int(packet.link)
        if edge<0 or edge>=_implicit_routes.size():
            continue
        var path: PackedVector3Array=_implicit_routes[edge]
        if path.size()<2:
            continue
        var phase:=clampf(float(int(state.tick)-int(packet.departure_tick))/float(maxi(1,int(packet.due_tick)-int(packet.departure_tick))),0.0,1.0)
        var f:=phase*float(path.size()-1)
        var n:=mini(floori(f),path.size()-2)
        mm.set_instance_transform(i,Transform3D(Basis.IDENTITY,path[n].lerp(path[n+1],f-float(n))))
    _implicit_packets.multimesh=mm

func _advance_implicit_fill(now: int) -> void:
    if not is_instance_valid(_implicit_flow) or not _epoch_current() or not _no_authority():
        _inconclusive("Ledger implicito desatualizado",true)
        return
    var state: Dictionary=_implicit_flow.state()
    if state.get("status")!="EXPERIMENTAL" or not state.get("conserved",false) or state.get("authorized",true) or state.get("certified",true) or state.get("transfer_authorized",true):
        _inconclusive("Massa implicita invalida",true)
        return
    if _mode not in ["IMPLICIT_ENCHENDO","IMPLICIT_FLUXO"] or now<_fill_due:
        return
    _fill_due=now+100
    # Only the first basin receives input, bounded by remaining space in
    # the ENTIRE admitted cascade (including all in-flight commitments).
    for i in range(_implicit_speed):
        var amount:=_next_dose(int(state.remaining_ml),0,_dose_l)
        if amount>0:
            _fill_command+=1
            if _implicit_flow.input(_fill_command,amount)!=0:
                _inconclusive("Entrada recusada pelo ledger implicito",true)
                return
        if not _implicit_flow.step():
            _inconclusive("Limite do ledger de teste ou tick recusado")
            return
        state=_implicit_flow.state()
        if not state.conserved:
            _inconclusive("Conservacao violada",true)
            return
        if _fixture:
            _fixture_observe_transit(state)
        if state.full:
            if _network:
                if _network_select(false):
                    _mode="IMPLICIT_BOCA_PAUSADA"
                    _implicit_pause_seen=true
                else:
                    _mode="IMPLICIT_LIMITE"
                    _implicit_mouth={}
                break
            if _implicit_mouth.is_empty():
                _mode="IMPLICIT_LIMITE"
                print("HYD_LAB IMPLICIT_TAIL_LIMIT scenario=",_scenario," basin=",_implicit_views.size()," reason=NO_JOINED_MOUTH")
            else:
                _mode="IMPLICIT_BOCA_PAUSADA"
                _implicit_pause_seen=true
                var mark: MeshInstance3D=_implicit_marks[-1]
                if is_instance_valid(mark):
                    mark.material_override.albedo_color=Color(1.0,0.04,0.02)
                    mark.scale=Vector3.ONE*1.6
                print("HYD_LAB IMPLICIT_MOUTH_PAUSE PASS scenario=",_scenario," basin=",_implicit_views.size()," stock_ml=",state.basins[-1].stock_ml," tick=",state.tick," pending_ml=",state.pending_ml," crest=",_implicit_mouth.position)
            break
    var basins: Array=state.basins
    if basins.size()!=_implicit_views.size() or basins.size()!=_implicit_models.size() or int(state.link_count)!=_implicit_routes.size():
        _inconclusive("Identidade da cascata invalida",true)
        return
    var all_visible:=true
    for j in range(basins.size()):
        var basin: Dictionary=basins[j]
        if not _implicit_water_sync(_implicit_views[j],_implicit_models[j],int(basin.stock_ml),float(basin.height_m)):
            _inconclusive("Recorte de agua invalido na bacia "+str(j+1),true)
            return
        all_visible=all_visible and _implicit_views[j].water_count>0
    if _implicit_views[0].water_count>0 and not _implicit_water_seen:
        _implicit_water_seen=true
        print("HYD_LAB IMPLICIT_WATER_VISIBLE PASS scenario=",_scenario," source_ml=",state.source_ml," triangles=",int(_implicit_views[0].water_count/3.0))
    if basins.size()>1:
        _draw_implicit_packets(state)
        if not _implicit_flow_pass and _implicit_source_ready and _implicit_water_seen and all_visible and _camera_moved and basins[1].stock_ml>0 and _no_authority():
            _implicit_flow_pass=true
            print("HYD_LAB IMPLICIT_FLOW PASS scenario=",_scenario," source_ml=",state.source_ml," destination_ml=",basins[1].stock_ml," pending_ml=",state.pending_ml," transit_ml=",state.transit_ml," input_ml=",state.input_ml," conserved=true camera=true no_authority=true")
        if state.full and all_visible and _camera_moved and _implicit_flow_pass and _no_authority():
            print("HYD_LAB IMPLICIT_CASCADE_FULL PASS scenario=",_scenario," basins=",basins.size()," links=",state.link_count," total_ml=",state.total_ml," input_ml=",state.input_ml," transit_ml=",state.transit_ml," pending_ml=",state.pending_ml," conserved=true")
            if _implicit_merge_pending_fill:
                _implicit_merge_pending_fill=false
                print("HYD_LAB IMPLICIT_MERGE_CONTINUED PASS scenario=",_scenario," basins=",basins.size()," links=",state.link_count," merge_count=",state.merge_count," source_identity=",state.source_identity," source_group=",state.source_group," total_ml=",state.total_ml," input_ml=",state.input_ml," transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true")
            if basins.size()>=3 and _implicit_all_live and not _implicit_cascade_pass:
                _implicit_cascade_pass=true
                print("HYD_LAB IMPLICIT_CASCADE PASS scenario=",_scenario," basins=",basins.size()," links=",state.link_count," total_ml=",state.total_ml," input_ml=",state.input_ml," transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true")
    if _network and state.full and all_visible and _camera_moved and _no_authority():
        var outgoing: Dictionary={}
        var branch:=false
        for link: Dictionary in state.links:
            outgoing[link.from]=int(outgoing.get(link.from,0))+1
            branch=branch or int(outgoing[link.from])>=2
        if branch and _camera_moved and _network_has_water():
            print("HYD_LAB NETWORK_FULL PASS scenario=",_scenario," basins=",state.basin_count," links=",state.link_count," total_ml=",state.total_ml," input_ml=",state.input_ml," transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true")
    if _fixture and state.full:
        if _rating_mode and basins.size()==1:
            _fixture_verify_rating(state,all_visible)
        elif basins.size()==4 and state.link_count==4 and _fixture_merge_stage==0:
            _fixture_verify(state,all_visible)
        elif _fixture_merge and _fixture_merge_stage>0:
            _fixture_verify_merge(state,all_visible)
    if basins.size()==1 and state.full and all_visible and _camera_moved and _implicit_merge_pending_fill and not _implicit_mouth.is_empty() and _no_authority():
        _implicit_merge_pending_fill=false
        print("HYD_LAB IMPLICIT_MERGE_CONTINUED PASS scenario=",_scenario," basins=1 links=0 merge_count=",state.merge_count," source_identity=",state.source_identity," source_group=",state.source_group," total_ml=",state.total_ml," input_ml=",state.input_ml," transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true")
    _implicit_fill_hud()

# Exact native curve, integer mL. Never add pending overflow before the
# explicit mouth pause, and never treat the observation ceiling as a mouth.
func _fill_plan(receipt: Dictionary) -> Dictionary:
    var source: Dictionary=receipt.get("source",{})
    var profile: Dictionary=source.get("profile",{})
    var curve: PackedInt64Array=profile.get("capacity_samples_ml",PackedInt64Array())
    var floor_tick:=int(profile.get("floor_ticks",0))
    var ceiling:=int(profile.get("ceiling_ticks",0))
    var capacity:=int(profile.get("capacity_ml",0))
    var mouths: Dictionary=source.get("lab_mouths",{})
    if curve.size()<2 or curve.size()!=ceiling-floor_tick+1 or curve[0]!=0 or curve[-1]!=capacity or capacity<=0:
        return {}
    if source.has("rim_survey"):
        var rim: Dictionary=source.get("lab_rim_witness",{})
        var crest: Vector3=rim.get("position",Vector3.INF)
        var downstream: Vector3=rim.get("downstream",Vector3.INF)
        var chain: Dictionary=rim.get("chain",{})
        if rim.get("status")!="OBSERVED_LOCAL_RIM" or rim.get("authorized",true) or rim.get("certified",true) or rim.get("minimum_proven",true) or rim.get("revision")!=receipt.get("revision") or rim.get("generation")!=receipt.get("generation") or rim.get("activation_ticks")!=ceiling or not crest.is_finite() or not downstream.is_finite() or crest.y<float(ceiling)/16.0 or crest.y-float(ceiling)/16.0>0.06251 or crest.y-downstream.y<0.20 or chain.get("status")!="CONNECTED" or chain.get("authorized",true) or chain.get("ceiling")!=ceiling:
            return {}
        return {"limit":capacity,"groups":PackedInt32Array(),"selected":rim}
    if mouths.get("status")!="OBSERVED_MOUTHS" or mouths.get("authorized",true) or mouths.get("certified",true) or mouths.get("minimum_proven",true) or mouths.get("revision")!=receipt.get("revision") or mouths.get("generation")!=receipt.get("generation") or mouths.get("ceiling_ticks")!=ceiling:
        return {}
    var groups: PackedInt32Array=mouths.get("groups",PackedInt32Array())
    if groups.size()!=int(mouths.get("count",-1))*8:
        return {}
    for i in range(0,groups.size(),8):
        if groups[i+3] not in [0,1,2] or groups[i+4] not in [-1,1] or groups[i+7]<=0:
            return {}
    var selected: Dictionary=mouths.get("selected",{})
    if selected.is_empty():
        return {"limit":capacity,"groups":groups,"selected":{}}
    var activation:=int(selected.get("activation_ticks",floor_tick))
    var axis:=int(selected.get("axis",-1))
    var inside: Vector3i=selected.get("inside_cell",Vector3i.ZERO)
    var outside: Vector3i=selected.get("outside_cell",Vector3i.ZERO)
    var direction:=int(selected.get("direction",0))
    var chain: Dictionary=mouths.get("selected_chain",{})
    if selected.get("status")!="CANDIDATE" or selected.get("authorized",true) or selected.get("revision")!=receipt.get("revision") or selected.get("generation")!=receipt.get("generation") or axis not in [0,2] or direction not in [-1,1] or activation!=inside.y+1 or activation<=floor_tick or activation>ceiling or chain.get("status")!="CONNECTED" or chain.get("authorized",true) or chain.get("ceiling")!=ceiling:
        return {}
    var adjacent:=inside
    adjacent[axis]+=direction
    if adjacent!=outside or curve[activation-floor_tick]<=0:
        return {}
    return {"limit":curve[activation-floor_tick],"groups":groups,"selected":selected}

func _no_authority() -> bool:
    return runtime.session.get_scout_session_state().get("accounts",-1)==0 and not runtime._scout_publication_live and not runtime._scout_publication_pending

func _draw_mouths(groups: PackedInt32Array) -> void:
    _mouth_material=_material_for(Color.WHITE)
    _mouth_material.vertex_color_use_as_albedo=true
    _mouth_marks=MultiMeshInstance3D.new()
    runtime.terrain.add_child(_mouth_marks)
    var mm:=MultiMesh.new()
    mm.transform_format=MultiMesh.TRANSFORM_3D
    mm.use_colors=true
    var sphere:=SphereMesh.new()
    sphere.radius=0.075
    sphere.height=0.15
    mm.mesh=sphere
    mm.instance_count=int(groups.size()/8.0)
    for i in range(mm.instance_count):
        var j:=i*8
        var axis:=groups[j+3]
        var direction:=groups[j+4]
        var center:=Vector3(groups[j],groups[j+1],groups[j+2])+Vector3.ONE*0.5
        center[axis]+=0.5*direction
        mm.set_instance_transform(i,Transform3D(Basis.IDENTITY,center/16.0))
        mm.set_instance_color(i,Color(1.0,0.58,0.12) if axis!=1 else Color(0.58,0.58,0.70))
    _mouth_marks.multimesh=mm
    _mouth_marks.material_override=_mouth_material
    if not _selected.is_empty():
        _selected_material=_material_for(Color(1.0,0.4,0.02))
        _selected_mark=MeshInstance3D.new()
        runtime.terrain.add_child(_selected_mark)
        var marker:=SphereMesh.new()
        marker.radius=0.16
        marker.height=0.32
        _selected_mark.mesh=marker
        _selected_mark.material_override=_selected_material
        if _selected.get("status")=="OBSERVED_LOCAL_RIM":
            _selected_mark.position=_selected.position
        else:
            var point:=Vector3(_selected.inside_cell)+Vector3.ONE*0.5
            point[int(_selected.axis)]+=0.5*float(_selected.direction)
            _selected_mark.position=point/16.0

func _begin_fill(receipt: Dictionary) -> bool:
    var plan:=_fill_plan(receipt)
    if plan.is_empty() or not _no_authority():
        return false
    _fill_visual=preload("res://scripts/hydraulics/hydraulic_preview_visual.gd").new()
    runtime.terrain.add_child(_fill_visual)
    if not _fill_visual.configure(receipt,true) or not runtime.hydraulic_source_preview_begin():
        _fill_visual.queue_free()
        _fill_visual=null
        return false
    _fill_visual.set_xray(_xray)
    _fill_limit=plan.limit
    _selected=plan.selected
    _mouth_count=1 if _selected.get("status")=="OBSERVED_LOCAL_RIM" else int(plan.groups.size()/8.0)
    _draw_mouths(plan.groups)
    var initial: Dictionary=runtime.hydraulic_link_state()
    if not _fill_visual.sync(initial,[]) or initial.get("source_ml",-1)!=0 or not _fill_state_ok(initial):
        _end_fill()
        return false
    print("HYD_LAB MOUTHS_OBSERVED PASS scenario=",_scenario," groups=",_mouth_count," selected=",_selected," limit_ml=",_fill_limit," minimum_proven=false")
    print("HYD_LAB FILL_READY PASS scenario=",_scenario," capacity_ml=",initial.source_capacity_ml," source_ml=0")
    return true

func _fill_state_ok(state: Dictionary) -> bool:
    return _no_authority() and state.get("status")=="EXPERIMENTAL" and state.get("source_only",false) and not state.get("authorized",true) and not state.get("certified",true) and not state.get("transfer_authorized",true) and state.get("conserved",false) and state.get("source_ml",-1)>=0 and state.get("source_ml",_fill_limit+1)<=_fill_limit and state.get("source_ml") == state.get("total_ml") and state.get("total_ml")==state.get("input_ml") and state.get("pending_ml",-1)==0 and state.get("output_ml",-1)==0 and state.get("destination_ml",-1)==0 and state.get("transit_ml",-1)==0

func _adjust_dose(change: int) -> void:
    if _auto_mode and is_instance_valid(_auto):
        if not _auto.replay_source_pending:
            _auto.source_lps=clampf(_auto.source_lps+float(change),0.0,100000.0)
        return
    if _variable_mode and is_instance_valid(_variable):
        _variable.source_lps=clampf(_variable.source_lps+float(change),0.0,100000.0)
        _variable_equil_ticks=0
        return
    if _implicit_mode:
        if _mode not in ["IMPLICIT_PRONTO","IMPLICIT_ENCHENDO","IMPLICIT_PAUSADO","IMPLICIT_BOCA_PAUSADA","IMPLICIT_FLUXO","IMPLICIT_FLUXO_PAUSADO"]:
            return
        _dose_l=clampi(_dose_l+change,100,100000)
        _implicit_fill_hud()
        return
    if _mode not in ["PRONTO","ENCHENDO","PAUSADO"]:
        return
    _dose_l=clampi(_dose_l+change,100,100000)
    _fill_hud()

func _toggle_fill() -> void:
    if _auto_mode and is_instance_valid(_auto):
        _auto.toggle_source()
        return
    if _variable_mode and is_instance_valid(_variable):
        _variable_toggle_source()
        return
    if _implicit_mode:
        _toggle_implicit_fill()
        return
    if _mode=="BOCA_PAUSADA":
        _show("Boca candidata identificada. Emissao automatica sera ligada na entrega 3; agua permanece conservada.")
        return
    if _mode=="ENCHENDO":
        _mode="PAUSADO"
    elif _mode in ["PRONTO","PAUSADO"] and is_instance_valid(runtime._hydraulic_link):
        _mode="ENCHENDO"
        _fill_due=Time.get_ticks_msec()
    else:
        return
    _fill_hud()

func _fill_hud() -> void:
    var state: Dictionary=runtime.hydraulic_link_state()
    var note: String="Laranja: soleira local observada; cota de agua ate 6,25 cm abaixo." if _selected.get("status")=="OBSERVED_LOCAL_RIM" else "Laranja: boca lateral candidata | cinza: face horizontal (nao e vertedouro)."
    if _selected.is_empty():
        note="Sem boca lateral observada. A cota de busca NAO e uma soleira."
    if _mode=="BOCA_PAUSADA":
        note="PAUSA na boca destacada em vermelho; posicione a camera. Sem emissao nesta entrega."
    if _mode=="LIMITE_OBSERVADO":
        note="Limite do perfil atingido sem saida comprovada. F10 para novo cenario."
    _show("%.3f / %.3f L | nivel %.4f m | dose %d L/s | %d grupos
%s"%[float(state.get("source_ml",0))/1000.0,float(_fill_limit)/1000.0,float(state.get("source_height_m",0.0)),_dose_l,_mouth_count,note])

static func _next_dose(limit_ml: int, volume_ml: int, liters_per_second: int) -> int:
    return maxi(0,mini(liters_per_second*100,limit_ml-volume_ml))

func _advance_fill(now: int) -> void:
    var before: Dictionary=runtime.hydraulic_link_state()
    if not _fill_state_ok(before):
        _inconclusive("Ledger desatualizado ou invalido",true)
        return
    if _mode=="BOCA_PAUSADA" and not _stage2_pass and _pause_tick>=0 and now-_pause_since>=300:
        var valid_pause: bool=_fill_exercised and _selected.get("status")=="OBSERVED_LOCAL_RIM" and before.tick==_pause_tick and before.source_ml==_fill_limit and absf(float(before.source_height_m)-float(_selected.activation_ticks)/16.0)<0.00001
        _stage2_pass=_stage1_pass and valid_pause
        _surface_pause_pass=_surface_scenario_pass and valid_pause
        if _surface_relocated:
            print("HYD_LAB SURFACE_MOUTH_PAUSE ", "PASS" if _surface_pause_pass else "INCONCLUSIVE"," scenario=",_scenario," tile=",_selected," state=",before)
        else:
            print("HYD_LAB MOUTH_PAUSE ", "PASS" if _stage2_pass else "INCONCLUSIVE"," scenario=",_scenario," tile=",_selected," state=",before)
        _pause_tick=-1
    if _mode!="ENCHENDO" or now<_fill_due:
        return
    # Native tick = 100 ms. Wall-clock presentation at one tick/100 ms,
    # never run catch-up doses across a mouth or while paused.
    _fill_due=now+100
    var amount:=_next_dose(_fill_limit,int(before.source_ml),_dose_l)
    if amount<=0:
        _inconclusive("Dose invalida")
        return
    _fill_command+=1
    if runtime.hydraulic_link_input(_fill_command,amount)!=0 or runtime.hydraulic_link_advance()!=1:
        _inconclusive("Ledger recusou a dose",true)
        return
    var state: Dictionary=runtime.hydraulic_link_state()
    if not _fill_state_ok(state) or int(state.source_ml)!=int(before.source_ml)+amount or not _fill_visual.sync(state,runtime.hydraulic_link_packets()):
        _inconclusive("Massa ou visual invalido",true)
        return
    if not _fill_exercised:
        _fill_exercised=true
        print("HYD_LAB FILL_CONSERVATION PASS scenario=",_scenario," ",state)
    if state.source_ml==_fill_limit:
        if _selected.is_empty():
            _mode="LIMITE_OBSERVADO"
            print("HYD_LAB FILL_LIMIT_NO_MOUTH scenario=",_scenario," ",state)
        else:
            _mode="BOCA_PAUSADA"
            _selected_material.albedo_color=Color(1.0,0.03,0.02)
            _selected_mark.scale=Vector3.ONE*1.6
            _pause_tick=int(state.tick)
            _pause_since=now
            print("HYD_LAB MOUTH_REACHED scenario=",_scenario," tile=",_selected," state=",state)
    _fill_hud()

func _end_fill() -> void:
    if is_instance_valid(_implicit_flow):
        _implicit_flow.freeze()
        print("HYD_LAB IMPLICIT_FLOW_RETIRED scenario=",_scenario," state=",_implicit_flow.state())
        _implicit_flow=null
    if is_instance_valid(runtime._hydraulic_link):
        var frozen: Dictionary=runtime.hydraulic_link_end()
        if is_instance_valid(_fill_visual):
            _fill_visual.hide_stale()
        print("HYD_LAB FILL_RETIRED scenario=",_scenario," state=",frozen)

func _report() -> void:
    if _scenario==0:
        return
    # Never reinterpret an active experimental Ledger as production stock,
    # and preserve the original stage-1 gate before admitting that ledger.
    if is_instance_valid(runtime._hydraulic_link):
        return
    var no_authority: bool=_no_authority()
    if _implicit_mode:
        if _implicit_receiver:
            return
        # A fast search can finish between frames. Mark that distinction
        # separately; visual live qualification needs actual nonempty pages.
        _implicit_pass=_camera_moved and _motion_observed and _dynamics_observed and _rest_observed and _dom_final and _dom_progress and no_authority
        print("HYD_LAB IMPLICIT_SCENARIO ", "PASS" if _implicit_pass else "INCONCLUSIVE"," scenario=",_scenario," camera=",_camera_moved," motion=",_motion_observed," dynamics=",_dynamics_observed," rest=",_rest_observed," live_shell=",_dom_progress," profile=",_dom_final," no_authority=",no_authority," live_pages=",_cell_snapshots," relocated=",_surface_relocated)
        return
    var visual_ok: bool=_camera_moved and _motion_observed and _dynamics_observed and _rest_observed and _dom_progress and _dom_final and no_authority
    _stage1_pass=_stage1_pass or (visual_ok and not _surface_relocated)
    _surface_scenario_pass=_surface_scenario_pass or (visual_ok and _surface_relocated)
    if _surface_relocated:
        print("HYD_LAB SURFACE_SCENARIO ", "PASS" if _surface_scenario_pass else "INCONCLUSIVE"," scenario=",_scenario," camera=",_camera_moved," motion=",_motion_observed," dynamics=",_dynamics_observed," rest=",_rest_observed," live_cells=",_dom_progress," profile=",_dom_final," no_authority=",no_authority," physical_rest_at_seed=false")
    else:
        print("HYD_LAB SCENARIO ", "PASS" if _stage1_pass else "INCONCLUSIVE"," scenario=",_scenario," camera=",_camera_moved," motion=",_motion_observed," dynamics=",_dynamics_observed," rest=",_rest_observed," live_cells=",_dom_progress," profile=",_dom_final," no_authority=",no_authority)

func _session_summary() -> void:
    _auto_dom_timing("CLOSE",Time.get_ticks_msec())
    if is_instance_valid(_auto) and _auto_background_attempts>0:
        print("HYD_LAB AUTO_BACKGROUND_TIMING basin=",_auto_key.x+1," port=",_auto_key.y+1," dispatches=",_auto_background_calls," attempts=",_auto_background_attempts," total_us=",_auto_background_us," peak_us=",_auto_background_peak_us," source_frozen=true close=true")
    if _auto_mode and is_instance_valid(_auto):
        _auto_archive()
        var l: RefCounted=_auto.ledger
        var cascaded:=false
        for e in l.links:
            if e.a!=0 and e.delivered_ml>0:
                cascaded=true
        var diamond:=false
        var branches: Array[int]=[]
        for e: Dictionary in l.links:
            if e.a==0 and e.delivered_ml>0 and not branches.has(e.b):
                branches.append(e.b)
        for ea: Dictionary in l.links:
            for eb: Dictionary in l.links:
                if ea.a!=eb.a and branches.has(ea.a) and branches.has(eb.a) and ea.b==eb.b and ea.b!=0 and ea.delivered_ml>0 and eb.delivered_ml>0:
                    diamond=true
        var chain: Dictionary=l.cascade_chain()
        var criterion: bool=cascaded and diamond if _fixture else not chain.is_empty()
        print("HYD_LAB AUTO_CASCADE_CHAIN_CLOSE ", "PASS" if not chain.is_empty() else "INCONCLUSIVE"," distinct_forward_chain=",chain," minimum_per_edge_ml=1000"," conserved=",l.conserved())
        var extended: Dictionary=l.extended_cascade_chain()
        print("HYD_LAB AUTO_EXTENDED_CASCADE_CLOSE ", "PASS" if not extended.is_empty() else "INCONCLUSIVE"," distinct_forward_chain=",extended," minimum_per_edge_ml=1000 conserved=",l.conserved())
        print("HYD_LAB AUTO_SESSION ", "PASS" if criterion and _auto.prelaunches>0 and l.conserved() and _auto.fault.is_empty() and _no_authority() and (not _fixture or diamond) else "INCONCLUSIVE"," diamond=",diamond," basins=",l.profiles.size()," links=",l.links.size()," groups=",l.groups()," input_ml=",l.input_ml," transit_ml=",l.transit_ml()," waiting_ml=",l.waiting_total_ml()," flow_cache_ml=",l.cache_total_ml()," delivered_ml=",l.delivered_ml," prelaunches=",_auto.prelaunches," reused=",_auto.returned_receivers," history=",l.history.size()," source_on=",_auto.source_on," source_lps=",_auto.source_lps," replay_wait=",_auto.replay_source_pending," replay_started=",_auto.replay_source_started," conserved=",l.conserved()," no_authority=",_no_authority())
        return
    if _mode=="VOO" and not _last_scout_dwell.is_empty():
        print("HYD_LAB SCOUT_REST_AT_CLOSE scenario=",_scenario," ",_last_scout_dwell)
    if _variable_mode:
        if is_instance_valid(_variable):
            var passed: bool=_variable_flow and _variable_head and _variable_edit and _variable_equilibrium and _variable.conserved() and _variable.status=="READY" and _no_authority()
            print("HYD_LAB VARIABLE_SESSION ","PASS" if passed else "INCONCLUSIVE"," scenario=",_scenario," flow=",_variable_flow," head_response=",_variable_head," edit=",_variable_edit," equilibrium=",_variable_equilibrium," stock_ml=",_variable.stock_ml," input_ml=",_variable.input_ml," export_ml=",_variable.export_ml," conserved=",_variable.conserved()," blocked_input_ml=",_variable.blocked_input_ml," reason=",_variable.reason," no_authority=",_no_authority())
    elif _storage_mode:
        if is_instance_valid(_storage_control):
            print("HYD_LAB STORAGE_SESSION ","PASS" if _storage_changed and _storage_control.conserved() and _storage_fault.is_empty() and not _storage_visual_pending and _local_events.is_empty() and _storage_control.input_ml>=_storage_initial and _storage_control.excess_ml()==0 and _no_authority() else "INCONCLUSIVE"," scenario=",_scenario," changed=",_storage_changed," initial_ml=",_storage_initial," stock_ml=",_storage_control.stock_ml," input_ml=",_storage_control.input_ml," export_ml=",_storage_control.export_ml," excess_ml=",_storage_control.excess_ml()," conserved=",_storage_control.conserved()," no_authority=",_no_authority()," reason=",_storage_fault)
    elif _local_mode:
        print("HYD_LAB LOCAL_SESSION ", "PASS" if _local_receipt and _local_rate_step and _local_export_ml>0 and _no_authority() else "INCONCLUSIVE"," scenario=",_scenario," edited=",_local_receipt," level_response=",_local_rate_step," export_ml=",_local_export_ml," supplied_ml=",_local_export_ml," no_authority=",_no_authority())
    elif _adaptive_mode:
        print("HYD_LAB ADAPTIVE_SESSION ", "PASS" if _adaptive_baseline and _adaptive_after_edit and _no_authority() else "INCONCLUSIVE"," extended=",_adaptive_baseline," edit_reobserved=",_adaptive_after_edit," rechecks=",_adaptive_rechecks," no_authority=",_no_authority())
    _end_fill()
    _report()


class FocalHost extends Node:
    var terrain: Node3D

func _focal() -> void:
    runtime=FocalHost.new()
    root.add_child(runtime)
    runtime.terrain=Node3D.new()
    runtime.add_child(runtime.terrain)
    runtime.terrain.position=Vector3(-2,4,8)
    _launch_transform=Transform3D(Basis.IDENTITY,Vector3(1,5,9))
    inspection=Camera3D.new()
    root.add_child(inspection)
    inspection.position=Vector3(7,8,9)
    var camera_before:=inspection.global_transform
    _create_visuals()
    var points:=PackedVector3Array([Vector3(-1,2,3),Vector3(1,2,4)])
    _draw_trace(points)
    var data:=PackedInt32Array([-16,32,48,16,0,32,48,8])
    var valid:=_draw_cells(data)
    var mm:=_cubes.multimesh
    var ok:=valid and mm!=null and mm.instance_count==2 and _cell_transform(data,0).origin.is_equal_approx(Vector3(-1,2,3)) and _cell_transform(data,1).basis.get_scale().is_equal_approx(Vector3.ONE*0.5)
    var expected_buffer:=PackedFloat32Array([1,0,0,-1,0,1,0,2,0,0,1,3,0.5,0,0,0,0,0.5,0,2,0,0,0.5,3])
    ok=ok and _cell_buffer(data)==expected_buffer
    ok=ok and _marker.position==points[-1] and inspection.global_transform==camera_before
    ok=ok and not _draw_cells(PackedInt32Array([0,0,0,0])) and not _draw_cells(PackedInt32Array([1,2,3]))
    var large:=PackedInt32Array()
    for i in range(4867):
        large.append_array(PackedInt32Array([i%128,32,int(i/128.0),1]))
    ok=ok and _draw_cells(large) and _cubes.multimesh.instance_count==4867 and inspection.global_transform==camera_before
    # The same complete profile must also be accepted by the water renderer
    # used in the next lab stage, with one exact surface quad per cell.
    var visual: Node3D=load("res://scripts/hydraulics/hydraulic_preview_visual.gd").new()
    runtime.terrain.add_child(visual)
    var capacity:=int(4867.0*1000000.0/4096.0)
    var profile: Dictionary={"status":"OBSERVED_PROFILE","authorized":false,"certified":false,
        "revision":7,"generation":1,"floor_ticks":32,"ceiling_ticks":33,"capacity_ml":capacity,"cells":large}
    var receipt: Dictionary={"status":"INCONCLUSIVE","authorized":false,"certified":false,
        "transfer_authorized":false,"proof_retired":true,"revision":7,"generation":1,
        "source":{"seed":Vector3i(0,32,0),"capacity_ml":capacity,"profile":profile}}
    var configured: bool=visual.configure(receipt,true)
    var surface: ArrayMesh=visual._plane(large,33.0/16.0)
    ok=ok and configured and surface!=null and surface.surface_get_array_len(0)==4867*6
    print("HYD LAB PROFILE VIEW cells=",_cubes.multimesh.instance_count," water_quads=",surface.surface_get_array_len(0)/6 if surface!=null else 0)
    var compact_view_ok:=_draw_cells(PackedInt32Array([-128,0,-128,128,11,256]),6) and _cubes.multimesh.instance_count==1 and _cell_buffer(PackedInt32Array([-128,0,-128,128,11,256]),6)==PackedFloat32Array([8,0,0,-8,0,0.6875,0,0,0,0,16,-8])
    print("HYD LAB COMPACT VIEW PASS" if compact_view_ok else "HYD LAB COMPACT VIEW FAIL")
    ok=ok and compact_view_ok
    var large_view_ok:=_large_view_focal(camera_before)
    ok=ok and large_view_ok
    var fill_ok:=_fill_focal(camera_before)
    var rim_ok:=_rim_focal()
    var chunk_ok:=_chunk_focal()
    ok=ok and fill_ok and rim_ok and chunk_ok
    if OS.get_environment("HYD_LAB_NATIVE_LIVE_FOCAL")=="1":
        var native_ok:=_native_live_focal()
        var clip_ok:=_native_clip_focal()
        var large_ok:=_native_large_focal()
        var wide_ok:=_native_wide_capture_focal()
        var compact_ok:=_native_compact_focal(camera_before)
        var surface_ok:=_native_surface_focal(camera_before)
        ok=ok and native_ok and clip_ok and large_ok and wide_ok and compact_ok and surface_ok
    print("HYD LAB VIEW FOCAL PASS" if ok else "HYD LAB VIEW FOCAL FAIL")
    quit(0 if ok else 1)

func _fill_focal(camera_before: Transform3D) -> bool:
    # Synthetic receipt for the UI/threshold control only. Real terrain
    # mouth candidates are exported exclusively from the retained DOM.
    var profile: Dictionary={"floor_ticks":-4,"ceiling_ticks":0,"capacity_ml":100000,"capacity_samples_ml":PackedInt64Array([0,10000,30000,60000,100000])}
    var groups:=PackedInt32Array([1,-3,2,0,1,-3,-2,3, 4,-1,4,1,1,0,0,2])
    var tile: Dictionary={"status":"CANDIDATE","authorized":false,"revision":7,"generation":1,"inside_cell":Vector3i(1,-3,2),"outside_cell":Vector3i(2,-3,2),"axis":0,"direction":1,"activation_ticks":-2}
    var catalogue: Dictionary={"status":"OBSERVED_MOUTHS","authorized":false,"certified":false,"minimum_proven":false,"revision":7,"generation":1,"ceiling_ticks":0,"count":2,"groups":groups,"selected":tile,"selected_chain":{"status":"CONNECTED","authorized":false,"ceiling":0}}
    var receipt: Dictionary={"revision":7,"generation":1,"source":{"profile":profile,"lab_mouths":catalogue}}
    var plan:=_fill_plan(receipt)
    var valid: bool=plan.get("limit")==30000 and plan.get("selected")==tile and _next_dose(30000,29000,100)==1000 and _next_dose(30000,30000,100)==0
    _selected=tile
    _draw_mouths(groups)
    valid=valid and _mouth_marks.multimesh.instance_count==2 and _selected_mark.position.is_equal_approx(Vector3(2,-2.5,2.5)/16.0) and inspection.global_transform==camera_before
    tile["axis"]=1
    valid=valid and _fill_plan(receipt).is_empty()
    catalogue["selected"]={}
    plan=_fill_plan(receipt)
    valid=valid and plan.get("limit")==100000 and plan.get("selected",{})=={} # no invented outlet
    catalogue["generation"]=2
    valid=valid and _fill_plan(receipt).is_empty()
    var rim: Dictionary={"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"minimum_proven":false,"revision":7,"generation":1,"activation_ticks":0,"position":Vector3(2,0.03,0),"downstream":Vector3(3,-0.5,0),"chain":{"status":"CONNECTED","authorized":false,"ceiling":0}}
    receipt.source["rim_survey"]={"status":"RIM_CANDIDATE"}
    valid=valid and _fill_plan(receipt).is_empty()
    receipt.source["lab_rim_witness"]=rim
    plan=_fill_plan(receipt)
    valid=valid and plan.get("limit")==100000 and plan.get("selected")==rim
    rim["generation"]=2
    valid=valid and _fill_plan(receipt).is_empty()
    rim["generation"]=1
    rim["downstream"]=Vector3(3,0.02,0)
    valid=valid and _fill_plan(receipt).is_empty()
    print("HYD LAB FILL CONTROLS PASS" if valid else "HYD LAB FILL CONTROLS FAIL")
    return valid

class RimFocalGeo extends RefCounted:
    var revision := 7
    var generation := 1
    var fixture := "BOWL"
    var offset := 0
    func _generation_matches(value: int) -> bool:
        return value==generation
    func capture_field(origin: Vector3i,size: Vector3i) -> Dictionary:
        if origin.x< -26 or origin.z< -26 or origin.x+size.x>27 or origin.z+size.z>27:
            return {"available":false,"revision":revision,"generation":generation}
        var bytes:=PackedByteArray()
        bytes.resize(size.x*size.y*size.z*2)
        for z in range(size.z):
            for x in range(size.x):
                var wx:=origin.x+x
                var wz:=origin.z+z
                var height:=0.0
                if fixture in ["BOWL","DESCENT"]:
                    if fixture=="DESCENT" and wx==1 and wz==0:
                        height=-0.5
                    elif absi(wx)>=4 or absi(wz)>=4:
                        height=3.0
                    elif wx==2 and wz==0:
                        height=1.0
                    elif wx>=3 and absi(wz)<=1:
                        height=-0.5
                    elif absi(wx)<=1 and absi(wz)<=1:
                        height=0.0
                    else:
                        height=2.0
                elif fixture=="WIDE":
                    if wx==18 and wz==0:
                        height=1.0
                    elif wx>=19 and wx<=20 and absi(wz)<=1:
                        height=-0.5
                    elif absi(wx)>=18 or absi(wz)>=3:
                        height=3.0
                elif fixture=="SLOPE":
                    height=float(wx)*0.2
                for y in range(size.y):
                    var raw:=clampi(roundi((float(origin.y+y)-height)*64.0)+offset,-32767,32767)
                    bytes.encode_s16(2*((z*size.x+x)*size.y+y),raw)
        return {"available":true,"revision":revision,"generation":generation,"origin":origin,"size":size,"bytes":bytes}

func _survey_control(geo: RefCounted) -> Dictionary:
    var rim: RefCounted=RIM.new()
    if not rim.begin(geo,Vector3(0,0.05,0),7,1,4):
        return {}
    for i in range(5000):
        var result: Dictionary=rim.work(256,5000)
        if result.get("status")!="PENDING":
            return result
    return {}

func _rim_focal() -> bool:
    var geo:=RimFocalGeo.new()
    var good:=_survey_control(geo)
    var ok: bool=good.get("status")=="RIM_CANDIDATE" and good.get("ceiling_ticks")==15 and not good.get("minimum_proven",true) and not good.get("authorized",true)
    geo.fixture="FLAT"
    var flat:=_survey_control(geo)
    ok=ok and flat.get("status")=="UNKNOWN" and flat.get("reason")=="SURVEY_SURFACE_UNAVAILABLE" and int(flat.get("radius",0))>15
    geo.fixture="SLOPE"
    var slope:=_survey_control(geo)
    ok=ok and slope.get("status")=="UNKNOWN" and slope.get("reason")=="SURVEY_SURFACE_UNAVAILABLE" and int(slope.get("radius",0))>15 and slope.get("descent_path",PackedVector3Array()).size()>1
    geo.fixture="WIDE"
    var wide:=_survey_control(geo)
    ok=ok and wide.get("status")=="RIM_CANDIDATE" and int(wide.get("radius",0))>15 and wide.get("ceiling_ticks")==15
    geo.fixture="DESCENT"
    var descent:=_survey_control(geo)
    ok=ok and descent.get("status")=="RIM_CANDIDATE" and descent.get("relocated",false) and Vector3(descent.get("source_surface",Vector3.ZERO)).y< -0.2
    geo.fixture="BOWL"
    var stale: RefCounted=RIM.new()
    ok=ok and stale.begin(geo,Vector3(0,0.05,0),7,1,4)
    stale.work(256,5000)
    geo.offset=1
    ok=ok and not stale.current()
    geo.generation=2
    ok=ok and stale.work(256,5000).get("status")=="STALE"
    print("HYD LAB RIM CONTROLS PASS" if ok else "HYD LAB RIM CONTROLS FAIL: "+str({"bowl":good,"flat":flat,"slope":slope,"wide":wide,"descent":descent}))
    return ok

func _chunk_focal() -> bool:
    # Synthetic independent receipts; join can't skip a piece/step or
    # cross a discontinuous position, and cannot promote full geometry.
    var proof: Dictionary={"status":"VALIDATED","authorized":false,"certified":false,"full_geometry":true,"steps":2,"pieces":4,"roots":1,"physical_blocked_by_kind":Vector3i.ZERO,"physical_free_by_kind":Vector3i(0,2,2),"pieces_by_kind":Vector3i(0,2,2)}
    var chunks: Array[Dictionary]=[
        {"start_step":0,"end_step":2,"pieces":4,"start":Vector3.ZERO,"end":Vector3.RIGHT,"proof":proof.duplicate(true)},
        {"start_step":2,"end_step":4,"pieces":4,"start":Vector3.RIGHT,"end":Vector3(2,0,0),"proof":proof.duplicate(true)}]
    var joined: Dictionary=JOB.lab_join_chunks(chunks,4)
    var ok: bool=joined.get("status")=="VALIDATED" and joined.get("steps")==4 and joined.get("pieces")==8 and not joined.get("full_geometry",true) and not joined.get("authorized",true)
    chunks[1]["start"]=Vector3(1.01,0,0)
    ok=ok and JOB.lab_join_chunks(chunks,4).is_empty()
    chunks[1]["start"]=Vector3.RIGHT
    chunks[1].proof["physical_blocked_by_kind"]=Vector3i(0,0,1)
    ok=ok and JOB.lab_join_chunks(chunks,4).is_empty()
    chunks[1].proof["physical_blocked_by_kind"]=Vector3i.ZERO
    chunks[1]["start_step"]=3
    ok=ok and JOB.lab_join_chunks(chunks,4).is_empty()
    print("HYD LAB CHUNK CONTROLS PASS" if ok else "HYD LAB CHUNK CONTROLS FAIL")
    return ok

func _native_clip_focal() -> bool:
    var native: RefCounted=ClassDB.instantiate("DomainSnapshotProbe") as RefCounted
    if not is_instance_valid(native):
        return false
    var bytes:=PackedByteArray()
    for i in range(12):
        bytes.append_array(PackedByteArray([127,0]))
    var hi:=Vector3i(1,0,0)
    var start: Dictionary=native.call("begin_session",bytes,Vector3i.ZERO,Vector3i(3,2,2),7,Vector3i(8,1,8),hi,6,false,true,true,true)
    var ok: bool=start.get("status")=="PENDING"
    var growth: Dictionary={}
    for i in range(3000):
        growth=native.call("step_adaptive",Vector3i.ZERO,hi,7,true,256,2000)
        if growth.get("status")!="PENDING":
            break
    ok=ok and growth.get("status") in ["SEARCH_LIMIT","NO_FRONTIER"] and growth.get("capacity_ml")==750000
    var level: Dictionary={}
    for i in range(3000):
        level=native.call("step_spill_level",bytes,Vector3i.ZERO,Vector3i(3,2,2),7,1,true,256)
        if level.get("status")!="PENDING":
            break
    var profile: Dictionary=native.call("spill_preview_profile",7,1)
    ok=ok and level.get("status")=="READY" and profile.get("capacity_ml")==750000 and profile.get("ceiling_ticks")==6
    native.call("cancel_session")
    var drained:=false
    for i in range(3000):
        var result: Dictionary=native.call("drain_session",4096,2000)
        if result.get("status")=="IDLE":
            drained=true
            break
    ok=ok and drained
    print("HYD LAB NATIVE CLIP PASS" if ok else "HYD LAB NATIVE CLIP FAIL: "+str({"start":start,"growth":growth,"level":level,"drained":drained}))
    return ok

func _native_live_focal() -> bool:
    if not ClassDB.class_exists("DomainSnapshotProbe"):
        return false
    var native: RefCounted=ClassDB.instantiate("DomainSnapshotProbe") as RefCounted
    if not is_instance_valid(native):
        return false
    # Same exact mixed SDF layer as the Core profile test; 20 roots, 5120 leaves.
    var bytes:=PackedByteArray()
    for i in range(30):
        bytes.append_array(PackedByteArray([216,255,216,0]))
    var hi:=Vector3i(4,0,3)
    var start: Dictionary=native.call("begin_session",bytes,Vector3i.ZERO,Vector3i(6,2,5),7,Vector3i(8,3,8),hi,4,false,true,true)
    var ok: bool=start.get("status")=="PENDING"
    var growth: Dictionary={}
    var previous:=0
    var changes:=0
    var above_old_during_growth:=false
    var live: Dictionary={}
    for i in range(3000):
        growth=native.call("step_adaptive",Vector3i.ZERO,hi,7,true,256,2000)
        live=native.call("preview_discovery_cells",7,1,65536)
        var cells: PackedInt32Array=live.get("cells",PackedInt32Array())
        var total:=int(live.get("total",-1))
        ok=ok and live.get("status")=="OBSERVED_CELLS" and not live.get("authorized",true) and not live.get("certified",true) and not live.get("truncated",true) and cells.size()==total*4 and total>=previous and int(growth.get("operations",257))<=256
        changes+=int(total>previous)
        previous=total
        if growth.get("status")!="PENDING":
            break
        above_old_during_growth=above_old_during_growth or total>4096
    var short: Dictionary=native.call("preview_discovery_cells",7,1,4096)
    var oversized: Dictionary=native.call("preview_discovery_cells",7,1,65537)
    var stale: Dictionary=native.call("preview_discovery_cells",8,1,65536)
    ok=ok and growth.get("status") in ["SEARCH_LIMIT","NO_FRONTIER"] and growth.get("capacity_ml")==1250000 and growth.get("leaves")==5120 and previous==5120 and changes>=2 and above_old_during_growth and short.get("truncated",false) and short.get("cells",PackedInt32Array()).size()==4096*4 and oversized.get("status")=="UNAVAILABLE" and stale.get("status")=="UNAVAILABLE"
    var level: Dictionary={}
    for i in range(3000):
        level=native.call("step_spill_level",bytes,Vector3i.ZERO,Vector3i(6,2,5),7,1,true,256)
        if level.get("status")!="PENDING":
            break
    var mouths: Dictionary={}
    var cursor:=0
    var groups:=PackedInt32Array()
    var flat_ok: bool=level.get("status")=="READY"
    for i in range(3000):
        mouths=native.call("spill_preview_mouths",7,1,cursor,256)
        var used:=int(mouths.get("operations",-1))
        flat_ok=flat_ok and mouths.get("status") in ["PENDING","OBSERVED_MOUTHS"] and used>=0 and used<=256 and mouths.get("cursor")==cursor+used and mouths.get("selected",{})=={}
        if not flat_ok:
            break
        groups.append_array(mouths.groups)
        cursor+=used
        if mouths.get("status")!="PENDING":
            break
    var wrong_epoch: Dictionary=native.call("spill_preview_mouths",7,2,0,256)
    var profile: Dictionary=native.call("spill_preview_profile",7,1)
    flat_ok=flat_ok and mouths.get("status")=="OBSERVED_MOUTHS" and mouths.get("count")==level.get("mouths") and groups.size()==int(mouths.get("count",-1))*8 and wrong_epoch.get("status")=="UNAVAILABLE" and profile.get("capacity_ml")==1250000
    for i in range(0,groups.size(),8):
        flat_ok=flat_ok and groups[i+3]==1
    # Real Native source-only ledger: last dose clamps exactly to the trial
    # capacity. It produces no packets or overflow without a receiver.
    var link: RefCounted=ClassDB.instantiate("HydraulicLinkPreview") as RefCounted
    var ledger_ok: bool=is_instance_valid(link) and link.configure_source(profile,1)
    if ledger_ok:
        for id in range(1,20):
            var before: Dictionary=link.state()
            var dose:=_next_dose(1250000,int(before.source_ml),1000)
            if dose==0:
                break
            if link.input(id,dose)!=0 or not link.step():
                ledger_ok=false
                break
        var final: Dictionary=link.state()
        ledger_ok=ledger_ok and final.get("source_ml")==1250000 and final.get("input_ml")==1250000 and final.get("pending_ml")==0 and final.get("transit_ml")==0 and final.get("destination_ml")==0 and final.get("conserved",false) and link.packets().is_empty()
        link.freeze()
        ledger_ok=ledger_ok and not link.step()
    ok=ok and flat_ok and ledger_ok
    print("HYD LAB NATIVE MOUTHS AND FILL PASS" if flat_ok and ledger_ok else "HYD LAB NATIVE MOUTHS AND FILL FAIL: "+str({"level":level,"mouths":mouths,"ledger":ledger_ok}))
    native.call("cancel_session")
    var drained:=false
    for i in range(3000):
        var drain: Dictionary=native.call("drain_session",4096,2000)
        if drain.get("status")=="IDLE":
            drained=true
            break
    ok=ok and drained
    print("HYD LAB NATIVE LIVE FULL PASS leaves=5120 budget=256" if ok else "HYD LAB NATIVE LIVE FULL FAIL: "+str({"growth":growth,"total":previous,"changes":changes,"during_growth":above_old_during_growth,"drained":drained}))
    return ok

# Larger than the former combined record and profile budgets, through the
# actual registered extension, not only a synthetic GDScript receipt.
func _native_large_focal() -> bool:
    var native: RefCounted=ClassDB.instantiate("DomainSnapshotProbe") as RefCounted
    if not is_instance_valid(native):
        return false
    var bytes:=PackedByteArray()
    for i in range(18*17):
        bytes.append_array(PackedByteArray([216,255,216,0]))
    var origin:=Vector3i(-9,-2,-8)
    var size:=Vector3i(18,2,17)
    var hi:=Vector3i(7,-2,7)
    var start: Dictionary=native.call("begin_session",bytes,origin,size,7,Vector3i(-8,-29,-8),hi,-28,false,true,true,true)
    var ok: bool=start.get("status")=="PENDING"
    var growth: Dictionary={}
    for i in range(30000):
        growth=native.call("step_adaptive",origin,hi,7,true,256,2000)
        if growth.get("status")!="PENDING":
            break
    ok=ok and growth.get("adaptive_leaf_frontier",false) and growth.get("activation_rewinds",-1)==0 and growth.get("status") in ["NO_FRONTIER","SEARCH_LIMIT"] and growth.get("leaves")==69632 and growth.get("capacity_ml")==17000000 and growth.get("seen_count",0)>65536 and growth.get("seen_limit")==262144
    var live: Dictionary=native.call("preview_discovery_cells",7,1,262144)
    var cells: PackedInt32Array=live.get("cells",PackedInt32Array())
    ok=ok and live.get("status")=="OBSERVED_CELLS" and not live.get("truncated",true) and cells.size()==69632*4 and _draw_cells(cells) and _cubes.multimesh.instance_count==69632
    var level: Dictionary={}
    for i in range(30000):
        level=native.call("step_spill_level",bytes,origin,size,7,1,true,256)
        if level.get("status")!="PENDING":
            break
    var profile: Dictionary=native.call("spill_preview_profile",7,1)
    ok=ok and level.get("status")=="READY" and profile.get("fixed_lab",false) and profile.get("cells",PackedInt32Array())==cells and profile.get("capacity_ml")==17000000
    var link: RefCounted=ClassDB.instantiate("HydraulicLinkPreview") as RefCounted
    var ledger_ok: bool=is_instance_valid(link) and link.configure_source(profile,1)
    if ledger_ok:
        ledger_ok=link.input(1,17000000)==0 and link.step()
        var final: Dictionary=link.state()
        ledger_ok=ledger_ok and final.get("source_ml")==17000000 and final.get("conserved",false) and final.get("transit_ml")==0 and link.packets().is_empty()
        link.freeze()
    ok=ok and ledger_ok
    native.call("cancel_session")
    var drained:=false
    for i in range(30000):
        var cleanup: Dictionary=native.call("drain_session",4096,2000)
        if cleanup.get("status")=="IDLE":
            drained=true
            break
    ok=ok and drained
    print("HYD LAB NATIVE LARGE DOM PASS leaves=69632 capacity_ml=17000000" if ok else "HYD LAB NATIVE LARGE DOM FAIL: "+str({"growth":growth,"level":level,"profile_count":profile.get("cells",PackedInt32Array()).size()/4,"ledger":ledger_ok,"drained":drained}))
    return ok

# Exercise the same widened Native admission, capture growth and level
# contracts on signed coordinates. No receiver or authority is created.
func _native_wide_capture_focal() -> bool:
    var observer: Script=load("res://scripts/hydraulics/domain_incremental_observer.gd")
    var ok: bool=observer.capture_extent_allowed(Vector3i(-49,-4,-43),Vector3i(-16,2,-14),true)
    ok=ok and not observer.capture_extent_allowed(Vector3i(-49,-4,-43),Vector3i(-16,2,-14),false)
    ok=ok and observer.capture_extent_allowed(Vector3i.ZERO,Vector3i(62,62,62),true)
    ok=ok and not observer.capture_extent_allowed(Vector3i.ZERO,Vector3i(63,62,62),true)
    var native: RefCounted=ClassDB.instantiate("DomainSnapshotProbe") as RefCounted
    if not is_instance_valid(native):
        return false
    var origin:=Vector3i(-49,-2,-43)
    var size:=Vector3i(32,2,2)
    var seed:=origin*16+Vector3i(8,1,8)
    var allowed_hi:=Vector3i(-16,-2,-43)
    var bytes:=PackedByteArray()
    for i in range(35*2*2):
        bytes.append_array(PackedByteArray([127,0]))
    var legacy: Dictionary=native.call("begin_session",bytes,origin,Vector3i(35,2,2),7,seed,allowed_hi,-16,false,true,true,false)
    ok=ok and legacy.get("status")=="INVALID"
    bytes.resize(32*2*2*2)
    var start: Dictionary=native.call("begin_session",bytes,origin,size,7,seed,Vector3i(-19,-2,-43),-16,false,true,true,true)
    ok=ok and start.get("status")=="PENDING"
    var growth: Dictionary={}
    var captures:=0
    for i in range(30000):
        growth=native.call("step_adaptive",origin,allowed_hi,7,true,256,2000)
        if growth.get("status")=="CAPTURE_REQUIRED":
            var next_size: Vector3i=growth.size
            if growth.origin!=origin or next_size.x!=size.x+1 or next_size.y!=2 or next_size.z!=2:
                ok=false
                break
            size=next_size
            bytes.resize(0)
            for j in range(size.x*size.y*size.z):
                bytes.append_array(PackedByteArray([127,0]))
            if not native.call("begin_growth",bytes,origin,size,7):
                ok=false
                break
            var expanded: Dictionary={}
            for j in range(30000):
                expanded=native.call("step_growth",7,true,17,2000)
                if expanded.get("status")!="PENDING":
                    break
            if expanded.get("status")!="READY":
                ok=false
                break
            captures+=1
        elif growth.get("status")!="PENDING":
            break
    ok=ok and captures==3 and size==Vector3i(35,2,2) and growth.get("status")=="SEARCH_LIMIT" and growth.get("leaves")==34 and growth.get("capacity_ml")==34000000
    var level: Dictionary={}
    for i in range(30000):
        level=native.call("step_spill_level",bytes,origin,size,7,1,true,256)
        if level.get("status")!="PENDING":
            break
    var profile: Dictionary=native.call("spill_preview_profile",7,1)
    ok=ok and level.get("status")=="READY" and profile.get("fixed_lab",false) and profile.get("cells",PackedInt32Array()).size()==34*4 and profile.get("capacity_ml")==34000000 and not profile.get("authorized",true) and not profile.get("certified",true)
    native.call("cancel_session")
    var drained:=false
    for i in range(30000):
        var cleanup: Dictionary=native.call("drain_session",4096,2000)
        if cleanup.get("status")=="IDLE":
            drained=true
            break
    ok=ok and drained
    print("HYD LAB NATIVE WIDE CAPTURE PASS captures=3 roots=34 capacity_ml=34000000" if ok else "HYD LAB NATIVE WIDE CAPTURE FAIL: "+str({"captures":captures,"growth":growth,"level":level,"drained":drained}))
    return ok

func _large_view_focal(camera_before: Transform3D) -> bool:
    var cells:=PackedInt32Array()
    cells.resize(69632*4)
    for i in range(69632):
        cells[i*4]=i%272-144
        cells[i*4+1]=-29
        cells[i*4+2]=int(i/272.0)-128
        cells[i*4+3]=1
    var profile: Dictionary={"status":"OBSERVED_PROFILE","authorized":false,"certified":false,
        "revision":7,"generation":1,"floor_ticks":-29,"ceiling_ticks":-28,"capacity_ml":17000000,"cells":cells}
    var receipt: Dictionary={"status":"INCONCLUSIVE","authorized":false,"certified":false,"transfer_authorized":false,
        "proof_retired":true,"revision":7,"generation":1,"source":{"seed":Vector3i(-8,-29,-8),"capacity_ml":17000000,"profile":profile}}
    var visual: Node3D=load("res://scripts/hydraulics/hydraulic_preview_visual.gd").new()
    runtime.terrain.add_child(visual)
    var ok: bool=not visual.configure(receipt,true)
    profile["fixed_lab"]=true
    ok=ok and visual.configure(receipt,true) and _draw_cells(cells) and _cubes.multimesh.instance_count==69632
    var surface: ArrayMesh=visual._plane(cells,-28.0/16.0)
    ok=ok and surface!=null and surface.surface_get_array_len(0)==69632*6 and inspection.global_transform==camera_before
    visual.queue_free()
    print("HYD LAB LARGE VIEW PASS cells=69632" if ok else "HYD LAB LARGE VIEW FAIL")
    return ok

# Native macro slab, exact capacity, visual scale and isolated source ledger.
func _native_compact_focal(camera_before: Transform3D) -> bool:
    var native: RefCounted=ClassDB.instantiate("DomainSnapshotProbe") as RefCounted
    if not is_instance_valid(native):
        return false
    var origin:=Vector3i(-8,0,-8)
    var hi:=Vector3i(-1,0,-1)
    var size:=Vector3i(9,2,9)
    var bytes:=PackedByteArray()
    for i in range(9*2*9):
        bytes.append_array(PackedByteArray([127,0]))
    var start: Dictionary=native.call("begin_session",bytes,origin,size,7,Vector3i(-1,0,-1),hi,11,false,true,true,true,true)
    var ok: bool=start.get("status")=="PENDING"
    var growth: Dictionary={}
    for i in range(3000):
        growth=native.call("step_adaptive",origin,hi,7,true,256,2000)
        if growth.get("status")!="PENDING":
            break
    ok=ok and growth.get("status")=="SEARCH_LIMIT" and growth.get("leaves")==1 and growth.get("capacity_ml")==44000000
    var live: Dictionary=native.call("preview_discovery_cells",7,1,262144)
    var cells: PackedInt32Array=live.get("cells",PackedInt32Array())
    var wanted:=PackedInt32Array([-128,0,-128,128,11])
    ok=ok and live.get("cell_stride")==5 and not live.get("truncated",true) and cells==wanted and live.get("render_boxes",PackedInt32Array())==PackedInt32Array([-128,0,-128,128,11,128]) and _draw_cells(cells,5)
    ok=ok and _cell_buffer(wanted,5)==PackedFloat32Array([8,0,0,-8,0,0.6875,0,0,0,0,8,-8])
    var level: Dictionary={}
    for i in range(3000):
        level=native.call("step_spill_level",bytes,origin,size,7,1,true,256)
        if level.get("status")!="PENDING":
            break
    var profile: Dictionary=native.call("spill_preview_profile",7,1)
    ok=ok and level.get("status")=="READY" and profile.get("cell_stride")==5 and profile.get("cells",PackedInt32Array())==wanted and profile.get("capacity_ml")==44000000
    var visual: Node3D=load("res://scripts/hydraulics/hydraulic_preview_visual.gd").new()
    runtime.terrain.add_child(visual)
    var receipt: Dictionary={"status":"INCONCLUSIVE","authorized":false,"certified":false,"transfer_authorized":false,
        "proof_retired":true,"revision":7,"generation":1,"source":{"seed":Vector3i(-1,0,-1),"capacity_ml":44000000,"profile":profile}}
    var configured: bool=visual.configure(receipt,true)
    var surface: ArrayMesh=visual._plane(wanted,11.0/16.0,false,5)
    ok=ok and configured and surface!=null and surface.surface_get_array_len(0)==6
    ok=ok and inspection.global_transform==camera_before
    var link: RefCounted=ClassDB.instantiate("HydraulicLinkPreview") as RefCounted
    var ledger_ok: bool=is_instance_valid(link) and link.configure_source(profile,1)
    if ledger_ok:
        ledger_ok=link.input(1,44000000)==0 and link.step()
        var state: Dictionary=link.state()
        ledger_ok=ledger_ok and state.get("source_ml")==44000000 and state.get("conserved",false) and state.get("transit_ml")==0
        link.freeze()
    var forged: Dictionary=profile.duplicate(true)
    forged["cells"]=PackedInt32Array([-128,0,-128,128,11,-128,0,-128,16,11])
    var invalid: RefCounted=ClassDB.instantiate("HydraulicLinkPreview") as RefCounted
    ok=ok and ledger_ok and is_instance_valid(invalid) and not invalid.configure_source(forged,1)
    visual.queue_free()
    native.call("cancel_session")
    var drained:=false
    for i in range(3000):
        var cleanup: Dictionary=native.call("drain_session",4096,2000)
        if cleanup.get("status")=="IDLE":
            drained=true
            break
    ok=ok and drained
    print("HYD LAB NATIVE COMPACT MACRO PASS" if ok else "HYD LAB NATIVE COMPACT MACRO FAIL: "+str({"growth":growth,"level":level,"ledger":ledger_ok,"drained":drained}))
    return ok


# Native 12.5 cm rows, visual perimeter, source-only ledger and stale guards.
func _native_surface_focal(camera_before: Transform3D) -> bool:
    var native: RefCounted=ClassDB.instantiate("DomainSnapshotProbe") as RefCounted
    if not is_instance_valid(native):
        return false
    var origin:=Vector3i(-3,-1,-3)
    var size:=Vector3i(7,5,7)
    var bytes:=PackedByteArray()
    bytes.resize(size.x*size.y*size.z*2)
    for z in range(size.z):
        for x in range(size.x):
            for y in range(size.y):
                var wall:=x==0 or z==0 or x==size.x-1 or z==size.z-1
                bytes.encode_s16(2*((z*size.x+x)*size.y+y),(origin.y+y)*64-(128 if wall else 16))
    var start: Dictionary=native.call("begin_surface",bytes,origin,size,7,1,Vector3i(0,10,0),16)
    var ok: bool=start.get("status")=="PENDING"
    var r: Dictionary={}
    for i in range(3000):
        r=native.call("step_surface",7,1,256,2000)
        if r.get("status")!="PENDING":
            break
    var profile: Dictionary=native.call("surface_cells",7,1,true)
    var cells: PackedInt32Array=profile.get("cells",PackedInt32Array())
    var perimeter: PackedInt32Array=profile.get("render_boxes",PackedInt32Array())
    var stale: Dictionary=native.call("surface_cells",8,1,true)
    ok=ok and r.get("status")=="READY" and profile.get("status")=="OBSERVED_PROFILE" and profile.get("cell_stride")==6 and profile.get("surface_columns",false) and not cells.is_empty() and not perimeter.is_empty() and stale.get("status")=="STALE"
    ok=ok and _draw_cells(perimeter,6) and native.call("surface_contains",Vector3i(0,15,0),7,1)
    var visual: Node3D=load("res://scripts/hydraulics/hydraulic_preview_visual.gd").new()
    runtime.terrain.add_child(visual)
    var volume:=int(profile.get("capacity_ml",0))
    var receipt: Dictionary={"status":"INCONCLUSIVE","authorized":false,"certified":false,"transfer_authorized":false,
        "proof_retired":true,"revision":7,"generation":1,"source":{"seed":Vector3i(0,10,0),"capacity_ml":volume,"profile":profile}}
    var link: RefCounted=ClassDB.instantiate("HydraulicLinkPreview") as RefCounted
    var configured: bool=visual.configure(receipt,true)
    var ledger_ok: bool=is_instance_valid(link) and link.configure_source(profile,1)
    if ledger_ok:
        ledger_ok=link.input(1,volume)==0 and link.step()
        var state: Dictionary=link.state()
        ledger_ok=ledger_ok and state.get("source_ml")==volume and state.get("conserved",false) and state.get("transit_ml")==0 and not state.get("transfer_authorized",true)
    var forged: Dictionary=profile.duplicate(true)
    var duplicate: PackedInt32Array=cells.duplicate()
    if cells.size()>=6:
        duplicate.append_array(cells.slice(0,6))
    forged["cells"]=duplicate
    var invalid: RefCounted=ClassDB.instantiate("HydraulicLinkPreview") as RefCounted
    ok=ok and configured and ledger_ok and is_instance_valid(invalid) and not invalid.configure_source(forged,1) and inspection.global_transform==camera_before
    visual.queue_free()
    native.call("cancel_session")
    var drained: Dictionary=native.call("drain_session",4096,2000)
    ok=ok and drained.get("status")=="IDLE"
    print("HYD LAB NATIVE SURFACE 12.5CM PASS" if ok else "HYD LAB NATIVE SURFACE 12.5CM FAIL: "+str(r))
    return ok

# Lab-only driver. It uses the same F9/P actions, native Scout, measured
# receiver coverage, mouth inventory and existing graph ledger as manual mode.
func _fixture_identity(model: RefCounted) -> int:
    var found: int=-1
    var identities: Array=range(4) if _dynamic_mode else range(3) if _backwater_mode else [0,1,2,3,7] if _fixture_multilink else range(4 if _fixture_merge else 5)
    for id: int in identities:
        if model.water_contains(_launch_revision,_launch_generation,_fixture_definition.center(id)):
            if found!=-1:
                return -1
            found=id
    return found

func _fixture_edge_exists(state: Dictionary,from: int,target: int) -> bool:
    for link: Dictionary in state.links:
        if int(link.from)==from and _fixture_ids[int(link.to)]==target:
            return true
    return false

func _fixture_observe_transit(state: Dictionary) -> void:
    var active: Dictionary={}
    for link: Dictionary in state.links:
        if int(link.emitted_ml)>int(link.arrived_ml):
            active[_fixture_definition.edge(_fixture_ids[int(link.from)],_fixture_ids[int(link.to)])]=true
    if not _fixture_split and active.has("A>B") and active.has("A>C"):
        _fixture_split=true
        print("HYD_LAB SYNTHETIC_SPLIT PASS tick=",state.tick," A>B A>C simultaneous_transit=true")
    if not _fixture_join and active.has("B>D") and active.has("C>D"):
        _fixture_join=true
        print("HYD_LAB SYNTHETIC_JOIN PASS tick=",state.tick," B>D C>D simultaneous_transit=true")

func _fixture_verify(state: Dictionary,all_visible: bool) -> void:
    if _fixture_result:
        return
    var edges: Array[String]=[]
    var balances: Dictionary={}
    for link: Dictionary in state.links:
        var label: String=_fixture_definition.edge(_fixture_ids[int(link.from)],_fixture_ids[int(link.to)])
        edges.append(label)
        balances[label]=int(link.arrived_ml)
    edges.sort()
    var d: int=_fixture_ids.find(3)
    var a: int=_fixture_ids.find(0)
    var b: int=_fixture_ids.find(1)
    var c: int=_fixture_ids.find(2)
    var exact: bool=edges==_fixture_definition.EXPECTED_EDGES and a==0 and b>=0 and c>=0 and d>=0
    var stored: bool=false
    if exact:
        stored=balances["A>B"]+balances["A>C"]==int(state.input_ml)-int(state.basins[a].stock_ml) and balances["B>D"]+balances["C>D"]==int(state.basins[d].stock_ml) and balances["A>B"]==int(state.basins[b].stock_ml)+balances["B>D"] and balances["A>C"]==int(state.basins[c].stock_ml)+balances["C>D"]
    var ok: bool=exact and stored and balances.values().all(func(v: int) -> bool: return v>0) and _fixture_split and _fixture_join and _fixture_reused and all_visible and _camera_moved and _implicit_flow_pass and _no_authority() and state.conserved and state.full and state.source_identity==1 and state.total_ml==state.input_ml and state.transit_ml==0 and state.pending_ml==0 and not state.serial
    if not ok:
        _inconclusive("Fixture: grafo / massa / transito simultaneo / observacao nao comprovados")
        return
    if _fixture_merge:
        _fixture_merge_stage=1
        _fixture_merge_full=state.duplicate(true)
        print("HYD_LAB NETWORK_MERGE_DIAMOND PASS scenario=",_scenario," total_ml=",state.total_ml," input_ml=",state.input_ml," links=4 split=true convergence=true")
        return
    _fixture_result=true
    _mode="IMPLICIT_LIMITE"
    _implicit_mouth={}
    print("HYD_LAB NETWORK_SYNTHETIC PASS scenario=",_scenario," basins=4 links=4 edges=A>B,A>C,B>D,C>D split=true convergence=true reused=true total_ml=",state.total_ml," input_ml=",state.input_ml," transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true")
    print("HYD_LAB SYNTHETIC_EDGE_MASS ",balances," live_shell_all=",_implicit_all_live)

func _fixture_verify_merge(state: Dictionary,all_visible: bool) -> void:
    if _fixture_result:
        return
    if _fixture_multilink and _fixture_merge_stage>=3:
        _fixture_verify_multilink(state,all_visible)
        return
    if int(state.merge_count)!=_fixture_merge_stage:
        return
    var edges: Array[String]=[]
    var gained: Dictionary={}
    for link: Dictionary in state.links:
        edges.append(_fixture_definition.edge(_fixture_ids[int(link.from)],_fixture_ids[int(link.to)]))
        for prior: Dictionary in _fixture_merge_full.links:
            if prior.link_id==link.link_id:
                gained[link.link_id]=int(link.arrived_ml)-int(prior.arrived_ml)
    edges.sort()
    var expected: Array=["A>BD","A>C","C>BD"] if _fixture_merge_stage==1 else ["A>BCD","A>BCD"]
    var ok: bool=edges==expected and _fixture_ids[0]==0 and state.source_identity==1 and state.source_group==_fixture_merge_full.source_group and state.basins[0]==_fixture_merge_full.basins[0] and state.total_ml>_fixture_merge_full.total_ml and state.total_ml==state.input_ml and state.conserved and state.pending_ml==0 and state.transit_ml==0 and all_visible and _camera_moved and _no_authority() and gained.size()==edges.size() and gained.values().all(func(v: int) -> bool: return v>0)
    if not ok:
        _inconclusive("Fixture: grupos, links externos ou entrada apos fusao incorretos")
        return
    print("HYD_LAB NETWORK_MERGE_REFILL PASS scenario=",_scenario," merge=",state.merge_count," basins=",state.basin_count," links=",state.link_count," total_ml=",state.total_ml," input_ml=",state.input_ml," source_identity=",state.source_identity," retained_arrivals=",gained)
    _fixture_merge_full=state.duplicate(true)
    _fixture_merge_stage+=1
    if state.merge_count==2 and not _fixture_multilink:
        _fixture_result=true
        _mode="IMPLICIT_LIMITE"
        _implicit_mouth={}
        print("HYD_LAB NETWORK_MERGE_SYNTHETIC PASS scenario=",_scenario," merges=2 basins=2 links=2 source_identity=1 parallel_links=true total_ml=",state.total_ml," input_ml=",state.input_ml," transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true")

func _fixture_verify_multilink(state: Dictionary,all_visible: bool) -> void:
    var ok: bool=state.merge_count==3 and state.source_identity==1 and state.conserved and state.full and state.total_ml==state.input_ml and state.transit_ml==0 and state.pending_ml==0 and all_visible and _camera_moved and _no_authority()
    if _fixture_merge_stage==3:
        var retired: Array=state.last_merge.get("retired_links",[])
        ok=ok and _fixture_ids==[6] and state.link_count==0 and state.basin_count==1 and state.source_group==state.last_merge.group and state.last_merge.left==_fixture_merge_full.source_group and state.last_merge.right==_fixture_merge_full.basins[1].group_id and state.last_merge.stock_ml==_fixture_merge_full.total_ml and state.total_ml>_fixture_merge_full.total_ml and retired.size()==2 and _implicit_routes.is_empty() and _implicit_link_nodes.is_empty()
        if ok:
            for prior: Dictionary in _fixture_merge_full.links:
                var found:=false
                for receipt: Dictionary in retired:
                    found=found or (receipt.link_id==prior.link_id and receipt.arrived_ml==prior.arrived_ml and receipt.emitted_ml==prior.emitted_ml)
                ok=ok and found
        ok=ok and _mode=="IMPLICIT_BOCA_PAUSADA" and not _implicit_mouth.is_empty() and _fixture_definition.outlet_target(6,_implicit_mouth.position)==7
        if not ok:
            _inconclusive("Fixture: retirada conjunta, fonte ou nova soleira incorreta",true)
            return
        print("HYD_LAB NETWORK_MULTILINK_REFILL PASS scenario=",_scenario," merges=3 retired=2 source_identity=1 source_group=",state.source_group," total_ml=",state.total_ml," input_ml=",state.input_ml," conserved=true")
        _fixture_merge_full=state.duplicate(true)
        _fixture_merge_stage=4
        return
    ok=ok and _fixture_ids==[6,7] and state.link_count==1 and state.basin_count==2 and state.source_group==_fixture_merge_full.source_group and state.basins[0]==_fixture_merge_full.basins[0] and state.basins[1].stock_ml>0 and state.total_ml==int(_fixture_merge_full.total_ml)+int(state.basins[1].stock_ml)
    if ok:
        var edge: Dictionary=state.links[0]
        ok=edge.from==0 and edge.to==1 and edge.emitted_ml==edge.arrived_ml and edge.arrived_ml==state.basins[1].stock_ml and state.last_merge.retired_links.all(func(r: Dictionary) -> bool: return int(edge.link_id)>int(r.link_id))
    if not ok:
        _inconclusive("Fixture: nova transferencia apos fusao incorreta",true)
        return
    _fixture_result=true
    _mode="IMPLICIT_LIMITE"
    _implicit_mouth={}
    print("HYD_LAB NETWORK_MULTILINK_SYNTHETIC PASS scenario=",_scenario," merges=3 retired=2 basins=2 links=1 source_identity=1 source_group=",state.source_group," total_ml=",state.total_ml," input_ml=",state.input_ml," transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true")

func _fixture_verify_rating(state: Dictionary,all_visible: bool) -> void:
    if _fixture_result:
        return
    var mouths: Array=_network_inventory[0]
    var ok: bool=mouths.size()==2 and state.full and state.conserved and state.link_count==0 and state.pending_ml==0 and state.transit_ml==0 and state.total_ml==state.input_ml and all_visible and _camera_moved and _no_authority() and _epoch_current() and not _network_partial
    var values: Array[float]=[]
    for mouth: Dictionary in mouths:
        var a:=_rating_at(mouth,0.10)
        var b:=_rating_at(mouth,0.25)
        var crest: Vector3=mouth.position
        var actual:=RATING.evaluate(mouth.get("rating_section",{}),float(state.basins[0].height_m),crest.y,RATING_GRAVITY,RATING_DENSITY,RATING_CD,_launch_revision,_launch_generation)
        ok=ok and a.get("status")=="ESTIMATED_FREE_DISCHARGE" and b.get("status")=="ESTIMATED_FREE_DISCHARGE" and float(a.get("q_l_s",0.0))>0.0 and float(b.get("q_l_s",0.0))>float(a.get("q_l_s",0.0)) and actual.get("status")=="ZERO_FORWARD_FLOW" and actual.get("q_l_s",-1.0)==0.0
        values.append(float(b.get("q_l_s",0.0)))
    ok=ok and values.size()==2 and absf(values[0]-values[1])<=0.01
    if not ok:
        _inconclusive("Fixture vazao: secoes/simetria/estoque nao comprovados")
        return
    _fixture_result=not _surcharge_mode
    print("HYD_LAB MOUTH_RATING_SYNTHETIC PASS scenario=",_scenario," mouths=2 q_25cm_lps=",values," actual_q_lps=0 total_ml=",state.total_ml," input_ml=",state.input_ml," links=0 conserved=true camera=true no_authority=true")
    if _surcharge_mode:
        _begin_surcharge(state,mouths)
    else:
        _implicit_fill_hud()

func _begin_surcharge(base: Dictionary,mouths: Array) -> void:
    var sections: Array[Dictionary]=[]
    var targets: Array[int]=[]
    for mouth: Dictionary in mouths:
        var target: int=_fixture_definition.outlet_target(0,mouth.position)
        if target not in [1,2] or target in targets:
            _inconclusive("Sobrecarga: bocas nao independentes na fixture")
            return
        targets.append(target)
        sections.append(mouth.get("rating_section",{}))
    # Two opposite cardinal sections of the known fixture, no overlapping
    # mouth or inferred additional outlet. This is not a general topology test.
    if sections.size()!=2 or sections[0].crest.x*sections[1].crest.x>=0.0:
        _inconclusive("Sobrecarga: secoes sobrepostas")
        return
    var crest: Vector3=mouths[0].position
    # Drawing buffers are already cleared in _draw_implicit_final().
    # The source water model stays alive with its native profile/sections.
    if _implicit_models.size()!=1 or _implicit_views.size()!=1 or not is_instance_valid(_implicit_views[0]):
        _inconclusive("Sobrecarga: modelo de origem ausente",true)
        return
    var envelope: float=HEAD_SWEEP.MAX_HEAD if _head_sweep_mode else 0.25
    var proof:=SURCHARGE.capture_full_source(runtime.geometry_query,_implicit_models[0],base,crest.y+envelope,_launch_revision,_launch_generation)
    if proof.get("status")!="OBSERVED_FIXED_PLANFORM":
        print("HYD_LAB SURCHARGE_GEOMETRY_DIAGNOSTIC scenario=",_scenario," detail=",proof," transient_vertices=",_implicit_final_top.size())
        _inconclusive("Sobrecarga: "+str(proof.get("reason","UNKNOWN")))
        return
    if not _epoch_current() or not _no_authority():
        _inconclusive("Sobrecarga: epoch/autoridade alterado",true)
        return
    var cap: float=proof.cap_m
    var top: PackedVector3Array=proof.vertices
    if _implicit_views[0].water_count!=top.size() or absf(_implicit_views[0].water_height-cap)>0.0001:
        _inconclusive("Sobrecarga: recorte nativo difere da agua visivel",true)
        return
    print("HYD_LAB SURCHARGE_RETIRED_SECTION PASS scenario=",_scenario," transient_vertices=",_implicit_final_top.size()," native_vertices=",top.size()," cap_m=",cap," base_ml=",base.source_ml)
    _surcharge=SURCHARGE.new()
    if not _surcharge.begin(proof,top,int(base.source_ml),sections,_launch_revision,_launch_generation):
        _inconclusive("Sobrecarga: volume/portas incompatíveis")
        return
    if _shoreline_mode:
        var expanded:=SHORELINE.capture(runtime.geometry_query,_implicit_models[0],proof,sections,_network_rest[0],_launch_revision,_launch_generation)
        if not _surcharge.attach_expanded(expanded):
            print("HYD_LAB SHORELINE_DIAGNOSTIC scenario=",_scenario," details=",expanded)
            _inconclusive("Margem expansivel: "+str(expanded.get("reason","CURVE_REJECTED")))
            return
        _shoreline_base_area=float(expanded.base_area)
        _shoreline_area=_shoreline_base_area
        var upper_section: Dictionary=expanded.model.water_section(_launch_revision,_launch_generation,float(proof.limit_m))
        if not _implicit_views[0].replace_top(upper_section.get("vertices",PackedVector3Array()),roundi(float(proof.limit_m)*16.0)):
            _inconclusive("Margem expansivel: superficie limite invalida",true)
            return
        print("HYD_LAB SHORELINE_PROFILE PASS scenario=",_scenario," base_ml=",expanded.base_ml," base_area_m2=",expanded.base_area," limit_area_m2=",expanded.limit_area," extra_limit_ml=",expanded.extra_curve_ml[-1]," cut_left=",expanded.cut_left," cut_right=",expanded.cut_right," model=NATIVE_SDF_CURVE_1_16M")
    _surcharge_base=base.duplicate(true)
    if _backwater_mode:
        _backwater_models.resize(2)
        _backwater_views.resize(2)
        if _dynamic_mode:
            _dynamic_sections.resize(2)
    if _head_sweep_mode:
        _head_sweep_sections=sections.duplicate(true)
    _surcharge_stage=0
    _surcharge_peak=0.0
    _surcharge_log_tick=0
    _fill_due=Time.get_ticks_msec()+100
    _mode="IMPLICIT_SOBRECARGA"
    print("HYD_LAB SURCHARGE_PROFILE PASS scenario=",_scenario," area_m2=",proof.area_m2," cap_m=",cap," crest_m=",crest.y," samples=",proof.samples," base_ml=",base.source_ml," model=","EXPANDED_SDF_CONTROL_VOLUME" if _shoreline_mode else "FIXED_PLANFORM_FREE_EXPORT"," certified=false")
    if _physical_network_mode:
        if not _network_select(false):
            _inconclusive("Rede fisica: nenhuma boca inicial",true)
            return
        _mode="IMPLICIT_BOCA_PAUSADA"
        _implicit_pause_seen=true
        _implicit_fill_hud()
        return
    _surcharge_hud(_surcharge.state())

func _surcharge_hud(s: Dictionary) -> void:
    if _physical_network_mode:
        var n: Dictionary=_implicit_flow.state()
        if n.basins.size()!=3:
            return
        var q: PackedFloat64Array=s.port_lps if _surcharge_stage<2 else PackedFloat64Array([0.0,0.0])
        var dose: int=HEAD_SWEEP.SOURCE_LPS if _head_sweep_mode else 200
        var note: String=("Fonte %d L/s"%dose) if _surcharge_stage==0 else "Fonte desligada" if _surcharge_stage==1 else "Janela encerrada; drenando transito"
        if _fixture_result:
            note="Teste concluido; janela encerrada. Feche para salvar."
        if _head_sweep_mode:
            var comparison: PackedStringArray=[]
            for sample: Dictionary in _head_sweep_rise:
                comparison.append("%dcm: %.1f / %.1f L/s"%[int(sample.landmark_cm),sample.q_lps[0],sample.q_lps[1]])
            var measured: String=" | ".join(comparison) if not comparison.is_empty() else "Aguardando +10 cm"
            var peak_text: String="Subida: "+measured
            if _head_sweep_rise.size()>2:
                peak_text="Subida: "+" | ".join(comparison.slice(0,2))+"\n             "+" | ".join(comparison.slice(2))
            if not _fixture_result and Time.get_ticks_msec()<_head_sweep_hold_until:
                note="Pausa de observacao (camera livre); "+note
            if _fixture_result:
                note="Janela encerrada. Ultima vazao %.2f / %.2f L/s; feche."%[_head_sweep_fall[-1].q_lps[0],_head_sweep_fall[-1].q_lps[1]]
            var heading: String="Margem SDF | area %.2f -> %.2f m2 | limite +50 cm"%[_shoreline_base_area,_shoreline_area] if _shoreline_mode else "Teste de carga | area fixa | limite +50 cm"
            _show(heading+"\nOrigem %.1f L | nivel %.3f m | acima da boca %.1f cm\nBoca 1 %.2f L/s | Boca 2 %.2f L/s\n%s\nReceptores %.1f / %.1f L | transito %.1f L\n%s"%[float(s.stock_ml)/1000.0,float(s.level_m),float(s.head_m)*100.0,q[0],q[1],peak_text,float(n.basins[1].stock_ml)/1000.0,float(n.basins[2].stock_ml)/1000.0,float(n.transit_ml)/1000.0,note])
            return
        _show("Rede fisica PROVISORIA | area fixa | 2 ramais\nOrigem %.1f L | nivel %.3f m | carga %.3f m\nBoca 1 %.2f L/s | boca 2 %.2f L/s\nReceptores %.1f L / %.1f L | transito %.1f L\nEntrada %.1f L | %s"%[float(s.stock_ml)/1000.0,float(s.level_m),float(s.head_m),q[0],q[1],float(n.basins[1].stock_ml)/1000.0,float(n.basins[2].stock_ml)/1000.0,float(n.transit_ml)/1000.0,float(s.input_ml)/1000.0,note])
        return
    _show("Sobrecarga PROVISORIA: area fixa, descarga livre nas 2 bocas\nNivel %.3f m | acima da soleira %.3f m | estoque %.1f L\nBoca 1 %.2f L/s | boca 2 %.2f L/s | exportado %.1f L\nFonte %s | entrada %.1f L | destino ainda nao acoplado\n%s"%[float(s.level_m),float(s.head_m),float(s.stock_ml)/1000.0,float(s.port_lps[0]),float(s.port_lps[1]),float(s.exported_ml)/1000.0,"200 L/s" if _surcharge_stage==0 else "desligada",float(s.input_ml)/1000.0,"Teste concluido. Feche para salvar." if _fixture_result else "Aguarde subida e descida do nivel; camera livre."])

func _advance_surcharge(now: int) -> void:
    if _physical_network_mode:
        _advance_physical_network(now)
        return
    if not _epoch_current() or not _no_authority() or not is_instance_valid(_surcharge) or not is_instance_valid(_implicit_flow):
        _inconclusive("Sobrecarga: epoch/autoridade alterado",true)
        return
    var base: Dictionary=_implicit_flow.state()
    if not base.conserved or base.source_ml!=_surcharge_base.source_ml or base.input_ml!=_surcharge_base.input_ml or base.tick!=_surcharge_base.tick or base.source_identity!=_surcharge_base.source_identity or base.source_group!=_surcharge_base.source_group or base.link_count!=0 or base.transit_ml!=0 or base.pending_ml!=0:
        _inconclusive("Sobrecarga: estoque base alterado",true)
        return
    if _fixture_result or now<_fill_due:
        return
    _fill_due=now+100
    var s: Dictionary=_surcharge.state()
    for i in range(_implicit_speed):
        if not _surcharge.step(20000 if _surcharge_stage==0 else 0,_launch_revision,_launch_generation):
            _inconclusive("Sobrecarga: passo recusado",true)
            return
        s=_surcharge.state()
        if _surcharge_stage==0 and float(s.head_m)>=0.18:
            _surcharge_stage=1
            _surcharge_peak=float(s.head_m)
            print("HYD_LAB SURCHARGE_SOURCE_OFF PASS scenario=",_scenario," tick=",s.tick," head_m=",s.head_m," input_ml=",s.input_ml," q_lps=",s.port_lps)
            break
        if _surcharge_stage==1 and float(s.head_m)<=0.12:
            _surcharge_stage=2
            break
    if not _implicit_views[0].set_water(_surcharge.water(),float(s.level_m)):
        _inconclusive("Sobrecarga: superficie invalida",true)
        return
    for m in range(_network_markers[0].size()):
        var marker: MeshInstance3D=_network_markers[0][m]
        if is_instance_valid(marker):
            marker.material_override.albedo_color=Color(0.08,0.55,1.0) if float(s.port_lps[m])>0.0 else Color(1.0,0.58,0.09)
    if int(s.tick)-_surcharge_log_tick>=200:
        _surcharge_log_tick=int(s.tick)
        print("HYD_LAB SURCHARGE_PROGRESS scenario=",_scenario," tick=",s.tick," head_m=",s.head_m," q_lps=",s.port_lps," stock_ml=",s.stock_ml," export_ml=",s.exported_ml)
    if _surcharge_stage==2:
        var ok: bool=s.conserved and s.stock_ml+s.exported_ml==s.input_ml and s.port_ml[0]>0 and s.port_ml[1]>0 and absi(s.port_ml[0]-s.port_ml[1])<=1 and s.rejected_ml==0 and _surcharge_peak>=0.18 and float(s.head_m)<=0.12 and _camera_moved and _implicit_views[0].water_count>0
        if not ok:
            _inconclusive("Sobrecarga: balanço ou resposta dinamica inconclusiva")
            return
        _fixture_result=true
        print("HYD_LAB SURCHARGE_SYNTHETIC PASS scenario=",_scenario," peak_head_m=",_surcharge_peak," final_head_m=",s.head_m," ports_ml=",s.port_ml," stock_ml=",s.stock_ml," export_ml=",s.exported_ml," input_ml=",s.input_ml," conserved=true camera=true no_authority=true")
    _surcharge_hud(s)

# The native source holds only the original cap. The surcharge owns the
# extra water. Count that base once, then add receiver stock and transit.
func _physical_balance(n: Dictionary,s: Dictionary) -> bool:
    if n.get("status")!="EXPERIMENTAL" or not n.get("conserved",false) or not s.get("conserved",false) or n.get("authorized",true) or n.get("certified",true) or n.get("transfer_authorized",true):
        return false
    if n.get("rate_model")!="PHYSICAL_DIRECT_OBSERVED_SCOUT_DELAY" or n.basin_count!=3 or n.link_count!=2 or n.source_ml!=_surcharge_base.source_ml or n.source_group!=_surcharge_base.source_group or n.source_identity!=_surcharge_base.source_identity or n.pending_ml!=0:
        return false
    if n.total_ml-n.source_ml!=s.exported_ml or n.input_ml-n.source_ml!=s.exported_ml or s.stock_ml+n.total_ml-n.source_ml!=s.input_ml:
        return false
    for m in range(2):
        var edge: Dictionary=n.links[_physical_edges[m]]
        if edge.from!=0 or edge.emitted_ml!=s.port_ml[m] or edge.arrived_ml!=n.basins[edge.to].stock_ml:
            return false
    return true

func _start_physical_network() -> void:
    var n: Dictionary=_implicit_flow.state()
    if not _epoch_current() or not _no_authority() or not n.conserved or n.basin_count!=3 or n.link_count!=2 or n.input_ml!=_surcharge_base.input_ml or n.source_ml!=_surcharge_base.source_ml or _fixture_ids[0]!=0 or not (1 in _fixture_ids and 2 in _fixture_ids) or _implicit_routes.size()!=2 or _implicit_edge_mouths.size()!=2:
        _inconclusive("Rede fisica: admissao dos ramais invalida",true)
        return
    if _shoreline_mode:
        var expanded: RefCounted=_surcharge.expanded_model()
        if not is_instance_valid(expanded):
            _inconclusive("Margem expansivel: modelo ausente",true)
            return
        for j in range(1,3):
            if expanded.water_overlaps(_implicit_models[j]):
                _inconclusive("Margem expansivel: sobreposicao com receptor",true)
                return
        print("HYD_LAB SHORELINE_RECEIVER_ISOLATION PASS scenario=",_scenario," overlap=false")
    _physical_edges.clear()
    for mouth: Dictionary in _network_inventory[0]:
        var found: int=-1
        for e in range(n.links.size()):
            var link: Dictionary=n.links[e]
            if _implicit_edge_mouths[e].position==mouth.position and link.from==0 and link.to in [1,2] and int(link.travel_ticks)>0 and _implicit_routes[e].size()>1:
                if found>=0:
                    _inconclusive("Rede fisica: boca duplicada",true)
                    return
                found=e
        if found<0 or found in _physical_edges:
            _inconclusive("Rede fisica: boca sem rota distinta",true)
            return
        _physical_edges.append(found)
    if _physical_edges.size()!=2 or not _implicit_flow.has_method("enable_physical_direct") or not _implicit_flow.enable_physical_direct() or not _physical_balance(_implicit_flow.state(),_surcharge.state()):
        _inconclusive("Rede fisica: ledger direto recusado",true)
        return
    _mode="IMPLICIT_SOBRECARGA"
    _fill_due=Time.get_ticks_msec()+100
    if _head_sweep_mode:
        print("HYD_LAB HEAD_SWEEP_READY PASS scenario=",_scenario," max_head_m=",HEAD_SWEEP.MAX_HEAD," target_m=",HEAD_SWEEP.UP[-1]," source_lps=",HEAD_SWEEP.SOURCE_LPS," area_fixed=",not _shoreline_mode)
    print("HYD_LAB PHYSICAL_NETWORK_READY PASS scenario=",_scenario," basins=3 links=2 ports=",_physical_edges," delays=",[n.links[0].travel_ticks,n.links[1].travel_ticks]," base_ml=",n.source_ml," model=","EXPANDED_SDF_FREE_OVERFLOW_SCOUT_DELAY" if _shoreline_mode else "FIXED_PLANFORM_FREE_OVERFLOW_SCOUT_DELAY")
    _surcharge_hud(_surcharge.state())

func _physical_handoff(moved: PackedInt64Array) -> bool:
    var amounts:=PackedInt64Array([0,0])
    for m in range(2):
        amounts[_physical_edges[m]]=moved[m]
    if _implicit_flow.input_physical(_fill_command+1,amounts)!=0:
        return false
    _fill_command+=1
    return true

# Draw a literal vertical head indicator at each crest. No vertical
# exaggeration, and no modification of the volume or terrain.
func _draw_head_sweep_gauge(level: float) -> void:
    if not is_instance_valid(_head_sweep_gauge):
        _head_sweep_gauge=MeshInstance3D.new()
        _head_sweep_gauge.mesh=ImmediateMesh.new()
        _head_sweep_gauge.material_override=_material_for(Color(1.0,0.81,0.12))
        runtime.terrain.add_child(_head_sweep_gauge)
    _head_sweep_gauge.material_override.no_depth_test=_xray
    var mesh: ImmediateMesh=_head_sweep_gauge.mesh
    mesh.clear_surfaces()
    mesh.surface_begin(Mesh.PRIMITIVE_LINES)
    for mouth: Dictionary in _network_inventory[0]:
        var crest: Vector3=mouth.position
        var top:=Vector3(crest.x,maxf(crest.y,level),crest.z)
        if top.y>crest.y:
            mesh.surface_add_vertex(crest)
            mesh.surface_add_vertex(top)
        for point: Vector3 in [crest,top]:
            mesh.surface_add_vertex(point-Vector3(0.0,0.0,0.35))
            mesh.surface_add_vertex(point+Vector3(0.0,0.0,0.35))
    mesh.surface_end()

func _head_sweep_record(before: Dictionary,after: Dictionary,tails: PackedFloat64Array,now: int) -> int:
    var rising:=_surcharge_stage==0
    var landmarks: Array=HEAD_SWEEP.UP if rising else HEAD_SWEEP.DOWN
    var samples: Array[Dictionary]=_head_sweep_rise if rising else _head_sweep_fall
    if samples.size()>=landmarks.size():
        return 0
    var target:=float(landmarks[samples.size()])
    if (rising and float(after.head_m)<target) or (not rising and float(after.head_m)>target):
        return 0
    # Falling samples start after the actually measured peak, not zero.
    var previous: Dictionary=samples[-1] if not samples.is_empty() else {} if rising else _head_sweep_rise[-1]
    var sample:=HEAD_SWEEP.sample(before,after,_head_sweep_sections,tails,_launch_revision,_launch_generation)
    if not HEAD_SWEEP.monotonic(previous,sample,rising):
        return -1
    if _shoreline_mode:
        var current_area:=SHORELINE.area(_surcharge.water())
        if not is_finite(current_area) or current_area<=_shoreline_base_area or (not previous.is_empty() and ((current_area>float(previous.area_m2))!=rising or absf(current_area-float(previous.area_m2))<0.0001)):
            return -1
        sample["area_m2"]=current_area
        print("HYD_LAB SHORELINE_SAMPLE PASS scenario=",_scenario," phase=","UP" if rising else "DOWN"," landmark_cm=",roundi(100.0*target)," area_m2=",current_area," stock_ml=",after.stock_ml," head_m=",after.head_m)
    sample["landmark_cm"]=roundi(100.0*target)
    samples.append(sample)
    _head_sweep_hold_until=now+(5000 if rising and samples.size()==landmarks.size() else 2300)
    print("HYD_LAB HEAD_SWEEP_SAMPLE PASS scenario=",_scenario," phase=","UP" if rising else "DOWN"," landmark_cm=",sample.landmark_cm," head_m=",sample.head_m," evaluated_head_m=",sample.evaluated_head_m," q_lps=",sample.q_lps," ideal_lps=",sample.expected_lps," moved_ml=",sample.moved_ml)
    return 1

func _advance_physical_network(now: int) -> void:
    if not _epoch_current() or not _no_authority() or not is_instance_valid(_surcharge) or not is_instance_valid(_implicit_flow):
        _inconclusive("Rede fisica: epoch/autoridade alterado",true)
        return
    if _fixture_result or now<_fill_due or (_head_sweep_mode and now<_head_sweep_hold_until):
        return
    _fill_due=now+100
    var s: Dictionary=_surcharge.state()
    var n: Dictionary=_implicit_flow.state()
    for i in range(_implicit_speed):
        if not _physical_balance(n,s):
            _inconclusive("Rede fisica: balanco antes do passo",true)
            return
        var before: Dictionary=s
        var tails:=PackedFloat64Array()
        var measuring:=_head_sweep_mode and _surcharge_stage<2
        if _surcharge_stage<2:
            var room:=PackedInt64Array()
            for m in range(2):
                var edge: Dictionary=n.links[_physical_edges[m]]
                var dest: Dictionary=n.basins[edge.to]
                room.append(int(dest.capacity_ml)-int(dest.stock_ml)-int(edge.emitted_ml)+int(edge.arrived_ml))
                tails.append(float(dest.height_m))
            var request: int=HEAD_SWEEP.SOURCE_LPS*100 if _head_sweep_mode else 20000
            if not _surcharge.step(request if _surcharge_stage==0 else 0,_launch_revision,_launch_generation,room,tails,_physical_handoff):
                _inconclusive("Rede fisica: descarga/admissao recusada; estoque preservado",true)
                return
            s=_surcharge.state()
        # Existing packets drain only after the finite measurement window.
        if not _implicit_flow.step():
            _inconclusive("Rede fisica: passo nativo recusado",true)
            return
        n=_implicit_flow.state()
        if not _physical_balance(n,s):
            _inconclusive("Rede fisica: balanco depois do passo",true)
            return
        if not _physical_seen_transit and n.transit_ml>0 and n.links[0].emitted_ml>n.links[0].arrived_ml and n.links[1].emitted_ml>n.links[1].arrived_ml:
            _physical_seen_transit=true
            print("HYD_LAB PHYSICAL_NETWORK_TRANSIT PASS scenario=",_scenario," transit_ml=",n.transit_ml)
        var checkpoint:=0
        if measuring:
            checkpoint=_head_sweep_record(before,s,tails,now)
            if checkpoint<0:
                _inconclusive("Teste de carga: vazao observada diverge da curva ou nao monotona",true)
                return
        var peak_target: float=HEAD_SWEEP.UP[-1] if _head_sweep_mode else 0.18
        if _surcharge_stage==0 and float(s.head_m)>=peak_target:
            _surcharge_stage=1
            _surcharge_peak=float(s.head_m)
            print("HYD_LAB PHYSICAL_NETWORK_SOURCE_OFF PASS scenario=",_scenario," tick=",s.tick," head_m=",s.head_m," q_lps=",s.port_lps)
        elif _surcharge_stage==1 and float(s.head_m)<=0.12:
            _surcharge_stage=2
            print("HYD_LAB PHYSICAL_NETWORK_WINDOW_END PASS scenario=",_scenario," head_m=",s.head_m," transit_ml=",n.transit_ml)
        if checkpoint>0 or (_surcharge_stage==2 and n.transit_ml==0):
            break
    var water: PackedVector3Array=_surcharge.water()
    if water.is_empty() or not _implicit_views[0].set_water(water,float(s.level_m)):
        _inconclusive("Rede fisica: superficie da origem invalida",true)
        return
    if _shoreline_mode:
        _shoreline_area=SHORELINE.area(water)
    for j in range(1,3):
        var basin: Dictionary=n.basins[j]
        if not _implicit_water_sync(_implicit_views[j],_implicit_models[j],int(basin.stock_ml),float(basin.height_m)):
            _inconclusive("Rede fisica: superficie do receptor invalida",true)
            return
    _draw_implicit_packets(n)
    if _head_sweep_mode:
        _draw_head_sweep_gauge(float(s.level_m))
    if not _physical_seen_receivers and _network_has_water() and n.basins[1].stock_ml>0 and n.basins[2].stock_ml>0:
        _physical_seen_receivers=true
        print("HYD_LAB PHYSICAL_NETWORK_RECEIVERS PASS scenario=",_scenario," stocks_ml=",[n.basins[1].stock_ml,n.basins[2].stock_ml])
    if int(s.tick)-_surcharge_log_tick>=200:
        _surcharge_log_tick=int(s.tick)
        print("HYD_LAB PHYSICAL_NETWORK_PROGRESS scenario=",_scenario," tick=",s.tick," head_m=",s.head_m," q_lps=",s.port_lps," transit_ml=",n.transit_ml," input_ml=",s.input_ml)
    if _surcharge_stage==2 and n.transit_ml==0:
        if not _physical_seen_transit or not _physical_seen_receivers or not _network_has_water() or not _camera_moved or not _no_authority() or s.rejected_ml!=0 or s.port_ml[0]<=0 or absi(s.port_ml[0]-s.port_ml[1])>1 or _surcharge_peak<0.18 or float(s.head_m)>0.12:
            _inconclusive("Rede fisica: resposta ou observacao incompleta")
            return
        if _head_sweep_mode:
            if _head_sweep_rise.size()!=HEAD_SWEEP.UP.size() or _head_sweep_fall.size()!=HEAD_SWEEP.DOWN.size() or _surcharge_peak<float(HEAD_SWEEP.UP[-1]) or _surcharge_peak>HEAD_SWEEP.MAX_HEAD:
                _inconclusive("Teste de carga: amostras ou pico incompletos",true)
                return
            print("HYD_LAB HEAD_SWEEP_SYNTHETIC PASS scenario=",_scenario," rise=4 fall=3 peak_head_m=",_surcharge_peak," peak_q_lps=",_head_sweep_rise[-1].q_lps," final_head_m=",s.head_m," final_q_lps=",_head_sweep_fall[-1].q_lps," receivers_ml=",[n.basins[1].stock_ml,n.basins[2].stock_ml]," transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true")
        if _shoreline_mode:
            print("HYD_LAB SHORELINE_SYNTHETIC PASS scenario=",_scenario," base_area_m2=",_shoreline_base_area," peak_area_m2=",_head_sweep_rise[-1].area_m2," final_area_m2=",_shoreline_area," rise=4 fall=3 transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true")
        _fixture_result=true
        print("HYD_LAB PHYSICAL_NETWORK_SYNTHETIC PASS scenario=",_scenario," basins=3 links=2 peak_head_m=",_surcharge_peak," final_head_m=",s.head_m," ports_ml=",s.port_ml," source_ml=",s.stock_ml," receivers_ml=",[n.basins[1].stock_ml,n.basins[2].stock_ml]," input_ml=",s.input_ml," transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true")
    _surcharge_hud(s)

# The existing normal graph cannot admit receivers above its source cap.
# Keep that graph unchanged. The separate bounded adjacent-control ledger
# inherits the full source exactly once, after both real Scout witnesses.
func _backwater_receiver_ready(now: int) -> void:
    if not _overflow_stock_unchanged() or _network_from!=0 or _network_index not in [0,1] or _backwater_models.size()!=2 or is_instance_valid(_backwater_models[_network_index]):
        _inconclusive("Remanso: identidade ou estoque anterior invalido",true)
        return
    var source: RefCounted=_surcharge.expanded_model()
    var section: Dictionary=_head_sweep_sections[_network_index]
    var result:=BACKWATER_GEOMETRY.receiver(runtime.geometry_query,source,section,_rest,_launch_revision,_launch_generation)
    if result.get("status")!="OBSERVED_RECEIVER_CONTROL":
        print("HYD_LAB BACKWATER_GEOMETRY_DIAGNOSTIC scenario=",_scenario," detail=",result)
        _inconclusive("Remanso: "+str(result.get("reason","UNKNOWN")))
        return
    var model: RefCounted=result.model
    var target: int=_fixture_definition.outlet_target(0,_implicit_mouth.position)
    if target not in [1,2] or not model.water_contains(_launch_revision,_launch_generation,_fixture_definition.center(target)):
        _inconclusive("Remanso: Scout repousou em componente distinto",true)
        return
    for other in _backwater_models:
        if is_instance_valid(other) and model.water_overlaps(other):
            _inconclusive("Remanso: receptores sobrepostos",true)
            return
    var limit: Dictionary=model.water_section(_launch_revision,_launch_generation,float(result.profile.ceiling_ticks)/16.0)
    if not is_instance_valid(_implicit_view) or not _implicit_view.replace_top(limit.get("vertices",PackedVector3Array()),int(result.profile.ceiling_ticks)):
        _inconclusive("Remanso: superficie potencial indisponivel",true)
        return
    _backwater_models[_network_index]=model
    _backwater_views[_network_index]=_implicit_view
    _implicit_view=null
    var link_node:=MeshInstance3D.new()
    link_node.mesh=_trail.mesh
    link_node.material_override=_trail_material
    runtime.terrain.add_child(link_node)
    _implicit_link_nodes.append(link_node)
    _network_used[0][_network_index]=true
    print("HYD_LAB BACKWATER_RECEIVER PASS scenario=",_scenario," target=",target," mouth=",_network_index+1," actual_scout_steps=",_implicit_route_steps," rest=",_rest," reciprocal_widths=",result.widths," capacity_ml=",result.profile.capacity_ml," overlap=false")
    _overflow_plans.clear()
    _overflow_plan={}
    _overflow_before={}
    _overflow_note=""
    _implicit_receiver=false
    if not is_instance_valid(_backwater_models[0]) or not is_instance_valid(_backwater_models[1]):
        if not _network_select(false):
            _inconclusive("Remanso: segunda boca ausente",true)
            return
        _mode="IMPLICIT_BOCA_PAUSADA"
        _implicit_pause_seen=true
        _implicit_fill_hud()
        return
    if not OVERFLOW.same_idle_stock(_surcharge_base,_implicit_flow.state()):
        _inconclusive("Remanso: fonte original mudou",true)
        return
    var profiles: Array[Dictionary]=[source.water_profile(_launch_revision,_launch_generation),_backwater_models[0].water_profile(_launch_revision,_launch_generation),_backwater_models[1].water_profile(_launch_revision,_launch_generation)]
    var initial:=PackedInt64Array([int(_surcharge_base.source_ml),0,0])
    _backwater=BACKWATER_CONTROL.new()
    if not _backwater.begin(profiles,_head_sweep_sections,initial,_launch_revision,_launch_generation):
        _inconclusive("Remanso: perfis ou ledger de controle recusados",true)
        return
    # No double accounting: the old experimental ledger stops here. The
    # exact initial volume is inherited, not reinjected as a new dose.
    _end_fill()
    _mode="IMPLICIT_BACKWATER"
    _fill_due=now+100
    print("HYD_LAB BACKWATER_READY PASS scenario=",_scenario," controls=3 interfaces=2 inherited_ml=",initial[0]," model=LOCAL_CRITICAL_SUBMERGED_EXCHANGE no_scout_delay=true")
    _backwater_hud(_backwater.state())

func _backwater_hud(state: Dictionary) -> void:
    var h: PackedFloat64Array=state.levels
    var q: PackedFloat64Array=state.last.get("q_lps",PackedFloat64Array([0.0,0.0]))
    var free: PackedFloat64Array=state.last.get("free_lps",PackedFloat64Array([0.0,0.0]))
    var regimes: PackedStringArray=state.last.get("regimes",PackedStringArray(["ZERO","ZERO"]))
    var phase: String="Fonte 1200 L/s" if _backwater_source_on else "Fonte desligada: equalizacao"
    if _fixture_result:
        phase="Teste concluido. Feche para salvar."
    _show("Remanso local | 3 bacias, 2 interfaces SDF
Niveis A %.3f | B %.3f | C %.3f m
Boca 1 %.2f / livre %.2f L/s | %s
Boca 2 %.2f / livre %.2f L/s | %s
Estoques %.1f / %.1f / %.1f L | entrada %.1f L
%s | massa %s"%[h[0],h[1],h[2],q[0],free[0],regimes[0],q[1],free[1],regimes[1],float(state.stock_ml[0])/1000.0,float(state.stock_ml[1])/1000.0,float(state.stock_ml[2])/1000.0,float(state.input_ml)/1000.0,phase,"conservada" if state.conserved else "INVALIDA"])

func _advance_backwater(now: int) -> void:
    if not _epoch_current() or not _no_authority() or not is_instance_valid(_backwater) or is_instance_valid(_implicit_flow):
        _inconclusive("Remanso: epoch ou ledger invalido",true)
        return
    if _fixture_result or now<_fill_due or now<_backwater_hold:
        return
    _fill_due=now+100
    var state: Dictionary=_backwater.state()
    var finished:=false
    for i in range(_implicit_speed):
        if not _backwater.step(120000 if _backwater_source_on else 0,_launch_revision,_launch_generation):
            _inconclusive("Remanso: passo recusado; estoque preservado",true)
            return
        state=_backwater.state()
        var h: PackedFloat64Array=state.levels
        var last: Dictionary=state.last
        if not state.conserved or state.pending_ml!=0 or state.transit_ml!=0:
            _inconclusive("Remanso: conservacao violada",true)
            return
        if not _backwater_free and h[0]>=14.6 and h[1]<14.5 and h[2]<14.5 and last.regimes[0]=="FREE_CRITICAL" and last.regimes[1]=="FREE_CRITICAL" and last.q_lps[0]>0 and last.q_lps[1]>0 and not last.limited:
            _backwater_free=true
            _backwater_hold=now+2500
            print("HYD_LAB BACKWATER_FREE PASS scenario=",_scenario," levels=",h," q_lps=",last.q_lps," free_lps=",last.free_lps)
            break
        if _backwater_source_on and h[0]>=14.95:
            _backwater_source_on=false
            _backwater_peak=h[0]
            _backwater_hold=now+4000
            print("HYD_LAB BACKWATER_SOURCE_OFF PASS scenario=",_scenario," levels=",h," q_lps=",last.q_lps," input_ml=",state.input_ml)
            break
        if not _backwater_submerged and h[1]>14.5 and h[2]>14.5 and last.regimes[0]=="SUBMERGED" and last.regimes[1]=="SUBMERGED" and not last.limited and last.q_lps[0]>0 and last.q_lps[1]>0 and last.q_lps[0]<0.75*last.free_lps[0] and last.q_lps[1]<0.75*last.free_lps[1]:
            _backwater_submerged=true
            _backwater_hold=now+5000
            print("HYD_LAB BACKWATER_SUBMERGED PASS scenario=",_scenario," levels=",h," q_lps=",last.q_lps," free_lps=",last.free_lps," limited=false")
            break
        if not _backwater_source_on and _backwater_free and _backwater_submerged and h[1]>14.5 and h[2]>14.5 and absf(h[0]-h[1])<=0.0005 and absf(h[0]-h[2])<=0.0005 and absf(last.q_lps[0])<=5 and absf(last.q_lps[1])<=5:
            finished=true
            break
    var models: Array[RefCounted]=[_surcharge.expanded_model(),_backwater_models[0],_backwater_models[1]]
    var views: Array[Node3D]=[_implicit_views[0],_backwater_views[0],_backwater_views[1]]
    for j in range(3):
        var section: Dictionary=models[j].water_section(_launch_revision,_launch_generation,float(state.levels[j]))
        var vertices: PackedVector3Array=section.get("vertices",PackedVector3Array())
        if section.get("status")!="OBSERVED_WATER_SECTION" or (state.stock_ml[j]>0 and vertices.is_empty()) or not views[j].set_water(vertices,float(state.levels[j])):
            _inconclusive("Remanso: recorte de agua indisponivel",true)
            return
    for j in range(2):
        var mark: MeshInstance3D=_network_markers[0][j]
        mark.material_override.albedo_color=Color(0.92,0.15,0.85) if state.last.regimes[j]=="SUBMERGED" else Color(1.0,0.65,0.12)
    _draw_head_sweep_gauge(float(state.levels[0]))
    if int(state.tick)-_backwater_last_log>=200:
        _backwater_last_log=int(state.tick)
        print("HYD_LAB BACKWATER_PROGRESS scenario=",_scenario," tick=",state.tick," levels=",state.levels," q_lps=",state.last.q_lps," free_lps=",state.last.free_lps)
    if finished:
        if not _camera_moved or _backwater_peak<14.95 or _backwater_peak>15.0 or views[0].water_count<=0 or views[1].water_count<=0 or views[2].water_count<=0:
            _inconclusive("Remanso: observacao visual incompleta")
            return
        _fixture_result=true
        print("HYD_LAB BACKWATER_SYNTHETIC PASS scenario=",_scenario," peak_m=",_backwater_peak," levels=",state.levels," final_q_lps=",state.last.q_lps," stocks_ml=",state.stock_ml," input_ml=",state.input_ml," transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true")
    _backwater_hud(state)

# Provisional dynamic graph: B's second outlet is found by its actual DOM
# before B can fill past it. D is not admitted (or searched) until the
# front reaches that outlet. During the Scout/DOM transaction all input
# and transport pause; the already admitted water remains visible.
func _dynamic_receiver_ready(now: int) -> void:
    if not _overflow_stock_unchanged() or _network_partial or not is_instance_valid(_implicit_current_model):
        _inconclusive("Rede dinamica: estoque ou inventario invalido")
        return
    var target: int=_fixture_definition.outlet_target(1 if _dynamic_search else 0,_implicit_mouth.position)
    var expected:=3 if _dynamic_search else target
    if expected not in ([3] if _dynamic_search else [1,2]) or target!=expected or _fixture_identity(_implicit_current_model)!=target:
        _inconclusive("Rede dinamica: receptor fora do componente esperado")
        return
    var upstream: RefCounted=_backwater_models[0] if _dynamic_search else _surcharge.expanded_model()
    var incoming: Dictionary=_dynamic_frontier.rating_section if _dynamic_search else _head_sweep_sections[_network_index]
    var g:=DYNAMIC_GEOMETRY.expand(runtime.geometry_query,upstream,incoming,_implicit_current_model,_network_current,_network_partial,_rest,_launch_revision,_launch_generation)
    if g.get("status")!="OBSERVED_DYNAMIC_CONTROL" or (not g.frontier.is_empty())!=(target==1):
        print("HYD_LAB DYNAMIC_GEOMETRY_DIAGNOSTIC scenario=",_scenario," target=",target," detail=",g)
        _inconclusive("Rede dinamica: "+str(g.get("reason","FRONTIER_COUNT")))
        return
    var model: RefCounted=g.model
    if _fixture_identity(model)!=target or model.water_overlaps(_surcharge.expanded_model()):
        _inconclusive("Rede dinamica: volume duplicado")
        return
    for previous in _backwater_models:
        if is_instance_valid(previous) and model.water_overlaps(previous):
            _inconclusive("Rede dinamica: receptores sobrepostos")
            return
    var upper: Dictionary=model.water_section(_launch_revision,_launch_generation,float(g.profile.ceiling_ticks)/16.0)
    if not _implicit_view.replace_top(upper.get("vertices",PackedVector3Array()),int(g.profile.ceiling_ticks)):
        _inconclusive("Rede dinamica: limite visual invalido")
        return
    if is_instance_valid(_selected_mark):
        _selected_mark.queue_free()
        _selected_mark=null
    print("HYD_LAB DYNAMIC_RECEIVER PASS scenario=",_scenario," target=",target," actual_scout_steps=",_implicit_route_steps," base_ml=",g.base_ml," limit_ml=",g.profile.capacity_ml," widths=",g.widths," frontier=",not g.frontier.is_empty()," overlap=false")
    if target==1:
        _dynamic_frontier=g.frontier.duplicate(true)
        if _fixture_definition.outlet_target(1,_dynamic_frontier.position)!=3:
            _inconclusive("Rede dinamica: nova boca nao corresponde ao terreno")
            return
        _dynamic_frontier_mark=MeshInstance3D.new()
        var sphere:=SphereMesh.new()
        sphere.radius=0.18
        sphere.height=0.36
        _dynamic_frontier_mark.mesh=sphere
        _dynamic_frontier_mark.material_override=_material_for(Color(1.0,0.65,0.12))
        _dynamic_frontier_mark.position=_dynamic_frontier.position
        runtime.terrain.add_child(_dynamic_frontier_mark)
        _implicit_marks.append(_dynamic_frontier_mark)
        print("HYD_LAB DYNAMIC_FRONTIER_OBSERVED PASS scenario=",_scenario," from=1 crest=",_dynamic_frontier.position," measured=true active=false")
    if _dynamic_search:
        var old: Dictionary=_dynamic_before
        if not _dynamic_control.append_receiver(1,incoming,g.profile,_launch_revision,_launch_generation):
            _inconclusive("Rede dinamica: transacao de expansao recusada")
            return
        var after: Dictionary=_dynamic_control.state()
        if after.tick!=old.tick or after.input_ml!=old.input_ml or after.stock_ml.slice(0,3)!=old.stock_ml or after.stock_ml[3]!=0 or after.edge_count!=3 or not after.conserved or after.source_identity!=_dynamic_source_identity:
            _inconclusive("Rede dinamica: transacao violou identidade/estoque",true)
            return
        _backwater_models.append(model)
        _backwater_views.append(_implicit_view)
        _dynamic_search=false
        _dynamic_before={}
        _dynamic_append_input=after.input_ml
        print("HYD_LAB DYNAMIC_APPEND PASS scenario=",_scenario," controls=4 links=3 inherited_ml=",old.input_ml," before_stocks=",old.stock_ml," after_stocks=",after.stock_ml," source_identity=",after.source_identity," tick_unchanged=true conserved=true")
        _mode="IMPLICIT_DYNAMIC"
        _dynamic_hold=now+3000
    else:
        if is_instance_valid(_backwater_models[target-1]):
            _inconclusive("Rede dinamica: receptor repetido")
            return
        _backwater_models[target-1]=model
        _backwater_views[target-1]=_implicit_view
        _dynamic_sections[target-1]=incoming
        _network_used[0][_network_index]=true
    _implicit_view=null
    var trail:=MeshInstance3D.new()
    trail.mesh=_trail.mesh
    trail.material_override=_trail_material
    runtime.terrain.add_child(trail)
    _implicit_link_nodes.append(trail)
    _overflow_plans.clear()
    _overflow_plan={}
    _overflow_before={}
    _overflow_note=""
    _implicit_receiver=false
    if is_instance_valid(_dynamic_control):
        _dynamic_hud(_dynamic_control.state())
        return
    if not is_instance_valid(_backwater_models[0]) or not is_instance_valid(_backwater_models[1]):
        if not _network_select(false):
            _inconclusive("Rede dinamica: ramal inicial ausente")
            return
        _mode="IMPLICIT_BOCA_PAUSADA"
        _implicit_pause_seen=true
        _implicit_fill_hud()
        return
    if _dynamic_frontier.is_empty() or not OVERFLOW.same_idle_stock(_surcharge_base,_implicit_flow.state()):
        _inconclusive("Rede dinamica: base ou nova boca ausente")
        return
    var profiles: Array[Dictionary]=[_surcharge.expanded_model().water_profile(_launch_revision,_launch_generation),_backwater_models[0].water_profile(_launch_revision,_launch_generation),_backwater_models[1].water_profile(_launch_revision,_launch_generation)]
    var edges: Array[Dictionary]=[{"a":0,"b":1,"section":_dynamic_sections[0]},{"a":0,"b":2,"section":_dynamic_sections[1]}]
    var initial:=PackedInt64Array([int(_surcharge_base.source_ml),0,0])
    _dynamic_source_identity=int(_surcharge_base.get("source_identity",0))
    _dynamic_source_group=int(_surcharge_base.get("source_group",0))
    _dynamic_control=DYNAMIC_CONTROL.new()
    if not _dynamic_control.begin(profiles,edges,initial,{"a":1,"section":_dynamic_frontier.rating_section},_launch_revision,_launch_generation,_dynamic_source_identity,_dynamic_source_group):
        _inconclusive("Rede dinamica: controle recusado")
        return
    _end_fill()
    _mode="IMPLICIT_DYNAMIC"
    _fill_due=now+100
    print("HYD_LAB DYNAMIC_READY PASS scenario=",_scenario," controls=3 links=2 frontier=1 source_identity=",_dynamic_source_identity," input_ml=",initial[0])
    _dynamic_hud(_dynamic_control.state())

func _launch_dynamic_frontier(now: int) -> void:
    if not _epoch_current() or not _no_authority() or not is_instance_valid(_dynamic_control) or not _dynamic_control.due() or _dynamic_frontier.is_empty() or not runtime.geometry_query.ordered_idle() or not runtime.hydraulic_preview_idle():
        _inconclusive("Rede dinamica: transbordamento nao disponivel")
        return
    _dynamic_before=_dynamic_control.state()
    _dynamic_search=true
    _network_from=1
    _implicit_mouth=_dynamic_frontier
    _overflow_plans=OVERFLOW.plans(_implicit_mouth)
    if _overflow_plans.is_empty():
        _inconclusive("Rede dinamica: Scout sem saida confirmada")
        return
    _overflow_attempt=0
    _overflow_note=""
    _mode="IMPLICIT_OVERFLOW_RETRY"
    _deadline=now+60000
    print("HYD_LAB DYNAMIC_SCOUT_TRIGGER PASS scenario=",_scenario," from=1 target=3 tick=",_dynamic_before.tick," stock_ml=",_dynamic_before.stock_ml," input_ml=",_dynamic_before.input_ml)
    _show("B transbordou: Scout busca D; estoque e fonte em pausa durante a transacao.")

func _dynamic_hud(state: Dictionary) -> void:
    var labels: Array[String]=[]
    for i in range(state.levels.size()):
        labels.append("%s %.3f m"%[DYNAMIC_FIXTURE.NAMES[i],state.levels[i]])
    var flows: Array[String]=[]
    var q: PackedFloat64Array=state.last.get("q_lps",PackedFloat64Array())
    for j in range(q.size()):
        flows.append("%s %.2f L/s"%[["A-B","A-C","B-D"][j],q[j]])
    var stocks: Array[String]=[]
    for ml in state.stock_ml:
        stocks.append("%.1f L"%(float(ml)/1000.0))
    var phase: String=["Fonte 1200 L/s","Fonte 100 L/s","Fonte desligada: equalizacao","Fonte original: reenchimento 1000 L/s","Teste concluido. Feche para salvar."][_dynamic_phase]
    if _mode=="IMPLICIT_DYNAMIC_FRONTIER":
        phase="B atingiu a boca: busca D, agua preservada"
    _show("Rede dinamica | %d contas | %d links | grupo fonte %d\n%s\n%s\nEstoques: %s | entrada %.1f L\n%s | massa %s | F8 %dx"%[state.account_count,state.edge_count,state.source_group," | ".join(labels)," | ".join(flows) if not flows.is_empty() else "Sem descarga interna"," / ".join(stocks),float(state.input_ml)/1000.0,phase,"conservada" if state.conserved else "INVALIDA",_implicit_speed])

func _dynamic_render(state: Dictionary) -> bool:
    var models: Array[RefCounted]=[_surcharge.expanded_model()]
    var views: Array[Node3D]=[_implicit_views[0]]
    models.append_array(_backwater_models)
    views.append_array(_backwater_views)
    if state.levels.size()!=models.size() or views.size()!=models.size():
        return false
    for j in range(models.size()):
        var section: Dictionary=models[j].water_section(_launch_revision,_launch_generation,float(state.levels[j]))
        var vertices: PackedVector3Array=section.get("vertices",PackedVector3Array())
        var wet: bool=state.account_count==1 or state.stock_ml[j]>0
        if section.get("status")!="OBSERVED_WATER_SECTION" or (wet and vertices.is_empty()) or not views[j].set_water(vertices,float(state.levels[j])):
            return false
    if state.account_count==1:
        for mark in _network_markers[0]:
            mark.visible=false
        _dynamic_frontier_mark.visible=false
        for trace in _implicit_link_nodes:
            trace.visible=false
        _trail.visible=false
        _marker.visible=false
        if is_instance_valid(_surface_marker):
            _surface_marker.visible=false
        if is_instance_valid(_surface_trail):
            _surface_trail.visible=false
    else:
        var regimes: PackedStringArray=state.last.get("regimes",PackedStringArray())
        for j in range(2):
            var target: int=_fixture_definition.outlet_target(0,_network_inventory[0][j].position)
            _network_markers[0][j].material_override.albedo_color=Color(0.92,0.15,0.85) if regimes.size()>=2 and regimes[target-1]=="SUBMERGED" else Color(1.0,0.65,0.12)
        _dynamic_frontier_mark.material_override.albedo_color=Color(1.0,0.04,0.02) if state.frontier_due else Color(0.92,0.15,0.85) if regimes.size()==3 and regimes[2]=="SUBMERGED" else Color(1.0,0.65,0.12)
    return true

func _advance_dynamic(now: int) -> void:
    if not _epoch_current() or not _no_authority() or not is_instance_valid(_dynamic_control) or is_instance_valid(_implicit_flow):
        _inconclusive("Rede dinamica: epoch ou ledger invalido",true)
        return
    if _fixture_result or now<_fill_due or now<_dynamic_hold:
        return
    _fill_due=now+100
    var state: Dictionary=_dynamic_control.state()
    for j in range(_implicit_speed):
        var dose: int=[120000,10000,0,100000,0][_dynamic_phase]
        if not _dynamic_control.step(dose,_launch_revision,_launch_generation):
            _inconclusive("Rede dinamica: passo recusado; estoque preservado")
            return
        state=_dynamic_control.state()
        if not state.conserved or state.transit_ml!=0 or state.pending_ml!=0:
            _inconclusive("Rede dinamica: conservacao invalida",true)
            return
        if _dynamic_phase==0 and state.levels[0]>=14.95:
            _dynamic_phase=1
            _dynamic_hold=now+3000
            print("HYD_LAB DYNAMIC_PEAK PASS scenario=",_scenario," levels=",state.levels," input_ml=",state.input_ml)
            break
        if state.frontier_due:
            if _dynamic_phase!=1 or state.account_count!=3 or state.edge_count!=2:
                _inconclusive("Rede dinamica: fronteira fora de ordem")
                return
            _mode="IMPLICIT_DYNAMIC_FRONTIER"
            _dynamic_hold=now+2500
            print("HYD_LAB DYNAMIC_FRONTIER_WET PASS scenario=",_scenario," levels=",state.levels," stocks_ml=",state.stock_ml," tick=",state.tick)
            break
        if _dynamic_phase==1 and state.edge_count==3 and state.last.q_lps[2]>0 and state.stock_ml[3]>0 and not _dynamic_received:
            _dynamic_received=true
            print("HYD_LAB DYNAMIC_FLOW_D PASS scenario=",_scenario," q_lps=",state.last.q_lps," stocks_ml=",state.stock_ml," input_ml=",state.input_ml)
        if _dynamic_phase==1 and state.account_count==4 and state.stock_ml[3]>=5000000:
            if _dynamic_append_input<=0 or state.input_ml<=_dynamic_append_input:
                _inconclusive("Rede dinamica: fonte nao retomou apos novo ramal")
                return
            _dynamic_phase=2
            _dynamic_hold=now+3000
            print("HYD_LAB DYNAMIC_SOURCE_OFF PASS scenario=",_scenario," levels=",state.levels," stocks_ml=",state.stock_ml," input_ml=",state.input_ml," continued_ml=",int(state.input_ml)-_dynamic_append_input)
            break
        if _dynamic_phase==2 and _dynamic_received and _dynamic_control.can_merge():
            var old:=state
            if not _dynamic_control.merge_all(_launch_revision,_launch_generation):
                _inconclusive("Rede dinamica: fusao recusada")
                return
            state=_dynamic_control.state()
            if state.input_ml!=old.input_ml or state.tick!=old.tick or state.account_count!=1 or state.edge_count!=0 or state.source_identity!=_dynamic_source_identity or state.source_group!=maxi(5,_dynamic_source_group+1) or not state.conserved or state.merge_history.retired_edges.size()!=3:
                _inconclusive("Rede dinamica: fusao nao conservada",true)
                return
            _dynamic_merge_input=state.input_ml
            _dynamic_phase=3
            _dynamic_hold=now+5000
            print("HYD_LAB DYNAMIC_MERGE PASS scenario=",_scenario," old_levels=",old.levels," level=",state.levels[0]," retired_links=3 source_identity=",state.source_identity," source_group=",state.source_group," input_ml=",state.input_ml," capacity_ml=",state.merged_capacity_ml," conserved=true")
            break
        if _dynamic_phase==3:
            _dynamic_refill+=dose
            if _dynamic_refill>=2000000:
                if state.input_ml!=_dynamic_merge_input+2000000 or not _camera_moved or state.source_identity!=_dynamic_source_identity or state.source_group!=maxi(5,_dynamic_source_group+1) or state.account_count!=1:
                    _inconclusive("Rede dinamica: fonte pos-fusao invalida")
                    return
                _dynamic_phase=4
                break
    if not _dynamic_render(state):
        _inconclusive("Rede dinamica: recorte de agua indisponivel")
        return
    if state.tick-_dynamic_last_log>=200:
        _dynamic_last_log=state.tick
        print("HYD_LAB DYNAMIC_PROGRESS scenario=",_scenario," tick=",state.tick," levels=",state.levels," stocks_ml=",state.stock_ml," input_ml=",state.input_ml)
    if _dynamic_phase==4:
        for view in [_implicit_views[0]]+_backwater_views:
            if not is_instance_valid(view) or view.water_count<=0:
                _inconclusive("Rede dinamica: geometria final nao visivel")
                return
        _fixture_result=true
        print("HYD_LAB DYNAMIC_SYNTHETIC PASS scenario=",_scenario," controls=4 accounts=1 links=0 source_identity=",state.source_identity," source_group=",state.source_group," refill_ml=",_dynamic_refill," levels=",state.levels," stock_ml=",state.stock_ml," input_ml=",state.input_ml," transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true")
    _dynamic_hud(state)

func _fixture_drive(now: int) -> void:
    if _auto_mode and is_instance_valid(_auto):
        return
    if _fixture_result or not _fixture_auto:
        return
    if now-_fixture_started>600000:
        _inconclusive("Fixture: tempo maximo do ensaio excedido")
        return
    if _mode=="EXPLORAR" and _scenario==0:
        var generation: int=runtime.geo7_observation_generation()
        if generation<=0 or generation!=_fixture_generation:
            _fixture_generation=generation
            _fixture_stable=now
            return
        if now-_fixture_stable<3000 or now<_fixture_next:
            return
        _fixture_next=now+500
        var field: Dictionary=runtime.geometry_query.capture_field(Vector3i(-2,11,-10),Vector3i(5,7,5))
        if field.get("available",false) and runtime.hydraulic_preview_idle() and runtime.geometry_query.ordered_idle():
            _start_inspection()
        return
    if _mode=="VOO" and not _fixture_camera and is_instance_valid(inspection):
        inspection.position.x+=0.25
        _fixture_camera=true
        print("HYD_LAB SYNTHETIC_CAMERA auto_motion=true")
    if now<_fixture_next:
        return
    if _mode=="IMPLICIT_PRONTO" and is_instance_valid(_implicit_flow):
        _fixture_next=now+750
        _toggle_implicit_fill()
    elif _mode=="IMPLICIT_FLUXO_PAUSADO" and _fixture_merge and _implicit_merge_pending_fill:
        _fixture_next=now+750
        _toggle_implicit_fill()
    elif _mode=="IMPLICIT_BOCA_PAUSADA":
        if not _overflow_note.is_empty():
            _inconclusive("Fixture: "+_overflow_note)
            return
        _fixture_next=now+750
        _toggle_implicit_fill()
    elif _mode=="IMPLICIT_LIMITE":
        _inconclusive("Fixture: sem boca apta antes de concluir o grafo")

# Isolated physical source experiment. Visible stream is a local flow proxy,
# not an additional water account or a routed downstream simulation.
func _variable_toggle_source() -> void:
    if not is_instance_valid(_variable):
        return
    if _variable.can_toggle_source():
        _variable.source_on=not _variable.source_on
        _variable_equil_ticks=0
        print("HYD_LAB VARIABLE_SOURCE_COMMAND scenario=",_scenario," enabled=",_variable.source_on," state=",_variable.status," stock_ml=",_variable.stock_ml)
    else:
        _show("Fonte suspensa: geometria da bacia sem revisao valida.")

func _variable_select() -> void:
    if not is_instance_valid(_variable) or _variable.jobs.is_empty():
        return
    if _variable.status=="READY":
        _adaptive_index=_variable.canonical_index(_adaptive_index)
    _adaptive_job=_variable.jobs[_adaptive_index]
    _local_jobs[_adaptive_index]=_adaptive_job
    _local_anchor_visual("MEDIDA" if _variable.status=="READY" else "PENDENTE",_adaptive_job.anchor_position())

func _variable_hide_streams() -> void:
    for stream in _variable_streams:
        if is_instance_valid(stream):
            stream.visible=false

func _variable_draw() -> bool:
    _local_level=_variable.level()
    if _variable_draw_revision!=_variable.revision or _variable_draw_level!=_local_level:
        if not STORAGE_CONTROL.commit_surface(_local_water,_variable.water_vertices(),_variable.stock_ml):
            return _variable._fail("WATER_SURFACE_UNAVAILABLE",false)
        _variable_draw_revision=_variable.revision
        _variable_draw_level=_local_level
    var seen_flow:=false
    for i in _variable.sections.size():
        while _variable_streams.size()<=i:
            var node:=MeshInstance3D.new()
            var shader:=Shader.new()
            shader.code="shader_type spatial; render_mode unshaded, cull_disabled; uniform float flow_speed=1.0; void fragment(){ float ripple=0.5+0.5*sin(UV.y*24.0-TIME*flow_speed*9.0); ALBEDO=mix(vec3(0.025,0.18,0.75),vec3(0.08,0.52,0.95),ripple*0.55); }"
            var mat:=ShaderMaterial.new()
            mat.shader=shader
            node.material_override=mat
            node.visible=false
            runtime.terrain.add_child(node)
            _variable_streams.append(node)
        var stream:=_variable_streams[i]
        var rate: float=_variable.actual_lps[i]
        var path: PackedVector3Array=_variable.routes[i]
        if rate<=0.0 or path.size()<4:
            stream.visible=false
            continue
        var section: Dictionary=_variable.sections[i]
        var estimate:=VARIABLE.port_rate(section,_local_level)
        if estimate.get("status")!="OBSERVED_LOCAL_ESTIMATE":
            stream.visible=false
            continue
        var width:=minf(float(estimate.width_m)*0.25,0.35)*clampf(sqrt(rate/100.0),0.08,1.0)
        if width<=0.0:
            stream.visible=false
            continue
        var n: Vector2=section.normal
        var side:=Vector3(n.x,0,n.y)*width*0.5
        var mesh:=ImmediateMesh.new()
        mesh.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
        for k in range(int(section.get("route_outlet_index",2)),path.size()-1):
            var a:=path[k]+Vector3.UP*0.04
            var b:=path[k+1]+Vector3.UP*0.04
            var vertices: Array[Vector3]=[a-side,b-side,a+side,a+side,b-side,b+side]
            var uv: Array[Vector2]=[Vector2(0,k),Vector2(0,k+1),Vector2(1,k),Vector2(1,k),Vector2(0,k+1),Vector2(1,k+1)]
            for j in vertices.size():
                mesh.surface_set_uv(uv[j])
                mesh.surface_add_vertex(vertices[j])
        mesh.surface_end()
        var mat:=stream.material_override as ShaderMaterial
        mat.set_shader_parameter("flow_speed",clampf(sqrt(rate/100.0),0.15,5.0))
        stream.mesh=mesh
        stream.visible=true
        seen_flow=true
    if seen_flow and not _variable_flow:
        _variable_flow=true
        print("HYD_LAB VARIABLE_FLOW PASS scenario=",_scenario," revision=",_variable.revision," port_lps=",_variable.actual_lps," stock_ml=",_variable.stock_ml," conserved=",_variable.conserved()," local_stream=true")
    return true

func _variable_frame(now: int) -> void:
    if not is_instance_valid(_variable) or not _no_authority():
        return
    if not _variable_edit_event.is_empty():
        var generation: int=runtime.geo7_observation_generation()
        if generation<=0 and now-int(_variable_edit_event.started)<10000:
            _show("Aguardando streaming da edicao; estoque e superficie mantidos.")
            return
        var event:=_variable_edit_event
        _variable_edit_event={}
        _variable.edit(event.bounds,event.revision,event.command)
    if not _variable.current() and _variable.status!="INCONCLUSIVE":
        _variable._fail("OBSERVATION_EPOCH_CHANGED")
    if _variable.status in ["PORTS","ROUTE","GEOMETRY"]:
        _variable_hide_streams()
        _variable.work()
    if _variable.status in ["PORTS","ROUTE","GEOMETRY","BASE_ONLY"] and _variable.base_available():
        # The last valid *original* storage remains physically independent
        # of the pending/failed outlet survey. No discharge is debited here.
        _variable_hide_streams()
        _mode="IMPLICIT_ADAPTIVE_SCAN" if _variable.status!="BASE_ONLY" else "IMPLICIT_ADAPTIVE_UNAVAILABLE"
        if now>=_variable_due:
            _variable_due=now+100
            var old_stock: int=_variable.stock_ml
            if _variable.source_on and not _variable.base_full():
                for i in _variable_speed:
                    if not _variable.base_tick():
                        _variable._fail("BASE_FILL_TICK",false)
                        return
                    if _variable.base_full():
                        break
                if not _variable_draw():
                    return
                if _variable.stock_ml>old_stock and not _variable_base_fill:
                    _variable_base_fill=true
                    print("HYD_LAB VARIABLE_BASE_FILL PASS scenario=",_scenario," initial_ml=",old_stock," stock_ml=",_variable.stock_ml," cap_ml=",_variable._base.capacity_ml," export_ml=",_variable.export_ml," state=",_variable.status," conserved=",_variable.conserved())
            if _variable.base_full() and not _variable_base_cap:
                _variable_base_cap=true
                print("HYD_LAB VARIABLE_BASE_CAP PASS scenario=",_scenario," stock_ml=",_variable.stock_ml," cap_ml=",_variable._base.capacity_ml," export_ml=",_variable.export_ml," conserved=",_variable.conserved())
        var note: String=_variable.reason if _variable.status=="BASE_ONLY" else "Medindo bocas/curva: "+_variable.status
        if _variable.status=="BASE_ONLY" and _variable_last_fault!=_variable.reason:
            _variable_last_fault=_variable.reason
            print("HYD_LAB VARIABLE_BASE_ONLY scenario=",_scenario," reason=",_variable.reason," cap_ml=",_variable._base.capacity_ml," stock_ml=",_variable.stock_ml," no_discharge=true")
        _show("Bacia original valida | nivel %.3f m | %.1f / %.1f L\nFonte %s | %dx | descarga ainda suspensa\n%s\n%s"%[_variable.level(),_variable.stock_ml/1000.0,_variable._base.capacity_ml/1000.0,"solicitada; aguarda nova curva acima da soleira" if _variable.source_on and _variable.base_full() else "ligada" if _variable.source_on else "desligada",_variable_speed,note,"R remede sem novo Scout; edicoes da boca aguardam validacao." if _variable.status=="BASE_ONLY" else "P aceita enchimento ate o teto observado."])
        return
    if _variable.status in ["PORTS","ROUTE","GEOMETRY"]:
        _variable_hide_streams()
        _variable_due=now+100
        _mode="IMPLICIT_ADAPTIVE_SCAN"
        _show("Medindo secoes e curva SDF | estoque %.1f L preservado | %s"%[_variable.stock_ml/1000.0,_variable.status])
        return
    if _variable.status!="READY":
        _variable_hide_streams()
        _mode="IMPLICIT_ADAPTIVE_UNAVAILABLE"
        _show("Geometria inconclusiva: "+_variable.reason+"\nUltima superficie azul mantida; estoque contabilizado, fonte e descarga suspensas.")
        return
    if _variable_seen!=_variable.ready_count:
        _variable_seen=_variable.ready_count
        _variable_draw_level=NAN
        _mode="IMPLICIT_ADAPTIVE_READY"
        _variable_select()
        if not _variable_draw():
            return
        print("HYD_LAB VARIABLE_READY PASS scenario=",_scenario," revision=",_variable.revision," mouths=",_variable.sections.size()," distinct_cuts=",_variable.distinct_cuts()," cap_m=",_variable.limit_ticks/16.0," stock_ml=",_variable.stock_ml," conserved=",_variable.conserved()," atomic_dark_blue=true")
        if not _variable_before.is_empty():
            var index: int=_variable_before.index
            var old: Dictionary=_variable_before.section
            var new: Dictionary=_variable.sections[index]
            var comparison: float=minf(float(old.level_m),float(new.level_m))
            var qa:=VARIABLE.port_rate(old,comparison)
            var qb:=VARIABLE.port_rate(new,comparison)
            if not new.has("alias_of") and _variable_before.stock==_variable.stock_ml and old.anchor==new.anchor and qa.status=="OBSERVED_LOCAL_ESTIMATE" and qb.status=="OBSERVED_LOCAL_ESTIMATE" and absf(float(qa.free_lps)-float(qb.free_lps))>0.01:
                _variable_edit=true
                print("HYD_LAB VARIABLE_EDIT PASS scenario=",_scenario," revision=",_variable.revision," stock_ml=",_variable.stock_ml," compare_h_m=",comparison," old_q=",qa.free_lps," new_q=",qb.free_lps," same_anchor=true scout_relaunches=0 conserved=",_variable.conserved())
            _variable_before={}
        _variable_due=now+100
    if now<_variable_due:
        return
    _variable_due=now+100
    for i in _variable_speed:
        var before: float=_variable.level()
        var blocked: int=_variable.blocked_input_ml
        if not _variable.tick():
            _variable._fail("BALANCE_TICK")
            return
        var q:=0.0
        for rate in _variable.actual_lps:
            q+=rate
        if is_finite(_variable_last_level) and _variable_last_revision==_variable.revision and absf(before-_variable_last_level)>0.02 and (before-_variable_last_level)*(q-_variable_last_q)>0.0 and absf(q-_variable_last_q)>0.1:
            if not _variable_head:
                print("HYD_LAB VARIABLE_HEAD_RESPONSE PASS scenario=",_scenario," level_m=",before," old_level_m=",_variable_last_level," q_lps=",q," old_q_lps=",_variable_last_q," conserved=",_variable.conserved())
            _variable_head=true
        if not is_finite(_variable_last_level) or absf(before-_variable_last_level)>0.02 or _variable_last_revision!=_variable.revision:
            _variable_last_level=before
            _variable_last_q=q
            _variable_last_revision=_variable.revision
        var equilibrium: bool=_variable.source_on and _variable.source_lps>0.0 and absf(q-_variable.source_lps)<=maxf(1.0,_variable.source_lps*0.02) and absf(_variable.level()-before)<0.0005 and blocked==_variable.blocked_input_ml
        _variable_equil_ticks=_variable_equil_ticks+1 if equilibrium else 0
        if _variable_equil_ticks>=30 and not _variable_equilibrium:
            _variable_equilibrium=true
            print("HYD_LAB VARIABLE_EQUILIBRIUM PASS scenario=",_scenario," qin_lps=",_variable.source_lps," qout_lps=",q," level_m=",_variable.level()," ticks=",_variable_equil_ticks," conserved=",_variable.conserved())
        if _variable.source_on and _variable.level()>=float(_variable.limit_ticks)/16.0-0.03 and q<_variable.source_lps:
            # Keep this tick's actual accounted surface, then freeze while
            # a wider/higher observation is prepared.
            if _variable_draw():
                _variable.expand()
            _variable_hide_streams()
            return
    if not _variable_draw():
        return
    var total_q:=0.0
    for rate in _variable.actual_lps:
        total_q+=rate
    if _variable.ticks-_variable_log_tick>=100:
        _variable_log_tick=_variable.ticks
        print("HYD_LAB VARIABLE_BALANCE scenario=",_scenario," tick=",_variable.ticks," level_m=",_variable.level()," qin_lps=",_variable.source_lps if _variable.source_on else 0.0," qout_lps=",total_q," ports=",_variable.actual_lps," stock_ml=",_variable.stock_ml," input_ml=",_variable.input_ml," export_ml=",_variable.export_ml," conserved=",_variable.conserved())
    _show("Bacia 1 | rev %d | nivel %.3f m | estoque %.1f L\nEntrada %.1f L/s (%s) | saida total %.2f L/s | boca %d/%d %.2f L/s\nExportado %.1f L | massa conservada | %dx | equilibrio %s"%[_variable.revision,_variable.level(),_variable.stock_ml/1000.0,_variable.source_lps,"ligada" if _variable.source_on else "desligada",total_q,_adaptive_index+1,_variable.sections.size(),_variable.actual_lps[_adaptive_index],_variable.export_ml/1000.0,_variable_speed,"observado" if _variable_equil_ticks>=30 else "em busca"])

# Autonomously route the existing Scout/DOM discoveries into disjoint
# editable-control geometry, with no P pause or infinite outfall debit.
func _auto_admit() -> void:
    var first:=not is_instance_valid(_auto)
    if first:
        _auto=AUTO_SESSION.new(runtime.geometry_query,runtime.terrain,_launch_revision,_launch_generation)
        _auto.ledger.streaming_forward=true
        _auto.set_xray(_xray)
        _auto.set_search_visible(_show_cubes)
    if not first and _auto.is_early(_auto_key):
        if not _auto.record_early(_auto_key,_overflow_plan,_implicit_route,_rest,_implicit_current_model,_adaptive_mouths,_implicit_view,_implicit_control_seed):
            if not _geometric_fallback("EARLY_RECEIVER_REJECTED"):
                _auto_abort("EARLY_RECEIVER_REJECTED")
            return
        if _geometric_candidate:
            print("HYD_LAB GEOMETRIC_DOM PASS basin=",_auto_key.x+1," port=",_auto_key.y+1," provisional=true capacity_ml=",_implicit_final_capacity," physical_route=false")
        _implicit_view=null # provisional session owns this blue reference
        _auto_finish_candidate()
        return
    var id: int=_auto.admit(_implicit_current_model,_adaptive_mouths,_rest,_implicit_control_seed)
    if id<0:
        if first:
            _auto=null
            _inconclusive("Rede: volume inicial nao admitido",true)
        else:
            if not _geometric_fallback("RECEIVER_OVERLAP_OR_PROFILE"):
                _auto_abort("RECEIVER_OVERLAP_OR_PROFILE")
        return
    if not _auto.retain_preview(id,_implicit_view):
        _auto.fault="FINAL_PREVIEW_NOT_RETAINED"
        _auto_abort(_auto.fault)
        return
    # The persistent session now owns the final view. Do not let the
    # candidate cleanup destroy it on admission or on the next launch.
    _implicit_view=null
    if not first and not _auto.connect_receiver(_auto_key,id,_implicit_route,false,_overflow_plan):
        _auto_abort("RECEIVER_LINK")
        return
    if _geometric_candidate:
        print("HYD_LAB GEOMETRIC_DOM PASS basin=",id+1," provisional=false capacity_ml=",_implicit_final_capacity," physical_route=false")
    if first and _replay_corridor:
        _auto.arm_replay_source()
    if first and _fixture:
        _auto.source_on=true
        _auto.source_lps=5000.0
        _auto.speed=10
    _auto_finish_candidate()
    _auto_due=Time.get_ticks_msec()

func _auto_finish_candidate() -> void:
    _auto_dom_timing("FINISHED",Time.get_ticks_msec())
    if _auto_background_attempts>0:
        print("HYD_LAB AUTO_BACKGROUND_TIMING basin=",_auto_key.x+1," port=",_auto_key.y+1," dispatches=",_auto_background_calls," attempts=",_auto_background_attempts," total_us=",_auto_background_us," peak_us=",_auto_background_peak_us," source_frozen=true")
    _auto_background_due=0
    _auto_background_calls=0
    _auto_background_us=0
    _auto_background_peak_us=0
    _auto_background_attempts=0
    _auto_background_seen.clear()
    _discard_overflow_candidate()
    _geometric_force_gravity=false
    _implicit_receiver=false
    _overflow_plan={}
    _overflow_plans.clear()
    _auto_key=Vector2i(-1,-1)
    _mode="AUTO_NETWORK"

func _auto_abort(reason: String) -> void:
    runtime.hybrid_cancel_observation()
    runtime.hydraulic_preview_cancel()
    if _auto_key.x>=0:
        _auto.reject(_auto_key,reason)
    _auto_finish_candidate()
    _show("Rota pendente: "+reason+" | demais contas preservadas.")

func _auto_existing_receiver() -> bool:
    var target: int=_auto.receiver_at(_rest)
    if target==-1:
        if _geometric_candidate and _auto.reuse_retained_dom(_auto_key,_overflow_plan,_implicit_route,_rest):
            _auto_finish_candidate()
            return true
        return false
    if target<0 or target==_auto_key.x:
        if not _geometric_fallback("AMBIGUOUS_OR_SELF_RECEIVER"):
            _auto_abort("AMBIGUOUS_OR_SELF_RECEIVER")
        return true
    if _auto.is_early(_auto_key):
        if not _auto.record_early(_auto_key,_overflow_plan,_implicit_route,_rest):
            if not _geometric_fallback("EARLY_EXISTING_RECEIVER_REJECTED"):
                _auto_abort("EARLY_EXISTING_RECEIVER_REJECTED")
            return true
        _auto_finish_candidate()
        return true
    if not _auto.connect_receiver(_auto_key,target,_implicit_route,true,_overflow_plan):
        _auto_abort("EXISTING_RECEIVER_LINK")
        return true
    _auto_finish_candidate()
    return true

func _auto_frame(now: int) -> void:
    if not _auto.edit_event.is_empty() and _auto.fault.is_empty():
        if not _auto.edit_work():
            # Only affected owners wait for the geometry receipt. Continue
            # independent hydraulic groups once disjoint metadata is current.
            if _auto.current() and now>=_auto_due:
                _auto_due=now+100
                for i in _auto.speed:
                    if not _auto.step():
                        _auto.fault="EDIT_BALANCE"
                        break
                if _auto.fault.is_empty():
                    _auto.draw()
            _show("Revisao local em andamento; estoque afetado mantido.")
            return
    if not _auto.current() or not _no_authority() or not _auto.fault.is_empty():
        var reason: String=_auto.fault if not _auto.fault.is_empty() else "EPOCH_OR_TOPOLOGY_CHANGED"
        if _auto_key.x>=0:
            _auto_abort(reason)
        _mode="AUTO_NETWORK"
        _show("Rede suspensa: "+reason+" | estoque preservado.")
        return
    # The massless job owns a progress-aware watchdog. Do not cancel an
    # actively advancing Scout after an arbitrary 120 seconds in the HUD.
    var idle: bool=runtime.geometry_query.ordered_idle() and runtime.hydraulic_preview_idle() and not is_instance_valid(runtime._hybrid_job)
    if _auto_key.x<0 and idle and _auto.candidate().x<0:
        _auto.work()
    elif _auto_key.x>=0 and _mode=="DOM" and not runtime.hydraulic_preview_idle() and runtime.geometry_query.ordered_idle() and not is_instance_valid(runtime._hybrid_job) and now>=_auto_background_due and (_auto.source_on or _auto.ledger.transit_ml()>0):
        # Read-only snapshots and independent native probes, same epoch,
        # main-thread serial dispatch. Never advance unpublished candidates
        # or replace the active route emitter. Leave at least 33 ms between
        # attempts; long nonpreemptible captures repay their time via cooldown.
        var started:=Time.get_ticks_usec()
        var basin: int=_auto.work(_auto_key.x)
        var spent:=Time.get_ticks_usec()-started
        _auto_background_attempts+=1
        _auto_background_due=now+maxi(33,ceili(float(spent)/1000.0)*4)
        if basin>=0:
            _auto_background_calls+=1
            _auto_background_us+=spent
            _auto_background_peak_us=maxi(_auto_background_peak_us,spent)
            if not _auto_background_seen.has(basin):
                _auto_background_seen[basin]=true
                print("HYD_LAB AUTO_BACKGROUND_CONTROL PASS active_source=",_auto_key.x+1," basin=",basin+1," tick=",_auto.ledger.tick," source_frozen=true conserved=",_auto.ledger.conserved())
    if _auto_key.x<0 and idle and _mode=="AUTO_NETWORK":
        var next: Vector2i=_auto.candidate()
        if next.x>=0:
            _auto_key=next
            _auto.started(next)
            _network_from=next.x
            _network_index=next.y
            _overflow_plans=_auto.plans(next)
            _overflow_attempt=0
            if _overflow_plans.is_empty():
                _auto_abort("NO_OBSERVED_DESCENT_OUTSIDE_SOURCE")
            else:
                _mode="IMPLICIT_OVERFLOW_RETRY"
                _deadline=now+60000
                if runtime.geometry_query.ordered_idle() and runtime.hydraulic_preview_idle() and not is_instance_valid(runtime._hybrid_job):
                    _start_overflow_attempt()
    _auto.try_replay_source()
    if now>=_auto_due:
        _auto_due=now+100
        for i in _auto.speed:
            if not _auto.step():
                _auto.fault="BALANCE"
                return
        if not _auto.draw():
            if _auto.fault.is_empty():
                _auto.fault="WATER_SECTION"
            return
    var l: RefCounted=_auto.ledger
    var pending_text:=""
    for n: Dictionary in _auto.nodes:
        if not n.fault.is_empty():
            pending_text=n.fault
            break
    var stock:=0
    for amount in l.stocks:
        stock+=amount
    if l.tick-_auto_last_log>=100:
        _auto_last_log=l.tick
        print("HYD_LAB AUTO_PROGRESS tick=",l.tick," basins=",l.profiles.size()," links=",l.links.size()," groups=",l.groups()," stock_ml=",stock," input_ml=",l.input_ml," transit_ml=",l.transit_ml()," waiting_ml=",l.waiting_total_ml()," flow_cache_ml=",l.cache_total_ml()," delivered_ml=",l.delivered_ml," blocked_ml=",l.blocked_ml," source_on=",_auto.source_on," source_lps=",_auto.source_lps," source_stock_ml=",l.stocks[0]," source_head_m=",l.level(0)," replay_wait=",_auto.replay_source_pending," conserved=",l.conserved())
    if _mode!="AUTO_NETWORK":
        return
    if pending_text.is_empty():
        for n: Dictionary in _auto.nodes:
            if is_instance_valid(n.control) and n.control.status in ["PORTS","ROUTE","GEOMETRY"]:
                pending_text="Validando boca / volume: "+n.control.status
                break
    if l.quarantined_route_ml()>0:
        pending_text+=" | %.3f L em rota antiga (retidos)"%[l.quarantined_route_ml()/1000.0]
    if not _auto.route_repairs.is_empty():
        pending_text+=" | %d reparos locais de rota"%[_auto.route_repairs.size()]
    if _auto._extended_cascade_reported:
        pending_text+=" | Cascata A-B-C-D observada (>=1 L por link)"
    elif _auto._cascade_reported:
        pending_text+=" | Cascata A-B-C observada; aguarde D"
    var flows:=PackedStringArray()
    for i in l.links.size():
        var e: Dictionary=l.links[i]
        if e.get("route_retired",false):
            continue
        if flows.size()>=3:
            break
        var tag: String=str(e.get("flow_limit",""))
        var limit: String=" | receptor cheio/reservado" if tag=="RECEIVER_ROOM" else (" | cache" if tag=="CREST_CACHE" else (" | estoque sobre soleira" if tag=="SOURCE_STOCK_ABOVE_SILL" else (" | remanso" if tag=="RECIPROCAL_HEAD" else "")))
        flows.append("%d->%d %.1f L/s%s"%[int(e.a)+1,int(e.b)+1,float(e.q_lps),limit])
    _show("%d bacias | %d grupos | %d links | %d eventos merge/split\nOrigem %.3f m | estoque %.1f L | transito %.1f L\nPendencia %.1f L | cache de fluxo %.1f L\nFonte %s %.0f L/s | %dx | entregue %.1f L\n%s\n%s"%[l.profiles.size(),l.groups(),l.links.size(),l.history.size(),l.level(0),stock/1000.0,l.transit_ml()/1000.0,l.waiting_total_ml()/1000.0,l.cache_total_ml()/1000.0,"ligada" if _auto.source_on else "desligada",_auto.source_lps,_auto.speed,l.delivered_ml/1000.0," / ".join(flows),pending_text])


func _auto_archive() -> void:
    if not is_instance_valid(_auto) or _auto_saved:
        return
    _auto_saved=true
    var l: RefCounted=_auto.ledger
    var path: String=OS.get_environment("HYD_LAB_AUTO_HISTORY")
    if path.is_empty():
        path=ProjectSettings.globalize_path("user://hydraulic_auto_"+str(Time.get_ticks_usec())+".bin")
    if FileAccess.file_exists(path):
        path=path.get_basename()+"_"+str(Time.get_ticks_usec())+".bin"
    var file:=FileAccess.open(path,FileAccess.WRITE)
    if file==null:
        print("HYD_LAB AUTO_HISTORY INCONCLUSIVE reason=WRITE_FAILED")
        return
    # Store typed curves, packet endpoints, actual mouth/route receipts
    # and each historical topology event. Native geometry must be reobserved
    # on a future world load; this is not a production checkpoint.
    var leaves: Array[Dictionary]=[]
    for node: Dictionary in _auto.nodes:
        leaves.append({"mouths":node.mouths,"sections":node.sections,"routes":node.routes,"base":node.base,"flow_cache_receipt":node.control.cache_receipt})
    var archive: Dictionary={"leaves":leaves,"revision":_auto.revision,"generation":_auto.generation,"profiles":l.profiles,"stocks":l.stocks,"links":l.links,"packets":l.packets,"flow_cache":l.flow_cache,"streaming_forward":l.streaming_forward,"edit_receipts":_auto.edit_receipts,"route_edit_receipts":_auto.route_edit_receipts,"retired_route_receipts":_auto.retired_receipts,"quarantined_route_ml":l.quarantined_route_ml(),"held_basins":l.held_basins,"held_edges":l.held_edges,"history":l.history,"input_ml":l.input_ml,"tick":l.tick,"conserved":l.conserved()}
    file.store_var(archive)
    file.close()
    var readback:=FileAccess.open(path,FileAccess.READ)
    var verified: bool=readback!=null and readback.get_var()==archive
    if readback!=null:
        readback.close()
    print("HYD_LAB AUTO_HISTORY ","PASS" if verified else "INCONCLUSIVE"," path=",path," events=",l.history.size()," conserved=",l.conserved())
