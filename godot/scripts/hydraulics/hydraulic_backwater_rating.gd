extends RefCounted
# Bounded local ideal specific-energy model, not a channel/backwater PDE.
# Each transverse strip uses critical depth until tail depth exceeds it;
# thereafter q = y_tail * sqrt(2*g*(H_high-H_low)). Integrate along
# the observed piecewise-linear bed, splitting at the critical transition.
const RATING := preload("res://scripts/hydraulics/hydraulic_mouth_rating.gd")
const EPS:=0.000000001

static func _side(heights: PackedFloat64Array,high: float,low: float,g: float,dx: float) -> float:
    var integral:=0.0
    var critical_bed:=3.0*low-2.0*high
    var critical_factor:=sqrt(g)*pow(2.0/3.0,1.5)
    var submerged_factor:=sqrt(2.0*g*(high-low))
    for i in range(heights.size()-1):
        var b0:=heights[i]
        var b1:=heights[i+1]
        if b0>=high:
            break
        var span:=dx
        var dry:=b1>=high
        if dry:
            span*= (high-b0)/(b1-b0)
            b1=high
        # Split only if the segment straddles the transition.
        var cuts:=PackedFloat64Array([0.0,1.0])
        if (b0<critical_bed and b1>critical_bed) or (b0>critical_bed and b1<critical_bed):
            cuts=PackedFloat64Array([0.0,(critical_bed-b0)/(b1-b0),1.0])
        for j in range(cuts.size()-1):
            var a:=lerpf(b0,b1,cuts[j])
            var b:=lerpf(b0,b1,cuts[j+1])
            var length:=span*(cuts[j+1]-cuts[j])
            if (a+b)*0.5<critical_bed:
                integral+=length*submerged_factor*(low-(a+b)*0.5)
            elif absf(a-b)<EPS:
                integral+=length*critical_factor*pow(maxf(0.0,high-(a+b)*0.5),1.5)
            else:
                integral+=length*critical_factor*0.4*(pow(maxf(0.0,high-a),2.5)-pow(maxf(0.0,high-b),2.5))/(b-a)
        if dry:
            break
    return integral

static func evaluate(section: Dictionary,a: float,b: float,revision: int,generation: int) -> Dictionary:
    if not is_finite(a) or not is_finite(b):
        return {"status":"INCONCLUSIVE","reason":"INVALID_LEVEL"}
    var crest: Vector3=section.get("crest",Vector3.INF)
    var high:=maxf(a,b)
    var low:=minf(a,b)
    # Reuse all of the observed section, bank and epoch validation.
    var free:=RATING.evaluate(section,high,crest.y,9.81,1000.0,1.0,revision,generation)
    if free.get("status") not in ["ESTIMATED_FREE_DISCHARGE","ZERO_FORWARD_FLOW"]:
        return free
    var ideal:=float(free.q_l_s)
    var direction:=signf(a-b)
    if ideal<=0.0 or direction==0.0:
        return {"status":"OBSERVED_LOCAL_EXCHANGE","q_lps":0.0,"free_lps":ideal,"regime":"ZERO","authorized":false,"certified":false}
    var regime: String="FREE_CRITICAL"
    var q:=ideal
    if low>crest.y+2.0/3.0*(high-crest.y):
        q=1000.0*(_side(section.left,high,low,9.81,float(section.step_m))+_side(section.right,high,low,9.81,float(section.step_m)))
        if not is_finite(q) or q<0.0 or q>ideal+0.000001:
            return {"status":"INCONCLUSIVE","reason":"NUMERIC_RANGE"}
        q=minf(q,ideal)
        regime="SUBMERGED"
    return {"status":"OBSERVED_LOCAL_EXCHANGE","q_lps":direction*q,"free_lps":ideal,"regime":regime,"authorized":false,"certified":false}
