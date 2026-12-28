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
var search_visible:=true
var xray:=true
var _first_deliveries: Dictionary={}
var _route_lengths: Array[PackedFloat64Array]=[]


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

func _label(at: Vector3,caption: String,color: Color) -> Label3D:
    var label:=Label3D.new()
    label.position=at
    label.text=caption
    label.modulate=color
    label.billboard=BaseMaterial3D.BILLBOARD_ENABLED
    label.font_size=36
    label.pixel_size=0.008
    label.no_depth_test=xray
    terrain.add_child(label)
    return label

func _mouth_visuals(id: int) -> void:
    var n:=nodes[id]
    for mark in n.marks:
        mark.queue_free()
    n.marks.clear()
    var measured: bool=not n.base
    var sections: Array=n.sections if measured else n.mouths
    for j in sections.size():
        var section: Dictionary=sections[j]
        if section.has("alias_of"):
            continue
        var at: Vector3=section.get("anchor",section.get("position",Vector3.INF))
        if not at.is_finite():
            continue
        var color:=Color(1.0,0.24,0.7) if measured else Color(1.0,0.58,0.09)
        var mark:=_mesh(color)
        mark.material_override.no_depth_test=xray
        var sphere:=SphereMesh.new()
        sphere.radius=0.15
        sphere.height=0.3
        mark.mesh=sphere
        mark.position=at+Vector3.UP*0.15
        n.marks.append(mark)
        var label:=_label(at+Vector3.UP*0.55,"B%d boca %d | %s"%[id+1,j+1,"medida" if measured else "candidata"],color)
        n.marks.append(label)
        # Draw the actual retained native cross-section, not a guessed rectangle.
        var faces: PackedFloat64Array=section.get("native_faces",PackedFloat64Array())
        if measured and not faces.is_empty() and faces.size()%7==0:
            var normal: Vector2=section.normal
            var triangles:=PackedVector3Array()
            for k in range(0,faces.size(),7):
                for v in 3:
                    var u:=faces[k+2*v]
                    triangles.append(Vector3(at.x+normal.x*u,faces[k+2*v+1],at.z+normal.y*u))
            var arrays: Array=[]
            arrays.resize(Mesh.ARRAY_MAX)
            arrays[Mesh.ARRAY_VERTEX]=triangles
            var cut:=ArrayMesh.new()
            cut.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays)
            var panel:=_mesh(Color(1.0,0.24,0.7,0.55))
            panel.material_override.transparency=BaseMaterial3D.TRANSPARENCY_ALPHA
            panel.material_override.no_depth_test=xray
            panel.mesh=cut
            n.marks.append(panel)
    print("HYD_LAB AUTO_MOUTH_VISUAL PASS basin=",id+1," measured=",measured," objects=",n.marks.size())

func retain_preview(id: int,view: Node3D) -> bool:
    # Transfer ownership of the FINAL DOM view before the lab discards the
    # transient candidate. The preview has no water accounting authority.
    if id<0 or id>=nodes.size() or not is_instance_valid(view) or view.top_count<=0 or view.is_queued_for_deletion() or is_instance_valid(nodes[id].preview):
        return false
    nodes[id].preview=view
    view.set_search_visible(search_visible)
    view.set_xray(xray)
    print("HYD_LAB AUTO_BASIN_VISUAL PASS basin=",id+1," shell_vertices=",view.shell_count," top_vertices=",view.top_count," stock_ml=",ledger.stocks[id]," visible=",search_visible)
    return true

func set_search_visible(enabled: bool) -> void:
    search_visible=enabled
    for n in nodes:
        if is_instance_valid(n.preview):
            n.preview.set_search_visible(enabled)

