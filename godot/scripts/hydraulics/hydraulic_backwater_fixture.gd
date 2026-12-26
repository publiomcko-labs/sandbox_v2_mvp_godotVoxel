extends RefCounted
# Three adjacent diamond wells, two identical shared saddles at y=14.5.
# No lower, unrelated outlet. Integer planes x=-5,+5 are the local interfaces.
const WELLS := [
    [0.0,-8.0,12.0,0.5,0.5,0.0],
    [-8.0,-8.0,13.0,0.5,0.5,0.0],
    [8.0,-8.0,13.0,0.5,0.5,0.0],
]
const NAMES := ["A","B","C"]
static func height(x: float,z: float) -> float:
    var result:=INF
    for w: Array in WELLS:
        result=minf(result,float(w[2])+.5*absf(x-float(w[0]))+.5*absf(z-float(w[1])))
    return result
static func center(i: int) -> Vector3:
    var w: Array=WELLS[i]
    return Vector3(w[0],w[2]+0.25,w[1])
static func outlet_target(basin: int,pos: Vector3) -> int:
    if basin==0 and absf(pos.z+8.0)<=0.01 and absf(absf(pos.x)-5.0)<=0.01 and absf(pos.y-14.5)<=0.01:
        return 1 if pos.x<0 else 2
    return -1
static func edge(a: int,b: int) -> String:
    return NAMES[a]+">"+NAMES[b]
