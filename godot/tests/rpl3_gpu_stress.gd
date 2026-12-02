extends "res://tests/rpl2_gpu_smoke.gd"
# RPL3 reuses the exact normal-edit 1x/10x A->B->C RPL2 fixture,
# then observes same camera/world for focal late-frame stability.
# All receivers are SDF certified, no fake inputs or hidden bypasses.
var _perf:Array=[]
var _last_perf_ms:int=0
var _first_perf_ms:int=0
var _basin_levels:Dictionary={}
var _head_photo_owner:String=""
var _head_photo_litres:int=0
var _head_photo_level:float=0.0
var _head_photos:Dictionary={}
var _source_profiles:Array=[]

func _sample_real_source_corridors(snapshot:Dictionary)->void:
    # Read-only SDF probes during the already mandated flow window.
    # Distinguish physical narrowing/rock from solver congestion in 10x.
    if _source_profiles.size()>=2 or runtime==null:
        return
    var source:String=String(snapshot.get("primary_owner",""))
    var profile:Dictionary={"elapsed_s":float(
        Time.get_ticks_msec()-_first_perf_ms)/1000.0,"mouths":[]}
    for opening:Dictionary in snapshot.get("openings",[]):
        if String(opening.get("source",""))!=source or (
                int(opening.get("emitted_litres",0))<=0):
            continue
        var lip:Vector3=opening.get("exit",Vector3.ZERO)
        var throat:Vector3=opening.get("throat",Vector3.ZERO)
        var direction:Vector3=lip-throat
        if direction.length_squared()<0.01:
            continue
        direction=direction.normalized()
        var samples:Array=[]
        for metres:float in [1.0,3.0,6.0,9.0]:
            for below:float in [0.0,0.4,0.9]:
                var position:Vector3=lip+direction*metres-Vector3.UP*below
                var measured:Dictionary=runtime.session.rpl2_sdf_probe(
                    runtime.world,position)
                samples.append({"distance_m":metres,"below_m":below,
                    "known":bool(measured.get("known",false)),
                    "sdf_m":measured.get("sdf",null)})
        profile["mouths"].append({"id":opening.get("id",""),
            "lip":lip,"direction":direction,"samples":samples})
    _source_profiles.append(profile)

func _capture_head_photo(tag:String)->void:
    var folder:String=OS.get_environment("RPL2_DIAGNOSTIC_ROOT")
    if folder.is_empty():
        return
    var visual:Image=root.get_texture().get_image()
    if visual==null or visual.is_empty():
        return
    var name:String=folder.path_join("rpl3-"+tag+".png")
    if visual.save_png(name)==OK:
        _head_photos[tag]=name

func _inspect(snapshot:Dictionary)->void:
    super._inspect(snapshot)
    # Distinct F9 snapshots of the SAME native ID: no inferred level from
    # a growing surface radius, no synthetic geometry or injected volume.
    for basin:Dictionary in snapshot.get("basins",[]):
        var id:String=String(basin.get("id",""))
        if id.is_empty():
            continue
        var litres:int=int(basin.get("litres",0))
        var head:float=float(basin.get("head_m",0.0))
        var entry:Dictionary=_basin_levels.get(id,{
            "id":id,"min_litres":litres,"max_litres":litres,
            "min_head_m":head,"max_head_m":head,"observations":0})
        entry["min_litres"]=mini(int(entry["min_litres"]),litres)
        entry["max_litres"]=maxi(int(entry["max_litres"]),litres)
        entry["min_head_m"]=minf(float(entry["min_head_m"]),head)
        entry["max_head_m"]=maxf(float(entry["max_head_m"]),head)
        entry["observations"]=int(entry["observations"])+1
        _basin_levels[id]=entry
        if _head_photo_owner.is_empty() and litres>0:
            _head_photo_owner=id
            _head_photo_litres=litres
            _head_photo_level=head
            _capture_head_photo("same-owner-initial")
        elif id==_head_photo_owner and not _head_photos.has("same-owner-risen") and (
                litres>=_head_photo_litres+20 and head>=_head_photo_level+0.02):
            _capture_head_photo("same-owner-risen")
    if runtime==null or player==null:
        return
    if player.global_position.distance_to(Vector3(107,18,35))>20.0:
        return
    var now:int=Time.get_ticks_msec()
    if now-_last_perf_ms<1500:
        return
    _last_perf_ms=now
    if _first_perf_ms==0:
        _first_perf_ms=now
    if _source_profiles.is_empty() or (
            _source_profiles.size()==1 and now-_first_perf_ms>=12000):
        _sample_real_source_corridors(snapshot)
    var step:Dictionary=runtime.last_rpl2_step
    _perf.append({
        "elapsed_s":float(now-_first_perf_ms)/1000.0,
        "fps":Engine.get_frames_per_second(),
        "sdf_queries":step.get("sdf_queries",0),
        "sdf_ms":step.get("sdf_ms",0.0),
        "rpl3_motion_ms":step.get("rpl3_motion_ms",0.0),
        "rpl3_absorber_survey_ms":step.get("rpl3_absorber_survey_ms",0.0),
        "rpl3_consolidate_ms":step.get("rpl3_consolidate_ms",0.0),
        "parcels":snapshot.get("parcels",[]).size(),
        "reservoirs":snapshot.get("basins",[]).size(),
        "self_return_ratio":snapshot.get("secondary_self_return_ratio",0.0),
        "ledger_exact":snapshot.get("ledger_exact",false)
    })

