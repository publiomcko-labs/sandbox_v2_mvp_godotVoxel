extends SceneTree
func _initialize() -> void:
    var session := V3WorldSession.new()
    var ok := session.get_fluid_id("missing:fluid") == 0 and session.get_fluid_properties(1).is_empty()
    var base := ProjectSettings.globalize_path("user://scout_fluid_binding_" + str(Time.get_ticks_usec()))
    DirAccess.make_dir_recursive_absolute(base.path_join("external"))
    DirAccess.make_dir_recursive_absolute(base.path_join("worlds"))
    # Base contains only stone. Install a data-only external test mod.
    var mod := base.path_join("external/fluid_fixture")
    if DirAccess.make_dir_recursive_absolute(mod.path_join("content")) != OK:
        quit(1)
        return
    var manifest := FileAccess.open(mod.path_join("manifest.json"), FileAccess.WRITE)
    if manifest == null:
        quit(1)
        return
    manifest.store_string(JSON.stringify({"mod_id":"fluid_fixture","version":"1.0.0","schema_version":1,"script_policy":"data_only","dependencies":[],"content_roots":["content"]}))
    manifest.close()
    for spec in [["light",850.0,0.2],["dense",1300.0,2.5]]:
        var file := FileAccess.open(mod.path_join("content/" + spec[0] + ".json"), FileAccess.WRITE)
        if file == null:
            quit(1)
            return
        file.store_string(JSON.stringify({"id":"fluid_fixture:" + spec[0],"type":"liquid","data":{"density":spec[1],"viscosity":spec[2]}}))
        file.close()
    var opened := session.open(ProjectSettings.globalize_path("res://mods/first-party"), base.path_join("external"), base.path_join("worlds"), "fixture", 20261119)
    ok = ok and opened
    var count := 0
    if opened:
        for name in session.get_content_ids():
            var record: Variant = JSON.parse_string(session.get_record_json(name))
            var id := session.get_fluid_id(name)
            if record.get("type") == "liquid":
                count += 1
                var props := session.get_fluid_properties(id)
                ok = ok and id > 0 and props.get("density") == record.data.density and props.get("viscosity") == record.data.viscosity
            else:
                ok = ok and id == 0
        ok = ok and session.get_fluid_id("missing:fluid") == 0 and session.get_fluid_properties(0).is_empty() and session.get_fluid_properties(999999).is_empty()
        var light := session.get_fluid_id("fluid_fixture:light")
        var dense := session.get_fluid_id("fluid_fixture:dense")
        ok = ok and light > 0 and dense > 0 and light != dense and count == 2
    print("SCOUT_FLUID_BINDING ", "PASS" if ok and count == 2 else "FAIL", " liquids=", count, " error=", session.get_last_error())
    quit(0 if ok and count == 2 else 1)
