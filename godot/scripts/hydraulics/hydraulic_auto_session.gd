extends RefCounted
# Adapter between existing native variable control volumes and a single
# network ledger. All geometry remains provisional; no production writes.
const NETWORK=preload("res://scripts/hydraulics/hydraulic_auto_network.gd")
const VARIABLE=preload("res://scripts/hydraulics/hydraulic_variable_discharge.gd")
const INTERFACE=preload("res://scripts/hydraulics/hydraulic_auto_interface.gd")
const OVERFLOW=preload("res://scripts/hydraulics/hydraulic_overflow_launch.gd")
const STORAGE=preload("res://scripts/hydraulics/hydraulic_storage_control.gd")
var ledger:=NETWORK.new()
var nodes: Array[Dictionary]=[]
var ports: Dictionary={}
var revision: int
var generation: int
var geo: RefCounted
var terrain: Node3D
var source_on:=false
var source_lps:=1000.0
var speed:=1
var fault:=""
var _cursor:=0
var _history_seen:=0
var _streams: Array[MeshInstance3D]=[]
var prelaunches:=0
var returned_receivers:=0

func _init(g: RefCounted,t: Node3D,r: int,gen: int) -> void:
    geo=g
    terrain=t
    revision=r
    generation=gen

func current() -> bool:
    return is_instance_valid(geo) and geo.revision==revision and geo._generation_matches(generation)

func _disjoint(model: RefCounted,except: int=-1) -> bool:
    if not is_instance_valid(model):
        return false
    for i in nodes.size():
        if i!=except and model.water_overlaps(nodes[i].model):
            return false
    return true

func _mesh(color: Color) -> MeshInstance3D:
    var m:=MeshInstance3D.new()
    var mat:=StandardMaterial3D.new()
    mat.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
    mat.cull_mode=BaseMaterial3D.CULL_DISABLED
    mat.albedo_color=color
    m.material_override=mat
    terrain.add_child(m)
    return m

func admit(model: RefCounted,mouths: Array[Dictionary],rest: Vector3) -> int:
    if not current() or not _disjoint(model) or not model.water_contains(revision,generation,rest):
        return -1
    var base: Dictionary=model.storage_profile(revision,generation)
    if not STORAGE.valid(base) or base.get("partitioned_water",false):
        return -1
    var initial:=roundi(float(base.capacity_ml)*0.85) if nodes.is_empty() else 0
    var id:=ledger.add_basin(base,initial)
    if id<0:
        return -1
    var ctl:=VARIABLE.new()
    ctl.open(geo,base,mouths,rest,initial,model)
    nodes.append({"model":model,"base":true,"control":ctl,"sections":[],"routes":[],"mouths":mouths.duplicate(true),"surface":_mesh(STORAGE.CURRENT_COLOR),"render_head":NAN,"render_stock":-1,"ready_count":0,"small_retry":false,"extension_failed":false,"fault":"","history_models":[model]})
    nodes[id].surface.visible=false
    print("HYD_LAB AUTO_BASIN PASS id=",id+1," base_ml=",base.capacity_ml," initial_ml=",initial," mouths=",mouths.size()," conserved=",ledger.conserved())
    return id

func receiver_at(rest: Vector3) -> int:
    var found:=-1
    for i in nodes.size():
        if nodes[i].model.water_contains(revision,generation,rest):
            if found>=0:
                return -2
            found=i
    return found

func _compatible(id: int,sections: Array[Dictionary]) -> bool:
    # A pending or linked canonical outlet must retain identity on extension.
    var n:=nodes[id]
    for key: Vector2i in ports:
        if key.x!=id:
            continue
        if key.y>=sections.size() or sections[key.y].has("alias_of"):
            return false
        var old: Dictionary=n.sections[key.y]
        var next: Dictionary=sections[key.y]
        if old.anchor!=next.anchor or old.forward!=next.forward or absf(float(old.control_m)-float(next.control_m))>0.0001:
            return false
        if ports[key].has("edge") and ledger.links[int(ports[key].edge)].reciprocal:
            return false # reciprocal geometry must be revalidated together
    return true

func _publish(id: int) -> bool:
    var n:=nodes[id]
    var c: RefCounted=n.control
    if not _disjoint(c.model,id) or not _compatible(id,c.sections) or not ledger.replace_profile(id,c.profile):
        n.fault="CONTROL_OVERLAP_OR_PORT_TOPOLOGY"
        n.extension_failed=true
        return false
    n.model=c.model
    n.history_models.append(c.model)
    n.base=false
    n.sections=c.sections.duplicate(true)
    n.routes=c.routes.duplicate(true)
    n.ready_count=c.ready_count
    n.render_head=NAN
    n.fault=""
    for j in n.sections.size():
        if n.sections[j].has("alias_of"):
            continue
        var key:=Vector2i(id,j)
        if not ports.has(key):
            ports[key]={"state":"UNSEEN"}
    print("HYD_LAB AUTO_CONTROL PASS basin=",id+1," cap_m=",float(c.profile.ceiling_ticks)/16.0," ports=",c.distinct_cuts()," stock_ml=",ledger.stocks[id])
    _reciprocal_links()
    return true

