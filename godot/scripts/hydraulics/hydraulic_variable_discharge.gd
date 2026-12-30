extends RefCounted
# Experimental finite source, explicit infinite receivers. A measured mouth
# is a logical cut through observed SDF, not an invented solid wall.
const STORAGE=preload("res://scripts/hydraulics/hydraulic_storage_control.gd")
const ROUTE=preload("res://scripts/hydraulics/hydraulic_variable_route.gd")
const MOUTH=preload("res://scripts/hydraulics/hydraulic_local_mouth.gd")
const PARTITION=preload("res://scripts/hydraulics/hydraulic_variable_partition.gd")
const NATIVE_RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")
const INVENTORY=preload("res://scripts/hydraulics/hydraulic_lab_mouth_inventory.gd")
const RIM=preload("res://scripts/hydraulics/hydraulic_lab_rim.gd")
const SAMPLE_BUDGET:=262144
const TICK_SECONDS:=0.1
const MAX_PORTS:=16
const MAX_RECAPTURES:=4
const NETWORK_MAX_RECAPTURES:=16
const MAX_CAPTURE_PAD:=32
var geo: RefCounted
var jobs: Array[RefCounted]=[]
var sections: Array[Dictionary]=[]
var routes: Array[PackedVector3Array]=[]
var _candidate: Array[Dictionary]=[]
var _paths: Array[PackedVector3Array]=[]
var model: RefCounted
var base_model: RefCounted
var _mouths: Array[Dictionary]=[]
var _groups: Array=[]
var _group_choice: Array[int]=[]
var _active: Array[int]=[]
var _attempts:=0
var _cut_recovery_reason:=""
var _recovery_scanning:=false
var _recovery_scan:=0
var _route_options: Array=[]
var _recovery_plans: Array=[]
var _recovery_trial:=-1
var _route_job: RefCounted
var _route_section: Dictionary={}
var _probe: RefCounted
var profile: Dictionary={}
var _base: Dictionary={}
var _seed:=Vector3.ZERO
var origin:=Vector3i.ZERO
var upper:=Vector3i.ZERO
var _lo:=Vector3i.ZERO
var _hi:=Vector3i.ZERO
var revision: int
var generation: int
var model_revision: int
var limit_ticks: int
var _requested: int
var _requested_exact:=NAN
var _subband_attempted: Dictionary={}
var _subband_deferred: Array[Dictionary]=[]
# New unmeasurable nominations are provisional, not deletions. Retain the
# complete inventory witness and revalidate the owner at every extension.
var _extension_deferred: Array[Dictionary]=[]
var outlet_aliases: Array[Dictionary]=[]
var _scan:=0
var _expansions:=0
var status:="IDLE"
var reason:=""
var stock_ml:=0
var input_ml:=0
var export_ml:=0
var port_ml:=PackedInt64Array()
var actual_lps:=PackedFloat64Array()
var _remainder:=PackedFloat64Array()
var _in_remainder:=0.0
var ticks:=0
var source_on:=false
var source_lps:=100.0
var initial_ml:=0
var _same_epoch_extension:=false
var blocked_input_ml:=0
var ready_count:=0
var initial_wide_limit:=0
var bank_recovery_enabled:=false
var _bank_failed_ticks:=2147483647
var _bank_min_ticks:=0
var _frontier_activation_m:=INF
var _outlet_scan: RefCounted
var _outlet_scanned_caps: Dictionary={}
var _ridge_candidate: Dictionary={}
var _outlet_receipt: Dictionary={}
var cache_receipt: Dictionary={}

func _request_height() -> float:
    return _requested_exact if is_finite(_requested_exact) else float(_requested)/16.0

func _retaining_cuts() -> bool:
    return _same_epoch_extension and model!=null and not sections.is_empty() and model_revision==revision

# A frontier at a new head can be another real outlet, not a dry wall.
# Scan the last observed shore at the next 1/16 m band, not an assumed
# extension. The native cut and exact prefix must still pass afterwards.
func _start_outlet_scan() -> bool:
    if not bank_recovery_enabled or not _retaining_cuts() or _outlet_scanned_caps.has(limit_ticks):
        return false
    var cap:=float(limit_ticks)/16.0
    if not is_finite(_frontier_activation_m) or _frontier_activation_m<cap-0.0001 or _frontier_activation_m>cap+0.0626:
        return false
    _outlet_scanned_caps[limit_ticks]=true
    var top: Dictionary=model.water_section(revision,generation,cap)
    if top.get("status")!="OBSERVED_WATER_SECTION" or top.get("vertices",PackedVector3Array()).is_empty():
        return false
    var rim:=RIM.new()
    if not rim.begin(geo,_seed,revision,generation):
        return false
    _outlet_scan=INVENTORY.new()
    _outlet_scan.begin(rim,model,top.vertices,{},revision,generation,limit_ticks,false)
    status="OUTLET_SCAN"
    _probe=null
    print("HYD_LAB VARIABLE_OUTLET_SCAN cap_m=",cap," activation_m=",_frontier_activation_m," revision=",revision)
    return true

# A candidate above the witnessed first bank crest is not active at
# this cap. Keep its identity in the receipt, rather than treating it as
# a lower escape or silently deleting it. Anything at/below the crest
# remains unresolved unless its observed route crosses a known native cut.
func _crest_inventory_proof(receipt: Dictionary,measured: Array[Dictionary]=[],paths: Array[PackedVector3Array]=[],exact_cap: float=NAN) -> Dictionary:
    if not _ridge_matches_cap() or receipt.get("status")!="OBSERVED_LOCAL_INVENTORY" or receipt.get("partial",true) or receipt.get("authorized",true):
        return {}
    var observed: Array=receipt.get("mouths",[])
    for deferred in _subband_deferred:
        if not observed.has(deferred):
            return {}
    var cuts:=sections if measured.is_empty() else measured
    var cap:=float(_ridge_candidate.cap_m) if not is_finite(exact_cap) else exact_cap
    # A prior, still unpublished candidate cannot disappear merely because
    # this scan did not nominate it again.
    for i in range(cuts.size(),_mouths.size()):
        var found:=false
        for candidate: Dictionary in observed:
            if candidate.get("position")==_mouths[i].get("position") and candidate.get("revision")==revision and candidate.get("generation")==generation:
                found=true
                break
        if not found:
            print("HYD_LAB VARIABLE_CREST_CACHE_DEFER reason=UNRECONCILED_PREVIOUS_OUTLET position=",_mouths[i].get("position"))
            return {}
    var deferred: Array[Dictionary]=[]
    var resolved: Array[Dictionary]=[]
    for mouth: Dictionary in observed:
        var pos: Vector3=mouth.get("position",Vector3.INF)
        if not pos.is_finite() or mouth.get("status")!="OBSERVED_LOCAL_RIM" or mouth.get("revision")!=revision or mouth.get("generation")!=generation or mouth.get("authorized",true):
            return {}
        var path: PackedVector3Array=mouth.get("launch_path",PackedVector3Array()).duplicate()
        var approach: Vector3=mouth.get("approach",Vector3.INF)
        var downstream: Vector3=mouth.get("downstream",Vector3.INF)
        if path.size()<2 or not approach.is_finite() or not downstream.is_finite() or not path[0].is_equal_approx(pos) or not path[-1].is_equal_approx(downstream) or downstream.y>=pos.y-0.199:
            return {}
        path.insert(0,approach)
        for k in range(1,path.size()):
            if not path[k].is_finite() or absf(Vector2(path[k].x-path[k-1].x,path[k].z-path[k-1].z).length()-0.5)>0.001:
                return {}
        var owner:=-1
        for i in cuts.size():
            var cut: Dictionary=cuts[i]
            if cut.has("alias_of") or not cut.has("native_faces"):
                continue
            var faces: PackedFloat64Array=cut.native_faces
            if faces.is_empty() or faces.size()%7!=0:
                continue
            var anchor: Vector3=cut.anchor
            if Vector2(pos.x-anchor.x,pos.z-anchor.z).length()>PARTITION.MAX_ANCHOR_DISTANCE:
                continue
            var dir:=Vector2(downstream.x-approach.x,downstream.z-approach.z).normalized()
            # At a measured widened terminal, a nomination at a higher
            # transverse bed can belong to the SAME cut. Its physical
            # crossing, connected face and bounded actual head must prove it.
            var widened:=is_finite(exact_cap) and pos.y<exact_cap and pos.y>=float(cut.control_m)-PARTITION.MAX_CONTROL_DELTA
            if dir.dot(cut.forward)<0.7071 or (not widened and absf(pos.y-float(cut.control_m))>PARTITION.MAX_CONTROL_DELTA):
                continue
            for crossing in PARTITION.crossings(cut,path,exact_cap if widened else NAN):
                if float(crossing.y)<=cap+0.001 and (not is_finite(exact_cap) or float(cut.control_m)<cap) and NATIVE_RATING.supports(faces,crossing.u,crossing.bed,cap):
                    if owner>=0 and owner!=i:
                        return {}
                    owner=i
                    break
        if owner<0 and is_finite(exact_cap) and paths.size()==cuts.size():
            # A newly measured nomination may have a refined descent
            # rather than the coarse inventory ray. Its exact nomination
            # identity AND current native face/route must agree.
            for k in range(sections.size(),mini(_mouths.size(),cuts.size())):
                if _mouths[k].get("position")!=pos or _mouths[k].get("revision")!=revision or _mouths[k].get("generation")!=generation:
                    continue
                var j:=int(cuts[k].get("alias_of",k))
                if j<0 or j>=cuts.size() or cuts[j].has("alias_of"):
                    return {}
                var cut: Dictionary=cuts[j]
                var a: Vector3=cut.anchor
                var direction:=Vector2(downstream.x-approach.x,downstream.z-approach.z).normalized()
                var faces: PackedFloat64Array=cut.get("native_faces",PackedFloat64Array())
                if faces.is_empty() or faces.size()%7!=0 or Vector2(pos.x-a.x,pos.z-a.z).length()>PARTITION.MAX_ANCHOR_DISTANCE or direction.dot(cut.forward)<0.7071 or absf(pos.y-float(cut.control_m))>PARTITION.MAX_CONTROL_DELTA or float(cut.control_m)>=cap:
                    continue
                for crossing in PARTITION.crossings(cut,paths[k]):
                    if float(crossing.y)<=cap+0.001 and NATIVE_RATING.supports(faces,crossing.u,crossing.bed,cap):
                        if owner>=0 and owner!=j:
                            return {}
                        owner=j
                        break
        if owner>=0:
            resolved.append({"position":pos,"owner":owner})
            continue
        if pos.y<=float(_ridge_candidate.peak_m)+0.001:
            print("HYD_LAB VARIABLE_CREST_CACHE_DEFER reason=OUTLET_AT_OR_BELOW_CREST position=",pos," peak_m=",_ridge_candidate.peak_m)
            return {}
        deferred.append(mouth.duplicate(true))
    var proof:=_ridge_candidate.duplicate(true)
    proof.inventory_complete=true
    if is_finite(exact_cap):
        proof.prior_cap_m=proof.cap_m
        proof.cap_m=exact_cap
        proof.subband=true
    proof.higher_candidates=deferred
    proof.reconciled_candidates=resolved
    proof.inventory_samples=int(receipt.get("samples",0))
    return proof

