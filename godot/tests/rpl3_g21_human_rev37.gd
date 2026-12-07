extends "res://tests/rpl3_g21_relay_rev7_closure.gd"
# Original human replay: 37 accepted ordinary excavations from F9.
# Clock is monotonic wall time; exact per-edit simulation ticks/camera
# were not recorded. Preserve positions, radius, order and original
# elapsed schedule, record actual timing, and separate all added edits.
var human_rows:Array=[]
var human_peak_capacity:int=0
var human_peak_received:int=0
var human_peak_nodes:int=0
var human_peak_pages:int=0
var human_peak_sill:bool=false
var human_peak_relay:int=0
var human_origin:=Vector3(114.0861,-3.695401,50.65274)

func _human_sample(s:Dictionary,phase:String)->Dictionary:
    var step:Dictionary=runtime.last_rpl2_step
    var owners:Array=[]
    var mouth_rows:Array=[]
    var nearby:int=0
    var mobile:int=0
    var internal:int=0
    var relay:int=0
    var false_sill:int=0
    var work_signature:Dictionary={}
    var routes:Dictionary={}
    var structural:Array=[]
    for p:Dictionary in s.get("parcels",[]):
        var n:int=int(p.get("litres",0))
        mobile+=n
        var at:Vector3=p.get("position",Vector3.ZERO)
        if Vector2(at.x-human_origin.x,at.z-human_origin.z).length()<=6.548:
            nearby+=n
        var src:String=String(p.get("source_opening",""))
        routes[src]=int(routes.get(src,0))+n
    for o:Dictionary in s.get("openings",[]):
        internal+=int(o.get("r14_uncrossed_internal_litres",0))
        relay+=int(o.get("relay_litres",0))
        mouth_rows.append({"id":o.get("id",""),"source":o.get("source",""),
            "revision":o.get("revision",0),"sill":o.get("sill_m",0),
            "relay":o.get("relay_litres",0),"internal":o.get("r14_uncrossed_internal_litres",0)})
    for owner:Dictionary in s.get("basins",[]):
        var cut:Dictionary=owner.get("g20_cut",{})
        var at:Vector3=owner.get("center",Vector3.ZERO)
        var id:String=String(owner.get("id",""))
        var physical:bool=bool(cut.get("physical_sill",false))
        var mouths:int=0
        for opening:Dictionary in s.get("openings",[]):
            if String(opening.get("source",""))==id:
                mouths+=1
        if physical and mouths==0:
            false_sill+=1
        if bool(cut.get("structural_limit",false)):
            structural.append(id)
        if phase=="original" and Vector2(at.x-human_origin.x,at.z-human_origin.z).length()<=6.548:
            human_peak_capacity=maxi(human_peak_capacity,int(owner.get("capacity_litres",0)))
            human_peak_received=maxi(human_peak_received,int(owner.get("received_litres",0)))
            human_peak_nodes=maxi(human_peak_nodes,int(cut.get("visited_nodes",0)))
            human_peak_pages=maxi(human_peak_pages,int(cut.get("work_pages",0)))
            human_peak_sill=human_peak_sill or physical
            human_peak_relay=maxi(human_peak_relay,int(owner.get("relay_litres",0)))
        owners.append({"id":id,"center":at,"litres":owner.get("litres",0),
            "capacity":owner.get("capacity_litres",0),"received":owner.get("received_litres",0),
            "from":owner.get("received_from_outlet_litres",{}),"relay":owner.get("relay_litres",0),
            "retention":owner.get("relay_retention_litres",0),"head":owner.get("head_m",0),
            "sill":owner.get("spill_m",0),"cut":cut,"dirty":owner.get("geometry_dirty",true),
            "blockers":owner.get("g20_publication_blockers",[]),
            "revision":owner.get("revision",0),"generation":owner.get("surface_generation",0),
            "sill_candidates":owner.get("r14_sill_candidates",[]),"mouth_count":mouths,
            "partition_count":owner.get("g20_partition_count",0),
            "effective_external_sill":owner.get("g21_effective_external_sill_m",null),
            "conditional_mouth_count":owner.get("g21_conditional_mouth_count",0),
            "relay_geometry_cache_hits":owner.get("relay_geometry_cache_hits",0),
            "relay_external_cache_hits":owner.get("relay_external_cache_hits",0)})
        work_signature[id]=[owner.get("litres",0),owner.get("received_litres",0),
            owner.get("relay_attempts",0),owner.get("relay_sdf_queries",0),
            owner.get("g20_intake_sdf_queries",0),cut.get("sdf_queries",0),
            cut.get("attempts",0),owner.get("surface_generation",0)]
    var row:Dictionary={"phase":phase,"sim_s":s.get("g20_simulated_seconds",0),
        "revision":runtime.last_revision,"fps":Engine.get_frames_per_second(),
        "owners":owners,"mouths":mouth_rows,"source_emitted":_source_emission(s),"mobile_litres":mobile,
        "nearby_mobile_litres":nearby,"route_mobile_litres":routes,
        "relay":relay,"internal_return":internal,"false_sill":false_sill,
        "physical_direct_litres":s.get("g21_physical_direct_transfer_litres",0),
        "physical_interfaces":s.get("g21_physical_interfaces",[]),
        "structural_limit_owners":structural,"work_signature":work_signature,
        "mass_balance_litres":baseline-int(s.get("reservoir_litres",0))-mobile,
        "ledger_exact":s.get("ledger_exact",false),"sdf_queries":step.get("sdf_queries",0),
        "motion_ms":step.get("rpl3_motion_ms",0),"step_ms":step.get("rpl3_step_ms",0),
        "absorber_ms":step.get("rpl3_absorber_survey_ms",0),
        "absorber_prepare_ms":step.get("rpl3_absorber_prepare_ms",0),
        "absorber_parcels_ms":step.get("rpl3_absorber_parcels_ms",0),
        "interface_ms":step.get("rpl3_interface_ms",0),
        "owner_turn_ms":step.get("rpl3_owner_turn_ms",0),
        "remap_ms":step.get("rpl3_remap_ms",0),
        "intake_contact_ms":step.get("rpl3_intake_contact_ms",0),
        "relay_ms":step.get("rpl3_relay_ms",0),
        "relay_external_ms":step.get("rpl3_relay_external_ms",0),
        "relay_geometry_lookup_ms":step.get("rpl3_relay_geometry_lookup_ms",0),
        "relay_geometry_proof_ms":step.get("rpl3_relay_geometry_proof_ms",0),
        "relay_geometry_cache_hits":step.get("relay_geometry_cache_hits",0),
        "relay_external_cache_hits":step.get("relay_external_cache_hits",0),
        "relay_external_lookup_ms":step.get("rpl3_relay_external_lookup_ms",0),
        "relay_external_proof_ms":step.get("rpl3_relay_external_proof_ms",0),
        "remap_pending":step.get("relay_remap_pending",0),
        "relay_count_tick":step.get("relay_count",0)}
    human_rows.append(row)
    report["human_samples"]=human_rows
    return row

