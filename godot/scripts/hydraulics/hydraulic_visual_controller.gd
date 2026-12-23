extends Node
signal exploration_requested
signal player_camera_requested(enabled: bool)
const VISUAL := preload("res://scripts/hydraulics/hydraulic_preview_visual.gd")
const HEAD_MM := 250
const TICK_SECONDS := 0.1
const SUPPLY_PER_TICK_ML := 50000
var runtime: Node
var receipt: Dictionary
var visual: Node3D
var camera: Camera3D
var state: Dictionary = {}
var paused := true
var supply_remaining_ml := 0
var _command := 1
var _accumulator := 0.0
var _refresh_elapsed := 0.0
var _speed := 1.0
var _yaw := 0.0
var _zoom := 1.0
var _view := 0
var _xray := false
var _active := false
var _procedural := false
var _source_only := false
var _player_view := false
var _status: Label
var _balances: Label
var _rate: Label
var _scheduled: Label
var _pause_button: Button
var _feed_button: Button
var _demo_button: Button
var _reset_button: Button
var _edit_button: Button

func configure(host: Node, p: Dictionary, procedural: bool = false) -> bool:
    if _active or not is_instance_valid(host) or p.get("status") not in (["PROVISIONAL","INCONCLUSIVE"] if procedural else ["PROVISIONAL"]):
        return false
    runtime=host
    receipt=p
    _procedural=procedural
    var began: bool=runtime.hydraulic_link_begin(HEAD_MM)
    if not began and procedural:
        began=runtime.hydraulic_source_preview_begin()
        _source_only=began
    if not began:
        return false
    visual=VISUAL.new()
    runtime.terrain.add_child(visual)
    if not visual.configure(p,_source_only):
        runtime.hydraulic_link_end()
        visual.queue_free()
        return false
    camera=Camera3D.new()
    camera.projection=Camera3D.PROJECTION_ORTHOGONAL
    camera.near=0.05
    camera.far=320.0
    runtime.terrain.add_child(camera)
    camera.make_current()
    _build_hud()
    select_view(0)
    _active=true
    return refresh()

func _button(parent: Control, caption: String, call: Callable) -> Button:
    var b := Button.new()
    b.text=caption
    b.focus_mode=Control.FOCUS_NONE
    b.pressed.connect(call)
    parent.add_child(b)
    return b

func _label(parent: Control, value: String, size: int = 15) -> Label:
    var l := Label.new()
    l.text=value
    l.add_theme_font_size_override("font_size",size)
    parent.add_child(l)
    return l

func _build_hud() -> void:
    var layer := CanvasLayer.new()
    layer.layer=30
    add_child(layer)
    var panel := PanelContainer.new()
    panel.position=Vector2(12,12)
    var style := StyleBoxFlat.new()
    style.bg_color=Color(0.035,0.065,0.10,0.94)
    style.set_corner_radius_all(10)
    style.set_content_margin_all(14)
    panel.add_theme_stylebox_override("panel",style)
    layer.add_child(panel)
    var column := VBoxContainer.new()
    column.add_theme_constant_override("separation",7)
    panel.add_child(column)
    _label(column,"Hidraulica experimental",21)
    _status=_label(column,"",14)
    column.add_child(HSeparator.new())
    _balances=_label(column,"")
    _rate=_label(column,"",14)
    _scheduled=_label(column,"",14)
    if _source_only:
        _label(column,"Sem receptor/rota validos; sem vazao.",13)
        _label(column,"Capacidade observada na cota de teste.\nContencao nao certificada.",12)
    else:
        _label(column,"Carga imposta: 250 mm (nao medida)",13)
        _label(column,"Destino alternativo; menor soleira\ne primeiro destino nao provados.",12)
    column.add_child(HSeparator.new())
    _demo_button=_button(column,"Encher origem" if _source_only else "Encher e transbordar",queue_demo)
    var controls := HBoxContainer.new()
    column.add_child(controls)
    _feed_button=_button(controls,"+100 L",func(): add_ml(100000))
    _pause_button=_button(controls,"Retomar",toggle_pause)
    _reset_button=_button(controls,"Reiniciar",reset_scenario)
    var speed := HBoxContainer.new()
    column.add_child(speed)
    _label(speed,"Velocidade")
    for multiplier in [1,4,8]:
        _button(speed,"%dx"%multiplier,set_speed.bind(float(multiplier)))
    var views := HBoxContainer.new()
    column.add_child(views)
    _button(views,"Geral",select_view.bind(0))
    _button(views,"Origem",select_view.bind(1))
    if not _source_only:
        _button(views,"Destino",select_view.bind(2))
    var orbit := HBoxContainer.new()
    column.add_child(orbit)
    _button(orbit,"Girar",orbit_camera)
    _button(orbit,"Zoom +",zoom_camera.bind(0.8))
    _button(orbit,"Zoom -",zoom_camera.bind(1.25))
    var xray := CheckButton.new()
    xray.text="Raio-X (diagnostico)"
    xray.toggled.connect(set_xray)
    column.add_child(xray)
    _edit_button=_button(column,"Editar ponto (congelar)" if _procedural else "Editar terreno (congelar)",edit_fixture)
    if _procedural:
        _button(column,"Camera jogador / inspecao",toggle_player_camera)
        _button(column,"Nova origem / encerrar cenario",func(): exploration_requested.emit())
    _button(column,"Fechar e salvar terreno",close_demo)