func work() -> void:
    if not current() or nodes.is_empty():
        return
    # One bounded geometry dispatch per frame. Source and receiver ticks do
    # not wait for unrelated mouth measurement.
    for k in nodes.size():
        var i:=(_cursor+k)%nodes.size()
        var n:=nodes[i]
        var c: RefCounted=n.control
        if n.extension_failed:
            continue
        c.stock_ml=ledger.stocks[i]
        if c.status in ["PORTS","ROUTE","GEOMETRY"]:
            c.work()
            _cursor=(i+1)%nodes.size()
            if c.status=="READY" and c.ready_count!=n.ready_count:
                _publish(i)
            return
        if c.status=="READY" and c.ready_count!=n.ready_count:
            _publish(i)
            return
        if c.status in ["BASE_ONLY","INCONCLUSIVE"]:
            # A broad bank at +0.5m need not prevent a measured lower head.
            # Retain the last accepted control; try a smaller initial band
            # once. Never guess a width or extrapolate outside observation.
            if n.base and not n.small_retry and c.jobs.size()>0 and c._requested>int(c._base.ceiling_ticks)+3:
                n.small_retry=true
                var lower: int=int(c._base.ceiling_ticks)+3
                c._request(lower)
                print("HYD_LAB AUTO_BANK_RETRY basin=",i+1," limit_ticks=",lower)
                return
            if n.fault!=c.reason:
                n.fault=c.reason
                print("HYD_LAB AUTO_CONTROL_PENDING basin=",i+1," reason=",n.fault," stock_ml=",ledger.stocks[i])
            continue
        if c.status=="READY" and ledger.members(i).size()==1 and ledger.level(i)>=float(ledger.profiles[i].ceiling_ticks)/16.0-0.015 and ledger.stocks[i]>0:
            c.expand()
            _cursor=(i+1)%nodes.size()
            return

func plans(key: Vector2i) -> Array[Dictionary]:
    var n:=nodes[key.x]
    var section: Dictionary=n.sections[key.y]
    var path: PackedVector3Array=n.routes[key.y]
    if path.size()<4:
        return []
    var k:=int(section.get("route_outlet_index",0))
    if k<1 or k>=path.size()-1:
        return []
    # Use the validated measured local path, not a fixture direction.
    var mouth: Dictionary=n.mouths[key.y].duplicate(true)
    mouth.position=path[k]
    mouth.approach=path[0]
    mouth.downstream=path[-1]
    mouth.launch_path=path.slice(k)
    mouth.upstream_contact=false
    return OVERFLOW.plans(mouth)

func candidate() -> Vector2i:
    var best:=Vector2i(-1,-1)
    var priority:=INF
    for key: Vector2i in ports:
        if ports[key].state!="UNSEEN":
            continue
        var n:=nodes[key.x]
        var section: Dictionary=n.sections[key.y]
        var sill:=float(section.control_m)
        if not is_finite(sill):
            continue
        var own:=ledger.members(key.x)
        var net:=source_lps if source_on and own.has(0) else 0.0
        for e in ledger.links:
            if own.has(int(e.a)) and not own.has(int(e.b)):
                net-=float(e.q_lps)
            elif own.has(int(e.b)) and not own.has(int(e.a)):
                net+=float(e.q_lps)
        var h:=ledger.level(key.x)
        if ledger.due_before_spill(key.x,sill,net,30.0*speed) and sill-h<priority:
            best=key
            priority=sill-h
    return best

func started(key: Vector2i) -> void:
    ports[key].state="SCOUT"
    var h:=ledger.level(key.x)
    var sill:=float(nodes[key.x].sections[key.y].control_m)
    if h<sill:
        prelaunches+=1
    print("HYD_LAB AUTO_SCOUT_TRIGGER basin=",key.x+1," port=",key.y+1," head_m=",h," sill_m=",sill," before_spill=",h<sill," tick=",ledger.tick)

func reject(key: Vector2i,reason: String) -> void:
    if ports.has(key):
        ports[key].state="BLOCKED"
        ports[key].reason=reason
    print("HYD_LAB AUTO_ROUTE_PENDING port=",key," reason=",reason," conserved=",ledger.conserved())

func connect_receiver(key: Vector2i,b: int,path: PackedVector3Array,reused: bool) -> bool:
    if not ports.has(key) or ports[key].state!="SCOUT" or key.x==b or b<0 or b>=nodes.size() or path.size()<2:
        return false
    var s: Dictionary=nodes[key.x].sections[key.y]
    var length:=0.0
    for i in range(1,path.size()):
        length+=path[i-1].distance_to(path[i])
    if length<=0.0:
        return false
    # Provisional advective delay at 1m/s. Scout frame/CPU speed is not
    # hydraulic speed; no pressure propagation inferred from this delay.
    var delay:=maxi(1,ceili(length/NETWORK.DT))
    var edge:=ledger.add_link(key.x,b,key.y,float(s.control_m),delay,false,{"section":s.duplicate(true),"route":path.duplicate(),"revision":revision,"generation":generation})
    if edge<0:
        return false
    ports[key]={"state":"LINKED","edge":edge}
    if reused:
        returned_receivers+=1
    print("HYD_LAB AUTO_LINK PASS edge=",edge+1," from=",key.x+1," to=",b+1," port=",key.y+1," existing=",reused," delay_ticks=",delay)
    _reciprocal_links()
    return true