# §3.8 I3: the historic numeric gate stays visible as a diagnostic.
# A smaller physical basin is acceptable ONLY on an exact, revisioned
# local mouth, sustained relay and actual distinct recipient receipts.
# Compare the actual load against the previous reconstructed replay.
func _human_progress(original:Dictionary)->Dictionary:
    var end:float=float(original.get("sim_s",0))
    var exact_load:bool=int(original.get("source_emitted",0))>=193276
    var receipts:Array=[]
    var accepted:bool=false
    for owner:Dictionary in original.get("owners",[]):
        var id:String=String(owner.get("id",""))
        var at:Vector3=owner.get("center",Vector3.ZERO)
        if Vector2(at.x-human_origin.x,at.z-human_origin.z).length()>6.548:
            continue
        var previous30:Dictionary={}
        var previous15:Dictionary={}
        var first:Dictionary={}
        for row:Dictionary in human_rows:
            if row.get("phase","")!="original":
                continue
            var when:float=float(row.get("sim_s",0))
            for prior:Dictionary in row.get("owners",[]):
                if String(prior.get("id",""))!=id:
                    continue
                if first.is_empty():
                    first=prior
                if when<=end-30.0:
                    previous30=prior
                if when<=end-15.0:
                    previous15=prior
        var received:int=int(owner.get("received",0))
        var cap:int=int(owner.get("capacity",0))
        var growth:bool=cap>83590 and received>83590 and not previous30.is_empty() and not previous15.is_empty() and received>int(previous15.get("received",received)) and int(previous15.get("received",0))>int(previous30.get("received",0))
        var cut:Dictionary=owner.get("cut",{})
        var sill:float=float(owner.get("sill",0))
        var proof_ids:Array=[]
        for proof:Dictionary in owner.get("sill_candidates",[]):
            if not bool(proof.get("accepted",false)) or not bool(proof.get("minimum_birth_certified",false)) or float(proof.get("flow_area_m2",0))<=0 or float(proof.get("flow_width_m",0))<=0 or float(proof.get("external_drop_m",0))<=0 or absf(float(proof.get("sill_m",0))-sill)>0.00001:
                continue
            for mouth:Dictionary in original.get("mouths",[]):
                if String(mouth.get("source",""))==id and int(mouth.get("revision",-1))==int(owner.get("revision",-2)) and absf(float(mouth.get("sill",0))-sill)<0.00001 and int(mouth.get("relay",0))>0 and int(mouth.get("internal",1))==0:
                    if not proof_ids.has(mouth.get("id","")):
                        proof_ids.append(mouth.get("id",""))
        var arrived:int=0
        for dest:Dictionary in original.get("owners",[]):
            if String(dest.get("id",""))==id:
                continue
            for mouth_id in proof_ids:
                arrived+=int(dest.get("from",{}).get(mouth_id,0))
        var relay_delta1:int=int(previous15.get("relay",0))-int(previous30.get("relay",0))
        var relay_delta2:int=int(owner.get("relay",0))-int(previous15.get("relay",0))
        var physical:bool=bool(cut.get("physical_sill",false)) and bool(cut.get("bracket_refined",false)) and not bool(owner.get("dirty",true)) and int(owner.get("revision",-1))==37 and int(owner.get("litres",0))<=int(owner.get("retention",0)) and absf(float(owner.get("head",0))-sill)<=0.01 and not proof_ids.is_empty() and not previous15.is_empty() and not previous30.is_empty() and relay_delta1>0 and relay_delta2>0 and arrived>0
        # A dirty receipt or a still-disputed retained prefix is not progress.
        var clean:bool=not bool(owner.get("dirty",true)) and owner.get("blockers",[]).is_empty() and not bool(cut.get("structural_limit",false))
        var passes:bool=exact_load and clean and (growth or physical)
        accepted=accepted or passes
        receipts.append({"owner":id,"initial":first,"final":owner,"growth":growth,
            "physical":physical,"proof_mouths":proof_ids,"distinct_arrived":arrived,
            "relay_windows":[relay_delta1,relay_delta2],"clean":clean,"accepted":passes})
    return {"accepted":accepted,"load":original.get("source_emitted",0),
        "prior_load":193276,"load_at_least_prior":exact_load,"receipts":receipts,
        "historical_numeric_gate":human_peak_capacity>83590 and human_peak_received>83590 and human_peak_nodes>32768 and human_peak_pages>0}

# Read-only evidence on original-phase FAIL. No simulation frame,
# terrain mutation, source mutation, gate change or forced residency.
# Samples describe the field, not a certificate of a separating wall.
func _human_interface_grid(origin:Vector3,dims:Vector3i,spacing:float,rev:int)->Dictionary:
    var values:Array=[]
    var unknown:int=0
    var wrong_revision:int=0
    for iy in range(dims.y):
        for iz in range(dims.z):
            for ix in range(dims.x):
                var p:Vector3=origin+Vector3(ix,iy,iz)*spacing
                var v:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,p)
                var correct:bool=int(v.get("revision",-1))==rev
                if not correct:
                    wrong_revision+=1
                if not correct or not bool(v.get("known",false)):
                    values.append(null)
                    unknown+=1
                else:
                    values.append(float(v["sdf"]))
    return {"origin":[origin.x,origin.y,origin.z],"dimensions":[dims.x,dims.y,dims.z],
        "spacing_m":spacing,"order":"y,z,x","values":values,
        "unknown":unknown,"wrong_revision":wrong_revision}

