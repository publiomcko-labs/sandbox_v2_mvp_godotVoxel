extends RefCounted
# Provisional one-account finite volume. Curve comes from native retained
# connected geometry. No water is created/deleted by a geometry revision.
const RATING:=preload("res://scripts/hydraulics/hydraulic_mouth_rating.gd")
const LIMIT_ML:=1000000000000
const ENVELOPE_SAMPLE_BUDGET:=262144 # same native implicit_root_limit
var profile: Dictionary={}
var stock_ml:=0
var input_ml:=0
var export_ml:=0
var _in_remainder:=0.0
var _out_remainder:=0.0
var ticks:=0

# The last sample alone may have a measured fractional height. Keep the
# legacy integer index and all lower samples unchanged.
static func cap_m(p: Dictionary) -> float:
    return float(p.get("ceiling_m",float(p.get("ceiling_ticks",0))/16.0))

static func valid_cap(p: Dictionary) -> bool:
    var tick:=int(p.get("ceiling_ticks",0))
    var h:=cap_m(p)
    return is_finite(h) and h>float(tick-1)/16.0 and h<=float(tick)/16.0

static func sample_height(p: Dictionary,i: int) -> float:
    return cap_m(p) if int(p.floor_ticks)+i==int(p.ceiling_ticks) else float(int(p.floor_ticks)+i)/16.0

static func sample_coordinate(p: Dictionary,h: float) -> float:
    var last:=int(p.ceiling_ticks)-int(p.floor_ticks)
    var penultimate:=float(int(p.ceiling_ticks)-1)/16.0
    if h>=penultimate:
        return float(last-1)+clampf((h-penultimate)/(cap_m(p)-penultimate),0.0,1.0)
    return clampf(h*16.0-float(p.floor_ticks),0.0,float(last))

static func valid(p: Dictionary) -> bool:
    if p.get("status")!="OBSERVED_STORAGE" or p.get("authorized",true) or p.get("certified",true):
        return false
    var samples: PackedInt64Array=p.get("capacity_samples_ml",PackedInt64Array())
    # Match the native envelope/height contract, including newly observed
    # lower slabs. No fixed 32 m height cap in the editable storage model.
    var origin: Vector3i=p.get("origin",Vector3i.ZERO)
    var size: Vector3i=p.get("size",Vector3i.ZERO)
    if mini(size.x,mini(size.y,size.z))<2 or maxi(size.x,maxi(size.y,size.z))>ENVELOPE_SAMPLE_BUDGET:
        return false
    if int(size.x)*int(size.y)*int(size.z)>ENVELOPE_SAMPLE_BUDGET:
        return false
    var floor_tick:=int(p.get("floor_ticks",0))
    var ceiling_tick:=int(p.get("ceiling_ticks",0))
    if not valid_cap(p) or (cap_m(p)!=float(ceiling_tick)/16.0 and not p.get("partitioned_control",false)):
        return false
    if floor_tick<int(origin.y)*16 or ceiling_tick>(int(origin.y)+int(size.y)-1)*16:
        return false
    if samples.size()<2 or ceiling_tick-floor_tick+1!=samples.size() or samples[0]!=0 or samples[-1]!=p.get("capacity_ml",-1) or samples[-1]<=0 or samples[-1]>LIMIT_ML:
        return false
    for i in range(1,samples.size()):
        if samples[i]<samples[i-1]:
            return false
    if p.get("partitioned_water",false):
        var stocks: PackedInt64Array=p.get("pool_stock_ml",PackedInt64Array())
        var levels: PackedFloat64Array=p.get("pool_levels_m",PackedFloat64Array())
        if stocks.size()!=levels.size() or stocks.is_empty():
            return false
        var total:=0
        var lowest:=INF
        for i in stocks.size():
            if stocks[i]<=0 or not is_finite(levels[i]) or levels[i]<float(p.floor_ticks)/16.0 or levels[i]>cap_m(p):
                return false
            total+=stocks[i]
            lowest=minf(lowest,levels[i])
        if total!=p.get("partition_stock_ml",-1) or total>int(p.capacity_ml) or lowest!=p.get("primary_level_m"):
            return false
    return true