func _reciprocal_links() -> void:
    # Match only independently observed opposite native faces on the same
    # plane. Unknown/coincident wet footprints are not merge authority.
    for i in ledger.links.size():
        var e: Dictionary=ledger.links[i]
        if e.reciprocal:
            continue
        var pending:=false
        for packet in ledger.packets:
            pending=pending or packet.edge==i
        var a: Dictionary=nodes[e.a].sections[e.port]
        var b:=nodes[e.b]
        for j in b.sections.size():
            var key:=Vector2i(e.b,j)
            if not ports.has(key) or ports[key].state not in ["UNSEEN","RECIPROCAL_PENDING"]:
                continue
            if INTERFACE.reciprocal(a,b.sections[j]):
                if pending:
                    e.reciprocal_pending=true
                    ports[key]={"state":"RECIPROCAL_PENDING","edge":i}
                    break
                e.erase("reciprocal_pending")
                e.reciprocal=true
                e.delay=0
                e.receipt.reciprocal_section=b.sections[j].duplicate(true)
                ports[key]={"state":"LINKED","edge":i}
                print("HYD_LAB AUTO_RECIPROCAL PASS edge=",i+1," receiver_port=",j+1)
                break

func step() -> bool:
    if not current() or not fault.is_empty():
        return false
    var rates:=PackedFloat64Array()
    for e in ledger.links:
        var s: Dictionary=nodes[e.a].sections[e.port]
        var a:=ledger.level(e.a)
        var b:=ledger.level(e.b)
        var q:=0.0
        if not e.internal and e.reciprocal:
            q=INTERFACE.local_rate(s,a,b)
        elif not e.internal and not e.get("reciprocal_pending",false) and b<float(e.sill):
            q=float(VARIABLE.port_rate(s,a).get("free_lps",0.0))
        rates.append(q)
    if not ledger.step(0,source_lps if source_on else 0.0,rates):
        fault="LEDGER"
        return false
    for i in range(_history_seen,ledger.history.size()):
        var event: Dictionary=ledger.history[i]
        print("HYD_LAB AUTO_",event.kind," PASS event=",event.id," members=",event.members," edge=",event.edge+1," head_m=",event.head_m," stock_ml=",event.stock_ml," conserved=",ledger.conserved())
    _history_seen=ledger.history.size()
    _reciprocal_links()
    return true

func draw() -> bool:
    for i in nodes.size():
        var n:=nodes[i]
        var h:=ledger.level(i)
        if n.render_head==h and n.render_stock==ledger.stocks[i]:
            continue
        var vertices:=PackedVector3Array()
        if ledger.stocks[i]>0:
            var section: Dictionary=n.model.storage_section(revision,generation,h) if n.base else n.model.water_section(revision,generation,h)
            if section.get("status") not in ["OBSERVED_STORAGE_SECTION","OBSERVED_WATER_SECTION"]:
                return false
            vertices=section.get("vertices",PackedVector3Array())
        if not STORAGE.commit_surface(n.surface,vertices,ledger.stocks[i]):
            return false
        n.render_head=h
        n.render_stock=ledger.stocks[i]
    # Draw only accounted routes with flow/transit; the polyline ribbon is
    # a visual proxy, not another water account.
    while _streams.size()<ledger.links.size():
        _streams.append(_mesh(Color(0.04,0.34,0.91)))
    var active: Dictionary={}
    for packet in ledger.packets:
        active[packet.edge]=true
    for i in ledger.links.size():
        var e:=ledger.links[i]
        var node:=_streams[i]
        var show_flow: bool=not e.internal and (absf(float(e.q_lps))>0.0 or active.has(i))
        if show_flow and not e.reciprocal:
            var path: PackedVector3Array=e.receipt.route
            var mesh:=ImmediateMesh.new()
            mesh.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
            var width:=clampf(sqrt(absf(float(e.q_lps))/100.0)*0.12,0.025,0.3)
            var stride:=maxi(1,ceili(float(path.size())/1000.0))
            var drawn:=false
            for k in range(0,path.size()-1,stride):
                var a:=path[k]+Vector3.UP*0.03
                var b:=path[mini(k+stride,path.size()-1)]+Vector3.UP*0.03
                var dir:=Vector3(b.x-a.x,0,b.z-a.z)
                if dir.length_squared()<0.0000001:
                    continue
                var side:=dir.normalized().cross(Vector3.UP)*width
                drawn=true
                for v in [a-side,b-side,a+side,a+side,b-side,b+side]:
                    mesh.surface_add_vertex(v)
            if drawn:
                mesh.surface_end()
                node.mesh=mesh
            else:
                show_flow=false
        node.visible=show_flow and not e.reciprocal
    return true

func close() -> void:
    for n in nodes:
        if is_instance_valid(n.surface):
            n.surface.queue_free()
    for n in _streams:
        if is_instance_valid(n):
            n.queue_free()
