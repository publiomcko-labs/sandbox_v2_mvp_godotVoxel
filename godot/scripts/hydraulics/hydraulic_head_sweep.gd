extends RefCounted
# Diagnostic only: run the same coupled rate law over a larger observed
# head range. A sample is actual dispatched integer mL, not a predicted Q.
const RATING := preload("res://scripts/hydraulics/hydraulic_mouth_rating.gd")
const SURCHARGE := preload("res://scripts/hydraulics/hydraulic_surcharge.gd")
const UP := [0.10,0.25,0.40,0.45]
const DOWN := [0.40,0.25,0.12]
const MAX_HEAD := 0.50
const SOURCE_LPS := 1200
const RATE_EPS_LPS := 0.01001 # one mL per 100ms, including carry

static func sample(before: Dictionary,after: Dictionary,sections: Array,tails: PackedFloat64Array,revision: int,generation: int) -> Dictionary:
    if sections.size()!=2 or tails.size()!=2 or not before.get("conserved",false) or not after.get("conserved",false) or after.tick!=int(before.tick)+1 or after.rejected_ml!=0:
        return {}
    var area:=float(after.area_m2)
    if not is_finite(area) or area<=0.0 or after.head_m<=0.0:
        return {}
    var moved:=PackedInt64Array()
    var total:=0
    for m in range(2):
        var delta:=int(after.port_ml[m])-int(before.port_ml[m])
        if delta<=0 or absf(float(after.port_lps[m])-float(delta)/(SURCHARGE.DT*1000.0))>0.000001:
            return {}
        moved.append(delta)
        total+=delta
    # Rating uses the level after input and BEFORE that tick's discharge.
    # Recover it from the conserved fixed-planform volume, not post-step Y.
    var eval_level:=float(after.level_m)+float(total)/(area*1000000.0)
    if after.get("expanded",false):
        eval_level=float(after.get("evaluated_level_m",NAN))
        if not is_finite(eval_level) or eval_level<float(after.level_m):
            return {}
    var expected:=PackedFloat64Array()
    for m in range(2):
        var result:=RATING.evaluate(sections[m],eval_level,tails[m],9.81,1000.0,1.0,revision,generation)
        if result.get("status")!="ESTIMATED_FREE_DISCHARGE" or absf(float(result.q_l_s)-float(after.port_lps[m]))>RATE_EPS_LPS:
            return {}
        expected.append(float(result.q_l_s))
    return {"head_m":float(after.head_m),"evaluated_head_m":eval_level-float(sections[0].crest.y),"q_lps":after.port_lps.duplicate(),"expected_lps":expected,"moved_ml":moved,"tick":int(after.tick)}

static func monotonic(previous: Dictionary,current: Dictionary,rising: bool) -> bool:
    if current.is_empty():
        return false
    if previous.is_empty():
        return true
    if (float(current.head_m)>float(previous.head_m))!=rising or current.tick<=previous.tick:
        return false
    for m in range(2):
        if float(current.q_lps[m])==float(previous.q_lps[m]) or (float(current.q_lps[m])>float(previous.q_lps[m]))!=rising:
            return false
    return true