func _finish_crest_cache() -> bool:
    if _outlet_receipt.get("cap_ticks")!=limit_ticks or _outlet_receipt.get("revision")!=revision or _outlet_receipt.get("generation")!=generation:
        return false
    var proof:=_crest_inventory_proof(_outlet_receipt.receipt)
    if proof.is_empty():
        if _ridge_matches_cap():
            print("HYD_LAB VARIABLE_CREST_CACHE_DEFER reason=INVENTORY_NOT_RECONCILED cap_m=",_ridge_candidate.cap_m," peak_m=",_ridge_candidate.peak_m," partial=",_outlet_receipt.receipt.get("partial",true)," mouths=",_outlet_receipt.receipt.get("mouths",[]).size())
        return false
    cache_receipt=proof
    print("HYD_LAB VARIABLE_CREST_CACHE_OBSERVED port=",int(proof.port)+1," cap_m=",proof.cap_m," peak_m=",proof.peak_m," drop_m=",proof.drop_m," revision=",revision," generation=",generation," higher_candidates=",proof.higher_candidates.size()," provisional=true")
    _fail("CREST_FLOW_CACHE_OBSERVED")
    return true

# One exact terminal sample below the witnessed crest. No retry can
# extrapolate above it, no new Scout is needed for the source basin.
func _try_subband() -> bool:
    if not _ridge_matches_cap() or _subband_attempted.has(limit_ticks) or _outlet_receipt.get("cap_ticks")!=limit_ticks or _outlet_receipt.get("revision")!=revision or _outlet_receipt.get("generation")!=generation:
        return false
    var receipt: Dictionary=_outlet_receipt.receipt
    if receipt.get("status")!="OBSERVED_LOCAL_INVENTORY" or receipt.get("partial",true) or receipt.get("authorized",true):
        return false
    var peak:=float(_ridge_candidate.peak_m)
    var cap:=minf(peak-0.002,float(limit_ticks+1)/16.0-0.000001)
    if cap<=float(limit_ticks)/16.0+0.000001:
        return false
    var eligible:=0
    var observed: Array=receipt.get("mouths",[])
    for m: Dictionary in observed:
        var pos: Vector3=m.get("position",Vector3.INF)
        if not pos.is_finite() or m.get("status")!="OBSERVED_LOCAL_RIM" or m.get("authorized",true) or m.get("revision")!=revision or m.get("generation")!=generation:
            return false
        # An outlet between the safe terminal and the crest cannot be
        # silently deferred. It needs finer observation/topology instead.
        if pos.y>=cap and pos.y<=peak+0.001:
            return false
        if pos.y<cap:
            eligible+=1
    if eligible==0:
        return false
    var deferred: Array[int]=[]
    for i in range(sections.size(),_mouths.size()):
        var pos: Vector3=_mouths[i].position
        var seen:=false
        for m: Dictionary in observed:
            if m.get("position")==pos:
                seen=true
                break
        if not seen:
            return false
        if pos.y>peak+0.001:
            if port_ml[i]!=0:
                return false
            deferred.append(i)
    for k in range(deferred.size()-1,-1,-1):
        var i:=deferred[k]
        _mouths.remove_at(i)
        jobs.remove_at(i)
        port_ml.remove_at(i)
        actual_lps.remove_at(i)
        _remainder.remove_at(i)
    _subband_deferred.clear()
    _subband_attempted[limit_ticks]=true
    _requested_exact=cap
    print("HYD_LAB VARIABLE_SUBBAND_REQUEST prior_cap_m=",float(limit_ticks)/16.0," cap_m=",cap," peak_m=",peak," candidates=",eligible," high_deferred=",deferred.size()," stock_ml=",stock_ml," revision=",revision)
    return _request(limit_ticks+1)

func _work_outlet_scan() -> bool:
    if not _outlet_scan.work(64,1500):
        return false
    var receipt: Dictionary=_outlet_scan.result()
    _outlet_scan=null
    _outlet_receipt={"cap_ticks":limit_ticks,"revision":revision,"generation":generation,"receipt":receipt.duplicate(true)}
    # Check actual crest ownership first. Higher candidates stay recorded,
    # but do not force an impossible extension across the lower bank ridge.
    if _finish_crest_cache():
        return false
    var added:=0
    var unresolved:=0
    for mouth: Dictionary in receipt.get("mouths",[]):
        var duplicate:=false
        for known in _mouths:
            if Vector3(known.position).distance_to(Vector3(mouth.position))<0.25:
                duplicate=true
                break
        if not duplicate:
            for alias: Dictionary in outlet_aliases:
                if alias.mouth==mouth:
                    duplicate=true
                    break
        if duplicate:
            continue
        print("HYD_LAB VARIABLE_OUTLET_NOMINATION position=",mouth.get("position")," approach=",mouth.get("approach")," downstream=",mouth.get("downstream")," cap_ticks=",limit_ticks)
        if jobs.size()>=MAX_PORTS:
            unresolved+=1
            continue
        var job:=MOUTH.new()
        if not job.open_anchor(geo,mouth,revision,generation,true):
            unresolved+=1
            continue
        _mouths.append(mouth.duplicate(true))
        jobs.append(job)
        _bank_min_ticks=maxi(_bank_min_ticks,floori(float(mouth.position.y)*16.0)+1)
        added+=1
    _outlet_receipt["jobs_complete"]=unresolved==0
    print("HYD_LAB VARIABLE_OUTLET_SCAN_RESULT added=",added," unresolved=",unresolved," partial=",receipt.get("partial",true)," samples=",receipt.get("samples",0)," cap_ticks=",limit_ticks)
    if added==0:
        if _try_subband():
            return true
        return _fail("HIGHER_OUTLET_NOT_OBSERVED")
    port_ml.resize(jobs.size())
    actual_lps.resize(jobs.size())
    _remainder.resize(jobs.size())
    _bank_failed_ticks=2147483647
    if unresolved==0 and _try_subband():
        return true
    _frontier_activation_m=INF
    return _request(maxi(limit_ticks+3,_bank_min_ticks))