func partitioned() -> bool:
    return profile.get("partitioned_water",false)

func open(p: Dictionary,initial_ml: int) -> bool:
    if not profile.is_empty() or not valid(p) or p.get("partitioned_water",false) or initial_ml<0 or initial_ml>int(p.capacity_ml):
        return false
    profile=p.duplicate(true)
    stock_ml=initial_ml
    input_ml=initial_ml
    return true

func rebind(p: Dictionary) -> bool:
    if profile.is_empty() or not valid(p) or p.get("revision")!=int(profile.revision)+1 or p.get("generation")!=profile.generation:
        return false
    if p.get("partitioned_water",false) and p.get("partition_stock_ml",-1)!=stock_ml:
        return false
    if partitioned() and not p.get("partitioned_water",false):
        return false
    profile=p.duplicate(true)
    return true

func excess_ml() -> int:
    return maxi(0,stock_ml-int(profile.get("capacity_ml",0)))

func level() -> float:
    if profile.is_empty():
        return NAN
    if partitioned():
        return float(profile.primary_level_m)
    var curve: PackedInt64Array=profile.capacity_samples_ml
    var v:=mini(stock_ml,curve[-1])
    if v==curve[-1]:
        return cap_m(profile)
    var lo:=0
    var hi:=curve.size()-1
    while lo<hi:
        var mid:=lo+((hi-lo)>>1)
        if curve[mid]<v:
            lo=mid+1
        else:
            hi=mid
    if lo==0 or curve[lo]==v:
        return sample_height(profile,lo)
    return lerpf(sample_height(profile,lo-1),sample_height(profile,lo),float(v-curve[lo-1])/float(curve[lo]-curve[lo-1]))

# Explicit 100 ms tick, integer mL accounting; fractional rates retain
# their remainders. Outflow is bounded by physically available mass.
# Above observed curve limit retain excess and freeze (never truncate).
func step(input_lps: float,out_lps: float) -> bool:
    if profile.is_empty() or partitioned() or excess_ml()>0 or not is_finite(input_lps) or not is_finite(out_lps) or input_lps<0.0 or out_lps<0.0 or maxf(input_lps,out_lps)>1000000.0:
        return false
    var inc:=input_lps*100.0+_in_remainder
    var out:=out_lps*100.0+_out_remainder
    var add:=floori(inc)
    var take:=mini(stock_ml,floori(out))
    if input_ml>LIMIT_ML-add or stock_ml>LIMIT_ML-add:
        return false
    _in_remainder=inc-float(add)
    # No debt for water which wasn't present.
    _out_remainder=out-float(floori(out))
    stock_ml+=add-take
    input_ml+=add
    export_ml+=take
    ticks+=1
    return conserved()

func conserved() -> bool:
    return stock_ml>=0 and export_ml>=0 and input_ml==stock_ml+export_ml and (not partitioned() or int(profile.partition_stock_ml)==stock_ml)

# Use measured upper-envelope transverse samples at arbitrary LOWER
# observed level, never extrapolate past banks or accept split intervals.
static func rate(section: Dictionary,level_m: float) -> Dictionary:
    if section.get("status")!="OBSERVED_ADAPTIVE_SECTION" or not is_finite(level_m) or level_m>float(section.get("level_m",-INF))+0.000001:
        return {"status":"INCONCLUSIVE"}
    var left: PackedFloat64Array=section.get("left",PackedFloat64Array())
    var right: PackedFloat64Array=section.get("right",PackedFloat64Array())
    var dx:=float(section.get("step_m",0))
    if mini(left.size(),right.size())<2 or dx<=0.0 or left[-1]<level_m or right[-1]<level_m or left[0]!=right[0]:
        return {"status":"INCONCLUSIVE"}
    var active:=false
    var intervals:=0
    var ordered:=left.duplicate()
    ordered.reverse()
    ordered.append_array(right.slice(1))
    for h in ordered:
        if not is_finite(h):
            return {"status":"INCONCLUSIVE"}
        if h<level_m and not active:
            intervals+=1
        active=h<level_m
    if intervals>1:
        return {"status":"INCONCLUSIVE","reason":"SECTION_SPLIT_NEEDS_TOPOLOGY"}
    var w:=0.0
    var a:=0.0
    var integral:=0.0
    for side in [left,right]:
        for i in range(side.size()-1):
            var h0: float=side[i]
            var h1: float=side[i+1]
            if minf(h0,h1)>=level_m:
                continue
            var part:=RATING._side_integrals(PackedFloat64Array([minf(h0,h1),maxf(h0,h1)]),level_m,dx)
            w+=part[0]
            a+=part[1]
            integral+=part[2]
    var q:=1000.0*sqrt(9.81)*pow(2.0/3.0,1.5)*integral
    return {"status":"OBSERVED_LOCAL_ESTIMATE","width_m":w,"area_m2":a,"free_lps":q,"authorized":false}

