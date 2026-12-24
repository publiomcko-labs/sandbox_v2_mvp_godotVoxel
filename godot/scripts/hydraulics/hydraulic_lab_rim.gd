extends RefCounted
# Observational surface scout. Lazy, signed, half-metre minimax frontier.
# 8m tiles of live SDF16 are not search boundaries. No fixed survey radius.
# A lower sublevel reachable without rising above the current source level
# becomes the next provisional source nomination, not a physical motion receipt.
const MIN_DROP_TICKS := 4
const TILE_M := 8
const STEP_M := 0.5
const UNREACHED := 2147483647
# Explicit memory safety cap; far beyond the normal loaded terrain.
const MAX_COLUMNS := 524288
const MAX_TILES := 8192
var _geo: RefCounted
var _rest: Vector3
var _revision := -1
var _generation := 0
var _tiles: Dictionary={}
var _heights: Dictionary={}
var _distance: Dictionary={}
var _parent: Dictionary={}
var _heap: Array=[]
var _serial := 0
var _start := Vector2i.ZERO
var _phase := "IDLE"
var _result: Dictionary={}
var _descent := PackedVector3Array()
var _min := Vector2i.ZERO
var _max := Vector2i.ZERO
var _bottom: Vector3
var _popped := 0
var _unknown: Vector3i
var _height_failure := "SURVEY_SURFACE_UNAVAILABLE"
var _radius := 0
var _merge_upper := -2147483648
var _merge_models: Array=[]
var _upstream: RefCounted
var _upstream_ceiling := UNREACHED

func begin(geo: RefCounted,rest: Vector3,revision: int,generation: int,_initial_radius: int=4,merge_upper: int=-2147483648,merge_models: Array=[],upstream: RefCounted=null,upstream_ceiling: int=UNREACHED) -> bool:
    if not is_instance_valid(geo) or not rest.is_finite() or generation<=0:
        return false
    _merge_upper=merge_upper
    _merge_models=merge_models.duplicate()
    if not _merge_models.is_empty() and (_merge_models.size()!=2 or not is_instance_valid(_merge_models[0]) or not is_instance_valid(_merge_models[1])):
        return false
    _upstream=upstream
    _upstream_ceiling=upstream_ceiling
    if is_instance_valid(_upstream) and (_merge_models.size()!=2 or _upstream_ceiling<_merge_upper or _upstream_ceiling==UNREACHED):
        return false
    _geo=geo
    _rest=rest
    _revision=revision
    _generation=generation
    _tiles.clear()
    _heights.clear()
    _descent.clear()
    _popped=0
    _radius=0
    _phase="START"
    _result={}
    return true

func _live() -> bool:
    return is_instance_valid(_geo) and _geo.revision==_revision and _geo._generation_matches(_generation)

func _exact(field: Dictionary,origin: Vector3i,size: Vector3i) -> bool:
    return _live() and field.get("available",false) and field.get("revision")==_revision and field.get("generation")==_generation and field.get("origin")==origin and field.get("size")==size and field.get("bytes",PackedByteArray()).size()==size.x*size.y*size.z*2

func current() -> bool:
    if not _live() or _tiles.is_empty():
        return false
    for origin in _tiles:
        var cached: Dictionary=_tiles[origin]
        var fresh: Dictionary=_geo.capture_field(origin,cached.size)
        if not _exact(fresh,origin,cached.size) or fresh.get("bytes")!=cached.bytes:
            return false
    return true

func _finish(status: String,reason: String,extra: Dictionary={}) -> Dictionary:
    _phase="DONE"
    _result={"status":status,"reason":reason,"authorized":false,"certified":false,"minimum_proven":false,"revision":_revision,"generation":_generation,"radius":_radius,"grid_m":STEP_M,"tiles":_tiles.size(),"columns":_heights.size(),"popped":_popped,"descent_path":_descent}
    _result.merge(extra,true)
    return _result

func progress() -> Dictionary:
    return {"phase":_phase,"tiles":_tiles.size(),"columns":_heights.size(),"popped":_popped,"radius":_radius,"bottom":_bottom,"descent_path":_descent}

static func _raw(bytes: PackedByteArray,size: Vector3i,x: int,y: int,z: int) -> float:
    return float(maxi(-32767,bytes.decode_s16(2*((z*size.x+x)*size.y+y))))