func set_speed(value: float) -> void:
    _speed=value

func toggle_player_camera() -> void:
    if not _procedural:
        return
    _player_view=not _player_view
    if _player_view:
        runtime.player.get_node("Camera3D").make_current()
    else:
        camera.make_current()
    player_camera_requested.emit(_player_view)

func select_view(value: int) -> void:
    if _player_view:
        toggle_player_camera()
    _view=clampi(value,0,2)
    _zoom=1.0
    _yaw=0.0
    _position_camera()

func orbit_camera() -> void:
    _yaw+=PI/4.0
    _position_camera()

func zoom_camera(factor: float) -> void:
    _zoom=clampf(_zoom*factor,0.45,3.0)
    _position_camera()

func set_xray(on: bool) -> void:
    _xray=on
    visual.set_xray(on)

func _position_camera() -> void:
    if not is_instance_valid(camera):
        return
    var a: Vector3=visual.source_focus
    var b: Vector3=visual.destination_focus
    var focus: Vector3=(a+b)*0.5
    var extent:=4.5 if _source_only else maxf(a.distance_to(b)*1.7,9.0)
    if _view==1:
        focus=a
        extent=3.6
    elif _view==2:
        focus=b
        extent=3.0
    # Keep the actual VoxelViewer at its certified stationary setup. Only
    # this independent presentation camera moves; no collision/stream input.
    var offset:=Vector3(7,10,9).rotated(Vector3.UP,_yaw)
    camera.position=focus+offset
    camera.look_at(runtime.terrain.to_global(focus),Vector3.UP)
    camera.size=extent*_zoom
    camera.h_offset=-camera.size*0.19

func queue_demo() -> void:
    if not refresh():
        return
    # Supply is not owned stock until each actual input command is accepted.
    var target: int=int(state.source_capacity_ml-state.source_ml-state.pending_ml)
    if not _source_only:
        target+=int(state.destination_capacity_ml-state.destination_committed_ml+10000)
    supply_remaining_ml=maxi(0,target)
    paused=false
    _update_hud()

func toggle_pause() -> void:
    if state.get("status")=="EXPERIMENTAL":
        paused=not paused
        _accumulator=0.0
        _update_hud()

func add_ml(volume: int) -> bool:
    if not _active or volume<=0:
        return false
    var r: int=runtime.hydraulic_link_input(_command,volume)
    if r!=0:
        refresh()
        return false
    _command+=1
    return refresh()

func advance_ticks(count: int) -> bool:
    if not _active or count<1 or count>256:
        return false
    for i in range(count):
        if supply_remaining_ml>0:
            var input_ml:=mini(supply_remaining_ml,SUPPLY_PER_TICK_ML)
            var r: int=runtime.hydraulic_link_input(_command,input_ml)
            if r!=0:
                refresh()
                return false
            _command+=1
            supply_remaining_ml-=input_ml
        if runtime.hydraulic_link_advance()!=1:
            refresh()
            return false
    return refresh()

func refresh() -> bool:
    if not _active:
        return false
    state=runtime.hydraulic_link_state()
    var packets: Array=runtime.hydraulic_link_packets()
    var ok: bool=visual.sync(state,packets)
    if not ok:
        paused=true
        supply_remaining_ml=0
    _update_hud()
    return ok

