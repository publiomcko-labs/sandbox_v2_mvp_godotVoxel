extends SceneTree
func _initialize() -> void:
    var session := V3WorldSession.new()
    var ok := session.get_fluid_id("missing:fluid") == 0 and session.get_fluid_properties(1).is_empty()
    var base := ProjectSettings.globalize_path("user://scout_fluid_binding_" + str(Time.get_ticks_usec()))
    DirAccess.make_dir_recursive_absolute(base.path_join("external"))
    DirAccess.make_dir_recursive_absolute(base.path_join("worlds"))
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
    print("SCOUT_FLUID_BINDING ", "PASS" if ok and count > 0 else "FAIL", " liquids=", count, " error=", session.get_last_error())
    quit(0 if ok and count > 0 else 1)
