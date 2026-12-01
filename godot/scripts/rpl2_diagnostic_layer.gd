extends Node3D
# RPL2 diagnostic only: two MultiMeshes, no per-parcel Node/RigidBody.
# The native Core retains all mass and collision authority.
var parcel_instances: MultiMeshInstance3D
var basin_instances: MultiMeshInstance3D
var _water: StandardMaterial3D
var _last_parcels := 0
var _last_basins := 0

func configure(shared_material: StandardMaterial3D = null) -> void:
    _water=shared_material
    if _water==null:
        _water=StandardMaterial3D.new()
        _water.albedo_color=Color(0.04,0.58,0.92,0.82)
        _water.transparency=BaseMaterial3D.TRANSPARENCY_ALPHA
        _water.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
        _water.cull_mode=BaseMaterial3D.CULL_DISABLED
    parcel_instances=MultiMeshInstance3D.new()
    parcel_instances.name="RPL2ParcelDiagnostics"
    var ball:=SphereMesh.new()
    ball.radius=1.0
    ball.height=2.0
    ball.radial_segments=8
    ball.rings=4
    ball.material=_water
    var balls:=MultiMesh.new()
    balls.transform_format=MultiMesh.TRANSFORM_3D
    balls.mesh=ball
    balls.instance_count=0
    parcel_instances.multimesh=balls
    add_child(parcel_instances)
    basin_instances=MultiMeshInstance3D.new()
    basin_instances.name="RPL2BasinDiagnostics"
    var disk:=CylinderMesh.new()
    disk.top_radius=1.0
    disk.bottom_radius=1.0
    disk.height=1.0
    disk.radial_segments=20
    disk.material=_water
    var disks:=MultiMesh.new()
    disks.transform_format=MultiMesh.TRANSFORM_3D
    disks.mesh=disk
    disks.instance_count=0
    basin_instances.multimesh=disks
    add_child(basin_instances)

func update_snapshot(data: Dictionary) -> void:
    if parcel_instances==null:
        return
    var parcels:Array=data.get("parcels",[])
    var shape:=parcel_instances.multimesh
    shape.instance_count=parcels.size()
    for i in parcels.size():
        var p:Dictionary=parcels[i]
        var axes:Vector3=p.get("half_axes",Vector3.ONE*0.1)
        var position:Vector3=p.get("position",Vector3.ZERO)
        var state:String=String(p.get("phase","ACTIVE"))
        if state=="UNKNOWN" or state=="TERRAIN_CONFLICT":
            # Diagnostic visibility, never mutation or deletion of fluid.
            axes*=0.96
        shape.set_instance_transform(i,Transform3D(
            Basis().scaled(Vector3(
                maxf(axes.x,0.02),maxf(axes.y,0.02),maxf(axes.z,0.02))),
            position))
    var basins:Array=data.get("basins",[])
    var disks:=basin_instances.multimesh
    disks.instance_count=basins.size()
    for i in basins.size():
        var basin:Dictionary=basins[i]
        var head:float=float(basin.get("head_m",0.0))
        var center:Vector3=basin.get("center",Vector3.ZERO)
        var radius:float=maxf(0.10,float(basin.get("radius",0.3)))
        # Diagnostic surface; rectangular overlays/rock intersections are
        # possible until the post-human RPL geometry stage.
        disks.set_instance_transform(i,Transform3D(
            Basis().scaled(Vector3(radius,0.03,radius)),
            Vector3(center.x,head-0.02,center.z)))
    _last_parcels=parcels.size()
    _last_basins=basins.size()

func get_report()->Dictionary:
    return {"parcel_instances":_last_parcels,"basin_instances":_last_basins,
        "geometry":"diagnostic_multimesh_only","mass_owner":"native_RPL"}