static func _row(bytes: PackedByteArray,size: Vector3i,ix: int,iz: int,y: int) -> float:
    var x:=ix>>1
    var z:=iz>>1
    var tx:=float(ix&1)*0.5
    var tz:=float(iz&1)*0.5
    return lerpf(lerpf(_raw(bytes,size,x,y,z),_raw(bytes,size,x+1,y,z),tx),lerpf(_raw(bytes,size,x,y,z+1),_raw(bytes,size,x+1,y,z+1),tx),tz)

func _height(id: Vector2i,reference_y: float) -> float:
    if _heights.has(id):
        return float(_heights[id])
    _height_failure="SURVEY_SURFACE_UNAVAILABLE"
    if _heights.size()>=MAX_COLUMNS or _tiles.size()>=MAX_TILES:
        _height_failure="SURVEY_RESOURCE_LIMIT"
        return NAN
    # Tile boundaries are transparent. Use exact halo for bilinear XZ.
    # Vertical pages follow the actual adjacent surface, including signed Y.
    var tx:=floori(float(id.x)/float(TILE_M*2))*TILE_M
    var tz:=floori(float(id.y)/float(TILE_M*2))*TILE_M
    var y0:=floori(reference_y/16.0)*16-16
    var size:=Vector3i(TILE_M+1,32,TILE_M+1)
    var origin:=Vector3i(tx,y0,tz)
    var ix:=id.x-tx*2
    var iz:=id.y-tz*2
    # Vertical pages also follow observed terrain. Stop only on an actual
    # unavailable capture, contradictory samples, cancellation or resource cap.
    var pages: Dictionary={}
    while _live():
        if pages.has(origin):
            _height_failure="SURVEY_SURFACE_INCONSISTENT"
            break
        pages[origin]=true
        if _tiles.size()>=MAX_TILES:
            _height_failure="SURVEY_RESOURCE_LIMIT"
            break
        if not _tiles.has(origin):
            var capture: Dictionary=_geo.capture_field(origin,size)
            if not _exact(capture,origin,size):
                # A tile can straddle unloaded space while this exact column
                # is still loaded. Try its own minimal interpolation halo.
                var x:=floori(float(id.x)/2.0)
                var z:=floori(float(id.y)/2.0)
                var small_origin:=Vector3i(x,origin.y,z)
                var small_size:=Vector3i(2,32,2)
                capture=_geo.capture_field(small_origin,small_size)
                if not _exact(capture,small_origin,small_size):
                    _unknown=small_origin
                    return NAN
                origin=small_origin
                size=small_size
                ix=id.x-x*2
                iz=id.y-z*2
            _tiles[origin]={"size":size,"bytes":capture.bytes}
        var cached: Dictionary=_tiles[origin]
        # Small halo and ordinary tiles can share an origin. Index using
        # the cached size; recapture a full tile if this column is outside.
        var actual_size: Vector3i=cached.size
        if ix<0 or iz<0 or (ix>>1)+1>=actual_size.x or (iz>>1)+1>=actual_size.z:
            var x:=floori(float(id.x)/2.0)
            var z:=floori(float(id.y)/2.0)
            origin=Vector3i(x,origin.y,z)
            size=Vector3i(2,32,2)
            ix=id.x-x*2
            iz=id.y-z*2
            if not _tiles.has(origin):
                var capture: Dictionary=_geo.capture_field(origin,size)
                if not _exact(capture,origin,size):
                    _unknown=origin
                    return NAN
                _tiles[origin]={"size":size,"bytes":capture.bytes}
            cached=_tiles[origin]
            actual_size=cached.size
        var bytes: PackedByteArray=cached.bytes
        var upper:=_row(bytes,actual_size,ix,iz,actual_size.y-1)
        if upper<=0.0:
            origin.y+=16
            continue
        for y in range(actual_size.y-2,-1,-1):
            var lower:=_row(bytes,actual_size,ix,iz,y)
            if lower<=0.0 and upper>0.0:
                var h:=float(origin.y+y)-lower/(upper-lower)
                _heights[id]=h
                var delta:=Vector2(float(id.x)*STEP_M-_rest.x,float(id.y)*STEP_M-_rest.z)
                _radius=maxi(_radius,ceili(delta.length()))
                return h
            upper=lower
        origin.y-=16
    _unknown=origin
    return NAN

