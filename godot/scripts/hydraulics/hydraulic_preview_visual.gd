extends Node3D
# Read-only portrayal of a current provisional receipt and the isolated Ledger.
# All geometry is in terrain-local coordinates. Never writes terrain or stock.
const MAX_LAB_CELLS := 262144
const MAX_CELLS := 65536 # complete bounded DOM profile, not the live sample
const MAX_ROUTE_POINTS := 20001
const MAX_PACKETS := 1668
var _source_cells := PackedInt32Array()
var _source_stride := 4
var _destination_cells := PackedInt32Array()
var _trace := PackedVector3Array()
var _source_capacity := 0
var _destination_capacity := 0
var _source_floor := 0.0
var _destination_floor := 0.0
var _source_ceiling := 0.0
var _destination_ceiling := 0.0
var _source_water: MeshInstance3D
var _destination_water: MeshInstance3D
var _markers: MultiMeshInstance3D
var _materials: Array[StandardMaterial3D] = []
var _ready_geometry := false
var _source_only := false
var _source_height := -INF
var _destination_height := -INF
var _source_volume := -1
var _destination_volume := -1
var _packet_volume := 0
var _source_quads := 0
var _destination_quads := 0
var source_focus := Vector3.ZERO
var destination_focus := Vector3.ZERO
var mouth_focus := Vector3.ZERO

func _material(color: Color, transparent: bool = false) -> StandardMaterial3D:
    var m := StandardMaterial3D.new()
    m.albedo_color = color
    m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
    m.cull_mode = BaseMaterial3D.CULL_DISABLED
    if transparent:
        m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
    _materials.append(m)
    return m

func _instance(m: StandardMaterial3D) -> MeshInstance3D:
    var inst := MeshInstance3D.new()
    inst.material_override = m
    inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
    add_child(inst)
    return inst

func _profile_valid(p: Dictionary, owner: Dictionary, source_only: bool = false) -> bool:
    var c: PackedInt32Array = p.get("cells",PackedInt32Array())
    var floor_tick: int = p.get("floor_ticks",0)
    var ceiling_tick: int = p.get("ceiling_ticks",0)
    var stride:=int(p.get("cell_stride",4))
    if stride!=4 and (stride not in [5,6] or not source_only or not p.get("fixed_lab",false)):
        return false
    if stride==6 and not p.get("surface_columns",false):
        return false
    var limit:=MAX_LAB_CELLS if source_only and p.get("fixed_lab",false) else MAX_CELLS
    if p.get("status") != "OBSERVED_PROFILE" or p.get("authorized",true) or p.get("certified",true) or p.get("capacity_ml",0) <= 0 or p.get("capacity_ml") != owner.get("capacity_ml") or floor_tick >= ceiling_tick or c.is_empty() or c.size()%stride != 0 or c.size() > limit*stride:
        return false
    for i in range(0,c.size(),stride):
        var e: int = c[i+3]
        var h: int = c[i+4] if stride>=5 else e
        if stride==6:
            if e!=2 or c[i+5]<=0 or c[i+5]%2!=0 or h<=0 or c[i+1]<floor_tick or c[i+1]+h!=ceiling_tick:
                return false
            continue
        if e not in ([1,2,4,8,16,32,64,128] if stride==5 else [1,2,4,8,16]) or h<=0 or h>e or c[i+1] < floor_tick or c[i+1]+h > ceiling_tick:
            return false
    return true

