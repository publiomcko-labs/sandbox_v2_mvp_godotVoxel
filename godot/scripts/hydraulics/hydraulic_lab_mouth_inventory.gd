extends RefCounted
# Local, provisional same-level outward paths. Only the surface is scanned;
# interior volume is never voxelized. A missing/unknown sample is NOT a wall.
const RATING = preload("res://scripts/hydraulics/hydraulic_mouth_rating.gd")
const DIRS := [Vector2i(1,0),Vector2i(-1,0),Vector2i(0,1),Vector2i(0,-1)]
const MAX_SAMPLES := 524288
const MAX_MOUTHS := 64
var _rim: RefCounted
var _water: RefCounted
var _top: PackedVector3Array
var _revision: int
var _generation: int
var _ceiling: int
var _level: float
var _primary: Dictionary
var _cursor:=0
var _cells: Array[Vector2i]=[]
var _seen: Dictionary={}
var _covered: Dictionary={}
var _candidates: Dictionary={}
var _scan:=0
var _partial:=false
var _done:=false
var _groups: Array[Dictionary]=[]
var _measure_sections:=false
var _grouped:=false
var _section_index:=0
var _section: RefCounted

func begin(rim: RefCounted,water: RefCounted,top: PackedVector3Array,primary: Dictionary,revision: int,generation: int,ceiling: int,measure_sections: bool=false) -> void:
    _rim=rim
    _water=water
    _top=top
    _primary=primary.duplicate(true)
    _revision=revision
    _generation=generation
    _ceiling=ceiling
    _level=float(ceiling)/16.0
    _measure_sections=measure_sections

func _point(id: Vector2i,y: float) -> Vector3:
    return Vector3(float(id.x)*0.5,y,float(id.y)*0.5)

func _covers(id: Vector2i) -> bool:
    if not _covered.has(id):
        _covered[id]=_water.water_covers(_revision,_generation,_point(id,_level))
    return bool(_covered[id])

func _height(id: Vector2i) -> float:
    var h: float=_rim._height(id,_level)
    if not is_finite(h):
        _partial=true
    return h

# Follow a short connected outward path, including bends, without passing
# above the nominated sill or re-entering this basin's wet footprint.
func _outward(inside: Vector2i,crest: Vector2i,h: float,approach_h: float) -> Dictionary:
    var queue: Array[Vector2i]=[crest]
    var parents: Dictionary={crest:inside}
    var depth: Dictionary={crest:0}
    var heights: Dictionary={crest:h}
    var direction:=crest-inside
    var cursor:=0
    while cursor<queue.size() and cursor<128:
        var id:=queue[cursor]
        cursor+=1
        var y: float=heights[id]
        if id!=crest and h-y>=0.20:
            var path:=PackedVector3Array()
            var at:=id
            while at!=inside:
                path.insert(0,_point(at,float(heights[at])))
                at=parents[at]
            return {"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"minimum_proven":false,"position":_point(crest,h),"approach":_point(inside,approach_h),"downstream":_point(id,y),"launch_direction":path[1]-path[0],"launch_path":path,"activation_ticks":_ceiling,"revision":_revision,"generation":_generation,"upstream_contact":false}
        if int(depth[id])>=10:
            _partial=true
            continue
        for delta: Vector2i in DIRS:
            var next:=id+delta
            var offset:=next-crest
            if offset.x*direction.x+offset.y*direction.y<0 or parents.has(next) or _covers(next):
                continue
            var nh:=_height(next)
            if not is_finite(nh) or nh>h+0.00001:
                continue
            parents[next]=id
            depth[next]=int(depth[id])+1
            heights[next]=nh
            queue.append(next)
    if cursor>=128:
        _partial=true
    return {}

func _inspect(id: Vector2i) -> void:
    if not _covers(id):
        return
    for direction: Vector2i in DIRS:
        var outside:=id+direction
        if _covers(outside) or _candidates.has(outside):
            continue
        var crest_y:=_height(outside)
        if not is_finite(crest_y) or crest_y<_level-0.00001 or crest_y>_level+0.06251:
            continue
        var inside_y:=_height(id)
        if not is_finite(inside_y) or inside_y>=_level-0.00001:
            continue
        var witness:=_outward(id,outside,crest_y,inside_y)
        if not witness.is_empty():
            _candidates[outside]=witness

func _group() -> void:
    # Connected crest samples, including diagonal bends, form one mouth.
    # Keep the original rim witness when its observed position joins a group.
    var visited: Dictionary={}
    var primary_used:=false
    var primary_pos: Vector3=_primary.get("position",Vector3.INF)
    for id: Vector2i in _candidates:
        if visited.has(id):
            continue
        var queue: Array[Vector2i]=[id]
        visited[id]=true
        var cursor:=0
        var best: Dictionary=_candidates[id]
        var joins_primary:=false
        while cursor<queue.size():
            var at:=queue[cursor]
            cursor+=1
            var candidate: Dictionary=_candidates[at]
            var pos: Vector3=candidate.position
            if pos.distance_to(primary_pos)<=1.0:
                joins_primary=true
            if pos.y<float(best.position.y):
                best=candidate
            for x in range(-1,2):
                for z in range(-1,2):
                    var neighbor:=at+Vector2i(x,z)
                    if _candidates.has(neighbor) and not visited.has(neighbor):
                        visited[neighbor]=true
                        queue.append(neighbor)
        if joins_primary:
            if not primary_used:
                var original:=_primary.duplicate(true)
                original["crest_samples"]=queue.size()
                _groups.push_front(original)
                primary_used=true
            continue
        if _groups.size()>=MAX_MOUTHS-1:
            _partial=true
            continue
        best=best.duplicate(true)
        best["crest_samples"]=queue.size()
        _groups.append(best)
    if not primary_used and not _primary.is_empty():
        _groups.push_front(_primary)
    _grouped=true
    _done=not _measure_sections or _groups.is_empty()

func _rate_work(budget: int,time_us: int) -> bool:
    if _section_index>=_groups.size():
        _done=true
        return true
    if not is_instance_valid(_section):
        _section=RATING.new()
        _section.begin(_rim,_groups[_section_index],_revision,_generation)
    if _section.work(budget,time_us):
        _groups[_section_index]["rating_section"]=_section.result()
        _section=null
        _section_index+=1
    _done=_section_index>=_groups.size()
    return _done

func work(budget: int=128,time_us: int=1500) -> bool:
    if _done:
        return true
    if _grouped:
        return _rate_work(budget,time_us)
    var deadline:=Time.get_ticks_usec()+time_us
    var count:=0
    while count<budget and Time.get_ticks_usec()<deadline:
        count+=1
        if _cursor<_top.size():
            var center:=(_top[_cursor]+_top[_cursor+1]+_top[_cursor+2])/3.0
            _cursor+=3
            var root:=Vector2i(floori(center.x)*2,floori(center.z)*2)
            for x in range(3):
                for z in range(3):
                    var id:=root+Vector2i(x,z)
                    if not _seen.has(id):
                        if _cells.size()>=MAX_SAMPLES:
                            _partial=true
                            _cursor=_top.size()
                            break
                        _seen[id]=true
                        _cells.append(id)
        elif _scan<_cells.size():
            _inspect(_cells[_scan])
            _scan+=1
        else:
            _group()
            return _done
    return false

func result() -> Dictionary:
    return {"mouths":_groups,"samples":_scan,"crest_samples":_candidates.size(),"partial":_partial,"status":"OBSERVED_LOCAL_INVENTORY" if _done else "PENDING","authorized":false,"certified":false,"minimum_proven":false}
