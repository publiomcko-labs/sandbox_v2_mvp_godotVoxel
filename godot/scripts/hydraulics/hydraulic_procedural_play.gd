extends SceneTree
# Explicit opt-in normal procedural sandbox; never use the V7 fixture terrain.
const REQUEST := preload("res://scripts/hydraulics/hydraulic_procedural_request.gd")
const CONTROLLER := preload("res://scripts/hydraulics/hydraulic_visual_controller.gd")
var runtime: Node
var controller: Node
var original_camera: Camera3D
var material := 0
var _mode := "EXPLORAR"
var _source_only := true
var _rise_ticks := 12
var _radius := 1
var _hud: Label
var _crosshair: Control
var _last_phase := ""
var _stable_generation := 0
var _stable_since := 0
var _deadline := 0
var _player_locked := false
var _saved: Dictionary={}
var _observed := false
var _linked := false
var _flow := false
var _arrival := false

func _initialize() -> void:
    call_deferred("_start")

func _start() -> void:
    var base:=ProjectSettings.globalize_path("user://hyd_procedural_"+str(Time.get_ticks_usec()))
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
    OS.set_environment("V3_WORLD_ID","procedural_preview")
    var seed_text:=OS.get_environment("HYD_PROCEDURAL_WORLD_SEED")
    OS.set_environment("V3_WORLD_SEED",seed_text if seed_text.is_valid_int() else "20261119")
    OS.set_environment("HYD_SCOUT_V7_FIXTURE","0")
    OS.set_environment("HYD_SCOUT_HYBRID_BASIN","0")
    for flag in ["HYD_PROCEDURAL_PREVIEW","HYD_HYDRAULIC_PREVIEW","HYD_HYDRAULIC_LINK_PREVIEW","HYD_SCOUT_DOM8C_COLLIDER_TRACE","HYD_SCOUT_DOM8C_ORDERED_TRACE","HYD_SCOUT_DOM8C_CERTIFIED_TRACE","HYD_SCOUT_DOM8C_RAW_MOTION","HYD_SCOUT_DOM8C_SKIN_PROXY","HYD_SCOUT_DOM8C_RECOVERY_SUPPORT","HYD_SCOUT_HYBRID_RUNTIME","HYD_GEO7","HYD_SCOUT_SESSION","HYD_GEO7_E9"]:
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
    _build_hud()
    root.window_input.connect(_on_input)
    root.close_requested.connect(_session_summary)
    process_frame.connect(_on_frame)
    Input.mouse_mode=Input.MOUSE_MODE_CAPTURED
    print("HYD_PROC WORLD_NORMAL PASS seed=",OS.get_environment("V3_WORLD_SEED")," fixture=",OS.get_environment("HYD_SCOUT_V7_FIXTURE")," world=",base)
    print("HYD_PROC READY")
    _show("Mire no solo e pressione F9. Esc libera mouse.")

func _build_hud() -> void:
    var layer:=CanvasLayer.new()
    layer.layer=20
    root.add_child(layer)
    var panel:=PanelContainer.new()
    panel.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT)
    panel.offset_left=12
    panel.offset_right=610
    panel.offset_top=-116
    panel.offset_bottom=-12
    panel.mouse_filter=Control.MOUSE_FILTER_IGNORE
    var style:=StyleBoxFlat.new()
    style.bg_color=Color(0.035,0.065,0.1,0.90)
    style.set_corner_radius_all(8)
    style.set_content_margin_all(10)
    panel.add_theme_stylebox_override("panel",style)
    layer.add_child(panel)
    _hud=Label.new()
    _hud.mouse_filter=Control.MOUSE_FILTER_IGNORE
    _hud.add_theme_font_size_override("font_size",15)
    panel.add_child(_hud)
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
    if not is_instance_valid(_hud):
        return
    _hud.text="SANDBOX PROCEDURAL | PREVIEW NAO AUTORITATIVO\n%s\nF9 selecionar +100 L | F10 encerrar cenario | F7 %s\nF5/F6 cota de teste %.2f m | [ / ] raio %d m | WASD/EQ, G, Esc"%[
        message,"somente origem" if _source_only else "origem + rota",float(_rise_ticks)/16.0,_radius]
    _crosshair.visible=_mode=="EXPLORAR"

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
    Input.mouse_mode=Input.MOUSE_MODE_VISIBLE