# Committed terrain bounds use sample coordinates, not mesh bounds. Native
# verifies unchanged halo before accepting the revision.
static func patch_model(model: RefCounted,geo: RefCounted,previous: Dictionary,event: Dictionary,generation: int,stock_ml: int=-1) -> Dictionary:
    if int(event.get("revision",-1))!=int(previous.revision)+1 or generation!=int(previous.generation):
        return {"status":"INCONCLUSIVE","reason":"EPOCH_GAP"}
    var bounds: AABB=event.bounds
    var lo:=Vector3i(bounds.position.floor())
    var hi:=Vector3i(bounds.end.ceil())
    var origin: Vector3i=previous.origin
    var last: Vector3i=origin+Vector3i(previous.size)-Vector3i.ONE
    if hi.x<origin.x or hi.y<origin.y or hi.z<origin.z or lo.x>last.x or lo.y>last.y or lo.z>last.z:
        return model.storage_disjoint(lo,hi,event.revision,generation)
    # Keep the original committed dirty bounds. An expansion only changes
    # the observation halo, never authorizes additional changed samples.
    var initial_a: Vector3i=(lo-Vector3i.ONE).max(origin)
    var initial_b: Vector3i=(hi+Vector3i.ONE).min(last)
    var a: Vector3i=event.get("patch_a",initial_a)
    var b: Vector3i=event.get("patch_b",initial_b)
    var size:=b-a+Vector3i.ONE
    var expansions:=int(event.get("patch_expansions",0))
    var budget:=1024 if expansions==0 else 3072
    if mini(size.x,mini(size.y,size.z))<3 or maxi(size.x,maxi(size.y,size.z))>64 or (size.x-1)*(size.y-1)*(size.z-1)>budget:
        return {"status":"INCONCLUSIVE","reason":"PATCH_BUDGET_OR_ENVELOPE","expansions":expansions}
    var receipt: Dictionary
    if event.has("lower_slab_origin"):
        var so: Vector3i=event.lower_slab_origin
        var ss: Vector3i=event.lower_slab_size
        var slab: Dictionary=geo.capture_field(so,ss)
        if not slab.get("available",false) or slab.get("revision")!=event.revision or slab.get("generation")!=generation or slab.get("origin")!=so or slab.get("size")!=ss:
            return {"status":"PENDING","reason":"LOWER_SLAB_CAPTURE_UNAVAILABLE","expansions":expansions}
        receipt=model.storage_patch_extended(event.lower_patch_bytes,a,size,event.revision,generation,lo,hi,slab.bytes,so,ss,stock_ml,stock_ml>=0)
    else:
        var f: Dictionary=geo.capture_field(a,size)
        if not f.get("available",false) or f.get("revision")!=event.revision or f.get("generation")!=generation or f.get("origin")!=a or f.get("size")!=size:
            return {"status":"PENDING","reason":"PATCH_CAPTURE_UNAVAILABLE","expansions":expansions}
        if event.get("partition_children",false) and model.has_method("network_storage_patch"):
            receipt=model.network_storage_patch(f.bytes,a,size,event.revision,generation,lo,hi,stock_ml)
        elif event.get("reconcile_cuts",false):
            receipt=model.storage_patch(f.bytes,a,size,event.revision,generation,lo,hi,stock_ml,stock_ml>=0,true,event.get("reconcile_banks",false),event.get("reconcile_outlets",false))
        else:
            receipt=model.storage_patch(f.bytes,a,size,event.revision,generation,lo,hi,stock_ml,stock_ml>=0)
        if receipt.get("reason")=="LOWER_ENVELOPE_SLAB_REQUIRED":
            event["lower_patch_bytes"]=f.bytes
            event["lower_slab_origin"]=receipt.slab_origin
            event["lower_slab_size"]=receipt.slab_size
            receipt["status"]="PENDING"
            receipt["expansions"]=expansions
            return receipt
    receipt["expansions"]=expansions
    if not receipt.get("frontier_known",false):
        return receipt
    var frontier: Vector3i=receipt.frontier
    var lower: bool=receipt.get("reason")=="NEW_OUTLET_OR_UNOBSERVED_ENVELOPE" and frontier.y<origin.y and frontier.x>=origin.x and frontier.x<last.x and frontier.z>=origin.z and frontier.z<last.z
    if receipt.get("reason")!="RECONCILE_EXPAND" and not lower:
        return receipt
    var envelope_a:=origin
    if lower or a.y<origin.y:
        envelope_a.y-=12
    if expansions>=4 or frontier.x<origin.x or frontier.y<envelope_a.y or frontier.z<origin.z or frontier.x>=last.x or frontier.y>=last.y or frontier.z>=last.z:
        receipt["reason"]="RECONCILE_EXPANSION_LIMIT"
        return receipt
    # Expand only toward a rooted frontier. A lower extension is bounded
    # separately from lateral/unobserved exits, which remain inconclusive.
    var next_a:=a
    var next_b:=b
    for axis in range(3):
        if frontier[axis]<a[axis]:
            var target:=frontier[axis]-2
            if lower and axis==1:
                target=mini(target,lo.y-1)
            next_a[axis]=maxi(envelope_a[axis],target)
        elif frontier[axis]>=b[axis]:
            next_b[axis]=mini(last[axis],frontier[axis]+3)
    var next_size:=next_b-next_a+Vector3i.ONE
    if (next_a==a and next_b==b) or maxi(next_size.x,maxi(next_size.y,next_size.z))>64 or (next_size.x-1)*(next_size.y-1)*(next_size.z-1)>3072:
        receipt["reason"]="RECONCILE_EXPANSION_BUDGET"
        return receipt
    event["patch_a"]=next_a
    event["patch_b"]=next_b
    event["patch_expansions"]=expansions+1
    receipt["status"]="PENDING"
    receipt["reason"]="RECONCILE_EXPAND"
    receipt["lower_growth"]=lower
    receipt["expansions"]=expansions+1
    receipt["next_origin"]=next_a
    receipt["next_size"]=next_size
    return receipt