func _human_joint_gap_probe(owner:Dictionary)->Dictionary:
    # Read-only samples locate the first failed old/candidate coverage pair.
    # SDF observations explain the gap but never authorize a union.
    if OS.get_environment("G21_JOINT_GAP_SDF")!="1":
        return {}
    var cut:Dictionary=owner.get("g20_cut",{})
    var joint:Dictionary=cut.get("joint_reconstruction",{})
    if not bool(joint.get("coverage_missing_cell_valid",false)):
        return {"state":"NO_RECORDED_GAP"}
    var revision:int=int(owner.get("revision",-1))
    var spacing:float=float(cut.get("horizontal_spacing_m",.375))
    var anchor_x:float=float(joint.get("coverage_anchor_x_m",0.0))
    var anchor_z:float=float(joint.get("coverage_anchor_z_m",0.0))
    var old_x:float=float(joint.get("coverage_missing_old_x_m",0.0))
    var old_y:float=float(joint.get("coverage_missing_old_y_m",0.0))
    var old_z:float=float(joint.get("coverage_missing_old_z_m",0.0))
    var support_x:float=float(joint.get("coverage_missing_support_x_m",old_x))
    var support_y:float=float(joint.get("coverage_missing_support_y_m",old_y))
    var support_z:float=float(joint.get("coverage_missing_support_z_m",old_z))
    var key_x:int=int(joint.get("coverage_missing_key_x",0))
    var key_z:int=int(joint.get("coverage_missing_key_z",0))
    var candidate_cell_keys:Array=joint.get("coverage_missing_candidate_keys",[])
    var present_cell_keys:Array=joint.get("coverage_missing_present_keys",[])
    var points:Array=[]
    var x_keys:Array[int]=[floori((support_x-anchor_x)/spacing),ceili((support_x-anchor_x)/spacing)]
    var z_keys:Array[int]=[floori((support_z-anchor_z)/spacing),ceili((support_z-anchor_z)/spacing)]
    for x:int in x_keys:
        for z:int in z_keys:
            var at:=Vector3(anchor_x+x*spacing,support_y,anchor_z+z*spacing)
            var sample:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,at)
            points.append({"key":[x,z],"position":at,"known":sample.get("known",false),
                "revision":sample.get("revision",-1),"sdf":sample.get("sdf",0.0),
                "is_missing_candidate_key":x==key_x and z==key_z,
                "is_candidate_layer_cell":present_cell_keys.has([x,z])})
    var direct:Array=[]
    var line_known_free:bool=true
    var source_center:=Vector3(old_x,old_y,old_z)
    var old_point:=Vector3(support_x,support_y,support_z)
    var missing_point:=Vector3(anchor_x+key_x*spacing,support_y,anchor_z+key_z*spacing)
    for i:int in range(9):
        var at:=old_point.lerp(missing_point,float(i)/8.0)
        var sample:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,at)
        var known:bool=bool(sample.get("known",false)) and int(sample.get("revision",-2))==revision
        var sdf:float=float(sample.get("sdf",0.0))
        line_known_free=line_known_free and known and sdf>0.0
        direct.append({"position":at,"known":known,"revision":sample.get("revision",-1),"sdf":sdf})
    # Sample the exact horizontal intersection of the old and missing
    # candidate footprints at quarter-voxel spacing. This is diagnostic
    # context only; finite samples never prove continuous coverage.
    var overlap_min_x=maxf(old_x-spacing*.5,missing_point.x-spacing*.5)
    var overlap_max_x=minf(old_x+spacing*.5,missing_point.x+spacing*.5)
    var overlap_min_z=maxf(old_z-spacing*.5,missing_point.z-spacing*.5)
    var overlap_max_z=minf(old_z+spacing*.5,missing_point.z+spacing*.5)
    var overlap_step:float=.0125
    var overlap_nx:int=maxi(2,ceili((overlap_max_x-overlap_min_x)/overlap_step)+1)
    var overlap_nz:int=maxi(2,ceili((overlap_max_z-overlap_min_z)/overlap_step)+1)
    var overlap_known:int=0
    var overlap_free:int=0
    var overlap_solid:int=0
    var overlap_unknown:int=0
    var overlap_min_sdf:float=INF
    var overlap_max_sdf:float=-INF
    for iz:int in range(overlap_nz):
        for ix:int in range(overlap_nx):
            var fx:float=float(ix)/float(overlap_nx-1)
            var fz:float=float(iz)/float(overlap_nz-1)
            var at:=Vector3(lerpf(overlap_min_x,overlap_max_x,fx),support_y,
                lerpf(overlap_min_z,overlap_max_z,fz))
            var sample:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,at)
            if not bool(sample.get("known",false)) or int(sample.get("revision",-2))!=revision:
                overlap_unknown+=1
                continue
            var sdf:float=float(sample.get("sdf",0.0))
            overlap_known+=1
            overlap_min_sdf=minf(overlap_min_sdf,sdf)
            overlap_max_sdf=maxf(overlap_max_sdf,sdf)
            if sdf>0.0:
                overlap_free+=1
            else:
                overlap_solid+=1
    var overlap_y_low:float=float(joint.get("coverage_missing_overlap_low_m",old_y))
    var overlap_y_high:float=float(joint.get("coverage_missing_overlap_high_m",old_y))
    var overlap_y_step:float=.0125
    var overlap_ny:int=maxi(2,ceili((overlap_y_high-overlap_y_low)/overlap_y_step)+1)
    var volume_known:int=0
    var volume_free:int=0
    var volume_solid:int=0
    var volume_unknown:int=0
    var volume_min_sdf:float=INF
    var volume_max_sdf:float=-INF
    for iy:int in range(overlap_ny):
        var fy:float=float(iy)/float(overlap_ny-1)
        var y:float=lerpf(overlap_y_low,overlap_y_high,fy)
        for iz:int in range(overlap_nz):
            var fz:float=float(iz)/float(overlap_nz-1)
            var z:float=lerpf(overlap_min_z,overlap_max_z,fz)
            for ix:int in range(overlap_nx):
                var fx:float=float(ix)/float(overlap_nx-1)
                var x:float=lerpf(overlap_min_x,overlap_max_x,fx)
                var sample:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,Vector3(x,y,z))
                if not bool(sample.get("known",false)) or int(sample.get("revision",-2))!=revision:
                    volume_unknown+=1
                    continue
                var sdf:float=float(sample.get("sdf",0.0))
                volume_known+=1
                volume_min_sdf=minf(volume_min_sdf,sdf)
                volume_max_sdf=maxf(volume_max_sdf,sdf)
                if sdf>0.0:
                    volume_free+=1
                else:
                    volume_solid+=1
    var neighbor_routes:Array=[]
    for candidate:Dictionary in points:
        if bool(candidate.get("is_missing_candidate_key",false)):
            continue
        var target:Vector3=candidate.get("position",Vector3.ZERO)
        var length:float=old_point.distance_to(target)
        var travelled:float=0.0
        var route_known_free:bool=true
        var route_min_sdf:float=INF
        var route_probes:int=0
        for route_step:int in range(2048):
            var at:Vector3=target if length<=1e-12 else old_point.lerp(target,travelled/length)
            var sample:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,at)
            if not bool(sample.get("known",false)) or int(sample.get("revision",-2))!=revision:
                route_known_free=false
                break
            var sdf:float=float(sample.get("sdf",0.0))
            route_probes+=1
            route_min_sdf=minf(route_min_sdf,sdf)
            if not is_finite(sdf) or sdf<=.001:
                route_known_free=false
                break
            if travelled>=length-1e-9:
                break
            travelled=minf(length,travelled+minf(.025,(sdf-.001)*.8))
        neighbor_routes.append({"key":candidate.get("key",[]),"target":target,
            "known_free":route_known_free,"probes":route_probes,"min_sdf_m":route_min_sdf})
    return {"state":"SDF_DIAGNOSTIC_ONLY","owner":joint.get("coverage_missing_owner",""),
        "revision":revision,"old_layer":joint.get("coverage_missing_old_layer",-1),
        "old_cell":joint.get("coverage_missing_old_cell",-1),"candidate_layer":joint.get("coverage_missing_new_layer",-1),
        "candidate_layer_cells":joint.get("coverage_missing_layer_cells",0),
        "candidate_slices":joint.get("coverage_candidate_slices",0),
        "candidate_cells":joint.get("coverage_candidate_cells",0),
        "old_point":old_point,"source_center":source_center,"source_support":old_point,
        "subarea":joint.get("coverage_missing_subarea",-1),
        "candidate_cell_keys":candidate_cell_keys,"present_candidate_cell_keys":present_cell_keys,
        "candidate_head_m":joint.get("coverage_missing_candidate_head_m",0.0),
        "missing_key":[key_x,key_z],"candidate_centers":points,
        "direct_segment_samples":direct,"direct_segment_known_free":line_known_free,
        "overlap_sample":{"step_m":overlap_step,"dimensions":[overlap_nx,overlap_nz],
            "bounds_xz":[overlap_min_x,overlap_max_x,overlap_min_z,overlap_max_z],
            "known":overlap_known,"free":overlap_free,"solid":overlap_solid,
            "unknown":overlap_unknown,"min_sdf_m":overlap_min_sdf,"max_sdf_m":overlap_max_sdf},
        "overlap_volume_sample":{"step_m":overlap_step,"dimensions":[overlap_nx,overlap_ny,overlap_nz],
            "bounds_xyz":[overlap_min_x,overlap_max_x,overlap_y_low,overlap_y_high,overlap_min_z,overlap_max_z],
            "known":volume_known,"free":volume_free,"solid":volume_solid,"unknown":volume_unknown,
            "min_sdf_m":volume_min_sdf,"max_sdf_m":volume_max_sdf},
        "neighbor_routes":neighbor_routes}