func _ridge_matches_cap() -> bool:
    if _ridge_candidate.is_empty() or not current() or not _retaining_cuts():
        return false
    var i:=int(_ridge_candidate.port)
    return i>=0 and i<sections.size() and not sections[i].has("alias_of") and _ridge_candidate.revision==revision and _ridge_candidate.generation==generation and absf(float(limit_ticks)/16.0-float(_ridge_candidate.cap_m))<0.0001 and _ridge_candidate.anchor==sections[i].anchor and _ridge_candidate.forward==sections[i].forward

func _remember_ridge(s: Dictionary) -> void:
    if not _retaining_cuts() or _scan>=sections.size() or sections[_scan].has("alias_of"):
        return
    if s.get("anchor")!=sections[_scan].anchor or s.get("forward")!=sections[_scan].forward:
        return
    var observed:=MOUTH.observed_bank_crest(s,float(limit_ticks)/16.0)
    if observed.is_empty():
        if s.get("reason","").contains("NO_DRY_BANK_WITHIN_"):
            var side:=int(s.get("bank_side",0))
            var heights: PackedFloat64Array=s.get("left" if side<0 else "right",PackedFloat64Array())
            var peak:=-INF
            for h in heights:
                if is_finite(h):
                    peak=maxf(peak,h)
            print("HYD_LAB VARIABLE_BANK_CREST_REJECT port=",_scan+1," cap_m=",float(limit_ticks)/16.0," sampled_peak_m=",peak," side=",side," span_m=",s.get("left_span_m" if side<0 else "right_span_m",0.0)," reason=NO_POSITIVE_ADJACENT_CREST")
        return
    observed.merge({"port":_scan,"revision":revision,"generation":generation})
    _ridge_candidate=observed
    _frontier_activation_m=minf(_frontier_activation_m,float(observed.peak_m))
    print("HYD_LAB VARIABLE_BANK_CREST port=",_scan+1," cap_m=",observed.cap_m," peak_m=",observed.peak_m," drop_m=",observed.drop_m," point=",observed.point)

# Failure to find dry banks is not a closed wall. Seek a smaller, still
# positive head band above the last exact storage prefix. Never retract a
# published capacity or alter a previously admitted cut direction.
func _bank_retry(why: String, native_geometry: bool=false) -> bool:
    if is_finite(_requested_exact):
        return _fail("SUBBAND_"+why)
    var crest_failure:=why.contains("OBSERVED_BANK_CREST_AT_RETAINED_CAP")
    if not bank_recovery_enabled or (not native_geometry and not why.contains("NO_DRY_BANK_WITHIN_") and not crest_failure):
        return _fail(why)
    _bank_failed_ticks=mini(_bank_failed_ticks,_requested)
    var retained:=int(_base.ceiling_ticks) if model==null else limit_ticks
    var minimum:=maxi(retained+1,_bank_min_ticks)
    if _requested<=minimum or crest_failure:
        if _ridge_matches_cap() and _finish_crest_cache():
            return false
        if _try_subband():
            return true
        if (why.begins_with("SOURCE_CAPTURE_LIMIT_") or ((why.contains("NO_DRY_BANK_WITHIN_") or crest_failure) and _ridge_matches_cap())) and _start_outlet_scan():
            return true
        return _fail(why)
    var span:=_requested-retained
    var next:=maxi(minimum,_requested-1 if span<=4 else retained+(span>>1))
    print("HYD_LAB VARIABLE_BANK_CAP_RETRY reason=",why," previous_ticks=",_requested," next_ticks=",next," retained_ticks=",retained," stock_ml=",stock_ml," revision=",revision)
    return _request(next)

func can_retry_wide() -> bool:
    return initial_wide_limit<_bank_failed_ticks


func conserved() -> bool:
    var total:=0
    for amount in port_ml:
        if amount<0:
            return false
        total+=amount
    return stock_ml>=0 and stock_ml+export_ml==input_ml and total==export_ml

static func height_at(p: Dictionary,ml: int) -> float:
    var c: PackedInt64Array=p.capacity_samples_ml
    var v:=clampi(ml,0,c[-1])
    var lo:=0
    var hi:=c.size()-1
    while lo<hi:
        var mid:=lo+((hi-lo)>>1)
        if c[mid]<v:
            lo=mid+1
        else:
            hi=mid
    if v==c[-1]:
        return STORAGE.cap_m(p)
    if lo==0 or c[lo]==v:
        return STORAGE.sample_height(p,lo)
    return lerpf(STORAGE.sample_height(p,lo-1),STORAGE.sample_height(p,lo),float(v-c[lo-1])/float(c[lo]-c[lo-1]))

static func volume_at(p: Dictionary,h: float) -> int:
    var c: PackedInt64Array=p.capacity_samples_ml
    var u:=STORAGE.sample_coordinate(p,h)
    var i:=floori(u)
    if i>=c.size()-1:
        return c[-1]
    return ceili(lerpf(float(c[i]),float(c[i+1]),u-float(i)))

func level() -> float:
    return height_at(profile,stock_ml) if not profile.is_empty() else height_at(_base,stock_ml)

func _fail(why: String,allow_base: bool=true) -> bool:
    status="BASE_ONLY" if allow_base and base_available() else "INCONCLUSIVE"
    reason=why
    if status!="BASE_ONLY":
        source_on=false
    _route_job=null
    _probe=null
    actual_lps.fill(0)
    return false

func current() -> bool:
    return is_instance_valid(geo) and geo.revision==revision and geo._generation_matches(generation)

func open(g: RefCounted,base: Dictionary,mouths: Array[Dictionary],seed: Vector3,initial: int,retained_base: RefCounted=null,initial_band_ticks: int=9,network_bank_recovery: bool=false) -> bool:
    if not STORAGE.valid(base) or base.get("partitioned_water",false) or mouths.is_empty() or mouths.size()>MAX_PORTS or initial<0 or initial>int(base.capacity_ml):
        return _fail("BASE_OR_PORT_INVENTORY")
    geo=g
    _base=base.duplicate(true)
    base_model=retained_base
    _mouths=mouths.duplicate(true)
    _seed=seed
    bank_recovery_enabled=network_bank_recovery
    _bank_min_ticks=int(base.ceiling_ticks)+1
    revision=int(base.revision)
    generation=int(base.generation)
    stock_ml=initial
    input_ml=initial
    initial_ml=initial
    if not current() or not seed.is_finite():
        return _fail("BASE_EPOCH")
    # Only the auto-network lab asks for a smaller initial control; the
    # controlled-head/free-export lab keeps the original +9 ticks.
    var band:=clampi(initial_band_ticks,3,9)
    var min_limit:=int(base.ceiling_ticks)+band
    initial_wide_limit=int(base.ceiling_ticks)+9
    for mouth in mouths:
        var j:=MOUTH.new()
        if not j.open_anchor(geo,mouth,revision,generation,true):
            return _fail("PORT_ANCHOR")
        jobs.append(j)
        var crest:=ceili(float(mouth.position.y)*16.0)
        _bank_min_ticks=maxi(_bank_min_ticks,floori(float(mouth.position.y)*16.0)+1)
        min_limit=maxi(min_limit,crest+band-1)
        initial_wide_limit=maxi(initial_wide_limit,crest+8)
    port_ml.resize(jobs.size())
    actual_lps.resize(jobs.size())
    _remainder.resize(jobs.size())
    origin=Vector3i(base.origin)-Vector3i(2,0,2)
    upper=Vector3i(base.origin)+Vector3i(base.size)-Vector3i.ONE+Vector3i(2,0,2)
    return _request(min_limit)

func _request(wanted: int) -> bool:
    if not current() or wanted<=int(_base.ceiling_ticks):
        return _fail("REQUEST_EPOCH_OR_LIMIT")
    if is_finite(_requested_exact) and wanted!=limit_ticks+1:
        return _fail("SUBBAND_REQUEST_CHANGED")
    _requested=wanted
    cache_receipt.clear()
    _lo=origin
    _hi=upper
    _hi.y=maxi(_hi.y,ceili(float(wanted)/16.0)+1)
    _candidate.clear()
    _paths.clear()
    _groups.clear()
    _group_choice.clear()
    _active.clear()
    _attempts=0
    _cut_recovery_reason=""
    _recovery_scanning=false
    _recovery_scan=0
    _route_options.clear()
    _recovery_plans.clear()
    _recovery_trial=-1
    _route_job=null
    _route_section={}
    _scan=0
    _expansions=0
    _probe=null
    actual_lps.fill(0)
    reason=""
    if bank_recovery_enabled:
        for i in jobs.size():
            jobs[i].configure_bank_search(origin,upper,model==null or i>=sections.size())
    status="PORTS"
    return _next_port()

