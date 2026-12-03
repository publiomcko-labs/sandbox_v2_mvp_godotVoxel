extends Node3D
# Streaming leases only: no voxel storage, generator or independent streamer.
const MAX_VIEWERS:int=2
const MAX_PENDING:int=64
const LEASE_MS:int=2000
const ROTATE_MS:int=5000
const UPDATE_MS:int=250
const SAFE_COVER_M:float=32.0
var terrain:VoxelLodTerrain
var enabled:bool=true
var _pending:Dictionary={}
var _slots:Dictionary={}
var _last_update:int=-10000
var _created:int=0
var _released:int=0
var _ready_count:int=0
var _deferred:int=0
var _missing:int=0
var _peak:int=0
var _latency_ms:int=0
var _max_latency_ms:int=0
var _cost_us:int=0
var _peak_blocks:int=0
var _stats:Dictionary={}
var _overlay:MeshInstance3D
var _show:bool=false
var _overlay_dirty:bool=true

func configure(t:VoxelLodTerrain,active:bool)->void:
    terrain=t
    enabled=active

func _covers(a:Vector3,b:Vector3)->bool:
    var d:Vector3=(a-b).abs()
    return maxf(d.x,maxf(d.y,d.z))<=SAFE_COVER_M

func _remove(key:Variant)->void:
    var node:VoxelViewer=_slots[key]["viewer"]
    remove_child(node)
    node.queue_free()
    _slots.erase(key)
    _released+=1
    _overlay_dirty=true

func set_active(active:bool)->void:
    enabled=active
    if not enabled:
        for key:Variant in _slots.keys():
            _remove(key)
        _pending.clear()

func update_demands(step:Dictionary)->void:
    if not enabled:
        return
    var begin:int=Time.get_ticks_usec()
    var now:int=Time.get_ticks_msec()
    _missing+=int(step.get("g20_residency_unknown_samples",0))
    _deferred+=int(step.get("g20_halo_demand_deferred",0))
    for request:Dictionary in step.get("g20_halo_demands",[]):
        var point:Vector3=request["point"]
        var key:Vector3=request["center"]
        var served:bool=false
        for slot_key:Vector3 in _slots:
            var slot:Dictionary=_slots[slot_key]
            if _covers(slot_key,point):
                slot["last"]=now
                served=true
                break
        if served:
            _pending.erase(key)
            continue
        if not _pending.has(key):
            if _pending.size()>=MAX_PENDING:
                _deferred+=1
                continue
            _pending[key]={"first":now,"last":now,"request":request}
        else:
            _pending[key]["last"]=now
            _pending[key]["request"]=request
    if now-_last_update>=UPDATE_MS:
        _last_update=now
        _service(now)
    _cost_us+=Time.get_ticks_usec()-begin

func _service(now:int)->void:
    for key:Vector3 in _pending.keys():
        if now-int(_pending[key]["last"])>LEASE_MS:
            _pending.erase(key)
    if _slots.is_empty() and _pending.is_empty() and not _overlay_dirty:
        return
    var tool:VoxelTool=terrain.get_voxel_tool()
    for key:Vector3 in _slots.keys():
        var slot:Dictionary=_slots[key]
        var point:Vector3=slot["point"]
        if not bool(slot["ready"]) and tool.is_area_editable(AABB(point.floor(),Vector3(2,2,2))):
            slot["ready"]=true
            _ready_count+=1
            _latency_ms=now-int(slot["first"])
            _max_latency_ms=maxi(_max_latency_ms,_latency_ms)
            _overlay_dirty=true
        if now-int(slot["last"])>LEASE_MS:
            _remove(key)
    var next:Variant=null
    var score:float=-1.0
    for key:Vector3 in _pending:
        var q:Dictionary=_pending[key]
        var priority:float=float(now-int(q["first"]))+(2000.0 if bool(q["request"]["missing"]) else 0.0)
        if priority>score:
            score=priority
            next=key
    if next!=null and _slots.size()>=MAX_VIEWERS:
        var oldest:Variant=null
        for key:Vector3 in _slots:
            if now-int(_slots[key]["first"])>=ROTATE_MS and (oldest==null or int(_slots[key]["first"])<int(_slots[oldest]["first"])):
                oldest=key
        if oldest!=null:
            _remove(oldest)
    if next!=null and _slots.size()<MAX_VIEWERS:
        var entry:Dictionary=_pending[next]
        var request:Dictionary=entry["request"]
        var v:=VoxelViewer.new()
        v.name="G20DataOnlyHalo"
        v.requires_visuals=false
        v.requires_collisions=false
        # In pinned Clipbox LOD0 radius comes from terrain.lod_distance.
        # view_distance affects the outermost LOD, not LOD0.
        v.view_distance=clampi(int(ceil(48.0+float(request["reach_m"]))),48,64)
        v.position=next
        add_child(v)
        _slots[next]={"viewer":v,"first":now,"last":now,"point":request["point"],"ready":false}
        _pending.erase(next)
        _created+=1
        _peak=maxi(_peak,_slots.size())
        _overlay_dirty=true
    _stats=terrain.get_statistics()
    _peak_blocks=maxi(_peak_blocks,terrain.debug_get_data_block_count())
    if _show and _overlay_dirty:
        _draw()
    elif not _show:
        _overlay_dirty=false