func _unlock_player() -> void:
    if not _player_locked:
        return
    var p: Node=runtime.player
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

func _on_input(event: InputEvent) -> void:
    if not is_instance_valid(runtime) or runtime.closing or not event is InputEventKey or not event.pressed or event.echo:
        return
    if event.keycode==KEY_F10 and _mode!="EXPLORAR":
        root.set_input_as_handled()
        _return_exploration()
        return
    if _mode!="EXPLORAR":
        return
    match event.keycode:
        KEY_F5: _rise_ticks=maxi(4,_rise_ticks-4)
        KEY_F6: _rise_ticks=mini(32,_rise_ticks+4)
        KEY_F7: _source_only=not _source_only
        KEY_BRACKETLEFT: _radius=maxi(1,_radius-1)
        KEY_BRACKETRIGHT: _radius=mini(3,_radius+1)
        KEY_F9:
            _lock_player()
            _mode="ESTABILIZAR"
            _deadline=Time.get_ticks_msec()+10000
            _stable_generation=0
            _stable_since=Time.get_ticks_msec()
            _show("Aguardando terreno carregado...")
            root.set_input_as_handled()
            return
        _: return
    root.set_input_as_handled()
    _show("Mire na regiao desejada e pressione F9.")

func _player_camera(enabled: bool) -> void:
    if enabled:
        _unlock_player()
        Input.mouse_mode=Input.MOUSE_MODE_CAPTURED
        _crosshair.visible=true
        _show("Camera jogador; edicao/streaming podem congelar o preview.")
        _crosshair.visible=true
    else:
        _lock_player()
        _show("Inspecao; F10 encerra o cenario.")

func _return_exploration() -> void:
    if is_instance_valid(controller):
        controller.release_presentation()
        controller.queue_free()
        controller=null
    runtime.hydraulic_preview_cancel()
    original_camera.make_current()
    _mode="DRENAR"
    _show("Encerrando cenario experimental; agua nao persistida.")

func _selection_failed(reason: String) -> void:
    print("HYD_PROC SELECTION_BLOCKED ",reason)
    _mode="EXPLORAR"
    _unlock_player()
    original_camera.make_current()
    Input.mouse_mode=Input.MOUSE_MODE_CAPTURED
    _show(reason+"; tente outra posicao/cota ou somente origem.")