func _point(id: Vector2i) -> Vector3:
    return Vector3(float(id.x)*STEP_M,float(_heights[id]),float(id.y)*STEP_M)

func _ticks(id: Vector2i) -> int:
    return ceili(float(_heights[id])*16.0)

static func _less(a: Array,b: Array) -> bool:
    return int(a[0])<int(b[0]) or (int(a[0])==int(b[0]) and int(a[1])<int(b[1]))

func _push(id: Vector2i,cost: int) -> void:
    _serial+=1
    var item: Array=[cost,_serial,id]
    _heap.append(item)
    var i:=_heap.size()-1
    while i>0:
        var p: int=(i-1)>>1
        if not _less(item,_heap[p]):
            break
        _heap[i]=_heap[p]
        i=p
    _heap[i]=item

func _pop() -> Array:
    var first: Array=_heap[0]
    var last: Array=_heap.pop_back()
    if not _heap.is_empty():
        var i:=0
        while 2*i+1<_heap.size():
            var child:=2*i+1
            if child+1<_heap.size() and _less(_heap[child+1],_heap[child]):
                child+=1
            if not _less(_heap[child],last):
                break
            _heap[i]=_heap[child]
            i=child
        _heap[i]=last
    return first

func _start_flood(id: Vector2i) -> void:
    _start=id
    _bottom=_point(id)
    _distance.clear()
    _parent.clear()
    _heap.clear()
    _min=id
    _max=id
    _distance[id]=_ticks(id)
    _push(id,_ticks(id))
    _phase="FLOOD"

func _path(target: Vector2i) -> PackedVector3Array:
    var path:=PackedVector3Array()
    var at:=target
    for i in range(_parent.size()+1):
        path.append(_point(at))
        if at==_start:
            path.reverse()
            return path
        if not _parent.has(at):
            break
        at=_parent[at]
    return PackedVector3Array()

func _nominate(target: Vector2i,cost: int,upstream_contact: bool=false) -> Dictionary:
    var path:=_path(target)
    if path.size()<3:
        return _finish("INCONCLUSIVE","RIM_PATH_INVALID")
    var peak:=-INF
    var crest_index:=-1
    for i in range(path.size()):
        if path[i].y>=peak:
            peak=path[i].y
            crest_index=i
    # An existing shallow reservoir is a contact, not a free waterfall.
    # Its live connected volume is the witness, so require positive depth
    # instead of the ordinary 20cm descent. Never fake an outlet.
    var drop:=0.00001 if upstream_contact else 0.20
    if crest_index<=0 or crest_index>=path.size()-1 or peak-path[-1].y<drop or peak-path[0].y<0.10:
        return _finish("INCONCLUSIVE","NO_INTERIOR_RIDGE_DESCENT")
    var ceiling:=ceili(peak*16.0)-1
    if ceiling<=_ticks(_start) or cost!=ceili(peak*16.0):
        return _finish("INCONCLUSIVE","RIM_TOO_SHALLOW")
    var approach:=path[0]
    for i in range(crest_index-1,-1,-1):
        if path[i].y<float(ceiling)/16.0-0.0625:
            approach=path[i]
            break
    if upstream_contact and ceiling!=_upstream_ceiling:
        return _finish("INCONCLUSIVE","UPSTREAM_CONTACT_AT_DIFFERENT_LEVEL")
    return _finish("RIM_CANDIDATE","KNOWN_UPSTREAM_CONTACT" if upstream_contact else "INTERIOR_RISE_AND_DESCENT",{"upstream_contact":upstream_contact,"crest":path[crest_index],"approach":approach,"downstream":path[-1],"path":path,"ceiling_ticks":ceiling,"crest_upper_ticks":cost,"source_surface":path[0],"surface_min":_min,"surface_max":_max,"relocated":_descent.size()>1})