func expand() -> bool:
    if status!="READY" or not current():
        return false
    if is_finite(_requested_exact):
        return _fail("CREST_FLOW_CACHE_OBSERVED" if not cache_receipt.is_empty() else "SUBBAND_TERMINAL")
    _same_epoch_extension=true
    var wanted:=mini(limit_ticks+8,_bank_failed_ticks-1)
    if wanted<=limit_ticks:
        return _start_outlet_scan() or _fail("OBSERVED_BANK_CAP_LIMIT")
    return _request(wanted)

func edit(bounds: AABB,next_revision: int,command: int) -> bool:
    if not outlet_aliases.is_empty() or not _extension_deferred.is_empty():
        return _fail("OUTLET_ALIAS_EDIT_RECONCILE_REQUIRED")
    if is_finite(_requested_exact):
        return _fail("SUBBAND_EDIT_RECONCILE_REQUIRED")
    if next_revision!=revision+1 or status!="READY" or not geo._generation_matches(generation):
        return _fail("EDIT_SEQUENCE_OR_EPOCH")
    var event: Dictionary={"bounds":bounds,"revision":next_revision,"command":command}
    revision=next_revision
    _bank_failed_ticks=2147483647
    _frontier_activation_m=INF
    _outlet_scanned_caps.clear()
    _outlet_receipt.clear()
    _ridge_candidate.clear()
    cache_receipt.clear()
    for job in jobs:
        if job.apply_epoch(revision,generation,[event])=="UNAVAILABLE":
            return _fail("PORT_EDIT_EPOCH")
    _same_epoch_extension=false
    # Only the bounded source control is reobserved in this lab. Retain its
    # identity, locked cut directions, old mesh and exact stock, no Scout.
    return _request(limit_ticks)

# Retain the initial cap model while its revision/epoch is current. A
# rejected mouth cannot make this previously observed storage disappear.
# Never use it after an edit, or above its original observed cap.
func base_available() -> bool:
    return model==null and is_instance_valid(base_model) and not _base.is_empty() and current() and revision==int(_base.revision) and generation==int(_base.generation) and stock_ml<=int(_base.capacity_ml)

func can_toggle_source() -> bool:
    return current() and (status=="READY" or (status in ["PORTS","ROUTE","GEOMETRY","BASE_ONLY"] and base_available()))

func base_full() -> bool:
    return base_available() and stock_ml>=int(_base.capacity_ml)

func base_tick() -> bool:
    if not base_available() or not status in ["PORTS","ROUTE","GEOMETRY","BASE_ONLY"]:
        return false
    if not source_on or base_full():
        return true
    var zero:=PackedFloat64Array()
    zero.resize(port_ml.size())
    return balance_tick(zero,zero,source_lps)

func retry_base() -> bool:
    if status!="BASE_ONLY" or not base_available():
        return false
    _bank_failed_ticks=2147483647
    return _request(_requested)

# Local free-outfall estimate; the highest observed longitudinal bed is a
# gate. Evaluate the transverse curve at reduced head, never pretend a
# slightly higher measured sill is lower. Not a global channel rating.
static func port_rate(s: Dictionary,h: float) -> Dictionary:
    if s.has("alias_of"):
        return {"status":"OBSERVED_LOCAL_ESTIMATE","width_m":0.0,"area_m2":0.0,"free_lps":0.0,"authorized":false}
    if s.has("native_rating"):
        return NATIVE_RATING.rate(s.native_rating,h,float(s.control_m),float(s.level_m))
    var sill:=float(s.sill_m)
    var control:=float(s.get("control_m",sill))
    if not is_finite(control) or control<sill-0.000001:
        return {"status":"INCONCLUSIVE"}
    var q:=STORAGE.rate(s,h-maxf(0.0,control-sill))
    if q.status=="OBSERVED_LOCAL_ESTIMATE" and h<=control:
        q.free_lps=0.0
    return q

func _choose_cuts() -> void:
    _active.clear()
    for i in _groups.size():
        _active.append(_groups[i][_group_choice[i]])
    print("HYD_LAB VARIABLE_CUT_CANDIDATES groups=",_groups," active=",_active," attempt=",_attempts+1)

func _retry_cuts(why: String) -> bool:
    print("HYD_LAB VARIABLE_CUT_REJECT reason=",why," active=",_active)
    if _retaining_cuts():
        # Reconciliation already established this identity. A new native
        # witness must fit it; never substitute another cut to pass.
        return _after_cut_trials(why)
    if _recovery_trial>=0:
        return _next_recovery_trial(why)
    if why.begins_with("PORT_NATIVE_CUT_WITNESS_") or why.begins_with("PORT_NATIVE_CUT_OCCLUDED_"):
        _cut_recovery_reason=why
    # Preserve the fast original representative search first.
    if _attempts<7:
        for k in _groups.size():
            _group_choice[k]+=1
            if _group_choice[k]<_groups[k].size():
                _attempts+=1
                _expansions=0
                _choose_cuts()
                return _capture()
            _group_choice[k]=0
    # A second, bounded observation of the same locked cuts. No new
    # geometry authority, no Scout, no change to accepted storage.
    if not _cut_recovery_reason.is_empty() and not _recovery_scanning:
        _probe=null
        _recovery_scanning=true
        _route_options.clear()
        for i in _candidate.size():
            var s: Dictionary=_candidate[i]
            var opts: Array[Dictionary]=[]
            if not _paths[i].is_empty():
                opts.append({"path":_paths[i],"control_m":s.control_m,"outlet_index":s.route_outlet_index})
            _route_options.append(opts)
        _recovery_scan=0
        print("HYD_LAB VARIABLE_CUT_RECOVERY_BEGIN reason=",_cut_recovery_reason," mouths=",_candidate.size()," revision=",revision," generation=",generation)
        return _begin_recovery_route()
    return _after_cut_trials(why)

func _after_cut_trials(why: String) -> bool:
    if bank_recovery_enabled and (why.begins_with("SOURCE_CAPTURE_LIMIT_") or (_retaining_cuts() and (why.begins_with("PORT_NATIVE_CUT_WITNESS_") or why.begins_with("PORT_NATIVE_CUT_OCCLUDED_") or why.begins_with("PORT_COMMITTED_"))) or why in ["SOURCE_BOUNDARY_INVALID_CUT_OUTSIDE_LEFT_BANK","SOURCE_BOUNDARY_INVALID_CUT_OUTSIDE_RIGHT_BANK","SOURCE_BOUNDARY_INVALID_CUT_BELOW_BOTTOM","SOURCE_PREFIX_MISMATCH"]):
        return _bank_retry(why,true)
    return _fail(why)

func _begin_recovery_route() -> bool:
    if _recovery_scan>=_candidate.size():
        _recovery_scanning=false
        _route_job=null
        _recovery_plans=PARTITION.recovery_hypotheses(_candidate,_route_options,_groups)
        _recovery_trial=-1
        print("HYD_LAB VARIABLE_CUT_RECOVERY_PLANS count=",_recovery_plans.size()," plans=",_recovery_plans)
        return _next_recovery_trial(_cut_recovery_reason)
    _route_job=ROUTE.new()
    if not _route_job.begin(jobs[_recovery_scan],_candidate[_recovery_scan],_mouths[_recovery_scan],true):
        return _fail("PORT_RECOVERY_ROUTE_START_"+str(_recovery_scan+1))
    status="ROUTE"
    return true

func _next_recovery_trial(why: String) -> bool:
    _recovery_trial+=1
    if _recovery_trial>=_recovery_plans.size():
        print("HYD_LAB VARIABLE_CUT_RECOVERY_PENDING reason=",why," trials=",_recovery_plans.size())
        return _after_cut_trials(why)
    _groups=_recovery_plans[_recovery_trial].duplicate(true)
    _group_choice.resize(_groups.size())
    _group_choice.fill(0)
    _active.clear()
    for group: Array in _groups:
        _active.append(int(group[0]))
    _expansions=0
    print("HYD_LAB VARIABLE_CUT_RECOVERY_TRIAL trial=",_recovery_trial+1," groups=",_groups," active=",_active)
    return _capture()

func canonical_index(index: int) -> int:
    return int(sections[index].get("alias_of",index)) if index>=0 and index<sections.size() else index

func distinct_cuts() -> int:
    var count:=0
    for section in sections:
        if not section.has("alias_of"):
            count+=1
    return count