func _human_add_interface_focus(foci:Array[Vector3],p:Vector3,head:float)->void:
    if foci.size()>=4:
        return
    p.y=head
    for prior:Vector3 in foci:
        if prior.distance_to(p)<.5:
            return
    foci.append(p)

func _human_contact(cut:Dictionary)->Dictionary:
    var boundary:Dictionary=cut.get("owner_boundary",{})
    if not boundary.is_empty():
        return boundary
    for wet:Dictionary in cut.get("local_wet_receipts",[]):
        if not String(wet.get("owner","")).is_empty():
            return {"owner":wet["owner"],"target":wet.get("active_focus",wet.get("focus",Vector3.ZERO))}
    return {}

func _human_interface_witness()->void:
    var s:Dictionary=runtime.session.rpl2_snapshot()
    var rev:int=int(s.get("revision",-1))
    var source:Dictionary={}
    var neighbor:Dictionary={}
    for owner:Dictionary in s.get("basins",[]):
        var at:Vector3=owner.get("center",Vector3.ZERO)
        if Vector2(at.x-human_origin.x,at.z-human_origin.z).length()>6.548:
            continue
        var cut:Dictionary=owner.get("g20_cut",{})
        var boundary:Dictionary=_human_contact(cut)
        if boundary.is_empty():
            continue
        if source.is_empty() or int(owner.get("received_litres",0))>int(source.get("received_litres",0)):
            source=owner
    if source.is_empty():
        report["human_interface_witness"]={"written":false,"reason":"NO_OWNER_CONTACT"}
        return
    var boundary:Dictionary=_human_contact(source.get("g20_cut",{}))
    var other_id:String=String(boundary.get("owner",""))
    for owner:Dictionary in s.get("basins",[]):
        if String(owner.get("id",""))==other_id:
            neighbor=owner
            break
    if neighbor.is_empty():
        report["human_interface_witness"]={"written":false,"reason":"OWNER_NOT_FOUND","owner":other_id}
        return
    var common:float=minf(float(source.get("head_m",0)),float(neighbor.get("head_m",0)))
    var foci:Array[Vector3]=[]
    var contact:Vector3=boundary.get("target",Vector3.ZERO)
    _human_add_interface_focus(foci,contact,common)
    for opening:Dictionary in s.get("openings",[]):
        var owner_id:String=String(opening.get("source",""))
        if owner_id!=String(source["id"]) and owner_id!=other_id:
            continue
        _human_add_interface_focus(foci,opening.get("throat",Vector3.ZERO),common)
        _human_add_interface_focus(foci,opening.get("exit",Vector3.ZERO),common)
    for wet:Dictionary in source.get("g20_cut",{}).get("local_wet_receipts",[]):
        _human_add_interface_focus(foci,wet.get("active_focus",wet.get("focus",contact)),common)
    var grids:Array=[]
    for at:Vector3 in foci:
        # One grid layer at common head -2mm. Coarse field extends below
        # and above it; the fine contact grid resolves smaller features.
        grids.append(_human_interface_grid(at-Vector3(1,.377,1),Vector3i(33,13,33),.0625,rev))
    grids.append(_human_interface_grid(Vector3(contact.x,common,contact.z)-Vector3(.5,.252,.5),
        Vector3i(41,21,41),.025,rev))
    # Diagnostic only: probe around measured no-floor sites. A known
    # deep void or low roof is not a certified external hydraulic mouth.
    var cave_sites:Array=[]
    var notes:Array=source.get("g20_cut",{}).get("horizontal_frontier",{}).get("rejection_sites",[])
    for note:Dictionary in notes:
        if cave_sites.size()>=2:
            break
        if String(note.get("reason",""))!="FLOOR_NOT_FOUND_WITHIN_4M":
            continue
        var at:Vector3=note.get("at",Vector3.ZERO)
        var field:Dictionary=_human_interface_grid(at-Vector3(.25,5.,.25),
            Vector3i(9,81,9),.0625,rev)
        cave_sites.append({"note":note,"grid":field,"classification":"DIAGNOSTIC_NOT_OUTLET"})
    var footprints:Array=[]
    for owner:Dictionary in [source,neighbor]:
        footprints.append(runtime.session.rpl3_surface_cells(String(owner["id"])))
    var after:Dictionary=runtime.session.rpl2_snapshot()
    var same:bool=int(after.get("revision",-2))==rev and int(after.get("parcel_litres",-1))==int(s.get("parcel_litres",-2)) and int(after.get("reservoir_litres",-1))==int(s.get("reservoir_litres",-2)) and float(after.get("g20_simulated_seconds",-1))==float(s.get("g20_simulated_seconds",-2)) and bool(after.get("ledger_exact",false))
    report["human_interface_witness"]={"schema":"g21_human_interface_sdf_v1","written":true,
        "revision":rev,"sim_s":s.get("g20_simulated_seconds",0),"same_snapshot":same,
        "runtime":OS.get_environment("RPL2_RUNTIME_SHA"),"native":OS.get_environment("RPL2_NATIVE_SHA256"),
        "engine":OS.get_environment("RPL2_GODOT_SHA256"),"common_head_m":common,
        "owners":[source,neighbor],"footprints":footprints,"grids":grids,
        "cave_descent_sites":cave_sites,
        "joint_gap_sdf":_human_joint_gap_probe(source)}
    print("G21_HUMAN_INTERFACE_WITNESS revision=",rev," grids=",grids.size()," unchanged=",same)

