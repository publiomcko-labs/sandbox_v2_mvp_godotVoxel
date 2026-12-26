extends RefCounted
# Four wells, the first three identical to the approved backwater fixture.
# B has an additional observed shared saddle toward D, at x=-11.
const WELLS := [
    [0.0,-8.0,12.0,0.5,0.5,0.0],
    [-8.0,-8.0,13.0,0.5,0.5,0.0],
    [8.0,-8.0,13.0,0.5,0.5,0.0],
    [-14.0,-8.0,13.0,0.5,0.5,0.0],
]
const NAMES := ["A","B","C","D"]
static func height(x: float,z: float) -> float:
    var h:=INF
    for w: Array in WELLS:
        h=minf(h,float(w[2])+0.5*absf(x-float(w[0]))+0.5*absf(z-float(w[1])))
    return h
static func center(i: int) -> Vector3:
    var w: Array=WELLS[i]
    return Vector3(w[0],w[2]+0.25,w[1])
static func outlet_target(basin: int,pos: Vector3) -> int:
    if absf(pos.z+8.0)>0.01 or absf(pos.y-14.5)>0.01:
        return -1
    if basin==0:
        if absf(pos.x+5.0)<0.01:
            return 1
        if absf(pos.x-5.0)<0.01:
            return 2
    if basin==1 and absf(pos.x+11.0)<0.01:
        return 3
    return -1
static func edge(a: int,b: int) -> String:
    return NAMES[a]+">"+NAMES[b]