# Never reinterpret an unknown or inconsistent portal as a dry wall.
# Only a concrete native cut violation authorizes another survey or
# a smaller observed head band, preserving the published stock/prefix.
func _native_boundary_retry(receipt: Dictionary) -> bool:
    var why:=str(receipt.get("reason","INVALID_INPUT"))
    var cut:=int(receipt.get("cut",-1))
    print("HYD_LAB VARIABLE_NATIVE_BOUNDARY reason=",why," receipt=",receipt," active=",_active," revision=",revision," generation=",generation)
    if bank_recovery_enabled and why in ["CUT_OUTSIDE_LEFT_BANK","CUT_OUTSIDE_RIGHT_BANK","CUT_BELOW_BOTTOM"] and cut>=0 and cut<_active.size():
        var index:=_active[cut]
        if jobs[index].retry_native_section():
            print("HYD_LAB VARIABLE_NATIVE_RESURVEY mouth=",index+1," cap_ticks=",_requested," same_anchor=true committed=",model!=null)
            return _request(_requested)
        if _candidate.size()==1:
            return _bank_retry("SOURCE_NATIVE_"+why,true)
    return _retry_cuts("SOURCE_BOUNDARY_INVALID_"+why)

static func _valid_capture_size(size: Vector3i) -> bool:
    return mini(size.x,mini(size.y,size.z))>=2 and int(size.x)*int(size.y)*int(size.z)<=SAMPLE_BUDGET

# Grow only the face reached by the native minimax frontier. Geometric
# padding amortizes repeated edge visits; shrink padding to fit the
# existing sample budget, never truncate the requested native root.
static func capture_growth(lo: Vector3i,hi: Vector3i,target: Vector3i) -> Dictionary:
    if (target.x>=lo.x and target.x<hi.x and target.y>=lo.y and target.y<hi.y and target.z>=lo.z and target.z<hi.z):
        return {}
    var span:=hi-lo+Vector3i.ONE
    var pad:=clampi(maxi(span.x,span.z)>>2,4,MAX_CAPTURE_PAD)
    while pad>=1:
        var next_lo:=lo
        var next_hi:=hi
        for axis in [0,1,2]:
            if target[axis]<lo[axis]:
                next_lo[axis]=target[axis]-pad+1
            elif target[axis]>=hi[axis]:
                next_hi[axis]=target[axis]+pad
        if _valid_capture_size(next_hi-next_lo+Vector3i.ONE):
            return {"lo":next_lo,"hi":next_hi}
        pad=pad>>1
    return {}

func _read_capture(lo: Vector3i,hi: Vector3i) -> Dictionary:
    var size:=hi-lo+Vector3i.ONE
    if not _valid_capture_size(size):
        return {}
    var data: Dictionary=geo.capture_field(lo,size)
    if not current() or not data.get("available",false) or data.get("revision")!=revision or data.get("generation")!=generation or data.get("origin")!=lo or data.get("size")!=size or data.get("bytes",PackedByteArray()).size()!=2*size.x*size.y*size.z:
        return {}
    return data

func _capture() -> bool:
    var size:=_hi-_lo+Vector3i.ONE
    if not _valid_capture_size(size):
        return _retry_cuts("SOURCE_CAPTURE_LIMIT_SAMPLES") if bank_recovery_enabled else _fail("SOURCE_CAPTURE_BUDGET")
    var data:=_read_capture(_lo,_hi)
    if data.is_empty():
        return _fail("SOURCE_CAPTURE_UNAVAILABLE")
    var cuts:=PackedFloat64Array()
    for index in _active:
        var s: Dictionary=_candidate[index]
        var a: Vector3=s.anchor
        var f: Vector2=s.forward
        cuts.append_array(PackedFloat64Array([a.x,a.z,f.x,f.y,float(s.left_span_m),float(s.right_span_m),float(s.sill_m)]))
    _probe=ClassDB.instantiate("DomainSnapshotProbe")
    if not is_instance_valid(_probe) or not _probe.has_method("begin_implicit_sections"):
        return _fail("SOURCE_NATIVE_CUT_UNAVAILABLE")
    var begin: Dictionary
    if is_finite(_requested_exact):
        begin=_probe.begin_implicit_sections(data.bytes,_lo,size,revision,generation,_seed,_requested,cuts,_requested_exact)
    else:
        begin=_probe.begin_implicit_sections(data.bytes,_lo,size,revision,generation,_seed,_requested,cuts)
    if begin.get("status")=="INVALID" and begin.has("failure"):
        return _native_boundary_retry(begin.failure)
    if begin.get("status")!="PENDING":
        return _retry_cuts("SOURCE_CUT_START_"+str(begin.get("status")))
    status="GEOMETRY"
    return true

# No hydraulic publication while a frontier is open. Finite-cut native
# jobs resume their actual queue after identical-overlap validation.
func _continue_capture(w: Dictionary) -> bool:
    var t: Vector3i=w.target
    print("HYD_LAB VARIABLE_CAPTURE_FRONTIER target=",t," activation_m=",w.get("boundary_activation_m",NAN)," face=",w.get("boundary_face",[])," lo=",_lo," hi=",_hi," cap_ticks=",_requested," recaptures=",_expansions," active=",_active)
    if t.y<_lo.y:
        # A lower pocket connected only above the published cap does not
        # invalidate the already admitted prefix. Observe it using the
        # SAME native frontier; exact prefix/disjointness still gate commit.
        var activation:=float(w.get("boundary_activation_m",NAN))
        if not bank_recovery_enabled or not _retaining_cuts() or not is_finite(activation) or activation<=STORAGE.cap_m(profile)+0.0001:
            return _fail("UNOBSERVED_LOWER_SOURCE")
        print("HYD_LAB VARIABLE_LOWER_CAPTURE target=",t," activation_m=",activation," retained_cap_m=",STORAGE.cap_m(profile)," prefix_required=true")
    if not bank_recovery_enabled:
        if _expansions>=MAX_RECAPTURES:
            return _retry_cuts("UNLISTED_OUTLET_OR_CAPTURE_LIMIT")
        _lo=_lo.min(t-Vector3i(2,0,2))
        _hi=_hi.max(t+Vector3i(3,2,3))
        _expansions+=1
        _capture()
        return false
    var growth:=capture_growth(_lo,_hi,t)
    if _expansions>=NETWORK_MAX_RECAPTURES or growth.is_empty():
        var why:="SOURCE_CAPTURE_LIMIT_DISPATCH" if _expansions>=NETWORK_MAX_RECAPTURES else "SOURCE_CAPTURE_LIMIT_SAMPLES"
        var activation:=float(w.get("boundary_activation_m",INF))
        if is_finite(activation):
            _frontier_activation_m=minf(_frontier_activation_m,activation)
        print("HYD_LAB VARIABLE_CAPTURE_LIMIT reason=",why," target=",t," activation_m=",w.get("boundary_activation_m",NAN)," cap_ticks=",_requested," retained_ticks=",int(_base.ceiling_ticks) if model==null else limit_ticks)
        return _retry_cuts(why)
    var lo: Vector3i=growth.lo
    var hi: Vector3i=growth.hi
    var data:=_read_capture(lo,hi)
    # Optional padding is a performance choice, not a requirement for
    # observation. If it crosses unloaded tiles, retry just the required
    # root and its samples, provided the original epoch still matches.
    if data.is_empty() and current():
        var minimal_lo:=_lo.min(t)
        var minimal_hi:=_hi.max(t+Vector3i.ONE)
        if minimal_lo!=lo or minimal_hi!=hi:
            lo=minimal_lo
            hi=minimal_hi
            data=_read_capture(lo,hi)
            print("HYD_LAB VARIABLE_CAPTURE_PADDING_RETRY target=",t," known=",not data.is_empty()," lo=",lo," hi=",hi)
    if data.is_empty():
        return _fail("SOURCE_CAPTURE_UNAVAILABLE")
    if not _probe.extend_implicit(data.bytes,lo,hi-lo+Vector3i.ONE,revision,generation):
        return _fail("SOURCE_CAPTURE_RESUME_REJECTED")
    _lo=lo
    _hi=hi
    _expansions+=1
    print("HYD_LAB VARIABLE_CAPTURE_RESUMED target=",t," lo=",_lo," hi=",_hi," samples=",(_hi-_lo+Vector3i.ONE)," recaptures=",_expansions," same_frontier=true")
    return false

# Keep historical aliases out of new SDF clipping and route searches.
# They are not active flows. Their previous proof remains valid in the
# same unchanged epoch; the canonical section is remeasured and checked.
func _next_port() -> bool:
    while _scan<jobs.size() and _retaining_cuts() and _scan<sections.size() and sections[_scan].has("alias_of"):
        _candidate.append(sections[_scan].duplicate(true))
        _paths.append(routes[_scan])
        _scan+=1
    if _scan<jobs.size():
        status="PORTS"
        if bank_recovery_enabled:
            if _retaining_cuts() and _scan<sections.size():
                var retained: Dictionary=sections[_scan]
                jobs[_scan].configure_crest_cap(float(limit_ticks)/16.0,float(retained.left_span_m),float(retained.right_span_m))
            else:
                jobs[_scan].configure_crest_cap(NAN)
        return jobs[_scan].request_absolute(_request_height()) or _fail("PORT_NEXT_REQUEST")
    return _start_cuts()