func set_xray(enabled: bool) -> void:
    xray=enabled
    for n in nodes:
        if is_instance_valid(n.preview):
            n.preview.set_xray(enabled)
        n.label.no_depth_test=enabled
        for mark in n.marks:
            if mark is Label3D:
                mark.no_depth_test=enabled
            else:
                mark.material_override.no_depth_test=enabled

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
    nodes.append({"model":model,"base":true,"control":ctl,"sections":[],"routes":[],"mouths":mouths.duplicate(true),"surface":_mesh(STORAGE.CURRENT_COLOR),"render_head":NAN,"render_stock":-1,"ready_count":0,"small_retry":false,"extension_failed":false,"fault":"","history_models":[model],"preview":null,"marks":[],"rest":rest,"label":_label(rest+Vector3.UP*1.0,"Bacia %d | %s"%[id+1,"vazia" if initial==0 else "origem"],Color(0.4,0.85,1.0))})
    nodes[id].surface.visible=false
    _mouth_visuals(id)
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
            ports[key]={"state":"UNSEEN","queued_tick":ledger.tick}
            print("HYD_LAB AUTO_DISCOVERY_QUEUED basin=",id+1," port=",j+1," tick=",ledger.tick," stock_ml=",ledger.stocks[id]," source_on=",source_on)
    _mouth_visuals(id)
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
    # Breadth-first by admission order, lowest validated sill first within
    # each basin. A dry receiver can discover its own mouths with source OFF.
    # One ordered native job in flight; no volume/forecast launch gate.
    var best:=Vector2i(-1,-1)
    var priority:=INF
    for key: Vector2i in ports:
        if ports[key].state!="UNSEEN":
            continue
        var sill:=float(nodes[key.x].sections[key.y].control_m)
        if not is_finite(sill):
            continue
        if best.x<0 or key.x<best.x or (key.x==best.x and (sill<priority or (sill==priority and key.y<best.y))):
            best=key
            priority=sill
    return best

func started(key: Vector2i) -> void:
    ports[key].state="SCOUT"
    var h:=ledger.level(key.x)
    var sill:=float(nodes[key.x].sections[key.y].control_m)
    if h<sill:
        prelaunches+=1
    print("HYD_LAB AUTO_SCOUT_TRIGGER basin=",key.x+1," port=",key.y+1," head_m=",h," sill_m=",sill," before_spill=",h<sill," tick=",ledger.tick," policy=EAGER"," stock_ml=",ledger.stocks[key.x]," source_on=",source_on," queued_tick=",ports[key].get("queued_tick",ledger.tick))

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
    var cumulative:=PackedFloat64Array([0.0])
    for i in range(1,path.size()):
        length+=path[i-1].distance_to(path[i])
        cumulative.append(length)
    if length<=0.0:
        return false
    # Provisional advective delay at 1m/s. Scout frame/CPU speed is not
    # hydraulic speed; no pressure propagation inferred from this delay.
    var delay:=maxi(1,ceili(length/NETWORK.DT))
    var edge:=ledger.add_link(key.x,b,key.y,float(s.control_m),delay,false,{"section":s.duplicate(true),"route":path.duplicate(),"revision":revision,"generation":generation})
    if edge<0:
        return false
    _route_lengths.append(cumulative)
    ports[key]={"state":"LINKED","edge":edge}
    if reused:
        returned_receivers+=1
    print("HYD_LAB AUTO_LINK PASS edge=",edge+1," from=",key.x+1," to=",b+1," port=",key.y+1," existing=",reused," delay_ticks=",delay)
    print("HYD_LAB AUTO_RECEIVER_WAITING basin=",b+1," stock_ml=",ledger.stocks[b]," edge=",edge+1," delay_s=",delay*NETWORK.DT)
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
    for i in ledger.links.size():
        var e:=ledger.links[i]
        if int(e.delivered_ml)>0 and not _first_deliveries.has(i):
            _first_deliveries[i]=true
            print("HYD_LAB AUTO_FIRST_DELIVERY PASS edge=",i+1," from=",e.a+1," to=",e.b+1," delivered_ml=",e.delivered_ml," receiver_stock_ml=",ledger.stocks[e.b]," tick=",ledger.tick)
    for i in range(_history_seen,ledger.history.size()):
        var event: Dictionary=ledger.history[i]
        print("HYD_LAB AUTO_",event.kind," PASS event=",event.id," members=",event.members," edge=",event.edge+1," head_m=",event.head_m," stock_ml=",event.stock_ml," conserved=",ledger.conserved())
    _history_seen=ledger.history.size()
    _reciprocal_links()
    return true