# Independent read-only witness for the dry-looking depression at the
# right of the original camera view. Pixel seeds come from the historical
# screenshot, not from an assumed XYZ or a synthetic terrain model.
func _human_cave_camera_witness()->void:
    var before:Dictionary=runtime.session.rpl2_snapshot()
    var rev:int=int(before.get("revision",-1))
    var head:float=human_origin.y
    var received:int=-1
    for owner:Dictionary in before.get("basins",[]):
        var at:Vector3=owner.get("center",Vector3.ZERO)
        if Vector2(at.x-human_origin.x,at.z-human_origin.z).length()<=6.548 and int(owner.get("received_litres",0))>received:
            head=float(owner.get("head_m",head))
            received=int(owner.get("received_litres",0))
    var camera:Camera3D=player.get_node("Camera3D")
    var viewport_size:Vector2=camera.get_viewport().get_visible_rect().size
    var hits:Array=[]
    var fields:Array=[]
    for uv:Vector2 in [Vector2(.72,.34),Vector2(.82,.43),Vector2(.91,.48)]:
        var pixel:Vector2=uv*viewport_size
        var origin:Vector3=camera.project_ray_origin(pixel)
        var direction:Vector3=camera.project_ray_normal(pixel)
        var distance:float=0.0
        var last_free:float=0.0
        var result:String="NO_HIT_IN_40M"
        var hit:Vector3=origin
        for step in range(1600):
            if distance>40.0:
                break
            var at:Vector3=origin+direction*distance
            var v:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,at)
            if int(v.get("revision",-2))!=rev or not bool(v.get("known",false)):
                result="UNKNOWN"
                break
            var sdf:float=float(v["sdf"])
            if sdf<=0.0:
                var lo:float=last_free
                var hi:float=distance
                var known:bool=true
                for k in range(10):
                    var mid:float=(lo+hi)*.5
                    var probe:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,origin+direction*mid)
                    if int(probe.get("revision",-2))!=rev or not bool(probe.get("known",false)):
                        known=false
                        break
                    if float(probe["sdf"])>0.0:
                        lo=mid
                    else:
                        hi=mid
                result="SDF_SURFACE_HIT" if known else "UNKNOWN"
                hit=origin+direction*hi
                break
            last_free=distance
            distance+=clampf(sdf*.8,.025,.25)
        hits.append({"uv":uv,"ray_origin":origin,"ray_direction":direction,"state":result,"hit":hit})
        if result!="SDF_SURFACE_HIT" or fields.size()>=2:
            continue
        var duplicate:bool=false
        for prior:Dictionary in fields:
            var p:Vector3=prior["at"]
            if Vector2(p.x-hit.x,p.z-hit.z).length()<.75:
                duplicate=true
        if duplicate:
            continue
        # This local volume includes the actual waterline and the
        # downward side. It does not prove an exterior hydraulic outlet.
        var grid:Dictionary=_human_interface_grid(Vector3(hit.x-1.5,head-3.,hit.z-1.5),
            Vector3i(25,33,25),.125,rev)
        fields.append({"at":hit,"grid":grid})
    var targeted_hits:Array=[]
    # The saved F10 view places the dark entrance around this pixel region.
    # These rays pass through the visible opening, if it is open, and can
    # seed the later read-only volume from the interior side of a far wall.
    for uv:Vector2 in [Vector2(.68,.27),Vector2(.69,.27),Vector2(.70,.27),
            Vector2(.71,.28),Vector2(.72,.29),Vector2(.69,.30),Vector2(.70,.31)]:
        var pixel:Vector2=uv*viewport_size
        var origin:Vector3=camera.project_ray_origin(pixel)
        var direction:Vector3=camera.project_ray_normal(pixel)
        var distance:float=0.0
        var last_free:float=0.0
        var result:String="NO_HIT_IN_40M"
        var hit:Vector3=origin+direction*40.0
        for step in range(1600):
            if distance>40.0:
                break
            var at:=origin+direction*distance
            var sample:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,at)
            if int(sample.get("revision",-2))!=rev or not bool(sample.get("known",false)):
                result="UNKNOWN"
                break
            var sdf:float=float(sample["sdf"])
            if sdf<=0.0:
                var lo:float=last_free
                var hi:float=distance
                var known:bool=true
                for k in range(10):
                    var mid:float=(lo+hi)*.5
                    var probe:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,origin+direction*mid)
                    if int(probe.get("revision",-2))!=rev or not bool(probe.get("known",false)):
                        known=false
                        break
                    if float(probe["sdf"])>0.0:
                        lo=mid
                    else:
                        hi=mid
                result="SDF_SURFACE_HIT" if known else "UNKNOWN"
                distance=hi
                hit=origin+direction*distance
                break
            last_free=distance
            distance+=clampf(sdf*.8,.025,.25)
        targeted_hits.append({"uv":uv,"ray_origin":origin,"ray_direction":direction,
            "state":result,"distance_m":distance,"hit":hit})
    var extended:Array=[]
    if OS.get_environment("G21_CAVE_EXTENDED")=="1":
        var best:Dictionary={}
        for witness:Dictionary in targeted_hits:
            if String(witness.get("state",""))!="SDF_SURFACE_HIT":
                continue
            if best.is_empty() or float(witness["distance_m"])>float(best["distance_m"]):
                best=witness
        if not best.is_empty():
            extended.append(_human_cave_extended_grid(
                Vector3(best["hit"]),Vector3(best["ray_direction"]),rev))
    var after:Dictionary=runtime.session.rpl2_snapshot()
    report["human_cave_camera_witness"]={"schema":"g21_camera_cave_diagnostic_v1",
        "revision":rev,"head_m":head,"hits":hits,"fields":fields,
        "targeted_hits":targeted_hits,"extended_fields":extended,
        "extended_scan_enabled":OS.get_environment("G21_CAVE_EXTENDED")=="1",
        "classification":"NOT_AN_OUTLET_PROOF",
        "same_snapshot":int(after.get("revision",-2))==rev and int(after.get("parcel_litres",-1))==int(before.get("parcel_litres",-2)) and int(after.get("reservoir_litres",-1))==int(before.get("reservoir_litres",-2)) and float(after.get("g20_simulated_seconds",-1))==float(before.get("g20_simulated_seconds",-2)) and bool(after.get("ledger_exact",false))}
    print("G21_HUMAN_CAVE_CAMERA_WITNESS hits=",hits.size()," targeted=",targeted_hits.size(),
        " fields=",fields.size()," extended=",extended.size(),
        " same_snapshot=",report["human_cave_camera_witness"]["same_snapshot"])