func work(budget: int,time_us: int) -> Dictionary:
    if _phase=="DONE":
        return _result
    if not _live():
        return _finish("STALE","SURVEY_EPOCH_CHANGED")
    if budget<=0 or time_us<=0:
        return {"status":"PENDING","phase":_phase,"operations":0}
    if _phase=="START":
        var id:=Vector2i(roundi(_rest.x*2.0),roundi(_rest.z*2.0))
        var h:=_height(id,_rest.y)
        if not is_finite(h):
            return _finish("RESOURCE_LIMIT" if _height_failure=="SURVEY_RESOURCE_LIMIT" else "UNKNOWN",_height_failure,{"unknown":_unknown})
        if absf(h-_rest.y)>0.75:
            return _finish("INCONCLUSIVE","REST_NOT_OBSERVED_TOP_SURFACE")
        _descent.append(_point(id))
        _start_flood(id)
        return {"status":"PENDING","phase":_phase,"operations":1}
    var started:=Time.get_ticks_usec()
    var used:=0
    while used<budget and Time.get_ticks_usec()-started<time_us:
        if _heap.is_empty():
            return _finish("INCONCLUSIVE","NO_INTERIOR_ESCAPE")
        var entry:=_pop()
        var cost: int=entry[0]
        var id: Vector2i=entry[2]
        used+=1
        if int(_distance.get(id,UNREACHED))!=cost:
            continue
        _min=Vector2i(mini(_min.x,id.x),mini(_min.y,id.y))
        _max=Vector2i(maxi(_max.x,id.x),maxi(_max.y,id.y))
        # Minimax priority is monotone: do not let the enlarged tail expand
        # above the next upstream account. First live contact caps this
        # transaction; the upstream shape remains independent until filled.
        if is_instance_valid(_upstream):
            if cost>_upstream_ceiling+1:
                return _finish("INCONCLUSIVE","UPSTREAM_CEILING_REACHED_WITHOUT_CONTACT")
            if float(_heights[id])<float(_upstream_ceiling)/16.0-0.00001 and _upstream.water_covers(_revision,_generation,_point(id)):
                if cost!=_upstream_ceiling+1:
                    return _finish("INCONCLUSIVE","UPSTREAM_CONTACT_AT_DIFFERENT_LEVEL")
                var contact:=_nominate(id,cost,true)
                if contact.get("status")=="RIM_CANDIDATE" and not current():
                    return _finish("STALE","SURVEY_CAPTURE_CHANGED")
                contact["operations"]=used
                return contact
        _popped+=1
        # The ballistic scout may have lost momentum before the basin floor.
        # Continue its surface nomination via the observed connected sublevel.
        # No teleport of the physical body; this path is independently labelled.
        if cost==_ticks(_start) and _ticks(id)<=cost-MIN_DROP_TICKS:
            var path:=_path(id)
            if path.size()<2:
                return _finish("INCONCLUSIVE","DESCENT_PATH_INVALID")
            for i in range(1,path.size()):
                _descent.append(path[i])
            _start_flood(id)
            continue
        if cost>_ticks(_start)+1 and _ticks(id)<=cost-MIN_DROP_TICKS:
            # The two old filled components are internal at their shared
            # saddle; never mistake their downhill side for a new outlet.
            # A third escape at or below that saddle is not silently skipped.
            var internal:=false
            for model in _merge_models:
                if model.water_covers(_revision,_generation,_point(id)):
                    internal=true
                    break
            if not _merge_models.is_empty() and not internal and cost<=_merge_upper:
                return _finish("INCONCLUSIVE","EXTERNAL_ESCAPE_AT_SHARED_LEVEL")
            if not internal:
                var result:=_nominate(id,cost)
                if not _merge_models.is_empty() and int(result.get("ceiling_ticks",-2147483648))<_merge_upper:
                    return _finish("INCONCLUSIVE","NEW_RIM_BELOW_SHARED_CONNECTION")
                if result.get("status")=="RIM_CANDIDATE" and not current():
                    return _finish("STALE","SURVEY_CAPTURE_CHANGED")
                result["operations"]=used
                return result
        for offset in [Vector2i.LEFT,Vector2i.RIGHT,Vector2i.UP,Vector2i.DOWN]:
            var next: Vector2i=id+offset
            var h:=_height(next,float(_heights[id]))
            if not is_finite(h):
                return _finish("RESOURCE_LIMIT" if _height_failure=="SURVEY_RESOURCE_LIMIT" else "UNKNOWN",_height_failure,{"unknown":_unknown,"frontier":next})
            var next_cost:=maxi(cost,_ticks(next))
            if next_cost<int(_distance.get(next,UNREACHED)):
                _distance[next]=next_cost
                _parent[next]=id
                _push(next,next_cost)
    return {"status":"PENDING","phase":_phase,"operations":used}
