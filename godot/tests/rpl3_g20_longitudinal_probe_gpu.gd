extends "res://tests/rpl3_g20_partition_gpu.gd"
# Original six-minute / 180 simulated second gate and all brush edits
# remain unchanged. Only record evidence at the terminal observation.
func _finish(reason:String,code:int)->void:
    if runtime!=null and runtime.running:
        var s:Dictionary=_snap()
        var details:Array=[]
        for b in s.get("basins",[]):
            var id:String=String(b.get("id",""))
            var footprint:Dictionary=runtime.session.rpl3_surface_cells(id)
            var mesh:MeshInstance3D=runtime.rpl_diagnostic_layer.get_node_or_null("RPL3Surface_"+id.replace(":","_")) as MeshInstance3D
            var coords:Array=footprint.get("cells",[])
            var lo:Vector2=Vector2(INF,INF)
            var hi:Vector2=Vector2(-INF,-INF)
            for q:Vector2 in coords:
                lo=Vector2(minf(lo.x,q.x),minf(lo.y,q.y))
                hi=Vector2(maxf(hi.x,q.x),maxf(hi.y,q.y))
            var bounds:Dictionary={}
            if mesh!=null and mesh.mesh!=null:
                var aabb:AABB=mesh.get_aabb()
                bounds={"position":aabb.position,"size":aabb.size,"global_position":mesh.global_position}
            details.append({"id":id,"center":b.get("center"),"head_m":b.get("head_m"),"patch_count":b.get("g20_partition_count"),"known":footprint.get("known",false),"truncated":footprint.get("truncated",false),"lo":lo if coords.size()>0 else null,"hi":hi if coords.size()>0 else null,"cell_count":coords.size(),"mesh":bounds,"cells":coords})
        report["terminal_surface_details"]=details
        report["terminal_merge_receipt"]=s.get("g20_last_merge",{})
        report["terminal_sim_s"]=s.get("g20_simulated_seconds",0.0)
        # Read the authoritative SDF along the expected longitudinal
        # corridor. UNKNOWN is retained explicitly, never treated as free.
        var rows:Array=[]
        for ix in range(117,145):
            for iz in range(25,30):
                for level in [-0.95,-0.85,-0.65,-0.45,-0.15,0.0]:
                    var at:Vector3=Vector3(float(ix)+0.5,float(level),float(iz)+0.5)
                    var probe:Dictionary=_probe(at)
                    rows.append({"at":at,"sdf":probe.get("sdf",null),"revision":probe.get("revision",null),"known":not probe.is_empty()})
        report["longitudinal_sdf"]=rows
    super._finish(reason,code)