func _human_cave_extended_grid(hit:Vector3,direction:Vector3,rev:int)->Dictionary:
    # Read-only authoritative SDF exploration around the interior side of a
    # hit found through the visible cave entrance. This is a sampled field,
    # not a route or closure certificate. The .25m lattice never authorizes
    # hydraulic connectivity.
    var spacing:float=.25
    var dims:=Vector3i(33,81,33)
    var origin:=Vector3(hit.x-4.0,hit.y-16.0,hit.z-4.0)
    var total:int=dims.x*dims.y*dims.z
    var air:=PackedByteArray()
    air.resize(total)
    var known:int=0
    var unknown:int=0
    var air_count:int=0
    var min_sdf:float=INF
    var max_sdf:float=-INF
    for y in range(dims.y):
        for z in range(dims.z):
            for x in range(dims.x):
                var at:=origin+Vector3(x*spacing,y*spacing,z*spacing)
                var sample:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,at)
                if int(sample.get("revision",-2))!=rev or not bool(sample.get("known",false)):
                    unknown+=1
                    continue
                var sdf:float=float(sample.get("sdf",0.0))
                known+=1
                min_sdf=minf(min_sdf,sdf)
                max_sdf=maxf(max_sdf,sdf)
                if sdf>0.0:
                    var index:int=(y*dims.z+z)*dims.x+x
                    air[index]=1
                    air_count+=1
    var seed_at:=hit-direction*.20
    var seed_x:int=clampi(roundi((seed_at.x-origin.x)/spacing),0,dims.x-1)
    var seed_y:int=clampi(roundi((seed_at.y-origin.y)/spacing),0,dims.y-1)
    var seed_z:int=clampi(roundi((seed_at.z-origin.z)/spacing),0,dims.z-1)
    var seed_index:int=-1
    var nearest:float=INF
    for y in range(maxi(0,seed_y-2),mini(dims.y,seed_y+3)):
        for z in range(maxi(0,seed_z-2),mini(dims.z,seed_z+3)):
            for x in range(maxi(0,seed_x-2),mini(dims.x,seed_x+3)):
                var index:int=(y*dims.z+z)*dims.x+x
                if air[index]==0:
                    continue
                var at:=origin+Vector3(x*spacing,y*spacing,z*spacing)
                var dist:float=at.distance_squared_to(seed_at)
                if dist<nearest:
                    nearest=dist
                    seed_index=index
    var component:int=0
    var lower:bool=false
    var upper:bool=false
    var x_edges:bool=false
    var z_edges:bool=false
    if seed_index>=0:
        var seen:=PackedByteArray()
        seen.resize(total)
        var queue:Array[int]=[seed_index]
        seen[seed_index]=1
        var cursor:int=0
        while cursor<queue.size():
            var index:int=queue[cursor]
            cursor+=1
            component+=1
            var x:int=index%dims.x
            var z:int=int(index/dims.x)%dims.z
            var y:int=int(index/(dims.x*dims.z))
            lower=lower or y==0
            upper=upper or y==dims.y-1
            x_edges=x_edges or x==0 or x==dims.x-1
            z_edges=z_edges or z==0 or z==dims.z-1
            for delta:Vector3i in [Vector3i(1,0,0),Vector3i(-1,0,0),
                    Vector3i(0,1,0),Vector3i(0,-1,0),
                    Vector3i(0,0,1),Vector3i(0,0,-1)]:
                var nx:int=x+delta.x
                var ny:int=y+delta.y
                var nz:int=z+delta.z
                if nx<0 or nx>=dims.x or ny<0 or ny>=dims.y or nz<0 or nz>=dims.z:
                    continue
                var next:int=(ny*dims.z+nz)*dims.x+nx
                if air[next]==0 or seen[next]!=0:
                    continue
                seen[next]=1
                queue.append(next)
    return {"schema":"g21_cave_sdf_window_v1","revision":rev,
        "hit":hit,"origin":origin,"dimensions":[dims.x,dims.y,dims.z],
        "spacing_m":spacing,"known":known,"unknown":unknown,
        "air_samples":air_count,"seed_index":seed_index,"component_voxels":component,
        "touches_lower_y":lower,"touches_upper_y":upper,
        "touches_x_boundary":x_edges,"touches_z_boundary":z_edges,
        "min_sdf_m":min_sdf,"max_sdf_m":max_sdf,
        "classification":"SAMPLED_COMPONENT_ONLY_NOT_HYDRAULIC_PROOF"}

