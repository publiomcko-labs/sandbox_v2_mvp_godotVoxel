extends SceneTree
# Stage 1: observe actual Scout + progressive admitted DOM cells.
# No water input, no links, no publication, no fixed fixture or camera path.
const BACKEND := preload("res://scripts/scout_native_backend.gd")
const REQUEST := preload("res://scripts/hydraulics/hydraulic_procedural_request.gd")
var runtime: Node
var original_camera: Camera3D
var inspection: Camera3D
var material := 0
var _mode := "EXPLORAR"
var _rise_ticks := 12
var _radius := 2
var _hud: Label
var _crosshair: Control
var _player_locked := false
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

func _initialize() -> void:
    call_deferred("_focal" if OS.get_environment("HYD_LAB_FOCAL")=="1" else "_start")

func _start() -> void:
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
    _build_hud()
    root.window_input.connect(_on_input)
    root.close_requested.connect(_session_summary)
    process_frame.connect(_on_frame)
    Input.mouse_mode=Input.MOUSE_MODE_CAPTURED
    print("HYD_LAB WORLD_NORMAL PASS seed=",OS.get_environment("V3_WORLD_SEED")," fixture=",OS.get_environment("HYD_SCOUT_V7_FIXTURE")," world=",base)
    print("HYD_LAB READY")
    _show("Explore, mire na direcao desejada e lance com F9.")

func _build_hud() -> void:
    var layer:=CanvasLayer.new()
    layer.layer=20
    root.add_child(layer)
    var panel:=PanelContainer.new()
    panel.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT)
    panel.offset_left=12
    panel.offset_right=700
    panel.offset_top=-140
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
    _message=message
    if not is_instance_valid(_hud):
        return
    _hud.text="SCOUT + DOM | OBSERVACAO PROVISORIA | "+_mode+"\n"+message+"\nF9 lancar | F10 cancelar/voltar | WASD/EQ + mouse | Esc liberar/capturar\nF5/F6 cota %.2f m | [ / ] raio %d m | X raio-X: %s\nDurante a prova: streaming fixado no jogador; camera livre, sem rastreamento automatico."%[float(_rise_ticks)/16.0,_radius,"sim" if _xray else "nao"]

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
    for point in points:
        mesh.surface_add_vertex(point)
    mesh.surface_end()
    _trail.mesh=mesh

func _cell_transform(cells: PackedInt32Array,i: int) -> Transform3D:
    var lo:=Vector3(cells[i*4],cells[i*4+1],cells[i*4+2])/16.0
    var edge:=float(cells[i*4+3])/16.0
    return Transform3D(Basis.from_scale(Vector3.ONE*edge),lo)

func _draw_cells(cells: PackedInt32Array) -> bool:
    if not is_instance_valid(_cubes) or cells.is_empty() or cells.size()%4!=0 or cells.size()>65536*4:
        return false
    var mm:=MultiMesh.new()
    mm.transform_format=MultiMesh.TRANSFORM_3D
    mm.mesh=_wire
    mm.instance_count=cells.size()/4
    for i in range(mm.instance_count):
        var edge:=float(cells[i*4+3])/16.0
        if edge<=0.0 or edge>1.0:
            return false
        mm.set_instance_transform(i,_cell_transform(cells,i))
    _cubes.multimesh=mm
    return true

func _clear_visuals() -> void:
    for item in [_marker,_trail,_cubes]:
        if is_instance_valid(item):
            item.queue_free()
    _marker=null
    _trail=null
    _cubes=null

