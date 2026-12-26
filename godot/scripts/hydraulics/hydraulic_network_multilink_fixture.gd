extends RefCounted
# Four terrain wells. A splits; B and C converge in D. B-D is the
# lower reciprocal saddle, C-(BD) is the next, A remains external.
const WELLS := [
    [0.0,-8.0,12.0,0.5,0.5,0.0],
    [-12.0,-8.0,8.0,1.0,0.5,0.0],
    [12.0,-8.0,8.0,1.0,0.625,0.0],
    [0.0,6.0,11.25,0.5,0.75,12.0],
    [0.0,18.0,10.0,1.0,0.75,0.0],
]
const NAMES := ["A","B","C","D","BD","BCD","ABCD","E"]
const EXPECTED_EDGES := ["A>B","A>C","B>D","C>D"]

static func height(x: float,z: float) -> float:
    var h:=INF
    for w: Array in WELLS:
        h=minf(h,w[2]+w[3]*maxf(0.0,absf(x-w[0])-w[5])+w[4]*absf(z-w[1]))
    return h

static func center(i: int) -> Vector3:
    var w: Array=WELLS[4 if i==7 else i]
    return Vector3(w[0],w[2]+0.25,w[1])

static func outlet_target(basin: int,pos: Vector3) -> int:
    if basin==0 and absf(pos.z+8.0)<=1.0 and absf(absf(pos.x)-5.0)<=1.0:
        return 1 if pos.x<0.0 else 2
    if basin in [1,2] and absf(pos.z-3.5)<=2.0 and absf(pos.x-WELLS[basin][0])<=2.0:
        return 3
    if basin==3 and absf(pos.z-3.0)<=2.0 and absf(pos.x+12.0)<=2.0:
        return 1
    if basin==4 and absf(pos.z-2.0)<=2.0 and absf(pos.x-12.0)<=2.0:
        return 2
    if basin==5 and absf(pos.z+8.0)<=1.0 and absf(absf(pos.x)-5.0)<=2.0:
        return 0
    if basin==6 and absf(pos.x)<=2.0 and absf(pos.z-11.0)<=2.0:
        return 7
    return -1

static func edge(a: int,b: int) -> String:
    return NAMES[a]+">"+NAMES[b]