func _start_cuts() -> bool:
    _groups=PARTITION.committed_groups(sections,_candidate,_paths) if _retaining_cuts() else PARTITION.groups(_candidate,_paths)
    if _groups.is_empty():
        return _fail("PORT_COMMITTED_PLAN_INVALID")
    # At the terminal sub-band, a new nomination can describe the same
    # widening mouth instead of an independent cut. Only merge fresh
    # groups into a unique committed owner with bidirectional measured
    # route evidence; the final native inventory proof remains mandatory.
    if is_finite(_requested_exact):
        var committed_count:=sections.size()
        for i in range(_groups.size()-1,-1,-1):
            var group: Array=_groups[i]
            if int(group[0])<committed_count:
                continue
            var owner:=-1
            for j in _groups.size():
                var canonical:=int(_groups[j][0])
                if canonical>=committed_count:
                    continue
                var compatible:=true
                for index: int in group:
                    if not PARTITION.aliases(_candidate[canonical],_candidate[index],_paths[canonical],_paths[index]):
                        compatible=false
                        break
                if compatible:
                    if owner>=0:
                        owner=-2
                        break
                    owner=j
            if owner>=0:
                _groups[owner].append_array(group)
                _groups.remove_at(i)
    # Only active cut banks define the observation envelope.
    for group: Array in _groups:
        for index: int in group:
            if _retaining_cuts() and index<sections.size() and sections[index].has("alias_of"):
                continue
            for v: Vector3 in _candidate[index].points:
                _lo.x=mini(_lo.x,floori(v.x)-1)
                _lo.z=mini(_lo.z,floori(v.z)-1)
                _hi.x=maxi(_hi.x,ceili(v.x)+1)
                _hi.z=maxi(_hi.z,ceili(v.z)+1)
    _group_choice.resize(_groups.size())
    _group_choice.fill(0)
    _choose_cuts()
    if _retaining_cuts():
        print("HYD_LAB VARIABLE_COMMITTED_CUTS groups=",_groups," active=",_active," cap_ticks=",_requested)
    return _capture()

# A failed NEW saddle nomination is not a published outlet. Try native
# closure using the other cuts, but only a complete current inventory can
# justify this. Every deferred nomination still has to cross an admitted
# native face in _crest_inventory_proof, otherwise the whole transaction fails.
func _defer_subband_nomination(why: String) -> bool:
    if why!="NO_LOCAL_SADDLE_CUT" or not is_finite(_requested_exact) or not _ridge_matches_cap() or _scan<sections.size() or _scan>=jobs.size() or port_ml[_scan]!=0:
        return false
    if _outlet_receipt.get("cap_ticks")!=limit_ticks or _outlet_receipt.get("revision")!=revision or _outlet_receipt.get("generation")!=generation:
        return false
    var receipt: Dictionary=_outlet_receipt.get("receipt",{})
    if receipt.get("status")!="OBSERVED_LOCAL_INVENTORY" or receipt.get("partial",true) or receipt.get("authorized",true):
        return false
    var candidate: Dictionary=_mouths[_scan]
    var pos: Vector3=candidate.get("position",Vector3.INF)
    if not pos.is_finite() or pos.y>=_requested_exact or candidate.get("revision")!=revision or candidate.get("generation")!=generation:
        return false
    if not receipt.get("mouths",[]).has(candidate):
        return false
    _subband_deferred.append(candidate.duplicate(true))
    print("HYD_LAB VARIABLE_SUBBAND_CANDIDATE_DEFER position=",pos," reason=",why," native_inventory_required=true")
    _mouths.remove_at(_scan)
    jobs.remove_at(_scan)
    port_ml.remove_at(_scan)
    actual_lps.remove_at(_scan)
    _remainder.remove_at(_scan)
    _next_port()
    return true

# Generalize the sub-band recovery to ordinary extensions. Failure of
# saddle calibration alone never proves that an outlet is redundant.
func _defer_extension_nomination(why: String) -> bool:
    if why!="NO_LOCAL_SADDLE_CUT" or is_finite(_requested_exact) or not _retaining_cuts() or _scan<sections.size() or _scan>=jobs.size() or port_ml[_scan]!=0:
        return false
    if _outlet_receipt.get("cap_ticks")!=limit_ticks or _outlet_receipt.get("revision")!=revision or _outlet_receipt.get("generation")!=generation or not _outlet_receipt.get("jobs_complete",false):
        return false
    var receipt: Dictionary=_outlet_receipt.get("receipt",{})
    if receipt.get("status")!="OBSERVED_LOCAL_INVENTORY" or receipt.get("partial",true) or receipt.get("authorized",true):
        return false
    var mouth: Dictionary=_mouths[_scan]
    if not receipt.get("mouths",[]).has(mouth) or _nomination_path(mouth).is_empty() or float(mouth.position.y)>=_request_height():
        return false
    _extension_deferred.append(mouth.duplicate(true))
    print("HYD_LAB VARIABLE_EXTENSION_NOMINATION_DEFER position=",mouth.position," reason=",why," native_inventory_required=true cap_m=",_request_height())
    _mouths.remove_at(_scan)
    jobs.remove_at(_scan)
    port_ml.remove_at(_scan)
    actual_lps.remove_at(_scan)
    _remainder.remove_at(_scan)
    _next_port()
    return true

func _nomination_path(mouth: Dictionary) -> PackedVector3Array:
    var path: PackedVector3Array=mouth.get("launch_path",PackedVector3Array()).duplicate()
    var pos: Vector3=mouth.get("position",Vector3.INF)
    var approach: Vector3=mouth.get("approach",Vector3.INF)
    var downstream: Vector3=mouth.get("downstream",Vector3.INF)
    if mouth.get("status")!="OBSERVED_LOCAL_RIM" or mouth.get("authorized",true) or mouth.get("revision")!=revision or mouth.get("generation")!=generation or not pos.is_finite() or not approach.is_finite() or not downstream.is_finite() or path.size()<2 or not path[0].is_equal_approx(pos) or not path[-1].is_equal_approx(downstream) or downstream.y>=pos.y-0.199:
        return PackedVector3Array()
    path.insert(0,approach)
    for k in range(1,path.size()):
        if not path[k].is_finite() or absf(Vector2(path[k].x-path[k-1].x,path[k].z-path[k-1].z).length()-0.5)>0.001:
            return PackedVector3Array()
    return path

# An alias is permitted only for a forward crossing through a unique
# native face at the new cap. No distance from the center heuristic can
# rule out an observed crossing at the shoulder of a wide mouth.
func _nomination_owner(mouth: Dictionary,cuts: Array[Dictionary],cap: float) -> int:
    var path:=_nomination_path(mouth)
    if path.is_empty() or mouth.position.y>=cap:
        return -1
    var owner:=-1
    for i in cuts.size():
        var cut: Dictionary=cuts[i]
        if cut.has("alias_of") or not cut.has("native_faces") or float(cut.control_m)>=cap or float(mouth.position.y)<float(cut.control_m)-PARTITION.MAX_CONTROL_DELTA:
            continue
        # Crossing itself is directional and confined to the actual measured
        # transverse profile. Native support also tests the connected face.
        var faces: PackedFloat64Array=cut.native_faces
        if faces.is_empty() or faces.size()%7!=0:
            continue
        for crossing in PARTITION.crossings(cut,path,cap):
            if NATIVE_RATING.supports(faces,crossing.u,crossing.bed,cap):
                if owner>=0 and owner!=i:
                    return -1
                owner=i
                break
    return owner

func _extension_alias_proof(cuts: Array[Dictionary],cap: float) -> Dictionary:
    var next: Array[Dictionary]=[]
    if not current():
        return {"ok":false}
    for alias: Dictionary in outlet_aliases:
        if _nomination_owner(alias.mouth,cuts,cap)!=int(alias.owner):
            return {"ok":false,"position":alias.mouth.position,"reason":"RETAINED_OWNER_CHANGED"}
        next.append(alias.duplicate(true))
    for mouth: Dictionary in _extension_deferred:
        var owner:=_nomination_owner(mouth,cuts,cap)
        if owner<0:
            return {"ok":false,"position":mouth.position,"reason":"UNOWNED_OR_AMBIGUOUS"}
        next.append({"mouth":mouth.duplicate(true),"owner":owner})
    return {"ok":true,"aliases":next}

