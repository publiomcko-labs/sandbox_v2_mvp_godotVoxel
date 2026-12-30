extends RefCounted
# Terrain-owned dirty-event routing. Keys encode [kind, owner, sub-id].
# A tile is only a broad phase: inclusive sample AABB intersection is final.
const TILE:=8.0
const BASIN:=0
const MOUTH:=1
const LINK:=2
var _tiles: Dictionary={}
var _regions: Dictionary={}
var _keys: Dictionary={}

static func _cells(box: AABB) -> Array[Vector3i]:
    var lo:=Vector3i((box.position/TILE).floor())
    var hi:=Vector3i((box.end/TILE).floor())
    var result: Array[Vector3i]=[]
    for x in range(lo.x,hi.x+1):
        for y in range(lo.y,hi.y+1):
            for z in range(lo.z,hi.z+1):
                result.append(Vector3i(x,y,z))
    return result

func remove(key: Vector3i) -> void:
    for cell in _keys.get(key,[]):
        _tiles[cell].erase(key)
        if _tiles[cell].is_empty():
            _tiles.erase(cell)
    _keys.erase(key)
    _regions.erase(key)

func put(key: Vector3i,boxes: Array[AABB]) -> void:
    remove(key)
    var cells: Dictionary={}
    for box in boxes:
        if not box.position.is_finite() or not box.size.is_finite():
            continue
        for cell in _cells(box):
            cells[cell]=true
            if not _tiles.has(cell):
                _tiles[cell]={}
            _tiles[cell][key]=true
    _keys[key]=cells.keys()
    _regions[key]=boxes.duplicate()

func hits(box: AABB) -> Array[Vector3i]:
    var candidates: Dictionary={}
    for cell in _cells(box):
        for key in _tiles.get(cell,{}):
            candidates[key]=true
    var result: Array[Vector3i]=[]
    for key: Vector3i in candidates:
        for region: AABB in _regions[key]:
            if region.intersects(box.grow(0.001)):
                result.append(key)
                break
    result.sort_custom(func(a: Vector3i,b: Vector3i)->bool: return a.x<b.x if a.x!=b.x else a.y<b.y if a.y!=b.y else a.z<b.z)
    return result

static func profile_box(p: Dictionary) -> AABB:
    return AABB(Vector3(p.origin),Vector3(p.size)-Vector3.ONE).grow(0.001)

static func route_boxes(path: PackedVector3Array,pad: float) -> Array[AABB]:
    var result: Array[AABB]=[]
    for i in range(1,path.size()):
        var a:=path[i-1]
        var b:=path[i]
        result.append(AABB(a.min(b),a.max(b)-a.min(b)).grow(pad))
    return result