func toggle_overlay()->void:
    _show=not _show
    if _show:
        _draw()
    elif _overlay!=null:
        _overlay.hide()

func _draw()->void:
    _overlay_dirty=false
    if _overlay==null:
        _overlay=MeshInstance3D.new()
        _overlay.name="G20HaloRequestedCoverage_NOT_TERRAIN"
        var mat:=StandardMaterial3D.new()
        mat.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
        mat.vertex_color_use_as_albedo=true
        _overlay.material_override=mat
        add_child(_overlay)
    if _slots.is_empty():
        _overlay.mesh=null
        return
    var m:=ImmediateMesh.new()
    m.surface_begin(Mesh.PRIMITIVE_LINES)
    for center:Vector3 in _slots:
        var slot:Dictionary=_slots[center]
        var color:=Color(0.2,1.0,0.7) if bool(slot["ready"]) else Color(1.0,0.55,0.2)
        var radius:float=SAFE_COVER_M
        for i:int in range(8):
            var corner:=center+Vector3(radius if (i&1)!=0 else -radius,radius if (i&2)!=0 else -radius,radius if (i&4)!=0 else -radius)
            for bit:int in [1,2,4]:
                if (i&bit)!=0:
                    continue
                var other:int=i|bit
                var endpoint:=center+Vector3(radius if (other&1)!=0 else -radius,radius if (other&2)!=0 else -radius,radius if (other&4)!=0 else -radius)
                m.surface_set_color(color)
                m.surface_add_vertex(corner)
                m.surface_set_color(color)
                m.surface_add_vertex(endpoint)
    m.surface_end()
    _overlay.mesh=m
    _overlay.show()

func get_report()->Dictionary:
    var leases:Array=[]
    for key:Vector3 in _slots:
        var s:Dictionary=_slots[key]
        var v:VoxelViewer=s["viewer"]
        leases.append({"center":key,"point":s["point"],"ready":s["ready"],"view_distance_m":v.view_distance,
            "requires_visuals":v.requires_visuals,"requires_collisions":v.requires_collisions})
    return {"enabled":enabled,"streamer":"VoxelLodTerrain Clipbox","max_viewers":MAX_VIEWERS,
        "active_viewers":_slots.size(),"peak_viewers":_peak,"pending":_pending.size(),
        "created":_created,"released":_released,"ready_witnesses":_ready_count,"deferred":_deferred,
        "residency_unknown_samples":_missing,"last_latency_ms":_latency_ms,"max_latency_ms":_max_latency_ms,
        "planner_total_us":_cost_us,"safe_request_half_extent_m":SAFE_COVER_M,
        "terrain_lod_distance_m":terrain.lod_distance,"terrain_data_blocks":terrain.debug_get_data_block_count(),
        "peak_terrain_data_blocks":_peak_blocks,"engine_static_bytes":OS.get_static_memory_usage(),
        "terrain_statistics":_stats,"leases":leases}