func configure(receipt: Dictionary, source_only: bool = false) -> bool:
    if source_only:
        return _configure_source(receipt)
    if _ready_geometry or receipt.get("status") != "PROVISIONAL" or receipt.get("authorized",true) or receipt.get("certified",true) or receipt.get("transfer_authorized",true):
        return false
    var source: Dictionary = receipt.get("source",{})
    var destination: Dictionary = receipt.get("destination",{})
    var a: Dictionary = source.get("profile",{})
    var b: Dictionary = destination.get("profile",{})
    var route: Dictionary = receipt.get("route",{})
    var tile: Dictionary = receipt.get("mouth",{}).get("tile",{})
    var points: PackedVector3Array = route.get("trace",PackedVector3Array())
    var prefix: PackedVector3Array = route.get("strict_prefix",PackedVector3Array())
    if destination.get("kind") != "NATURAL_REST" or not _profile_valid(a,source) or not _profile_valid(b,destination) or not route.get("physical_clear",false) or points.size() < 2 or points.size() > MAX_ROUTE_POINTS or int(route.get("steps",-1)) != points.size()-1 or prefix.size()<2 or prefix.size()>points.size() or prefix != points.slice(0,prefix.size()):
        return false
    if a.get("revision") != receipt.get("revision") or b.get("revision") != receipt.get("revision") or a.get("generation") != receipt.get("generation") or b.get("generation") != receipt.get("generation"):
        return false
    if tile.get("status") != "CANDIDATE" or tile.get("authorized",true) or typeof(tile.get("face")) != TYPE_VECTOR3I or typeof(source.get("seed")) != TYPE_VECTOR3I or typeof(destination.get("position")) != TYPE_VECTOR3:
        return false
    var axis: int = tile.get("axis",-1)
    if axis < 0 or axis > 2 or int(tile.get("direction",0)) not in [-1,1]:
        return false
    for point in points:
        if not point.is_finite():
            return false
    _source_cells = a.cells
    _destination_cells = b.cells
    _trace = points
    _source_capacity = a.capacity_ml
    _destination_capacity = b.capacity_ml
    _source_floor = float(a.floor_ticks)/16.0
    _destination_floor = float(b.floor_ticks)/16.0
    _source_ceiling = float(a.ceiling_ticks)/16.0
    _destination_ceiling = float(b.ceiling_ticks)/16.0
    source_focus = (Vector3(source.seed)+Vector3.ONE*0.5)/16.0
    source_focus.y = _source_ceiling
    destination_focus = destination.position
    destination_focus.y = _destination_ceiling
    mouth_focus = Vector3(tile.face)+Vector3.ONE*0.5
    mouth_focus[axis] -= 0.5
    mouth_focus /= 16.0

    _source_water = _instance(_material(Color(0.035,0.58,0.92,0.88),true))
    _destination_water = _instance(_material(Color(0.035,0.78,0.90,0.88),true))
    # Rim outlines are the cross-sections of actual admitted leaves at the
    # respective observed ceilings, not an invented enclosing reservoir wall.
    var source_rim := _instance(_material(Color(0.10,0.74,1.0)))
    source_rim.mesh = _plane(_source_cells,_source_ceiling,true,_source_stride)
    var destination_rim := _instance(_material(Color(0.22,0.95,0.96)))
    destination_rim.mesh = _plane(_destination_cells,_destination_ceiling,true)
    # Prefix and remaining observed trace are deliberately distinguishable.
    var line := _instance(_material(Color(1.0,0.67,0.20)))
    line.mesh = _mesh(points,Mesh.PRIMITIVE_LINE_STRIP)
    var strict := _instance(_material(Color(0.98,0.94,0.4)))
    strict.mesh = _mesh(prefix,Mesh.PRIMITIVE_LINE_STRIP)
    var mouth := _instance(_material(Color(1.0,0.51,0.12)))
    var sphere := SphereMesh.new()
    sphere.radius = 0.085
    sphere.height = 0.17
    mouth.mesh = sphere
    mouth.position = mouth_focus
    _label("ORIGEM",source_focus+Vector3.UP*0.30,Color(0.35,0.82,1.0))
    _label("BOCA",mouth_focus+Vector3.UP*0.14,Color(1.0,0.70,0.22))
    _label("DESTINO",destination_focus+Vector3.UP*0.30,Color(0.30,1.0,0.95))
    _markers = MultiMeshInstance3D.new()
    var mm := MultiMesh.new()
    mm.transform_format = MultiMesh.TRANSFORM_3D
    var marker := SphereMesh.new()
    marker.radius = 1.0
    marker.height = 2.0
    marker.radial_segments = 8
    marker.rings = 4
    mm.mesh = marker
    mm.instance_count = MAX_PACKETS
    mm.visible_instance_count = 0
    _markers.multimesh = mm
    _markers.material_override = _material(Color(0.28,0.89,1.0))
    _markers.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
    add_child(_markers)
    _ready_geometry = true
    return true

