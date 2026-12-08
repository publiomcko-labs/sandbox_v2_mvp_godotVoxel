"""Instrument only the disposable checkout. Fail on any source/anchor drift."""
import pathlib,hashlib,sys
root=pathlib.Path("native/src/fluids")
def read(name,sha):
    p=root/name;s=p.read_bytes().replace(b"\r\n",b"\n")
    assert hashlib.sha1(b"blob "+str(len(s)).encode()+b"\0"+s).hexdigest()==sha,name
    return p,s.decode()
p,s=read("rpl2_basins.hpp","e528599f8917abe745c7c86f6f9abfecc5346fa9")
start=s.index("    GeometryState g21_try_terminal_continuation(");end=s.index("    // A late receiver",start)
h=s[start:end]
def one(a,b):
    global h
    assert h.count(a)==1,a
    h=h.replace(a,b)
one("        if(original.size()<2","        r14::diag_stage=\"ELIGIBILITY\";std::cout<<\"BEGIN_CONTINUATION rev=\"<<rev<<\" receiver=\"<<mouth.downstream_owner<<\"\\n\";\n        if(original.size()<2")
one("!basins_.contains(mouth.downstream_owner))return GeometryState::Solid;","!basins_.contains(mouth.downstream_owner)){std::cout<<\"VETO MOUTH_ELIGIBILITY\\n\";return GeometryState::Solid;}")
one("!receiver.geometry.certified()||receiver.geometry.virtual_partition)return GeometryState::Solid;","!receiver.geometry.certified()||receiver.geometry.virtual_partition){std::cout<<\"VETO RECEIVER_ELIGIBILITY\\n\";return GeometryState::Solid;}")
one("        if(!terminal)return GeometryState::Solid;","        if(!terminal){std::cout<<\"VETO TERMINAL_SEGMENT\\n\";return GeometryState::Solid;}")
one("            const auto segment=r14::g20_owner_segment","            std::cout<<\"SEGMENT k=\"<<k<<\" next=\"<<next.x<<\",\"<<next.y<<\",\"<<next.z<<\"\\n\";\n            r14::diag_stage=\"ORIGINAL_HEIGHT_SEGMENT\";\n            const auto segment=r14::g20_owner_segment")
one("            if(!segment)return GeometryState::Unknown;","            if(!segment){std::cout<<\"VETO ORIGINAL_HEIGHT_UNKNOWN budget=\"<<cache.pending_budget()<<\"\\n\";return GeometryState::Unknown;}")
one("            if(!*segment)return GeometryState::Solid;","            if(!*segment){std::cout<<\"VETO ORIGINAL_HEIGHT_SOLID_OR_SEGMENT_LIMIT\\n\";return GeometryState::Solid;}")
one("            const auto section=r14::g20_owner_segment","            r14::diag_stage=\"FLOW_HEIGHT_SEGMENT\";\n            const auto section=r14::g20_owner_segment")
one("            if(!section)return GeometryState::Unknown;","            if(!section){std::cout<<\"VETO FLOW_HEIGHT_UNKNOWN budget=\"<<cache.pending_budget()<<\"\\n\";return GeometryState::Unknown;}")
one("            if(!*section)return GeometryState::Solid;","            if(!*section){std::cout<<\"VETO FLOW_HEIGHT_SOLID_OR_SEGMENT_LIMIT\\n\";return GeometryState::Solid;}")
one("            const auto at=cache.at(flow_z","            r14::diag_stage=\"CLEARANCE_0.09\";\n            const auto at=cache.at(flow_z")
one("            if(!at||!mid)return GeometryState::Unknown;","            if(!at||!mid){std::cout<<\"VETO CLEARANCE_UNKNOWN\\n\";return GeometryState::Unknown;}")
one("            if(*at<=.09||*mid<=.09)return GeometryState::Solid;","            std::cout<<\"CLEARANCE end=\"<<*at<<\" mid=\"<<*mid<<\" threshold=.09\\n\";\n            if(*at<=.09||*mid<=.09){std::cout<<\"VETO CLEARANCE_INSUFFICIENT\\n\";return GeometryState::Solid;}")
one("            if(!g21_exterior_direction(chain))continue;","            const bool direction=static_cast<bool>(g21_exterior_direction(chain));std::cout<<\"DIRECTION \"<<direction<<\"\\n\";if(!direction)continue;")
one("            const auto floor=r14::g20_column_floor","            r14::diag_stage=\"TERMINAL_FLOOR\";\n            const auto floor=r14::g20_column_floor")
one("            if(!floor)return (cache.pending_unknown()||cache.pending_budget())?\n                GeometryState::Unknown:GeometryState::Solid;","            if(!floor){std::cout<<\"VETO FLOOR_NOT_FOUND unknown=\"<<cache.pending_unknown()<<\" budget=\"<<cache.pending_budget()<<\"\\n\";return (cache.pending_unknown()||cache.pending_budget())?GeometryState::Unknown:GeometryState::Solid;}")
one("            if(*floor>mouth.sill_m-.05)return GeometryState::Solid;","            std::cout<<\"FLOOR value=\"<<*floor<<\" limit=\"<<mouth.sill_m-.05<<\"\\n\";if(*floor>mouth.sill_m-.05){std::cout<<\"VETO FLOOR_DROP\\n\";return GeometryState::Solid;}")
one("            const auto hits=g21_owner_hits","            r14::diag_stage=\"RECEIVER_CONNECTOR\";\n            const auto hits=g21_owner_hits")
one("            bool receiver_proved=false;","            std::cout<<\"OWNER_HITS \"<<hits.size()<<\"\\n\";bool receiver_proved=false;")
one("                if(hit.prism_overlap&&hit.owner!=receiver.id)return GeometryState::Solid;","                std::cout<<\"HIT owner=\"<<hit.owner<<\" overlap=\"<<hit.prism_overlap<<\" usable=\"<<hit.usable<<\" rev=\"<<hit.revision<<\" gen=\"<<hit.generation<<\" target=\"<<hit.target.x<<\",\"<<hit.target.y<<\",\"<<hit.target.z<<\"\\n\";\n                if(hit.prism_overlap&&hit.owner!=receiver.id){std::cout<<\"VETO COMPETING_OWNER\\n\";return GeometryState::Solid;}")
one("                if(!connection)return GeometryState::Unknown;","                if(!connection){std::cout<<\"VETO CONNECTOR_UNKNOWN\\n\";return GeometryState::Unknown;}")
one("            if(!receiver_proved)continue;","            if(!receiver_proved){std::cout<<\"NO_RECEIVER_PROOF\\n\";continue;}")
one("            const auto birth=core_.probe_minimum_birth","            r14::diag_stage=\"ORIGINAL_MINIMUM_BIRTH\";\n            const auto birth=core_.probe_minimum_birth")
one("            if(birth!=GeometryState::Free)return birth;","            std::cout<<\"MINIMUM_BIRTH state=\"<<static_cast<int>(birth)<<\"\\n\";if(birth!=GeometryState::Free){std::cout<<\"VETO ORIGINAL_MINIMUM_BIRTH\\n\";return birth;}")
one("                return crossed_exterior_witness(chain,candidate.position_m,candidate.half_axes_m)&&\n                       !inside_connected(basin,candidate.position_m,.8);","                const bool crossed=crossed_exterior_witness(chain,candidate.position_m,candidate.half_axes_m);\n                std::cout<<\"POSE \"<<candidate.position_m.x<<\",\"<<candidate.position_m.y<<\",\"<<candidate.position_m.z<<\" exterior=\"<<crossed;\n                if(!crossed){std::cout<<\" owned=NOT_EVALUATED\\n\";return false;}\n                const bool owned=inside_connected(basin,candidate.position_m,.8);std::cout<<\" owned=\"<<owned<<\"\\n\";return !owned;")
one("            const auto verdict=MotionCore::prepare_relay","            r14::diag_stage=\"PREPARE_RELAY\";\n            const auto verdict=MotionCore::prepare_relay")
one("            if(verdict==RelayState::Unknown||cache.pending_unknown()||cache.pending_budget())","            std::cout<<\"RELAY_VERDICT \"<<static_cast<int>(verdict)<<\" unknown=\"<<cache.pending_unknown()<<\" budget=\"<<cache.pending_budget()<<\"\\n\";\n            if(verdict==RelayState::Unknown||cache.pending_unknown()||cache.pending_budget())")
h=h.replace("        return GeometryState::Solid;\n    }","        std::cout<<\"VETO EXHAUSTED_SUFFIX\\n\";return GeometryState::Solid;\n    }")
s=s[:start]+h+s[end:]
a="                    if(!sealed&&stored.state!=OutletState::Unknown&&receiver_current&&\n                       (new_revision||(fallback&&(local_changed||retry.unknown)))){"
assert s.count(a)==1
s=s.replace(a,"                    std::cout<<\"RETRY tick=\"<<tick_<<\" rev=\"<<rev<<\" state=\"<<static_cast<int>(stored.state)<<\" unknown_state=\"<<(stored.state==OutletState::Unknown)<<\" sealed=\"<<sealed<<\" current=\"<<receiver_current<<\" generation=\"<<(known==basins_.end()?0:known->second.surface_generation)<<\" local_epoch=\"<<local_epoch<<\" retry_epoch=\"<<retry.epoch<<\" retry_rev=\"<<retry.revision<<\" retry_unknown=\"<<retry.unknown<<\" fallback=\"<<fallback<<\" new_revision=\"<<new_revision<<\" local_changed=\"<<local_changed<<\" call=\"<<(!sealed&&stored.state!=OutletState::Unknown&&receiver_current&&(new_revision||(fallback&&(local_changed||retry.unknown))))<<\"\\n\";\n"+a)
p.write_text(s,encoding="utf-8")
p,s=read("rpl3_adaptive_certificate.hpp","e36e86b6426dcab5e7038c61032c08e2768981c0")
s=s.replace("#pragma once","#pragma once\n#include <iostream>\n#include <iomanip>",1)
s=s.replace("namespace sandbox::rpl::r14 {","namespace sandbox::rpl::r14 {\ninline const char* diag_stage=nullptr;\ninline void diag_sample(Vec3 p,std::uint64_t r,const std::optional<double>& v,const char* state){if(!diag_stage)return;std::cout<<std::setprecision(17)<<\"SDF \"<<diag_stage<<\" rev=\"<<r<<\" xyz=\"<<p.x<<\",\"<<p.y<<\",\"<<p.z<<\" cache=\"<<state<<\" value=\";if(v)std::cout<<*v;else std::cout<<\"UNKNOWN\";std::cout<<\"\\n\";}",1)
s=s.replace("++total_hits_;return i->second;","++total_hits_;diag_sample(point,rev,i->second,\"HIT\");return i->second;",1)
s=s.replace("budget_hit_=true;return std::nullopt;","budget_hit_=true;diag_sample(point,rev,std::nullopt,\"BUDGET\");return std::nullopt;",1)
s=s.replace("        auto v=sdf(point,rev);","        auto v=sdf(point,rev);diag_sample(point,rev,v,\"MISS\");",1)
p.write_text(s,encoding="utf-8")