func _start_inspection() -> void:
    _launch_transform=original_camera.global_transform
    _lock_player()
    inspection=Camera3D.new()
    root.add_child(inspection)
    inspection.global_transform=_launch_transform
    inspection.fov=original_camera.fov
    inspection.near=original_camera.near
    inspection.far=original_camera.far
    inspection.make_current()
    _previous_camera=inspection.global_transform
    Input.mouse_mode=Input.MOUSE_MODE_CAPTURED
    _create_visuals()
    _scenario+=1
    _camera_moved=false
    _motion_observed=false
    _dynamics_observed=false
    _rest_observed=false
    _dom_final=false
    _dom_progress=false
    _stable_generation=0
    _stable_since=Time.get_ticks_msec()
    _deadline=_stable_since+10000
    _last_steps=-1
    _last_draw=0
    _last_phase=""
    _last_total=-1
    _cell_snapshots=0
    _cell_changes=0
    _last_cells=PackedInt32Array()
    _last_trace=PackedVector3Array()
    _launch_revision=-1
    _launch_generation=0
    _mode="ESTABILIZAR"
    _show("Aguardando dados atuais; camera ja livre. Lancamento fixado no instante F9.")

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
        inspection.rotate_y(-event.relative.x*0.0025)
        inspection.rotation.x=clampf(inspection.rotation.x-event.relative.y*0.0025,-1.55,1.55)
        root.set_input_as_handled()
        return
    if not event is InputEventKey or not event.pressed or event.echo:
        return
    if is_instance_valid(inspection):
        match event.keycode:
            KEY_ESCAPE:
                Input.mouse_mode=Input.MOUSE_MODE_VISIBLE if Input.mouse_mode==Input.MOUSE_MODE_CAPTURED else Input.MOUSE_MODE_CAPTURED
            KEY_X:
                _xray=not _xray
                for m in [_marker_material,_trail_material,_cube_material]:
                    m.no_depth_test=_xray
                _show(_message)
            KEY_F10:
                _retire()
            _: return
        root.set_input_as_handled()
        return
    if _mode!="EXPLORAR":
        return
    match event.keycode:
        KEY_F5: _rise_ticks=maxi(4,_rise_ticks-4)
        KEY_F6: _rise_ticks=mini(32,_rise_ticks+4)
        KEY_BRACKETLEFT: _radius=maxi(1,_radius-1)
        KEY_BRACKETRIGHT: _radius=mini(3,_radius+1)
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
    runtime.hybrid_cancel_observation()
    runtime.hydraulic_preview_cancel()
    _clear_visuals()
    _mode="DRENAR"
    _show("Cancelando e drenando; camera continua livre.")

func _inconclusive(reason: String, hide: bool=false) -> void:
    if hide:
        _clear_visuals()
        _dom_final=false
    runtime.hybrid_cancel_observation()
    runtime.hydraulic_preview_cancel()
    _mode="INCONCLUSIVO"
    _show(reason+" | F10 volta a exploracao")
    print("HYD_LAB INCONCLUSIVE scenario=",_scenario," reason=",reason)

func _epoch_current() -> bool:
    return _launch_generation>0 and runtime.geo7_observation_generation()==_launch_generation and runtime.geometry_query.revision==_launch_revision