func _on_frame() -> void:
    if not is_instance_valid(runtime) or runtime.closing:
        return
    match _mode:
        "ESTABILIZAR":
            var current: int=runtime.geo7_observation_generation()
            var now:=Time.get_ticks_msec()
            if now>_deadline:
                _selection_failed("Streaming ainda indisponivel")
                return
            if current<=0 or current!=_stable_generation:
                _stable_generation=current
                _stable_since=now
                return
            if now-_stable_since<250:
                return
            var nomination:=REQUEST.from_view(runtime,original_camera,_rise_ticks,_radius,material,_source_only)
            if nomination.get("status")!="NOMINATED":
                _selection_failed(str(nomination.get("status","UNKNOWN")))
                return
            print("HYD_PROC NOMINATION ",nomination)
            if not runtime.hydraulic_preview_begin(nomination.request):
                _selection_failed("Admissao indisponivel")
                return
            _mode="DESCOBRIR"
            _last_phase=""
        "DESCOBRIR":
            var p: Dictionary=runtime.hydraulic_preview_result()
            if p.get("status")=="PENDING":
                if p.get("phase","")!=_last_phase:
                    _last_phase=p.get("phase","")
                    _show("Observacao: "+_last_phase)
                    print("HYD_PROC phase=",_last_phase)
                return
            var src: Dictionary=p.get("source",{})
            var dest: Dictionary=p.get("destination",{})
            print("HYD_PROC OBSERVATION status=",p.get("status")," decision=",p.get("decision")," source=",src.get("capacity_ml")," profile=",src.get("profile",{}).get("status")," destination=",dest.get("capacity_ml")," mouth=",p.get("mouth",{})," route=",p.get("route",{}).get("status")," geometry=",p.get("link_geometry",{}).get("status"))
            print("HYD_PROC PROPOSAL_DIAGNOSTIC stop_phase=",p.get("stop_phase")," growth_failure=",src.get("discovery_failure",{})," local_basin=",src.get("local_basin",{})," epoch=",src.get("preview_epoch",{}))
            if p.get("status") not in ["PROVISIONAL","INCONCLUSIVE"]:
                _selection_failed(str(p.get("status","UNKNOWN")))
                return
            var next:=CONTROLLER.new()
            runtime.add_child(next)
            if not next.configure(runtime,p,true):
                next.queue_free()
                _selection_failed("Sem perfil observado utilizavel")
                return
            controller=next
            controller.exploration_requested.connect(_return_exploration)
            controller.player_camera_requested.connect(_player_camera)
            _mode="INSPECIONAR"
            # F9 explicitly requests the first 100 L. Only now, after live
            # profile admission, may that input become actual preview stock.
            var advanced: bool=controller.add_ml(100000) and controller.advance_ticks(1)
            var s: Dictionary=controller.state
            var diag: Dictionary=controller.visual.diagnostics()
            var ok: bool=advanced and int(s.get("source_ml",0))>0 and s.get("conserved",false) and not s.get("authorized",true) and not s.get("transfer_authorized",true) and int(s.get("input_ml",0))==100000 and int(s.get("total_ml",0))==100000 and int(diag.get("source_quads",0))>0 and diag.get("visible",false) and runtime.session.get_scout_session_state().get("accounts",-1)==0
            print("HYD_PROC SOURCE_RENDER ","PASS" if ok else "FAIL"," state=",s," mesh=",diag)
            if ok:
                _observed=true
                if not s.get("source_only",false):
                    _linked=true
                    print("HYD_PROC REAL_LINK_ADMITTED PASS")
                else:
                    print("HYD_PROC RECEIVER_UNRESOLVED: source-only Ledger, no transfer")
            _show(("Origem observada; sem receptor/rota admitidos." if s.get("source_only",false) else "Origem e rota provisorias; use Encher e transbordar.") if ok else "Render/estado bloqueado; F10 para voltar.")
        "INSPECIONAR":
            if is_instance_valid(controller):
                var live: Dictionary=controller.state
                if live.get("status")=="EXPERIMENTAL" and not live.get("source_only",true) and live.get("conserved",false) and not live.get("transfer_authorized",true):
                    if not _flow and int(live.get("transit_ml",0))>0:
                        _flow=true
                        print("HYD_PROC FLOW_OBSERVED PASS ",live)
                    if not _arrival and int(live.get("destination_ml",0))>0:
                        _arrival=true
                        print("HYD_PROC DESTINATION_ARRIVAL PASS ",live)
            if is_instance_valid(controller) and controller.state.get("status")=="FROZEN" and _last_phase!="FROZEN":
                _last_phase="FROZEN"
                _show("Terreno alterado/streaming: estoque congelado; F10 nova origem.")
                print("HYD_PROC FROZEN state=",controller.state," render=",controller.visual.diagnostics())
        "DRENAR":
            if runtime.hydraulic_preview_idle():
                _mode="EXPLORAR"
                _unlock_player()
                Input.mouse_mode=Input.MOUSE_MODE_CAPTURED
                _show("Cenario encerrado. Mire em nova regiao.")

func _session_summary() -> void:
    print("HYD_PROC SESSION_SUMMARY source_exercised=",_observed," provisional_link_admitted=",_linked," flow=",_flow," arrival=",_arrival)