# One work dispatch per rendered frame; publish only after every section and
# the entire bounded shape agree. Unlisted boundary is not a dry wall.
func work() -> bool:
    if not current():
        return _fail("SOURCE_EPOCH")
    if status=="OUTLET_SCAN":
        return _work_outlet_scan()
    if status=="PORTS":
        var job: RefCounted=jobs[_scan]
        if not job.work(24,2000):
            return false
        var s: Dictionary=job.result()
        if s.get("status")!="OBSERVED_ADAPTIVE_SECTION":
            if _defer_subband_nomination(str(s.get("reason",""))) or _defer_extension_nomination(str(s.get("reason",""))):
                return false
            print("HYD_LAB VARIABLE_PORT_OBSERVATION_PENDING mouth=",_scan+1," nomination=",_mouths[_scan].get("position")," reason=",s.get("reason")," cap_m=",_request_height())
            _remember_ridge(s)
            return _bank_retry("PORT_"+str(_scan+1)+"_"+str(s.get("reason")))
        var q:=STORAGE.rate(s,_request_height())
        if q.status!="OBSERVED_LOCAL_ESTIMATE":
            return _fail("PORT_SECTION_RATE")
        if _retaining_cuts() and _scan<sections.size() and not routes[_scan].is_empty():
            var old: Dictionary=sections[_scan]
            s.control_m=old.control_m
            s.route_outlet_index=old.route_outlet_index
            if s.anchor!=old.anchor or s.forward!=old.forward or float(s.sill_m)>float(old.control_m)+0.0001 or PARTITION.crossing(s,routes[_scan]).is_empty():
                return _bank_retry("PORT_COMMITTED_ROUTE_"+str(_scan+1),true)
            _candidate.append(s.duplicate(true))
            _paths.append(routes[_scan])
            _scan+=1
            _next_port()
            return false
        _route_section=s.duplicate(true)
        _route_job=ROUTE.new()
        if not _route_job.begin(job,s,_mouths[_scan]):
            return _fail("PORT_ROUTE_START_"+str(_scan+1))
        status="ROUTE"
        return false
    if status=="ROUTE":
        if not _route_job.work(24,2000):
            return false
        var route: Dictionary=_route_job.result
        if _recovery_scanning:
            var opts: Array=_route_options[_recovery_scan]
            # The originally observed witness is always tried first so a
            # completed eager Scout can be retained when its plan still fits.
            for alternative: Dictionary in route.get("alternatives",[]):
                if not opts.has(alternative):
                    opts.append(alternative)
            print("HYD_LAB VARIABLE_CUT_RECOVERY_ROUTE mouth=",_recovery_scan+1," status=",route.status," alternatives=",opts.size()," samples=",route.get("samples",0)," unknown=",route.get("unknown",0))
            _recovery_scan+=1
            return _begin_recovery_route()
        print("HYD_LAB VARIABLE_ROUTE ",route.status," mouth=",_scan+1," revision=",revision," anchor=",_route_section.anchor," sill_m=",_route_section.sill_m," control_m=",route.get("control_m",NAN)," reason=",route.get("reason","")," samples=",route.get("samples",0)," unknown=",route.get("unknown",0)," ridges=",route.get("ridges",0)," rays=",route.get("rays",0)," starts=",route.get("starts",0)," offset_m=",route.get("offset_m",0.0))
        if route.status not in ["OBSERVED","CLOSED"]:
            return _fail("PORT_LONGITUDINAL_WITNESS_"+str(_scan+1))
        _route_section.control_m=route.control_m
        _route_section.route_outlet_index=int(route.get("outlet_index",0))
        _paths.append(route.path)
        _candidate.append(_route_section)
        _route_section={}
        _route_job=null
        _scan+=1
        _next_port()
        return false
    if status!="GEOMETRY":
        return status=="READY"
    var w: Dictionary=_probe.step_implicit(revision,generation,512,2000)
    if w.status=="PENDING":
        return false
    if w.status=="CAPTURE_REQUIRED" and w.has("target"):
        return _continue_capture(w)
    if w.status=="INVALID" and w.has("failure"):
        return _native_boundary_retry(w.failure)
    if w.status!="READY":
        return _retry_cuts("SOURCE_BOUNDARY_"+str(w.status))
    var expanded: Dictionary=_probe.implicit_profile(revision,generation)
    var candidate_model: RefCounted=_probe.implicit_network_model(revision,generation) if bank_recovery_enabled else _probe.implicit_water_model(revision,generation)
    var areas: PackedFloat64Array=w.get("section_cut_areas",PackedFloat64Array())
    var faces: Array=w.get("section_cut_faces",[])
    if expanded.get("status")!="OBSERVED_PROFILE" or not expanded.get("partitioned_control",false) or expanded.get("authorized",true) or not is_instance_valid(candidate_model) or areas.size()!=_active.size() or faces.size()!=_active.size():
        return _retry_cuts("SOURCE_PROFILE_OR_NATIVE_CUT_RECEIPT")
    var accepted: Array[Dictionary]=_candidate.duplicate(true)
    var accepted_paths: Array[PackedVector3Array]=_paths.duplicate()
    var recovered: Dictionary={}
    if _recovery_trial>=0:
        recovered=PARTITION.reconcile(_candidate,_route_options,_groups,_active,areas,faces)
        if not recovered.ok:
            return _retry_cuts(str(recovered.reason))
        accepted.assign(recovered.sections)
        accepted_paths.assign(recovered.routes)
    else:
        var occluded: Array[int]=[]
        for i in _active.size():
            var index:=_active[i]
            var s: Dictionary=accepted[index]
            var q:=STORAGE.rate(s,_request_height())
            if q.get("status")!="OBSERVED_LOCAL_ESTIMATE":
                return _retry_cuts("PORT_COMMITTED_SECTION_RATE_"+str(index+1)) if _retaining_cuts() else _fail("PORT_SECTION_RATE")
            var rating:=NATIVE_RATING.prepare(faces[i],areas[i])
            if rating.is_empty():
                return _retry_cuts("PORT_NATIVE_CUT_INCONSISTENT_"+str(index+1))
            var cap:=_request_height()
            if areas[i]<=0.000001:
                if float(s.sill_m)<cap:
                    occluded.append(i)
            else:
                var witness:=PARTITION.crossing(s,_paths[index])
                if witness.is_empty() or not NATIVE_RATING.supports(faces[i],witness.u,witness.bed,cap):
                    print("HYD_LAB VARIABLE_CUT_WITNESS_DETAIL mouth=",index+1," witness=",witness," native_area_m2=",areas[i]," native_rating_floor=",rating.floor_m," cap_m=",cap)
                    return _retry_cuts("PORT_NATIVE_CUT_WITNESS_"+str(index+1))
                s.control_m=maxf(float(s.control_m),float(rating.floor_m))
            s.native_rating=rating
            s.native_faces=faces[i].duplicate()
            print("HYD_LAB VARIABLE_CUT_RECONCILED mouth=",index+1," native_area_m2=",areas[i]," survey_area_m2=",q.area_m2," control_m=",s.control_m," native_floor_m=",rating.floor_m)
            for alias in _groups[i]:
                if alias!=index:
                    accepted[alias].alias_of=index
        # A completely occluded nomination contributes no native boundary.
        # It is allowed only if its own observed runoff traverses a real
        # retained cut at the same local control. Never hide a blocked but
        # independent candidate, or assign positive discharge to zero area.
        for i in occluded:
            var index:=_active[i]
            var owner: int=-1
            var s: Dictionary=accepted[index]
            for j in _active.size():
                if j==i or areas[j]<=0.000001:
                    continue
                var other:=_active[j]
                var target: Dictionary=accepted[other]
                var a: Vector3=s.anchor
                var b: Vector3=target.anchor
                var f: Vector2=s.forward
                if Vector2(a.x-b.x,a.z-b.z).length()>PARTITION.MAX_ANCHOR_DISTANCE or f.dot(target.forward)<0.7071 or absf(float(s.control_m)-float(target.control_m))>PARTITION.MAX_CONTROL_DELTA:
                    continue
                var witness:=PARTITION.crossing(target,_paths[index])
                if not witness.is_empty() and NATIVE_RATING.supports(faces[j],witness.u,witness.bed,_request_height()):
                    owner=other
                    break
            if owner<0:
                return _retry_cuts("PORT_NATIVE_CUT_OCCLUDED_"+str(index+1))
            for alias in _groups[i]:
                accepted[alias].alias_of=owner
            print("HYD_LAB VARIABLE_CUT_OCCLUDED_ALIAS mouth=",index+1," owner=",owner+1," native_area_m2=",areas[i])
    if _retaining_cuts():
        for i in sections.size():
            var old: Dictionary=sections[i]
            var now: Dictionary=accepted[i]
            if int(now.get("alias_of",i))!=int(old.get("alias_of",i)) or (not old.has("alias_of") and (now.anchor!=old.anchor or now.forward!=old.forward or absf(float(now.control_m)-float(old.control_m))>0.0001)):
                return _retry_cuts("PORT_COMMITTED_IDENTITY_"+str(i+1))
    var next:=expanded.duplicate(true)
    next.status="OBSERVED_STORAGE"
    next.origin=_lo
    next.size=_hi-_lo+Vector3i.ONE
    if not STORAGE.valid(next) or absf(STORAGE.cap_m(next)-_request_height())>0.0000001 or stock_ml>int(next.capacity_ml):
        return _fail("SOURCE_CAPACITY_OR_STOCK")
    if model==null or _same_epoch_extension:
        var prior: Dictionary=_base if model==null else profile
        var old_curve: PackedInt64Array=prior.capacity_samples_ml
        var new_curve: PackedInt64Array=next.capacity_samples_ml
        if next.floor_ticks!=prior.floor_ticks or new_curve.size()<old_curve.size() or new_curve.slice(0,old_curve.size())!=old_curve:
            var mismatch:=-1
            for i in mini(old_curve.size(),new_curve.size()):
                if old_curve[i]!=new_curve[i]:
                    mismatch=i
                    break
            if _retaining_cuts():
                for index in _active:
                    if index>=sections.size():
                        continue
                    var before: Dictionary=sections[index]
                    var after: Dictionary=accepted[index]
                    print("HYD_LAB VARIABLE_CUT_PREFIX_SPANS index=",index," before=",Vector2(before.left_span_m,before.right_span_m)," after=",Vector2(after.left_span_m,after.right_span_m)," sill_before=",before.sill_m," sill_after=",after.sill_m," control=",before.control_m)
            print("HYD_LAB VARIABLE_CUT_PREFIX_DETAIL seed=",_seed," old_floor_ticks=",prior.floor_ticks," new_floor_ticks=",next.floor_ticks," old_samples=",old_curve.size()," new_samples=",new_curve.size()," first_mismatch_index=",mismatch," old_ml=",old_curve[mismatch] if mismatch>=0 else -1," new_ml=",new_curve[mismatch] if mismatch>=0 else -1," old_capacity_ml=",prior.capacity_ml," new_capacity_ml=",next.capacity_ml," cap_ticks=",_requested)
            return _retry_cuts("SOURCE_PREFIX_MISMATCH")
    elif not candidate_model.water_retains_wet_connection(model,level(),height_at(next,stock_ml)):
        return _fail("WET_TOPOLOGY_RECONCILE_REQUIRED")
    var surface: Dictionary=candidate_model.water_section(revision,generation,height_at(next,stock_ml))
    if surface.get("status")!="OBSERVED_WATER_SECTION" or (stock_ml>0 and surface.get("vertices",PackedVector3Array()).is_empty()):
        return _fail("SOURCE_WATER_SECTION")
    var terminal_proof: Dictionary={}
    if is_finite(_requested_exact):
        terminal_proof=_crest_inventory_proof(_outlet_receipt.get("receipt",{}),accepted,accepted_paths,_requested_exact)
        if terminal_proof.is_empty() or port_rate(accepted[int(_ridge_candidate.port)],_requested_exact).get("free_lps",0.0)<=0.0:
            return _fail("SUBBAND_INVENTORY_NOT_RECONCILED")
    var alias_proof:=_extension_alias_proof(accepted,_request_height())
    if not alias_proof.ok:
        print("HYD_LAB VARIABLE_EXTENSION_NOMINATION_PENDING position=",alias_proof.get("position")," reason=",alias_proof.get("reason")," cap_m=",_request_height())
        return _fail("EXTENSION_NOMINATION_NOT_RECONCILED")
    if not _extension_deferred.is_empty():
        print("HYD_LAB VARIABLE_EXTENSION_NOMINATION PASS deferred=",_extension_deferred.size()," aliases=",alias_proof.aliases.size()," cap_m=",_request_height()," exact_prefix=true unique_native_owner=true")
    outlet_aliases.assign(alias_proof.aliases)
    _extension_deferred.clear()
    model=candidate_model
    model_revision=revision
    profile=next
    if limit_ticks!=_requested:
        _ridge_candidate.clear()
        _outlet_receipt.clear()
    limit_ticks=_requested
    if _frontier_activation_m<STORAGE.cap_m(profile)-0.0001:
        _frontier_activation_m=INF
    origin=_lo
    upper=_hi
    sections=accepted
    routes=accepted_paths
    if not recovered.is_empty():
        print("HYD_LAB VARIABLE_CUT_RECOVERY PASS trial=",_recovery_trial+1," owners=",recovered.owners," ports=",distinct_cuts()," prefix_or_wet_connection=true stock_ml=",stock_ml," revision=",revision," generation=",generation)
    _probe=null
    _same_epoch_extension=false
    status="READY"
    if not terminal_proof.is_empty():
        cache_receipt=terminal_proof
        reason="CREST_FLOW_CACHE_OBSERVED"
        print("HYD_LAB VARIABLE_SUBBAND_COMMITTED PASS cap_m=",terminal_proof.cap_m," peak_m=",terminal_proof.peak_m," prior_cap_m=",terminal_proof.prior_cap_m," capacity_ml=",profile.capacity_ml," stock_ml=",stock_ml," ports=",distinct_cuts()," exact_prefix=true inventory_complete=true")
    ready_count+=1
    return true

