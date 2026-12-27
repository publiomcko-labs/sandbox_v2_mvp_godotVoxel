extends RefCounted
# Native clipped triangles define the actual connected hydraulic section.
# Decompose each into trapezoids of transverse width w(y). Integrate
# w(y)*sqrt(head-y) analytically, with the same ideal-critical coefficient
# as the prior transverse-bed estimate. No area multiplier or extrapolation.
const COEFF:=1000.0*sqrt(9.81)*pow(2.0/3.0,1.5)*1.5

static func prepare(faces: PackedFloat64Array,area: float) -> Dictionary:
    if faces.size()%7!=0 or not is_finite(area) or area<0.0:
        return {}
    var strips:=PackedFloat64Array()
    var floor_m:=INF
    var sum:=0.0
    for k in range(0,faces.size(),7):
        var pts: Array[Vector2]=[]
        for j in 3:
            var p:=Vector2(faces[k+j*2],faces[k+j*2+1])
            if not p.is_finite():
                return {}
            pts.append(p)
        var activation:=faces[k+6]
        if not is_finite(activation):
            return {}
        pts.sort_custom(func(a: Vector2,b: Vector2)->bool: return a.y<b.y)
        var a:=pts[0]
        var b:=pts[1]
        var c:=pts[2]
        if c.y-a.y<=0.0000001:
            continue
        var mid:=absf(b.x-lerpf(a.x,c.x,(b.y-a.y)/(c.y-a.y)))
        floor_m=minf(floor_m,maxf(float(a.y),activation))
        if b.y-a.y>0.0000001:
            strips.append_array(PackedFloat64Array([a.y,b.y,0.0,mid,activation]))
            sum+=(b.y-a.y)*mid*0.5
        if c.y-b.y>0.0000001:
            strips.append_array(PackedFloat64Array([b.y,c.y,mid,0.0,activation]))
            sum+=(c.y-b.y)*mid*0.5
    if absf(sum-area)>maxf(0.00005,area*0.0001):
        return {}
    return {"strips":strips,"floor_m":floor_m,"area_m2":sum}

# The known runoff witness must actually touch the retained native cut,
# not a portion removed by another half-space or disconnected from source.
static func supports(faces: PackedFloat64Array,u: float,bed: float,cap: float) -> bool:
    for k in range(0,faces.size(),7):
        var ys: Array[float]=[]
        for i in 3:
            var j:=(i+1)%3
            var a:=faces[k+2*i]
            var b:=faces[k+2*j]
            if u<minf(a,b)-0.000001 or u>maxf(a,b)+0.000001:
                continue
            if absf(a-b)<0.000001:
                if absf(u-a)<0.000001:
                    ys.append(faces[k+2*i+1])
                    ys.append(faces[k+2*j+1])
            else:
                ys.append(lerpf(faces[k+2*i+1],faces[k+2*j+1],clampf((u-a)/(b-a),0.0,1.0)))
        if ys.size()>=2 and float(ys.min())<=bed+0.125 and float(ys.max())>maxf(bed, float(ys.min()))+0.00001 and faces[k+6]<cap:
            return true
    return false

static func rate(r: Dictionary,h: float,control: float,cap: float) -> Dictionary:
    if not is_finite(h) or h>cap+0.000001:
        return {"status":"INCONCLUSIVE"}
    var w:=0.0
    var area:=0.0
    var integral:=0.0
    var floor_m:=float(r.floor_m)
    if h>control and is_finite(floor_m):
        var head:=h-maxf(0.0,control-floor_m)
        var strips: PackedFloat64Array=r.strips
        for k in range(0,strips.size(),5):
            var lo:=strips[k]
            var hi:=strips[k+1]
            if h<=strips[k+4] or head<=lo:
                continue
            var end:=minf(hi,head)
            var slope:=(strips[k+3]-strips[k+2])/(hi-lo)
            var w0:=strips[k+2]
            var w1:=maxf(0.0,w0+slope*(end-lo))
            area+=(end-lo)*(w0+w1)*0.5
            if head<=hi:
                w+=w1
            var t0:=head-lo
            var t1:=maxf(0.0,head-end)
            integral+=maxf(0.0,(w0+slope*t0)*(2.0/3.0)*(pow(t0,1.5)-pow(t1,1.5))-slope*(2.0/5.0)*(pow(t0,2.5)-pow(t1,2.5)))
    return {"status":"OBSERVED_LOCAL_ESTIMATE","width_m":w,"area_m2":area,"free_lps":COEFF*integral,"authorized":false}
