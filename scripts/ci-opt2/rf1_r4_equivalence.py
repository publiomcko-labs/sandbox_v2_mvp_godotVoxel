"""RF1 R4: exact, reviewable compatibility-only transforms.
For PreferMicroGrowth=true the predicate/evaluation is unchanged; for false
preferred was always false (short-circuit), now the same branch is discarded.
Fixture defaults C=Core/O=Opening preserve present-runtime types; making
member access dependent prevents parsing newer API on historical headers.
No claim of generic equivalence for any other source changes.
"""
HEADER="native/src/fluids/rpl1_motion.hpp"
FIXTURE="tests/v3/test_rpl1_motion.cpp"
TRANSFORMS={
 HEADER: ("                if(preferred&&merged.position_m.y+\n                   dot(merged.velocity_mps,merged.velocity_mps)/(2.0*gravity_mps2)>\n                       merged.energy_head_m+1e-9)continue;","                if constexpr(PreferMicroGrowth){\n                    if(preferred&&merged.position_m.y+\n                       dot(merged.velocity_mps,merged.velocity_mps)/(2.0*gravity_mps2)>\n                           merged.energy_head_m+1e-9)continue;\n                }"),
 FIXTURE: ("    template<bool Prefer,class M>\n    static Result run(Litres credit,double coefficient,int mode=0){\n        Core c(mode==5?1:32,mode==5?1:8);\n        ::source(c);\n        auto mouth=::exit_at(\"rf1-jet\",{.1,1.8,0},{0,0,1},20);","    template<bool Prefer,class M,class C=Core,class O=Opening>\n    static Result run(Litres credit,double coefficient,int mode=0){\n        C c(mode==5?1:32,mode==5?1:8);\n        ::source(c);\n        O mouth=::exit_at(\"rf1-jet\",{.1,1.8,0},{0,0,1},20);"),
}
def verify_compatibility(original,extension):
    for path,(old,new) in TRANSFORMS.items():
        before=original.read(path)
        if before.count(old)!=1 or extension.read(path)!=before.replace(old,new,1):
            raise RuntimeError("unapproved R4 compatibility change: "+path)
    return {path:{"original_blob":original.files[path][2],"corrected_blob":extension.files[path][2]} for path in TRANSFORMS}