func _on_frame() -> void:
    if not is_instance_valid(runtime) or runtime.closing:
        return
    var now:=Time.get_ticks_msec()
    var delta:=minf(float(now-_last_frame)/1000.0,0.05) if _last_frame>0 else 0.0
    _last_frame=now
    _free_camera(delta)
    var camera_changed:=false
    if is_instance_valid(inspection):
        camera_changed=not inspection.global_transform.is_equal_approx(_previous_camera)
        _previous_camera=inspection.global_transform
    if _mode=="INCONCLUSIVO" and _launch_generation>0 and not _epoch_current() and is_instance_valid(_marker):
        _clear_visuals()
    if _mode in ["VOO","REPOUSO","DOM","PRONTO"] and not _epoch_current():
        _inconclusive("STALE: terreno/streaming mudou",true)
        return
    if _mode in ["VOO","REPOUSO","DOM"] and not _camera_moved and is_instance_valid(inspection) and _epoch_current() and camera_changed:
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
            if now-_stable_since<250:
                return
            _launch_revision=runtime.geometry_query.revision
            _launch_generation=generation
            if not runtime.hybrid_submit_seed_observation(_launch_transform.origin,-_launch_transform.basis.z,material):
                _inconclusive("Lancamento recusado: dados/epoch/slot nao disponiveis")
                return
            _mode="VOO"
            print("HYD_LAB LAUNCH PASS scenario=",_scenario," origin=",_launch_transform.origin," velocity=",-_launch_transform.basis.z.normalized()*6.0," generation=",generation)
            _show("Scout em voo; amarelo = posicao e caminho realmente observados.")
        "VOO":
            var job: Node=runtime._hybrid_job
            if is_instance_valid(job):
                if is_instance_valid(job.body):
                    _marker.position=runtime.terrain.to_local(job.body.global_position)
                if job.steps!=_last_steps and now-_last_draw>=60:
                    _last_draw=now
                    _last_steps=job.steps
                    _draw_trace(job.trace)
                    if job.steps>1 and not _motion_observed:
                        _motion_observed=true
                        print("HYD_LAB MOTION_OBSERVED PASS scenario=",_scenario," steps=",job.steps)
                    _show("Scout: %d passos | %.2f m/s | camera livre"%[job.steps,job.body.motion_velocity.length() if is_instance_valid(job.body) else 0.0])
            var result: Dictionary=runtime.hybrid_observation_result()
            if result.get("status")=="PENDING":
                return
            result=runtime.hybrid_take_observation()
            var points: PackedVector3Array=result.get("trace",PackedVector3Array())
            _draw_trace(points)
            var segment: Dictionary=result.get("segment",{})
            var proof: Dictionary=result.get("route_certificate",{})
            var dynamics: Dictionary=result.get("lab_motion",{})
            var incoming:=float(dynamics.get("first_impact_in_mps",0.0))
            _dynamics_observed=int(dynamics.get("verified_contacts",0))>0 and incoming>0.0 and float(dynamics.get("first_impact_out_mps",INF))<=incoming*BACKEND.LAB_IMPACT_RETENTION+0.0001 and float(dynamics.get("peak_support_mps",INF))<=BACKEND.LAB_SUPPORT_SPEED+0.0001 and int(dynamics.get("uphill_energy_violations",-1))==0
            print("HYD_LAB DYNAMICS scenario=",_scenario," ",dynamics)
            print("HYD_LAB DISSIPATION ", "PASS" if _dynamics_observed else "INCONCLUSIVE"," scenario=",_scenario)
            print("HYD_LAB SCOUT_MOTION_STATS scenario=",_scenario," ",result.get("collider_swept",{}))
            print("HYD_LAB SCOUT_RESULT scenario=",_scenario," status=",result.get("status")," steps=",result.get("steps")," proof=",proof," failure=",result.get("failure",{}))
            if result.get("status")!="SPILL_REST_CANDIDATE" or not segment.get("rest",false) or not segment.get("terrain_hit",false) or proof.get("status")!="VALIDATED" or Vector3i(proof.get("physical_blocked_by_kind",Vector3i(-1,-1,-1))).z!=0 or result.get("authorized",true) or result.get("certified",true):
                _inconclusive("Scout: "+str(result.get("status","UNKNOWN"))+" / "+str(result.get("failure",{}).get("stage","sem repouso observado")))
                return
            if not _dynamics_observed:
                _inconclusive("Resposta dissipativa nao observada")
                return
            _rest=segment.to
            _rest_observed=true
            print("HYD_LAB REST_CANDIDATE PASS scenario=",_scenario," rest=",_rest," full_geometry=",proof.get("full_geometry",false))
            _mode="REPOUSO"
            _deadline=now+60000
            _show("Repouso candidato; liberando o Scout antes da busca.")
        "REPOUSO":
            if now>_deadline:
                _inconclusive("Liberacao do Scout expirou")
                return
            if not runtime.geometry_query.ordered_idle():
                return
            var nomination:=REQUEST.from_rest(runtime,_rest,_rise_ticks,_radius,material)
            if nomination.get("status")!="NOMINATED" or not runtime.hydraulic_preview_begin(nomination.request):
                _inconclusive("Busca DOM recusada: "+str(nomination.get("status")))
                return
            print("HYD_LAB REST_NOMINATION scenario=",_scenario," ",nomination)
            _mode="DOM"
            _last_draw=0
            _show("DOM: busca da componente a partir do repouso real.")
        "DOM":
            var result: Dictionary=runtime.hydraulic_preview_result()
            if result.get("status")=="PENDING":
                if result.get("phase")!=_last_phase:
                    _last_phase=result.get("phase","")
                    print("HYD_LAB DOM_PHASE scenario=",_scenario," phase=",_last_phase)
                if now-_last_draw>=30:
                    _last_draw=now
                    var live: Dictionary=runtime._hydraulic_preview.lab_discovery_cells()
                    if live.get("status")=="OBSERVED_CELLS" and not live.get("authorized",true) and not live.get("certified",true) and live.get("revision")==_launch_revision and live.get("generation")==_launch_generation:
                        var cells: PackedInt32Array=live.cells
                        if live.get("truncated",true) or cells.size()!=int(live.get("total",-1))*4:
                            _inconclusive("DOM: visualizacao incompleta")
                            return
                        if not cells.is_empty() and cells!=_last_cells and _draw_cells(cells):
                            _last_cells=cells
                            _cell_snapshots+=1
                            if live.total!=_last_total:
                                _cell_changes+=1
                            _dom_progress=_cell_changes>=2
                            _last_total=live.total
                            print("HYD_LAB DOM_CELLS scenario=",_scenario," admitted=",_last_total," visible=",cells.size()/4," truncated=",live.truncated)
                    _show("DOM: %s | %d celulas admitidas | %d visiveis"%[_last_phase,maxi(0,_last_total),_last_cells.size()/4])
                return
            _dom_progress=_cell_changes>=2
            print("HYD_LAB DOM_PROGRESS ", "PASS" if _dom_progress else "INCONCLUSIVE"," scenario=",_scenario," snapshots=",_cell_snapshots," distinct_counts=",_cell_changes)
            var source: Dictionary=result.get("source",{})
            print("HYD_LAB DOM_PROFILE_DIAGNOSTIC scenario=",_scenario," status=",result.get("status")," stop_phase=",result.get("stop_phase")," growth_leaves=",source.get("growth",{}).get("leaves")," profile=",source.get("profile_diagnostic",{}))
            var profile: Dictionary=source.get("profile",{})
            var cells: PackedInt32Array=profile.get("cells",PackedInt32Array())
            if result.get("status")!="INCONCLUSIVE" or profile.get("status")!="OBSERVED_PROFILE" or result.get("authorized",true) or result.get("certified",true) or cells.size()!=int(source.get("growth",{}).get("leaves",-1))*4 or not _draw_cells(cells):
                _inconclusive("DOM: "+str(result.get("status"))+" sem perfil utilizavel")
                return
            _dom_final=true
            print("HYD_LAB DOM_FINAL PASS scenario=",_scenario," capacity_ml=",profile.get("capacity_ml")," cells=",cells.size()/4," containment_certified=false")
            _mode="PRONTO"
            _show("Perfil observado: %.3f L | %d cubos | contencao NAO certificada. Sem agua nesta etapa."%[float(profile.get("capacity_ml",0))/1000.0,cells.size()/4])
            _report()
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

func _report() -> void:
    if _scenario==0:
        return
    var no_authority: bool=runtime.session.get_scout_session_state().get("accounts",-1)==0 and not runtime._scout_publication_live and not is_instance_valid(runtime._hydraulic_link)
    print("HYD_LAB SCENARIO ", "PASS" if _camera_moved and _motion_observed and _dynamics_observed and _rest_observed and _dom_progress and _dom_final and no_authority else "INCONCLUSIVE"," scenario=",_scenario," camera=",_camera_moved," motion=",_motion_observed," dynamics=",_dynamics_observed," rest=",_rest_observed," live_cells=",_dom_progress," profile=",_dom_final," no_authority=",no_authority)

func _session_summary() -> void:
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
    if OS.get_environment("HYD_LAB_NATIVE_LIVE_FOCAL")=="1":
        var native_ok:=_native_live_focal()
        ok=ok and native_ok
    print("HYD LAB VIEW FOCAL PASS" if ok else "HYD LAB VIEW FOCAL FAIL")
    quit(0 if ok else 1)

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