func _human_shot(name:String)->void:
    var camera:Camera3D=player.get_node("Camera3D")
    camera.look_at(human_origin,Vector3.UP)
    await RenderingServer.frame_post_draw
    var image:Image=root.get_texture().get_image()
    var folder:String=OS.get_environment("RPL2_DIAGNOSTIC_ROOT")
    if image!=null and not image.is_empty() and not folder.is_empty():
        report[name]=image.save_png(folder.path_join(name+".png"))==OK

func _run()->void:
    if DisplayServer.get_name()=="headless":
        _finish("GPU_DESKTOP_REQUIRED",2)
        return
    DisplayServer.window_set_size(Vector2i(1280,720))
    root.size=Vector2i(1280,720)
    var fixture_path:String=OS.get_environment("G21_HUMAN_FIXTURE")
    if fixture_path.is_empty() or not FileAccess.file_exists(fixture_path):
        _finish("G21_HUMAN_FIXTURE_MISSING",3)
        return
    var fixture=JSON.parse_string(FileAccess.get_file_as_string(fixture_path))
    if not fixture is Dictionary or int(fixture.get("seed",0))!=20261119 or fixture.get("source_f9_sha256","")!="00fb06989689af8cbedc08cfbcfc38cf41658c2d293c246526b8dfd8a6aafaba":
        _finish("G21_HUMAN_FIXTURE_INVALID",3)
        return
    var edits:Array=fixture.get("edits",[])
    if edits.size()!=37 or absf(float(fixture.get("horizon_sim_s",0))-282.75)>0.001:
        _finish("G21_HUMAN_FIXTURE_CONTRACT",3)
        return
    var scene:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
    if scene==null:
        _finish("G21_HUMAN_SCENE",4)
        return
    var start:int=Time.get_ticks_usec()
    runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running or not runtime.session.rpl2_enabled():
        _finish("G21_HUMAN_RUNTIME",4)
        return
    player=runtime.world.get_node("Player")
    controller=runtime.world.get_node("EditController")
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    controller.set_process(false)
    controller.set_process_unhandled_input(false)
    baseline=int(_snap().get("primary_litres",0))
    report["human_fixture"]=fixture
    report["human_timing"]=[]
    report["human_timing_limitation"]="Original monotonic edit schedule, deterministic camera; per-edit simulated times and camera not recorded."
    for i in range(edits.size()):
        var edit:Dictionary=edits[i]
        var point:Array=edit.get("center",[])
        if point.size()!=3 or int(edit.get("revision",0))!=i+1 or bool(edit.get("add",true)) or absf(float(edit.get("radius_m",0))-1.5)>0.0001:
            _finish("G21_HUMAN_INVALID_BRUSH",5)
            return
        var scheduled:int=int(edit.get("event_monotonic_usec",0))
        var where:=Vector3(float(point[0]),float(point[1]),float(point[2]))
        player.global_position=where+Vector3(0,11,7)
        while Time.get_ticks_usec()-start<scheduled:
            await process_frame
        var until:int=Time.get_ticks_msec()+20000
        var accepted:bool=false
        while Time.get_ticks_msec()<until:
            if runtime.world.can_edit_sphere(where,1.5):
                controller.call("_do_edit",where,false)
                var result:String=String(controller.get("last_edit_result"))
                if result=="accepted" and runtime.last_revision==i+1:
                    accepted=true
                    break
                if result!="deferred":
                    break
            await process_frame
        if not accepted:
            _finish("G21_HUMAN_EDIT_"+str(i+1),6)
            return
        var s:Dictionary=_snap()
        report["edits"].append({"p":where,"revision":runtime.last_revision,"radius_m":1.5,"add":false})
        report["human_timing"].append({"revision":i+1,"scheduled_usec":scheduled,
            "actual_usec":Time.get_ticks_usec()-start,"sim_s":s.get("g20_simulated_seconds",0)})
        _human_sample(s,"original")
        if not bool(s.get("ledger_exact",false)):
            _finish("G21_HUMAN_LEDGER",7)
            return
    await _move(human_origin+Vector3(2,13,8),12)
    var next_sample:float=0.0
    var deadline:int=Time.get_ticks_msec()+480000
    var original:Dictionary={}
    while Time.get_ticks_msec()<deadline:
        var s:Dictionary=_snap()
        var sim:float=float(s.get("g20_simulated_seconds",0))
        if not bool(s.get("ledger_exact",false)):
            _finish("G21_HUMAN_LEDGER",7)
            return
        if sim>=next_sample or sim>=282.75-0.0001:
            original=_human_sample(s,"original")
            next_sample=sim+1.0
        if sim>=282.75-0.0001:
            break
        await process_frame
    if float(original.get("sim_s",0))<282.75-0.0001 or runtime.last_revision!=37:
        _finish("G21_HUMAN_HORIZON",8)
        return
    report["human_original_final"]=original
    report["human_original_f9"]=runtime.export_rpl2_diagnostics()
    report["human_peak"]={"capacity":human_peak_capacity,"received":human_peak_received,
        "nodes":human_peak_nodes,"pages":human_peak_pages,"sill":human_peak_sill,"relay":human_peak_relay}
    # Independent full-limit causal diagnostic remains required in CI.
    var receipt:Dictionary=_human_progress(original)
    report["human_causal_receipt"]=receipt
    var progressed:bool=bool(receipt.get("accepted",false))
    report["human_causal_progress"]=progressed
    await _human_shot("human-original-surface")
    var event:=InputEventKey.new()
    event.keycode=KEY_F10
    event.pressed=true
    runtime.call("_input",event)
    await _human_shot("human-original-F10")
    if not progressed or not original.get("structural_limit_owners",[]).is_empty() or int(original.get("internal_return",1))!=0 or int(original.get("false_sill",1))!=0:
        _human_interface_witness()
        _human_cave_camera_witness()
        _finish("G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN",9)
        return
    # Added phase only: ordinary solid brushes on each actual primary
    # feeder line, identical upstream-offset policy to the complementary
    # closure. No direct fluid mutation or disabling source emission.
    var before_close:Dictionary=_snap()
    var mouths:Array[Vector3]=[]
    for o:Dictionary in before_close.get("openings",[]):
        if String(o.get("source",""))!=String(before_close.get("primary_owner","")) or int(o.get("emitted_litres",0))<=0:
            continue
        var throat:Vector3=o.get("throat",Vector3.ZERO)
        var exit:Vector3=o.get("exit",Vector3.ZERO)
        var direction:Vector3=(exit-throat).normalized()
        if direction.length()<0.99:
            _finish("G21_HUMAN_FEEDER_GEOMETRY",10)
            return
        mouths.append(throat-direction*3.0)
    report["human_extension_closure_positions"]=mouths
    if mouths.size()!=2:
        _finish("G21_HUMAN_FEEDER_COUNT",10)
        return
    report["human_extension_closure_sdf"]=[]
    for at:Vector3 in mouths:
        await _move(at+Vector3(0,11,7),12)
        var prior:Dictionary=_probe(at)
        if prior.is_empty() or float(prior.get("sdf",-1))<=0 or not await _seal(at):
            _finish("G21_HUMAN_SEAL_REJECTED",11)
            return
        var after:Dictionary=_probe(at)
        report["human_extension_closure_sdf"].append({"at":at,"before":prior,"after":after})
        if after.is_empty() or float(after.get("sdf",1))>=0:
            _finish("G21_HUMAN_SEAL_NOT_SOLID",11)
            return
    await _move(human_origin+Vector3(2,13,8),12)
    var closed:Dictionary=_snap()
    var close_sim:float=float(closed.get("g20_simulated_seconds",0))
    var close_emitted:int=_source_emission(closed)
    var close_primary:int=int(closed.get("primary_litres",0))
    report["human_extension_start"]=_human_sample(closed,"closure")
    deadline=Time.get_ticks_msec()+480000
    next_sample=close_sim
    var last:Dictionary={}
    var stable:int=0
    var prev:Dictionary={}
    while Time.get_ticks_msec()<deadline:
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)) or _source_emission(s)!=close_emitted or int(s.get("primary_litres",0))!=close_primary:
            _finish("G21_HUMAN_EXTENSION_LEDGER_OR_SOURCE",12)
            return
        var sim:float=float(s.get("g20_simulated_seconds",0))
        if sim>=next_sample or sim-close_sim>=240.0-0.0001:
            last=_human_sample(s,"extension")
            var signature:Dictionary=last.get("work_signature",{})
            if signature==prev and int(last.get("mobile_litres",-1))==0 and int(last.get("sdf_queries",-1))==0 and int(last.get("remap_pending",-1))==0:
                stable+=1
            else:
                stable=0
            prev=signature
            next_sample=sim+1.0
        if sim-close_sim>=240.0-0.0001:
            break
        await process_frame
    report["human_extension_final"]=last
    report["human_extension_sim_s"]=float(last.get("sim_s",0))-close_sim
    report["human_dormant_samples"]=stable
    await _human_shot("human-drained-surface")
    if float(report["human_extension_sim_s"])<240.0-0.0001 or stable<10 or int(last.get("internal_return",1))!=0 or int(last.get("false_sill",1))!=0 or not last.get("structural_limit_owners",[]).is_empty():
        _finish("G21_HUMAN_DORMANCY_NOT_PROVEN",13)
        return
    # Separate post-drain real cave witness, as in the complementary gate.
    var cave:=Vector3(112,-80,48)
    await _move(cave+Vector3(0,6,0),100)
    var air:Dictionary=_probe(cave)
    var shell:bool=not air.is_empty() and float(air.get("sdf",-1.0))>0.6
    for axis:Vector3 in [Vector3.RIGHT,Vector3.LEFT,Vector3.UP,Vector3.DOWN,Vector3.FORWARD,Vector3.BACK]:
        var sample:Dictionary=_probe(cave+axis*11.0)
        shell=shell and not sample.is_empty() and float(sample.get("sdf",1.0))<=0.16
    var final:Dictionary=_snap()
    var dry:bool=true
    for parcel:Dictionary in final.get("parcels",[]):
        if Vector3(parcel.get("position",Vector3.ZERO)).distance_to(cave)<12:
            dry=false
    for owner:Dictionary in final.get("basins",[]):
        if Vector3(owner.get("center",Vector3.ZERO)).distance_to(cave)<12:
            dry=false
    report["human_cave"]={"known_air":not air.is_empty(),"rock_shell":shell,"dry":dry}
    if not shell or not dry or not bool(final.get("ledger_exact",false)):
        _finish("G21_HUMAN_CAVE_OR_LEDGER",15)
        return
    for row:Dictionary in human_rows:
        if not bool(row.get("ledger_exact",false)) or int(row.get("mass_balance_litres",1))!=0:
            _finish("G21_HUMAN_BALANCE",14)
            return
    print("G21_HUMAN_REPLAY_PASS cap=",human_peak_capacity," received=",human_peak_received," nodes=",human_peak_nodes," pages=",human_peak_pages," idle_samples=",stable)
    _finish("G21_HUMAN_REPLAY_PASS",0)
