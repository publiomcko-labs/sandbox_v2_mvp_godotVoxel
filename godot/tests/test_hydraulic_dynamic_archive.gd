extends SceneTree
const NET=preload("res://scripts/hydraulics/hydraulic_auto_network.gd")
const INTERFACE=preload("res://scripts/hydraulics/hydraulic_auto_interface.gd")
func _initialize() -> void:
    # Optional receipt replay, not a replacement for the native natural
    # runtime. Use the authenticated R11 network_history.bin artifact.
    var args:=OS.get_cmdline_user_args()
    if args.size()!=1:
        push_error("Supply R11 network_history.bin after --")
        quit(1)
        return
    var f:=FileAccess.open(args[0],FileAccess.READ)
    if f==null:
        quit(1)
        return
    var a: Dictionary=f.get_var(false)
    f.close()
    if not a.get("conserved",false) or a.profiles.size()!=5 or a.links.size()!=4 or a.links[3].a!=3 or a.links[3].b!=4 or not a.links[3].reciprocal or a.links[3].internal:
        push_error("Unexpected archived replay topology")
        quit(1)
        return
    var n:=NET.new()
    n.streaming_forward=true
    n.add_basin(a.profiles[3],a.stocks[3])
    n.add_basin(a.profiles[4])
    n.stocks[1]=a.stocks[4]
    n.input_ml+=n.stocks[1]
    n.tick=a.tick
    var prior: Dictionary=a.links[3]
    var e:=n.add_link(0,1,0,prior.sill,0,true,prior.receipt)
    n.links[e].dynamic_terminal_observed=true
    var ids: Array[int]=[0,1]
    var total: int=n.input_ml
    var h: float=n._head(ids,total)
    var proof: Dictionary=n._dynamic_aperture(e,ids,total,h)
    print("ARCHIVE observed profiles partitioned=",a.profiles[3].get("partitioned_control"),",",a.profiles[4].get("partitioned_control")," level=",n.level(0),",",n.level(1)," proof=",proof)
    var start:=Time.get_ticks_usec()
    for i in 2000:
        var q:=0.0 if n.links[e].internal else INTERFACE.local_rate(prior.receipt.shared_section,n.level(0),n.level(1))
        if not n.step(0,1000.0,PackedFloat64Array([q])):
            push_error("failed")
            quit(1)
            return
        if i%500==0:
            print("ARCHIVE tick=",n.tick," groups=",n.groups()," h=",n.level(0),",",n.level(1)," room=",n.room(0))
    print("ARCHIVE END elapsed_ms=", (Time.get_ticks_usec()-start)/1000.0," history=",n.history.size()," conserved=",n.conserved()," delta=",n.input_ml-total)
    for event in n.history:
        print("ARCHIVE ",event.kind," tick=",event.tick," proof=",event.interface.get("dynamic_merge",{}))
    if n.history.size()!=1 or n.history[0].kind!="MERGE" or not n.history[0].interface.has("dynamic_merge") or n.groups()!=1 or n.input_ml-total!=200000000 or not n.conserved():
        push_error("ARCHIVE DYNAMIC MERGE FAIL")
        quit(1)
        return
    print("HYD AUTO ARCHIVED DYNAMIC MERGE PASS source_lps=1000 additional_sim_s=200 conserved=true no_native_requalification=true")
    quit(0)