func _update_hud() -> void:
    if not is_instance_valid(_status):
        return
    var live: bool=state.get("status")=="EXPERIMENTAL" and visual.visible
    var text_status: String="PAUSADO" if paused else "EM EXECUCAO"
    if not live:
        text_status="CONGELADO / GEOMETRIA INDISPONIVEL"
    _status.text="PROVISORIO - "+text_status
    _status.modulate=Color(1.0,0.75,0.32) if live else Color(1.0,0.41,0.33)
    var s:=state
    _balances.text="Origem       %8.3f / %.3f L\nNivel        %.3f m\nExcedente    %8.3f L\nEm transito  %8.3f L\nDestino      %8.3f / %.3f L\nNivel        %.3f m\nTotal        %8.3f L"%[
        float(s.get("source_ml",0))/1000.0,float(s.get("source_capacity_ml",0))/1000.0,float(s.get("source_height_m",0)),
        float(s.get("pending_ml",0))/1000.0,float(s.get("transit_ml",0))/1000.0,
        float(s.get("destination_ml",0))/1000.0,float(s.get("destination_capacity_ml",0))/1000.0,float(s.get("destination_height_m",0)),float(s.get("total_ml",0))/1000.0]
    _rate.text="Vazao %.3f L/s | percurso %.2f s\nTempo simulado %.1f s | %.0fx\nMassa: %s"%[
        float(s.get("q_effective_ul_s",0))/1000000.0,float(s.get("route_time_s",0)),float(s.get("tick",0))*TICK_SECONDS,_speed,
        "conservada" if s.get("conserved",false) else "indisponivel"]
    if _source_only:
        _balances.text="Origem       %8.3f / %.3f L\nNivel        %.3f m\nExcedente    %8.3f L\nDestino      SEM ROTA\nEm transito  0 L\nTotal        %8.3f L"%[
            float(s.get("source_ml",0))/1000.0,float(s.get("source_capacity_ml",0))/1000.0,float(s.get("source_height_m",0)),float(s.get("pending_ml",0))/1000.0,float(s.get("total_ml",0))/1000.0]
    _scheduled.text="A injetar (fora do ledger): %.3f L"% (float(supply_remaining_ml)/1000.0)
    _pause_button.text="Retomar" if paused else "Pausar"
    _feed_button.disabled=not live
    _demo_button.disabled=not live
    _pause_button.disabled=not live
    _edit_button.disabled=not live
    _reset_button.disabled=not live

func _process(delta: float) -> void:
    if not _active or not is_instance_valid(runtime) or runtime.closing:
        return
    _refresh_elapsed+=delta
    if paused:
        if _refresh_elapsed>=0.25:
            _refresh_elapsed=0.0
            refresh()
        return
    # No wall-clock catch-up bursts. Fixed 100-ms ledger ticks at a selectable
    # playback speed, with a bounded number per rendered frame.
    _accumulator=minf(_accumulator+delta*_speed,1.6)
    var steps:=mini(16,int(_accumulator/TICK_SECONDS))
    if steps>0:
        _accumulator-=float(steps)*TICK_SECONDS
        _refresh_elapsed=0.0
        if not advance_ticks(steps):
            paused=true
            _update_hud()
        elif supply_remaining_ml==0 and int(state.get("transit_ml",-1))==0 and (int(state.get("source_ml",-1))==int(state.get("source_capacity_ml",-2)) if _source_only else int(state.get("destination_ml",-1))==int(state.get("destination_capacity_ml",-2))):
            paused=true
            _update_hud()

func reset_scenario() -> bool:
    if not _active or state.get("status")!="EXPERIMENTAL":
        return false
    var retired: Dictionary=runtime.hydraulic_link_end()
    print("HYD_VISUAL RETIRED ",retired)
    supply_remaining_ml=0
    _command=1
    _accumulator=0.0
    paused=true
    var began: bool=runtime.hydraulic_source_preview_begin() if _source_only else runtime.hydraulic_link_begin(HEAD_MM)
    if not began:
        refresh()
        return false
    return refresh()

func edit_fixture() -> void:
    if not refresh():
        return
    var source: Dictionary=receipt.source
    var root:=Vector3i((Vector3(source.seed)/16.0).floor())
    # Actual terrain command only in the isolated demonstration world.
    var outcome: String=runtime.submit_brush(runtime.terrain.to_global(Vector3(root)+Vector3.ONE*0.5),true,0.75)
    print("HYD_VISUAL EDIT ",outcome)
    refresh()
    print("HYD_VISUAL AFTER_EDIT ",state," render=",visual.diagnostics())

func retire() -> void:
    if not _active:
        return
    paused=true
    supply_remaining_ml=0
    var final: Dictionary=runtime.hydraulic_link_end()
    print("HYD_VISUAL RETIRED ",final)
    visual.hide_stale()
    _active=false

func release_presentation() -> void:
    retire()
    if is_instance_valid(camera):
        camera.queue_free()
    if is_instance_valid(visual):
        visual.queue_free()

func close_demo() -> void:
    retire()
    runtime.request_close()

func _notification(what: int) -> void:
    if what==NOTIFICATION_WM_CLOSE_REQUEST and _active:
        retire()