# A real observed source can be drawn without fabricating a receiver,
# trajectory, outlet, or transit. The same water mesh and state checks apply.
func _configure_source(receipt: Dictionary) -> bool:
    if _ready_geometry or receipt.get("status") not in ["PROVISIONAL","INCONCLUSIVE"] or receipt.get("authorized",true) or receipt.get("certified",true) or receipt.get("transfer_authorized",true) or not receipt.get("proof_retired",false):
        return false
    var source: Dictionary = receipt.get("source",{})
    var p: Dictionary = source.get("profile",{})
    if not _profile_valid(p,source,true) or p.get("revision")!=receipt.get("revision") or p.get("generation")!=receipt.get("generation") or typeof(source.get("seed"))!=TYPE_VECTOR3I:
        return false
    _source_only=true
    _source_capacity=p.capacity_ml
    _source_cells=p.cells
    _source_stride=int(p.get("cell_stride",4))
    if _source_stride==5 and p.get("render_stride",0)==6:
        var runs: PackedInt32Array=p.get("render_boxes",PackedInt32Array())
        if not runs.is_empty() and runs.size()%6==0:
            _source_cells=runs
            _source_stride=6
    _source_floor=float(p.floor_ticks)/16.0
    _source_ceiling=float(p.ceiling_ticks)/16.0
    source_focus=(Vector3(source.seed)+Vector3.ONE*0.5)/16.0
    source_focus.y=_source_ceiling
    destination_focus=source_focus
    _source_water=_instance(_material(Color(0.035,0.58,0.92,0.88),true))
    var rim:=_instance(_material(Color(0.10,0.74,1.0)))
    rim.mesh=_plane(_source_cells,_source_ceiling,true,_source_stride)
    _label("ORIGEM OBSERVADA",source_focus+Vector3.UP*0.30,Color(0.35,0.82,1.0))
    _ready_geometry=true
    return true

func _label(value: String, at: Vector3, color: Color) -> void:
    var label := Label3D.new()
    label.text = value
    label.font_size = 28
    label.pixel_size = 0.0035
    label.outline_size = 8
    label.modulate = color
    label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
    label.no_depth_test = true
    add_child(label)
    label.position = at

func _mesh(vertices: PackedVector3Array, primitive: Mesh.PrimitiveType) -> ArrayMesh:
    if vertices.is_empty():
        return null
    var arrays := []
    arrays.resize(Mesh.ARRAY_MAX)
    arrays[Mesh.ARRAY_VERTEX] = vertices
    var m := ArrayMesh.new()
    m.add_surface_from_arrays(primitive,arrays)
    return m

func _plane(cells: PackedInt32Array, height_m: float, wire: bool = false, stride: int = 4) -> ArrayMesh:
    var v := PackedVector3Array()
    var y_ticks := height_m*16.0
    for i in range(0,cells.size(),stride):
        var edge: int = cells[i+3]
        var h: int = cells[i+4] if stride>=5 else edge
        # Half-open cross-section in Y: pick the cell below an exact boundary,
        # never both stacked cells. Each face lies inside the observed FREE cell.
        if y_ticks <= float(cells[i+1]) or y_ticks > float(cells[i+1]+h):
            continue
        var x := float(cells[i])/16.0
        var z := float(cells[i+2])/16.0
        var n := float(edge)/16.0
        var d_z := float(cells[i+5])/16.0 if stride==6 else n
        var a := Vector3(x,height_m,z)
        var b := Vector3(x+n,height_m,z)
        var c := Vector3(x+n,height_m,z+d_z)
        var d := Vector3(x,height_m,z+d_z)
        if wire:
            v.append_array(PackedVector3Array([a,b,b,c,c,d,d,a]))
        else:
            v.append_array(PackedVector3Array([a,b,c,a,c,d]))
    return _mesh(v,Mesh.PRIMITIVE_LINES if wire else Mesh.PRIMITIVE_TRIANGLES)

func set_xray(on: bool) -> void:
    # Explicit diagnostic option: reveal the same geometry through terrain,
    # never alter depth/visibility of the real terrain itself.
    for m in _materials:
        m.no_depth_test = on

func packet_position(tick: int, departure: int) -> Vector3:
    var index := clampi((tick-departure)*12,0,_trace.size()-1)
    return _trace[index]

func _water(inst: MeshInstance3D, cells: PackedInt32Array, height_m: float, volume: int, stride: int = 4) -> int:
    inst.mesh = _plane(cells,height_m,false,stride) if volume > 0 else null
    if inst.mesh == null:
        return 0
    return int(inst.mesh.surface_get_array_len(0)/6.0)