func _finish(reason:String,code:int)->void:
    if code!=0:
        report["rpl3_perf_samples"]=_perf
        report["rpl3_source_sdf_profiles"]=_source_profiles
        super._finish(reason,code)
        return
    call_deferred("_complete_focal_stability",reason,code)

func _complete_focal_stability(reason:String,code:int)->void:
    # The primary gate already proved physical A->B->C, UNKNOWN same-ID
    # recovery and a known-solid dry cavern. No new edits or water sources.
    await _move(Vector3(107,18,35),60,true)
    var begin:int=Time.get_ticks_msec()
    while Time.get_ticks_msec()-begin<12000:
        var snap:Dictionary=_snap()
        if not bool(snap.get("ledger_exact",false)):
            report["rpl3_perf_samples"]=_perf
            super._finish("RPL3_STABILITY_LEDGER_FAILED",30)
            return
        _inspect(snap)
        await create_timer(0.25).timeout
    var recent:Array=[]
    for entry:Dictionary in _perf:
        if float(entry.get("elapsed_s",-1))>=float(
                _perf.back().get("elapsed_s",0.0))-8.0:
            recent.append(entry)
    if recent.size()<3:
        report["rpl3_perf_samples"]=_perf
        super._finish("RPL3_INSUFFICIENT_STABILITY_SAMPLES",31)
        return
    var min_fps:float=1.0e9
    var peak_sdf_ms:float=0.0
    var peak_queries:int=0
    for entry:Dictionary in recent:
        min_fps=minf(min_fps,float(entry.get("fps",0.0)))
        peak_sdf_ms=maxf(peak_sdf_ms,float(entry.get("sdf_ms",0.0)))
        peak_queries=maxi(peak_queries,int(entry.get("sdf_queries",0)))
    var early_reference:float=0.0
    for i in range(mini(3,_perf.size())):
        early_reference=maxf(early_reference,
            float(_perf[i].get("fps",0.0)))
    var late_relative:float=min_fps/maxf(1.0,early_reference)
    var last:Dictionary=_snap()
    var scale:int=int(OS.get_environment("RPL3_STRESS_SCALE"))
    if scale!=10:
        scale=1
    report["rpl3_stability"]={
        "scale":scale,"min_tail_fps":min_fps,
        "early_reference_fps":early_reference,
        "late_over_early_fps":late_relative,
        "max_tail_sdf_ms":peak_sdf_ms,"max_tail_sdf_queries":peak_queries,
        "last_parcels":last.get("parcels",[]).size(),
        "cold_owners":last.get("basins",[]).size(),
        "self_return_ratio":last.get("secondary_self_return_ratio",0.0),
        "total_samples":_perf.size(),"tail_samples":recent.size(),
        "two_or_more_distinct_owners":bool(report["chain_seen"])
    }
    report["rpl3_perf_samples"]=_perf
    report["rpl3_source_sdf_profiles"]=_source_profiles
    var observed_growth:Array=[]
    for id:String in _basin_levels:
        var entry:Dictionary=_basin_levels[id]
        if int(entry["max_litres"])-int(entry["min_litres"])>=20 and (
                float(entry["max_head_m"])-float(entry["min_head_m"]))>=0.02:
            observed_growth.append(entry)
    report["rpl3_same_owner_level_growth"]=observed_growth
    report["rpl3_observed_basin_levels"]=_basin_levels
    report["rpl3_head_screenshots"]=_head_photos
    if observed_growth.is_empty():
        super._finish("RPL3_SAME_OWNER_HEAD_RISE_NOT_PROVEN",34)
        return
    if runtime.rpl_diagnostic_layer!=null:
        report["rpl3_render"]=runtime.rpl_diagnostic_layer.get_report()
    var render:Dictionary=report.get("rpl3_render",{})
    if render.get("geometry","")!="connected_sdf_clipped_surface" or (
            int(render.get("surface_rebuilds",0))<1 or
            int(render.get("surface_sdf_queries",0))<1 or
            int(render.get("surface_triangles",0))<1):
        super._finish("RPL3_CONNECTED_SDF_SURFACE_NOT_PUBLISHED",35)
        return
    if runtime.rpl_diagnostic_layer.get("_water")!=runtime.fluid_layer.lake_material():
        super._finish("RPL3_WATER_MATERIAL_INCONSISTENT",36)
        return
    var connected_heads_checked:int=0
    for basin:Dictionary in last.get("basins",[]):
        var surface:Dictionary=runtime.session.rpl3_surface_cells(String(
                basin.get("id","")))
        if not bool(surface.get("known",false)) or (
                bool(surface.get("truncated",true))):
            continue
        var cells:Array=surface.get("cells",[])
        if cells.is_empty():
            continue
        var probes:=PackedVector3Array()
        var head:float=float(surface.get("head_m",0.0))
        if absf(head-float(basin.get("head_m",0.0)))>0.00001:
            super._finish("RPL3_SURFACE_HEAD_DIVERGED_FROM_OWNER",37)
            return
        for i in range(mini(8,cells.size())):
            var center:Vector2=cells[i]
            probes.append(Vector3(center.x,head,center.y))
        var sdf:PackedFloat32Array=runtime.session.rpl3_batch_probe(
                runtime.world,probes)
        if sdf.size()!=probes.size():
            super._finish("RPL3_SURFACE_SDF_UNKNOWN",38)
            return
        for value:float in sdf:
            if is_nan(value) or is_inf(value):
                super._finish("RPL3_SURFACE_SDF_UNKNOWN",38)
                return
            if value>0.02:
                connected_heads_checked+=1
    report["rpl3_surface_known_free_samples"]=connected_heads_checked
    if connected_heads_checked==0:
        super._finish("RPL3_SURFACE_NO_KNOWN_FREE_WET_SAMPLES",39)
        return
    var evidence_dir:String=OS.get_environment("RPL2_DIAGNOSTIC_ROOT")
    if not evidence_dir.is_empty():
        await process_frame
        var visual:Image=root.get_texture().get_image()
        if visual!=null and not visual.is_empty():
            var screenshot:String=evidence_dir.path_join(
                "rpl3-%dx-flow.png"%scale)
            if visual.save_png(screenshot)==OK:
                report["rpl3_screenshot"]=screenshot
    if scale==10 and (
            min_fps<20.0 or late_relative<0.60 or
            peak_sdf_ms>100.0 or peak_queries>50000):
        super._finish("RPL3_10X_PROGRESSIVE_COST_UNACCEPTABLE",32)
        return
    if scale==10 and float(
            last.get("secondary_self_return_ratio",0.0))>0.35:
        super._finish("RPL3_10X_SELF_RECIRCULATION",33)
        return
    super._finish(reason,code)