# A pure integer-mL tick with simultaneous per-port estimates. Higher mouths
# cannot take mass below their own sill, and unavailable inflow isn't counted.
func balance_tick(rates: PackedFloat64Array,sills: PackedFloat64Array,requested_lps: float) -> bool:
    var p: Dictionary=profile if not profile.is_empty() else _base
    if p.is_empty() or rates.size()!=port_ml.size() or sills.size()!=port_ml.size() or not is_finite(requested_lps) or requested_lps<0.0 or requested_lps>1000000.0:
        return false
    var order: Array[int]=[]
    for i in rates.size():
        if not is_finite(rates[i]) or rates[i]<0.0 or rates[i]>1000000.0 or not is_finite(sills[i]):
            return false
        order.append(i)
    order.sort_custom(func(a: int,b: int)->bool: return sills[a]>sills[b] if sills[a]!=sills[b] else a<b)
    var available:=stock_ml
    var next_remainders:=_remainder.duplicate()
    var takes:=PackedInt64Array()
    takes.resize(rates.size())
    for i in order:
        var demand:=rates[i]*100.0+_remainder[i]
        var desired:=floori(demand)
        takes[i]=mini(desired,maxi(0,available-volume_at(p,sills[i]))) if rates[i]>0.0 else 0
        available-=takes[i]
        next_remainders[i]=demand-float(desired) if rates[i]>0.0 else 0.0
    var total:=stock_ml-available
    var dose:=requested_lps*100.0+_in_remainder
    var asked:=floori(dose)
    var add:=mini(asked,maxi(0,int(p.capacity_ml)-available))
    if input_ml>STORAGE.LIMIT_ML-add:
        return false
    stock_ml=available+add
    input_ml+=add
    export_ml+=total
    blocked_input_ml+=asked-add
    _in_remainder=dose-float(asked)
    _remainder=next_remainders
    actual_lps.resize(takes.size())
    for i in takes.size():
        port_ml[i]+=takes[i]
        actual_lps[i]=float(takes[i])/100.0
    ticks+=1
    return conserved()

func tick() -> bool:
    if status!="READY" or not current():
        return false
    var rates:=PackedFloat64Array()
    var sills:=PackedFloat64Array()
    for s in sections:
        var q:=port_rate(s,level())
        if q.status!="OBSERVED_LOCAL_ESTIMATE":
            return _fail("PORT_RATE_AT_CURRENT_LEVEL")
        rates.append(q.free_lps)
        sills.append(s.get("control_m",s.sill_m))
    return balance_tick(rates,sills,source_lps if source_on else 0.0)

func water_vertices() -> PackedVector3Array:
    if base_available() and status in ["PORTS","ROUTE","GEOMETRY","BASE_ONLY"]:
        var base_section: Dictionary=base_model.storage_section(revision,generation,level())
        return base_section.get("vertices",PackedVector3Array()) if base_section.get("status")=="OBSERVED_STORAGE_SECTION" else PackedVector3Array()
    if status!="READY" or not current() or not is_instance_valid(model):
        return PackedVector3Array()
    var s: Dictionary=model.water_section(model_revision,generation,level())
    return s.get("vertices",PackedVector3Array()) if s.get("status")=="OBSERVED_WATER_SECTION" else PackedVector3Array()
