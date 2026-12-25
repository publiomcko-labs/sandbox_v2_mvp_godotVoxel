extends SceneTree
const INVENTORY=preload("res://scripts/hydraulics/hydraulic_lab_mouth_inventory.gd")
class MockRim extends RefCounted:
    func _height(id: Vector2i,_reference: float) -> float:
        if absi(id.x)<=2 and absi(id.y)<=2:
            return -0.5
        if absi(id.y)<=1:
            if absi(id.x)==3:
                return 0.03
            if absi(id.x)>3:
                return -0.3
        return 1.0
class MockWater extends RefCounted:
    func water_covers(revision: int,generation: int,p: Vector3) -> bool:
        return revision==7 and generation==3 and absf(p.x)<=1.0 and absf(p.z)<=1.0

func _initialize() -> void:
    var top:=PackedVector3Array()
    for x in range(-1,1):
        for z in range(-1,1):
            var a:=Vector3(x,0,z)
            var b:=a+Vector3(1,0,0)
            var c:=a+Vector3(1,0,1)
            var d:=a+Vector3(0,0,1)
            top.append_array(PackedVector3Array([a,b,c,a,c,d]))
    var inventory:=INVENTORY.new()
    var primary: Dictionary={"position":Vector3(1.5,0.03,0),"approach":Vector3(1,-0.5,0),"downstream":Vector3(2,-0.3,0),"activation_ticks":0}
    inventory.begin(MockRim.new(),MockWater.new(),top,primary,7,3,0)
    var done:=false
    for i in range(1000):
        if inventory.work(4,10000):
            done=true
            break
    var result: Dictionary=inventory.result()
    var ok: bool=done and result.mouths.size()==2 and result.mouths[0].position.x>0 and result.mouths[1].position.x<0 and result.crest_samples==6 and not result.partial and not result.certified and not result.authorized
    print("HYD NETWORK MOUTHS FOCAL ", "PASS" if ok else "FAIL"," groups=",result.mouths.size()," crest_samples=",result.crest_samples," partial=",result.partial)
    quit(0 if ok else 1)
