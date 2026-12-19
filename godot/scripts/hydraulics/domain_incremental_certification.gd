extends RefCounted
var observer = preload("res://scripts/hydraulics/domain_incremental_observer.gd").new()
var index := 0
var calls := 0
var operations := 0
var peak := 0
var over := 0
var mixed_seen := false
var results := {2: [3995117,54,4,true,true], 4: [15512939,695,16,true,true], 8: [49841552,4903,60,true,true], 16: [120674804,9863,146,true,true]}
var expected_ops := {2:10203,4:47697,8:197425,16:440223}
var signatures_ops := {}
var idle_calls := 0
var idle_peak := 0
var revision := -1
var active := false
var total_calls := 0
var draining := false
var cleanup_calls := 0
var cleanup_peak := 0
var seen_peak := 0
var failure := ""
var terminal_reads := -1
var terminal_peak := -1

func step(runtime: Node, center: Vector3) -> String:
    if draining:
        var t := Time.get_ticks_usec()
        var d: Dictionary = observer.drain(4096, 800)
        var us := Time.get_ticks_usec()-t
        cleanup_calls += 1
        cleanup_peak = maxi(cleanup_peak, us)
        peak = maxi(peak, us)
        if us > 2000:
            over += 1
            print("DOM6D3F4C_CLEANUP_OVER total_us=",us)
        if d.get("authorized", true) or cleanup_calls > 100000:
            return "FAIL cleanup contract"
        if d.get("status") == "DRAINING":
            return "WAIT"
        if d.get("status") != "IDLE":
            return "FAIL cleanup " + str(d)
        draining = false
        if failure == "":
            if d.get("session_live",true) or int(d.get("sdf_reads",-1)) != terminal_reads or int(d.get("peak_bytes",-1)) != terminal_peak:
                return "FAIL cleanup telemetry " + str(d)
            print("DOM6D3F4C_DRAINED ",d)
        if failure != "":
            return failure
        return "WAIT"
    if index == 12:
        var idle_start := Time.get_ticks_usec()
        var idle: Dictionary = observer.drain(4096,800)
        var idle_us := Time.get_ticks_usec() - idle_start
        idle_peak = maxi(idle_peak,idle_us)
        idle_calls += 1
        if idle.get("status") != "IDLE" or idle.get("authorized",true) or idle.get("session_live",true) or idle.has("sdf_reads"):
            return "FAIL idle contract " + str(idle)
        if idle_calls < 120:
            return "WAIT"
        print("DOM6D3F4C_METRICS completed=",index," calls=",total_calls," max_us=",peak," over_target=",over," cleanup_calls=",cleanup_calls," cleanup_max_us=",cleanup_peak," seen_peak=",seen_peak," idle_calls=",idle_calls," idle_max_us=",idle_peak)
        if not mixed_seen or total_calls <= 1 or over > 0 or idle_peak > 2000:
            return "FAIL coverage or frame target"
        return "PASS"
    var q: RefCounted = runtime.geometry_query
    var terrain: VoxelLodTerrain = runtime.terrain
    var root := Vector3i(terrain.to_local(center).floor()) + Vector3i(-2,-2,-2)
    var width: int = [2,4,8,16][int(index / 3.0)]
    var budget: int = [256,2048,4096][index % 3]
    if revision == -1:
        revision = q.revision
    if q.revision != revision:
        return "FAIL revision"
    var start := Time.get_ticks_usec()
    if not active:
        var begun: Dictionary = observer.begin(q, root*16+Vector3i(8,8,8), root, root+Vector3i(width-1,0,width-1), (root.y+1)*16)
        if begun.get("status") != "PENDING" or begun.get("authorized",true):
            return "FAIL begin " + str(begun)
        active = true
        var begin_us := Time.get_ticks_usec()-start
        peak = maxi(peak,begin_us)
        if begin_us > 2000:
            over += 1
        print("DOM6D3F4C_BEGIN width=",width," budget=",budget," total_us=",begin_us)
        return "WAIT"
    var r: Dictionary = observer.advance(budget, 800)
    var elapsed := Time.get_ticks_usec()-start
    peak = maxi(peak,elapsed)
    if elapsed > 2000:
        over += 1
    calls += 1
    total_calls += 1
    var n: int = r.get("operations",-1)
    operations += n
    if n < 0 or n > budget or r.get("authorized",true) or q.revision != revision:
        return "FAIL contract " + str(r)
    var status: String = r.get("status","")
    var capacity: int = r.get("capacity_ml",-1)
    var reads: int = r.get("reads",-1)
    if reads < 0 or reads > width*width or capacity < 0 or capacity > width*width*1000000:
        return "FAIL bounds " + str(r)
    mixed_seen = mixed_seen or r.get("mixed",false)
    seen_peak = maxi(seen_peak, int(r.get("seen_count", -1)))
    if int(r.get("seen_limit", -1)) != 65536 or int(r.get("seen_count", -1)) < 0 or seen_peak > 65536:
        observer.cancel()
        draining = true
        failure = "FAIL seen limit"
        return "WAIT"
    if calls % 100 == 0 or elapsed > 2000 or status != "PENDING":
        print("DOM6D3F4C_STEP width=",width," budget=",budget," call=",calls," total_us=",elapsed," result=",r)
    if status == "PENDING":
        if capacity != 0 or calls >= 10000:
            return "FAIL incomplete or progress limit"
        return "WAIT"
    if status != "LEVEL_REACHED":
        draining = true
        failure = "FAIL terminal " + str(r)
        return "WAIT"
    var signature := [capacity,r.get("leaves"),reads,r.get("boundary"),r.get("mixed")]
    if results.has(width) and results[width] != signature:
        return "FAIL determinism " + str(width)
    if width == 2 and signature != [3995117,54,4,true,true] or width == 4 and signature != [15512939,695,16,true,true]:
        draining = true
        failure = "FAIL historical signature " + str(signature)
        return "WAIT"
    if operations > int(expected_ops[width]):
        draining = true
        failure = "FAIL signature or operation reduction " + str(operations)
        return "WAIT"
    if signatures_ops.has(width) and signatures_ops[width] != operations:
        return "FAIL operation determinism"
    signatures_ops[width] = operations
    if width == 16 and operations != 242905:
        return "FAIL selected variant operations"
    terminal_reads = int(r.get("sdf_reads",-1))
    terminal_peak = int(r.get("peak_bytes",-1))
    var face_tiles: int = r.get("face_tiles",-1)
    var queue_pops: int = r.get("queue_pops",-1)
    var capacity_ops: int = r.get("capacity_ops",-1)
    if terminal_reads != reads or int(r.get("root_requests",-1)) < terminal_reads or terminal_peak <= 0 or terminal_peak > 128*1024*1024 or face_tiles < 0 or queue_pops < 0 or int(r.get("queue_batched_entries",-1)) < 0 or int(r.get("queue_cache_hits",-1)) + int(r.get("queue_tree_checks",-1)) != queue_pops or capacity_ops != int(r.get("leaves",-1))+1 or face_tiles+queue_pops+capacity_ops+1 != operations:
        draining = true
        failure = "FAIL telemetry " + str(r)
        return "WAIT"
    print("DOM6D3F4C_TELEMETRY ",r)
    results[width] = signature
    print("DOM6D3F4C_COMPLETE width=",width," budget=",budget," calls=",calls," operations=",operations," result=",signature)
    index += 1
    active = false
    calls = 0
    operations = 0
    draining = true
    return "WAIT"