# Presentation only: keep the same already visible dark-blue mesh during
# pending revisions. Status is in the HUD, not a color or visibility flash.
# Only a validated replacement (or confirmed zero stock) may change it.
const CURRENT_COLOR:=Color(0.015,0.21,0.74,1.0)
static func surface_reference(node: MeshInstance3D,_pending: bool) -> bool:
    if not is_instance_valid(node) or node.mesh==null:
        return false
    var mat:=node.material_override as StandardMaterial3D
    if mat==null:
        return false
    mat.albedo_color=CURRENT_COLOR
    mat.no_depth_test=false
    # Preserve visibility of the last non-empty section. Do not show a
    # formerly dry basin merely because its revision is pending.
    return node.visible

# Atomic visual handoff: build before swapping. Never show an empty
# positive-stock section; keep the existing mesh until a valid replacement.
static func commit_surface(node: MeshInstance3D,vertices: PackedVector3Array,stock: int) -> bool:
    if not is_instance_valid(node) or stock<0:
        return false
    if vertices.is_empty():
        if stock!=0:
            return false
        node.visible=false
        return true
    if vertices.size()%3!=0 or stock==0:
        return false
    var arrays: Array=[]
    arrays.resize(Mesh.ARRAY_MAX)
    arrays[Mesh.ARRAY_VERTEX]=vertices
    var next:=ArrayMesh.new()
    next.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays)
    node.mesh=next
    node.visible=true
    surface_reference(node,false)
    return true