func status_line() -> String:
    var dry:=0
    var queued:=0
    var scouting:=0
    var first_due: int=-1
    for stock in ledger.stocks:
        if stock==0:
            dry+=1
    for key: Vector2i in ports:
        if ports[key].state=="UNSEEN":
            queued+=1
        elif ports[key].state=="SCOUT":
            scouting+=1
    for packet in ledger.packets:
        if first_due<0 or int(packet.due)<first_due:
            first_due=int(packet.due)
    var eta:="sem pacotes" if first_due<0 else "proxima chegada em %.1f s sim."%[maxi(0,first_due-ledger.tick)*NETWORK.DT]
    return "%d bacias (%d vazias) | %d bocas na fila, %d Scout | %s"%[nodes.size(),dry,queued,scouting,eta]

func _inflight_spans() -> Dictionary:
    # Each packet occupies one tick of visual travel. Keep gaps; don't paint
    # a complete downstream stream at the instant of first emission.
    var spans: Dictionary={}
    for packet in ledger.packets:
        var i:=int(packet.edge)
        var delay:=maxi(1,int(ledger.links[i].delay))
        var width:=1.0/float(delay)
        var start:=clampf(1.0-float(int(packet.due)-ledger.tick)/float(delay),0.0,1.0-width)
        if not spans.has(i):
            spans[i]=[]
        spans[i].append(Vector2(start,minf(1.0,start+width)))
    for i in spans:
        spans[i].sort_custom(func(a: Vector2,b: Vector2)->bool: return a.x<b.x)
        var merged: Array[Vector2]=[]
        for span: Vector2 in spans[i]:
            if not merged.is_empty() and span.x<=merged[-1].y+0.000001:
                merged[-1].y=maxf(merged[-1].y,span.y)
            else:
                merged.append(span)
        spans[i]=merged
    return spans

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
        n.label.text="Bacia %d | %s"%[i+1,"vazia, pronta" if ledger.stocks[i]==0 else "%.3f L"%[ledger.stocks[i]/1000.0]]
        n.label.position=Vector3(n.rest.x,maxf(n.rest.y,h)+0.8,n.rest.z)
    # The blue segments are an indication of actual in-flight ledger
    # packets along the observed route, not a second water account.
    while _streams.size()<ledger.links.size():
        _streams.append(_mesh(Color(0.04,0.34,0.91)))
    var active:=_inflight_spans()
    for i in ledger.links.size():
        var e:=ledger.links[i]
        var node:=_streams[i]
        var show_flow: bool=not e.internal and not e.reciprocal and active.has(i)
        if show_flow:
            var path: PackedVector3Array=e.receipt.route
            var lengths:=_route_lengths[i]
            var total:=lengths[-1]
            var spans: Array=active[i]
            var mesh:=ImmediateMesh.new()
            mesh.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
            var width:=clampf(sqrt(absf(float(e.q_lps))/100.0)*0.12,0.025,0.3)
            var stride:=maxi(1,ceili(float(path.size())/1000.0))
            var drawn:=false
            var cursor:=0
            for k in range(0,path.size()-1,stride):
                var next:=mini(k+stride,path.size()-1)
                var lo:=lengths[k]/total
                var hi:=lengths[next]/total
                if hi<=lo:
                    continue
                while cursor<spans.size() and spans[cursor].y<=lo:
                    cursor+=1
                if cursor>=spans.size():
                    break
                var j:=cursor
                while j<spans.size() and spans[j].x<hi:
                    var span: Vector2=spans[j]
                    var a:=path[k].lerp(path[next],(maxf(lo,span.x)-lo)/(hi-lo))+Vector3.UP*0.03
                    var b:=path[k].lerp(path[next],(minf(hi,span.y)-lo)/(hi-lo))+Vector3.UP*0.03
                    var dir:=Vector3(b.x-a.x,0,b.z-a.z)
                    if dir.length_squared()>=0.0000001:
                        var side:=dir.normalized().cross(Vector3.UP)*width
                        drawn=true
                        for v in [a-side,b-side,a+side,a+side,b-side,b+side]:
                            mesh.surface_add_vertex(v)
                    j+=1
            if drawn:
                mesh.surface_end()
                node.mesh=mesh
            else:
                show_flow=false
        node.visible=show_flow
    return true

func close() -> void:
    for n in nodes:
        for visual in [n.surface,n.preview,n.label]+n.marks:
            if is_instance_valid(visual) and not visual.is_queued_for_deletion():
                visual.queue_free()
    for n in _streams:
        if is_instance_valid(n):
            n.queue_free()
