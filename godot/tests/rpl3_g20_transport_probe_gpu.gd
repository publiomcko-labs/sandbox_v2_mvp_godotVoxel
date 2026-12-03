extends "res://tests/rpl2_gpu_smoke.gd"
# Diagnostic-only replay: inherited edits, time budget, flow gates and ledger.
# Read the same revisioned SDF used by the solver, never change fluid/terrain.
var last_witness_time:float=-100.0
func _clearance(pos:Vector3,axes:Vector3,revision:int)->Dictionary:
    var a:float=axes.x
    var b:float=axes.y
    var c:float=axes.z
    var offsets:Array[Vector3]=[Vector3.ZERO,Vector3(a,0,0),Vector3(-a,0,0),
        Vector3(0,b,0),Vector3(0,-b,0),Vector3(0,0,c),Vector3(0,0,-c),
        Vector3(a*.7,b*.7,0),Vector3(-a*.7,b*.7,0),
        Vector3(a*.7,-b*.7,0),Vector3(-a*.7,-b*.7,0),
        Vector3(0,-b*.7,c*.7),Vector3(0,-b*.7,-c*.7),
        Vector3(a*.70710678,0,c*.70710678),Vector3(-a*.70710678,0,c*.70710678),
        Vector3(a*.70710678,0,-c*.70710678),Vector3(-a*.70710678,0,-c*.70710678)]
    var min_sdf:float=INF
    var min_point:Vector3=pos
    var unknown:int=0
    for offset:Vector3 in offsets:
        var at:Vector3=pos+offset
        var q:Dictionary=_probe(at)
        if q.is_empty() or int(q.get("revision",-1))!=revision:
            unknown+=1
            continue
        var v:float=float(q["sdf"])
        if v<min_sdf:
            min_sdf=v
            min_point=at
    return {"min_sdf":min_sdf if min_sdf!=INF else null,"point":min_point,"unknown":unknown}
func _normal(at:Vector3,revision:int)->Variant:
    var n:Vector3=Vector3.ZERO
    for i:int in range(3):
        var delta:Vector3=Vector3.ZERO
        delta[i]=0.04
        var p:Dictionary=_probe(at+delta)
        var m:Dictionary=_probe(at-delta)
        if p.is_empty() or m.is_empty() or int(p.get("revision",-1))!=revision or int(m.get("revision",-1))!=revision:
            return null
        n[i]=float(p["sdf"])-float(m["sdf"])
    return n.normalized()
func _inspect(s:Dictionary)->void:
    super._inspect(s)
    var sim:float=float(s.get("g20_simulated_seconds",0.0))
    if sim<35.0 or sim-last_witness_time<8.0 or runtime.last_revision<93:
        return
    if not report.has("g20_transport_witnesses"):
        report["g20_transport_witnesses"]=[]
    if report["g20_transport_witnesses"].size()>=5:
        return
    var rows:Array=[]
    var revision:int=runtime.last_revision
    for p:Dictionary in s.get("parcels",[]):
        var pos:Vector3=p.get("position",Vector3.ZERO)
        var axes:Vector3=p.get("half_axes",Vector3.ZERO)
        if pos.x<118.5 or pos.x>124.0 or absf(pos.z-27.0)>2.0 or int(p.get("litres",0))<400:
            continue
        if rows.size()>=10:
            break
        var body:Dictionary=_clearance(pos,axes,revision)
        var below:Vector3=pos-Vector3(0,axes.y+0.022,0)
        var q:Dictionary=_probe(below)
        var cuts:Array=[]
        # Test the actual current equal-share in-place cut endpoints and
        # intermediate positions; no hypothetical child is ever created.
        var share:float=floorf(float(p["litres"])*0.5)/float(p["litres"])
        for axis:int in [0,2,1]:
            var lo:Vector3=axes
            var hi:Vector3=axes
            lo[axis]*=share
            hi[axis]*=1.0-share
            var lp:Vector3=pos
            var hp:Vector3=pos
            lp[axis]-=axes[axis]-lo[axis]
            hp[axis]+=axes[axis]-hi[axis]
            cuts.append({"axis":axis,"lo":_clearance(lp,lo,revision),
                "hi":_clearance(hp,hi,revision),
                "mid_lo":_clearance((lp+pos)*.5,(lo+axes)*.5,revision),
                "mid_hi":_clearance((hp+pos)*.5,(hi+axes)*.5,revision)})
        rows.append({"parcel":p,"body":body,"underside_sdf":q.get("sdf",null),
            "underside_normal":_normal(below,revision),
            "closest_body_normal":_normal(body["point"],revision),
            "down":_clearance(pos+Vector3(0,-.024525,0),axes,revision),
            "forward_x":_clearance(pos+Vector3(.02,0,0),axes,revision),
            "forward_down":_clearance(pos+Vector3(.02,-.01,0),axes,revision),
            "cuts":cuts})
    if rows.is_empty():
        return
    last_witness_time=sim
    var profile:Array=[]
    for ix:int in range(23):
        var x:float=118.5+float(ix)*.25
        var samples:Array=[]
        for iy:int in range(20):
            var y:float=-1.5+float(iy)*.25
            var q:Dictionary=_probe(Vector3(x,y,27))
            samples.append(q.get("sdf",null))
        profile.append({"x":x,"y0":-1.5,"dy":.25,"z":27,"sdf":samples})
    report["g20_transport_witnesses"].append({"sim_s":sim,"revision":revision,
        "player":player.global_position,"basins":s.get("basins",[]),"rows":rows,
        "profile":profile,"ledger_exact":s.get("ledger_exact",false)})
    print("G20_TRANSPORT_WITNESS sim=",sim," parcels=",rows.size())