func hide_stale() -> void:
    visible = false
    if is_instance_valid(_markers):
        _markers.multimesh.visible_instance_count = 0
    _packet_volume = 0

func sync(state: Dictionary, packets: Array) -> bool:
    if _source_only:
        return _sync_source(state,packets)
    if not _ready_geometry or state.get("status") != "EXPERIMENTAL" or state.get("authorized",true) or state.get("certified",true) or state.get("transfer_authorized",true) or not state.get("conserved",false):
        hide_stale()
        return false
    var sv: int = state.get("source_ml",-1)
    var dv: int = state.get("destination_ml",-1)
    var sh := float(state.get("source_height_m",-INF))
    var dh := float(state.get("destination_height_m",-INF))
    var tick: int = state.get("tick",-1)
    var travel: int = state.get("travel_ticks",0)
    if tick<0 or travel<1 or travel>=MAX_PACKETS or state.get("source_capacity_ml")!=_source_capacity or state.get("destination_capacity_ml")!=_destination_capacity or sv<0 or sv>_source_capacity or dv<0 or dv>_destination_capacity or not is_finite(sh) or not is_finite(dh) or sh<_source_floor or sh>_source_ceiling or dh<_destination_floor or dh>_destination_ceiling or packets.size()>MAX_PACKETS or packets.size()>travel:
        hide_stale()
        return false
    var total := 0
    for packet in packets:
        var departure: int = packet.get("departure_tick",-1)
        var due: int = packet.get("due_tick",-1)
        var volume: int = packet.get("volume_ml",0)
        if departure>tick or departure<0 or due<=tick or due-departure!=travel or volume<=0:
            hide_stale()
            return false
        total += volume
    if total!=int(state.get("transit_ml",-1)):
        hide_stale()
        return false
    if sh!=_source_height or sv!=_source_volume:
        _source_quads = _water(_source_water,_source_cells,sh,sv)
    if dh!=_destination_height or dv!=_destination_volume:
        _destination_quads = _water(_destination_water,_destination_cells,dh,dv)
    _source_height=sh
    _destination_height=dh
    _source_volume=sv
    _destination_volume=dv
    var mm := _markers.multimesh
    for i in range(packets.size()):
        var packet: Dictionary = packets[i]
        # Marker size is a visualization scale, not a physical sphere/parcel.
        var size := clampf(0.05*pow(float(packet.volume_ml)/1000.0,1.0/3.0),0.018,0.11)
        mm.set_instance_transform(i,Transform3D(Basis.IDENTITY.scaled(Vector3.ONE*size),packet_position(tick,int(packet.departure_tick))))
    mm.visible_instance_count=packets.size()
    _packet_volume=total
    visible=true
    return true

func _sync_source(state: Dictionary, packets: Array) -> bool:
    if not _ready_geometry or state.get("status")!="EXPERIMENTAL" or not state.get("source_only",false) or state.get("authorized",true) or state.get("certified",true) or state.get("transfer_authorized",true) or not state.get("conserved",false) or not packets.is_empty() or int(state.get("transit_ml",-1))!=0 or int(state.get("destination_ml",-1))!=0 or int(state.get("destination_capacity_ml",-1))!=0 or int(state.get("q_effective_ul_s",-1))!=0:
        hide_stale()
        return false
    var volume: int=state.get("source_ml",-1)
    var height_m:=float(state.get("source_height_m",-INF))
    if volume<0 or volume>_source_capacity or state.get("source_capacity_ml")!=_source_capacity or not is_finite(height_m) or height_m<_source_floor or height_m>_source_ceiling:
        hide_stale()
        return false
    if height_m!=_source_height or volume!=_source_volume:
        _source_quads=_water(_source_water,_source_cells,height_m,volume,_source_stride)
    _source_height=height_m
    _source_volume=volume
    visible=true
    return true

func diagnostics() -> Dictionary:
    var count := 0
    var first := Vector3.ZERO
    if is_instance_valid(_markers):
        count = _markers.multimesh.visible_instance_count
        if count>0:
            first = _markers.multimesh.get_instance_transform(0).origin
    return {"visible":visible,"source_quads":_source_quads,"destination_quads":_destination_quads,
        "source_height_m":_source_height,"destination_height_m":_destination_height,
        "route_points":_trace.size(),"packets":count,"packet_ml":_packet_volume,"first_packet":first}
