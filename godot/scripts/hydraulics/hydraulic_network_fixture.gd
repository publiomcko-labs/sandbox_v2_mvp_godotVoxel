extends RefCounted
# Only the lab may opt in. The analytic height is also used by the terrain
# graph and the deterministic profile fixture. All coordinates are metres.
# A -> B / C -> D -> E (E is an external outlet, outside this test).
const WELLS := [
    [0.0,-8.0,12.0,0.5,0.5],
    [-12.0,-8.0,8.0,1.0,0.5],
    [12.0,-8.0,8.0,1.0,0.5],
    [0.0,14.0,3.0,0.25,0.75],
    [0.0,28.0,0.0,0.25,0.75],
]
const NAMES := ["A","B","C","D","E"]
const EXPECTED_EDGES := ["A>B","A>C","B>D","C>D"]

static func height(x: float,z: float) -> float:
    var h:=INF
    for w: Array in WELLS:
        h=minf(h,w[2]+w[3]*absf(x-w[0])+w[4]*absf(z-w[1]))
    return h

static func center(i: int) -> Vector3:
    var w: Array=WELLS[i]
    return Vector3(w[0],w[2]+0.25,w[1])

static func outlet_target(basin: int, pos: Vector3) -> int:
    # Select only geometrically observed outlets belonging to the fixture's
    # expected ports. Never synthesize a mouth or authorize a transport.
    if basin==0 and absf(pos.z+8.0)<=1.0 and absf(absf(pos.x)-5.0)<=1.0:
        return 1 if pos.x<0.0 else 2
    if basin in [1,2] and absf(pos.z-3.5)<=2.0 and absf(pos.x-WELLS[basin][0])<=2.0:
        return 3
    return -1

static func edge(a: int,b: int) -> String:
    return NAMES[a]+">"+NAMES[b]
