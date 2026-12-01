#pragma once
// RPL2: geometric basin ownership and event-only physical openings.
// Reuses the ED-DFL *SDF domain survey* as a geometric certificate only;
// NEVER instantiates FlowRuntime, ED-DFL links, reaches, paths, or FIFO.
#include "rpl1_motion.hpp"
#include "rpl0_static_adapter.hpp"
#include "dfl4_domain.hpp"
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace sandbox::rpl {
struct Basin {
    Id id;
    Vec3 anchor;
    double bottom_m=0,spill_m=0,spacing_m=0.75;
    std::uint64_t revision=0;
    sandbox::fluids::DomainCertificate geometry;
    std::vector<Id> outlets;
};
struct Rpl2Report {
    MotionReport motion;
    std::size_t surveyed=0,formed=0,absorbed=0,opened=0,unknown=0;
    Litres absorbed_litres=0;
    std::size_t basin_count=0,parcel_count=0;
    bool ledger_exact=false;
};
class ReservoirSystem {
public:
    ReservoirSystem(sandbox::fluids::StaticRecipe recipe,
                    Material water,Material lava,
                    std::size_t parcel_budget=512,Litres parcel_scale=1):
        recipe_(recipe),core_(parcel_budget,48),motion_(core_),parcel_scale_(parcel_scale) {
        require(parcel_scale_==1||parcel_scale_==10,"invalid diagnostic parcel scale");
        core_.add_material(std::move(water));
        core_.add_material(std::move(lava));
        primary_id_=recipe_.reservoir_id(recipe_.center_x,recipe_.center_z);
        core_.add_reservoir(pristine_lake(recipe_,recipe_.center_x,
                                           recipe_.center_z,"hydro:water",0));
    }
    Litres parcel_scale()const{return parcel_scale_;}
    Core& core(){return core_;}
    const Core& core()const{return core_;}
    const MotionCore& motion()const{return motion_;}
    const std::map<Id,Basin>& basins()const{return basins_;}
    const Id& primary_id()const{return primary_id_;}
    std::uint64_t revision()const{return revision_;}
    const std::map<std::string,std::uint64_t>& survey_reasons()const{return survey_reasons_;}
    const std::string& last_survey_reason()const{return last_survey_reason_;}
    Vec3 last_survey_position()const{return last_survey_position_;}
    std::size_t last_survey_probes()const{return last_survey_probes_;}
    double last_survey_sill_m()const{return last_survey_sill_m_;}
    const std::map<Id,Litres>& received_litres()const{return received_litres_;}
    const std::map<Id,std::map<Id,Litres>>& received_from_outlet()const{return received_from_outlet_;}
    void set_revision(std::uint64_t revision){revision_=revision;}
    bool edit_would_overlap_water(Vec3 p,double radius)const{
        for(const auto& parcel:core_.parcels())
            if((parcel.position_m-p).norm()<radius+
               equivalent_radius(parcel.litres)+0.12)return true;
        // A source reservoir occupies a real region even when no parcels exist.
        const double horizontal=std::hypot(p.x-recipe_.center_x,
                                           p.z-recipe_.center_z);
        return horizontal<recipe_.radius-0.25 &&
               p.y<core_.reservoir(primary_id_).head()+radius &&
               p.y>recipe_.head-recipe_.depth-radius;
    }
    // Caller is the normal accepted Voxel Tool edit path. Merely touching an
    // edit does not authorize an opening; certify all intervening SDF samples.
    template<class Sampler>
    std::size_t on_edit(Vec3 center,double radius,bool add,
                        std::uint64_t revision,Sampler&& sample){
        revision_=revision;
        last_edit_tick_=tick_;
        if(add)return 0; // never emit from a solid addition
        std::size_t opened=0;
        // Each accepted physical shoreline opening can have an independent
        // outlet. Angular quantization bounds duplicate emitters at same cut.
        const double dx=center.x-recipe_.center_x;
        const double dz=center.z-recipe_.center_z;
        const double length=std::hypot(dx,dz);
        if(length>1.0 && std::abs(length-recipe_.radius)<
                recipe_.rim+radius+2.5){
            const Vec3 outward{dx/length,0,dz/length};
            const Vec3 lake_edge{
                recipe_.center_x+outward.x*(recipe_.radius-1.25),
                0,recipe_.center_z+outward.z*(recipe_.radius-1.25)};
            const Vec3 outside{
                recipe_.center_x+outward.x*(recipe_.radius+recipe_.rim+0.75),
                0,recipe_.center_z+outward.z*(recipe_.radius+recipe_.rim+0.75)};
            const int sector=static_cast<int>(
                std::llround(std::atan2(dz,dx)*180.0/pi/8.0));
            const Id id="rpl:lake-opening:"+std::to_string(sector);
            for(double depth:{0.35,0.75,1.25,1.75}){
                const double y=recipe_.head-depth;
                const Vec3 a{lake_edge.x,y,lake_edge.z};
                const Vec3 b{outside.x,y,outside.z};
                if(!open_line(a,b,revision,sample))continue;
                // The entire lake->outside route is certified directly,
                // but the RPL0 emitter contains only a SHORT physical lip.
                Opening opening;
                opening.id=id;opening.source=primary_id_;
                opening.terrain_revision=revision;
                opening.sill_m=y-0.10;
                opening.throat=b-outward*0.35;
                opening.exit=b+outward*0.12;
                opening.outward=outward;
                opening.area_m2=0.27;
                opening.coefficient=0.68;
                opening.max_lps=2200.0;
                // 20 L fits a 3 m physical excavation and avoids >500
                // tiny owners throttling genuine reservoir throughput.
                // RPL0 still halves any geometry-blocked birth exactly.
                opening.target_parcel_litres=20*parcel_scale_;
                opening.diagnostic_discharge_scale=static_cast<double>(parcel_scale_);
                opening.wet_connection_certified=true;
                if(known_outlets_.insert(id).second)core_.add_opening(opening);
                else core_.recertify_opening(opening);
                ++opened;break;
            }
        }
        for(auto& [id,basin]:basins_){
            (void)id;
            // Recheck existing physical crests after a relevant excavation.
            if((center-basin.anchor).norm()>18.0)continue;
            for(const auto& outlet_id:basin.outlets){
                auto o=core_.opening(outlet_id).geometry;
                if(open_line(o.throat,o.exit,revision,sample)){
                    o.terrain_revision=revision;
                    core_.recertify_opening(o);
                }
            }
        }
        return opened;
    }
    template<class Sampler>
    Rpl2Report step(double dt,std::uint64_t revision,Sampler&& sample){
        revision_=revision;
        Rpl2Report result;
        refresh_openings(revision,sample);
        result.motion=motion_.step(dt,revision,sample);
        std::vector<std::uint64_t> candidates;
        for(const auto& parcel:core_.parcels())
            candidates.push_back(parcel.id);
        for(std::uint64_t id:candidates){
            auto it=std::find_if(core_.parcels().begin(),core_.parcels().end(),
                [&](const Parcel& p){return p.id==id;});
            if(it==core_.parcels().end())continue;
            const Parcel parcel=*it;
            // A newly emitted overflow parcel has not yet LEFT its parent
            // reservoir. Local wet-cell tolerances can overlap the mouth;
            // do not mistake this birth clearance for return arrival.
            // Beyond the departure zone, genuine physically returning water
            // can still be reabsorbed by its origin.
            bool in_departure_zone=false;
            for(const auto& [parent_id,parent_basin]:basins_){
                (void)parent_basin;
                if(parcel.source_opening.rfind(
                       parent_id+":overflow:",0)!=0)continue;
                const auto& source_exit=
                    core_.opening(parcel.source_opening).geometry.exit;
                const double clearance=1.5+2.0*
                    equivalent_radius(parcel.litres);
                if((parcel.position_m-source_exit).norm()<clearance)
                    in_departure_zone=true;
                break;
            }
            // Arrival is physical: same material, location inside the current
            // wet domain, and positive SDF along the short contact segment.
            bool accepted=false;
            for(auto& [bid,basin]:basins_){
                if(core_.reservoir(bid).material!=parcel.material)continue;
                if(in_departure_zone && parcel.source_opening.rfind(
                       bid+":overflow:",0)==0)continue;
                const auto& receiver=core_.reservoir(bid);
                if(parcel.position_m.y>receiver.head()+0.5 ||
                   parcel.position_m.y<basin.bottom_m-0.6)continue;
                if(!inside_connected(basin,parcel.position_m))continue;
                const Vec3 touch{parcel.position_m.x,
                                  std::min(parcel.position_m.y,receiver.head()),
                                  parcel.position_m.z};
                if(!open_line(parcel.position_m,touch,revision,sample))continue;
                if(core_.absorb(id,bid)){
                    ++result.absorbed;
                    result.absorbed_litres=add_exact(result.absorbed_litres,
                                                    parcel.litres);
                    record_arrival(bid,parcel);
                    accepted=true;
                    break;
                }
            }
            if(accepted || in_departure_zone)continue;
            const auto state=motion_.states().find(id);
            if(state==motion_.states().end() ||
               state->second.phase==MotionPhase::SuspendedUnknown ||
               state->second.phase==MotionPhase::TerrainConflict ||
               state->second.phase==MotionPhase::WorkDeferred)continue;
            // A quasi-static speed threshold alone misses an active stream
            // constantly circulating *inside* a real depression. Only SDF-
            // supported floor contact may trigger a survey; the survey itself
            // still MUST prove connected capacity and a physical rock sill.
            bool contact=state->second.supported;
            if(!contact && parcel.velocity_mps.norm()<3.0){
                const auto underneath=sample(
                    parcel.position_m-Vec3{0,parcel.half_axes_m.y+0.035,0},
                    revision);
                contact=underneath && std::isfinite(*underneath) &&
                        *underneath>=-0.12 && *underneath<=0.26;
            }
            // Contact with several converging rock faces may not have a
            // single upwards normal. Repeated inelastic blocked sweeps are
            // also a physical contact witness, never a basin certificate.
            const bool contact_blocked=
                state->second.blocked_contact_ticks>=6;
            const bool candidate=
                state->second.phase==MotionPhase::SettlingCandidate ||
                ((contact || contact_blocked) &&
                 parcel.velocity_mps.norm()<3.0);
            if(!candidate)continue;
            // A partly excavated channel is not a stable SDF catchment.
            // Wait for 20 actual RPL physics ticks since the last accepted
            // edit before minting a permanent owner; motion/emission continue.
            if(tick_-last_edit_tick_<20)continue;
            if(result.surveyed>=1)break;
            // Group by spatial floor patch rather than parcel ID: 512 owners
            // crowded into the same depression must cause ONE survey, not
            // 512 copies of a costly flood at the same terrain revision.
            const auto key=std::make_tuple(
                static_cast<std::int32_t>(std::floor(parcel.position_m.x/2.0)),
                static_cast<std::int32_t>(std::floor(parcel.position_m.z/2.0)),
                revision);
            const auto attempt=last_survey_tick_.find(key);
            if(attempt!=last_survey_tick_.end()&&tick_-attempt->second<40)
                continue;
            last_survey_tick_[key]=tick_;
            ++result.surveyed;
            const double bottom=parcel.position_m.y-
                                parcel.half_axes_m.y-0.10;
            auto read=[&](double x,double y,double z,double& sdf)->bool{
                const auto val=sample(Vec3{x,y,z},revision);
                if(!val||!std::isfinite(*val))return false;
                sdf=*val;return true;
            };
            auto no_source=[](double,double,double){return false;};
            const auto cert=sandbox::fluids::survey_local_domain(
                parcel.position_m.x,parcel.position_m.z,
                bottom,bottom+9.0,0.75,12,4096,read,no_source,
                bottom+1.5);
            last_survey_reason_=cert.state;
            last_survey_position_=parcel.position_m;
            last_survey_probes_=cert.sdf_probes;
            last_survey_sill_m_=cert.spill_head_m;
            ++survey_reasons_[cert.state];
            if(cert.unknown){++result.unknown;continue;}
            // The survey horizon is NEVER a fictitious rim. Prove an
            // actual rock-supported spill before minting a basin owner.
            if(!cert.certified() || !cert.physical_sill ||
               cert.spill_edges.empty() || cert.capacity.size()<2)
                continue;
            const auto& endpoint=cert.capacity.back();
            if(endpoint.litres<=parcel.litres){
                ++survey_reasons_["physical_capacity_too_small"];
                continue;
            }
            // Avoid two owners for overlapping certified wet components.
            bool duplicate=false;
            for(const auto& [bid,basin]:basins_){
                (void)bid;
                if(inside_connected(basin,parcel.position_m)){
                    duplicate=true;break;
                }
            }
            if(duplicate){++survey_reasons_["already_owned"];continue;}
            const Id bid="rpl:basin:"+std::to_string(next_basin_++);
            std::vector<CapacityPoint> knots;
            knots.reserve(cert.capacity.size());
            for(const auto& point:cert.capacity)
                knots.push_back({point.head_m,point.litres});
            Reservoir reservoir;
            reservoir.id=bid;reservoir.material=parcel.material;
            reservoir.capacity=Capacity(std::move(knots));
            reservoir.litres=0;reservoir.terrain_revision=revision;
            core_.add_reservoir(reservoir);
            Basin basin;
            basin.id=bid;basin.anchor=parcel.position_m;
            basin.bottom_m=bottom;basin.spill_m=cert.spill_head_m;
            basin.revision=revision;basin.geometry=cert;
            auto [placed,ok]=basins_.emplace(bid,std::move(basin));
            require(ok,"duplicate discovered basin");
            require(core_.absorb(id,bid),
                    "certified receiver must absorb its first physical parcel");
            record_arrival(bid,parcel);
            ++survey_reasons_["certified_formed"];
            ++result.formed;++result.absorbed;
            result.absorbed_litres=add_exact(result.absorbed_litres,
                                            parcel.litres);
            auto& discovered=placed->second;
            std::size_t ordinal=0;
            std::set<std::tuple<int,int,int>> independent_lips;
            for(std::size_t edge_i=0;edge_i<cert.spill_edges.size();
                ++edge_i){
                if(ordinal>=3)break;
                // A rock crest inside the wetted component sets the head,
                // but it is NOT the exterior mouth of a reservoir. Emitting
                // at that crest let basin:3 immediately reclaim 8249 L of
                // its own overflow in the real-GPU F9 evidence.
                if(edge_i>=cert.spill_exits.size() ||
                   edge_i>=cert.spill_paths.size())continue;
                const auto& edge=cert.spill_exits[edge_i];
                const Vec3 from{edge[0],edge[1],edge[2]};
                const Vec3 to{edge[3],edge[4],edge[5]};
                const Vec3 direction=normalized_or(to-from);
                const double high=std::max(
                    cert.spill_head_m+0.10,std::min(from.y,to.y));
                double edge_y=high;
                bool clear=false;
                // The full connected wet-domain geometry is certified
                // by SDF at the chosen waterline. Parcel kinematics still
                // remain unconstrained by this one-time boundary survey.
                for(double candidate_y=cert.spill_head_m+0.10;
                    candidate_y<=high+0.001;candidate_y+=0.10){
                    if(certify_spill_path(cert.spill_paths[edge_i],
                                           candidate_y,revision,sample)!=
                       GeometryState::Free)
                        continue;
                    edge_y=candidate_y;clear=true;break;
                }
                if(!clear)continue;
                Vec3 throat{from.x,edge_y,from.z};
                Vec3 exit{to.x,edge_y,to.z};
                const auto physical_key=std::make_tuple(
                    static_cast<int>(std::llround(exit.x*2.0)),
                    static_cast<int>(std::llround(exit.y*2.0)),
                    static_cast<int>(std::llround(exit.z*2.0)));
                if(!independent_lips.insert(physical_key).second)
                    continue;
                Opening o;
                o.id=bid+":overflow:"+std::to_string(ordinal++);
                o.source=bid;o.kind=OpeningKind::Overflow;
                o.terrain_revision=revision;
                o.throat=throat;o.exit=exit;
                o.outward=direction;
                o.sill_m=cert.spill_head_m;
                o.area_m2=0.20;o.weir_width_m=0.75;
                o.coefficient=0.62;o.max_lps=1400;
                o.target_parcel_litres=20*parcel_scale_;o.wet_connection_certified=true;
                o.diagnostic_discharge_scale=static_cast<double>(parcel_scale_);
                core_.add_opening(o);
                discovered.outlets.push_back(o.id);
                spill_outlet_paths_[o.id]=cert.spill_paths[edge_i];
                ++result.opened;
            }
        }
        ++tick_;
        result.basin_count=basins_.size();
        result.parcel_count=core_.parcels().size();
        result.ledger_exact=core_.audit("hydro:water").exact()&&
                            core_.audit("hydro:lava").exact();
        return result;
    }
private:
    template<class Sampler>
    static GeometryState certify_spill_path(
        const std::vector<std::array<double,3>>& chain,double y,
        std::uint64_t revision,Sampler&& sample){
        if(chain.size()<2 || chain.size()>8192)return GeometryState::Solid;
        for(std::size_t k=1;k<chain.size();++k){
            const Vec3 a{chain[k-1][0],y,chain[k-1][2]};
            const Vec3 b{chain[k][0],y,chain[k][2]};
            const auto verdict=certify_line(a,b,revision,sample);
            if(verdict!=GeometryState::Free)return verdict;
        }
        return GeometryState::Free;
    }
    void record_arrival(const Id& basin,const Parcel& parcel){
        received_litres_[basin]=add_exact(received_litres_[basin],parcel.litres);
        auto& from=received_from_outlet_[basin];
        from[parcel.source_opening]=
            add_exact(from[parcel.source_opening],parcel.litres);
    }
    template<class Sampler>
    void refresh_openings(std::uint64_t revision,Sampler&& sample){
        // An accepted edit anywhere advances the authoritative VoxelTool
        // revision. A physically unchanged opening must not become permanently
        // UNKNOWN merely because another terrain brush was accepted.
        // Every 20 physical ticks also retries unloaded SDF after residency
        // returns without requiring an additional edit.
        const bool revision_changed=last_openings_checked_revision_!=revision;
        if(!revision_changed && tick_%20!=0)return;
        for(const auto& id:known_outlets_){
            const auto& stored=core_.opening(id);
            if(!revision_changed &&
               stored.state!=OutletState::Unknown &&
               stored.state!=OutletState::Sealed)continue;
            Opening opening=stored.geometry;
            const Vec3 outward=normalized_or(opening.outward);
            const Vec3 inside{
                recipe_.center_x+outward.x*(recipe_.radius-1.25),
                opening.throat.y,
                recipe_.center_z+outward.z*(recipe_.radius-1.25)};
            const auto proof=certify_line(inside,opening.exit,revision,sample);
            if(proof==GeometryState::Free){
                opening.terrain_revision=revision;
                core_.recertify_opening(std::move(opening));
            }else if(proof==GeometryState::Unknown){
                core_.suspend_opening_unknown(id);
            }else core_.close_opening(id);
        }
        for(const auto& [id,basin]:basins_){
            (void)id;
            for(const Id& outlet_id:basin.outlets){
                const auto& stored=core_.opening(outlet_id);
                if(!revision_changed &&
                   stored.state!=OutletState::Unknown &&
                   stored.state!=OutletState::Sealed)continue;
                auto opening=stored.geometry;
                const auto path=spill_outlet_paths_.find(outlet_id);
                GeometryState proof=path==spill_outlet_paths_.end()?
                    GeometryState::Solid:certify_spill_path(
                        path->second,opening.throat.y,revision,sample);
                if(proof==GeometryState::Free)
                    proof=certify_line(opening.throat,opening.exit,
                                       revision,sample);
                if(proof==GeometryState::Free){
                    opening.terrain_revision=revision;
                    core_.recertify_opening(std::move(opening));
                }else if(proof==GeometryState::Unknown){
                    core_.suspend_opening_unknown(outlet_id);
                }else core_.close_opening(outlet_id);
            }
        }
        last_openings_checked_revision_=revision;
    }
    template<class Sampler>
    static GeometryState certify_line(Vec3 a,Vec3 b,std::uint64_t rev,
                                      Sampler&& sample){
        const double length=(b-a).norm();
        if(!std::isfinite(length)||length>24)return GeometryState::Solid;
        const int count=std::max(1,static_cast<int>(std::ceil(length/0.125)));
        for(int i=0;i<=count;++i){
            const Vec3 p=a+(b-a)*(static_cast<double>(i)/count);
            const auto val=sample(p,rev);
            if(!val||!std::isfinite(*val))return GeometryState::Unknown;
            if(*val<=0.07+length/(2.0*count))return GeometryState::Solid;
        }
        return GeometryState::Free;
    }
    template<class Sampler>
    static bool open_line(Vec3 a,Vec3 b,std::uint64_t rev,Sampler&& sample){
        return certify_line(a,b,rev,sample)==GeometryState::Free;
    }
    static bool inside_connected(const Basin& basin,Vec3 position){
        for(const auto& cell:basin.geometry.wet_connected_cells){
            const Vec3 center{
                basin.anchor.x+basin.spacing_m*cell.x,
                basin.bottom_m+basin.spacing_m*(cell.y+0.5),
                basin.anchor.z+basin.spacing_m*cell.z};
            if((position-center).norm()<=basin.spacing_m*1.8)return true;
        }
        return false;
    }
    sandbox::fluids::StaticRecipe recipe_;
    Core core_;
    MotionCore motion_;
    Litres parcel_scale_;
    Id primary_id_;
    std::map<Id,Basin> basins_;
    std::set<Id> known_outlets_;
    std::map<Id,std::vector<std::array<double,3>>> spill_outlet_paths_;
    std::map<std::tuple<std::int32_t,std::int32_t,std::uint64_t>,std::uint64_t>
        last_survey_tick_;
    std::map<std::string,std::uint64_t> survey_reasons_;
    std::string last_survey_reason_="never_surveyed";
    Vec3 last_survey_position_{};
    std::size_t last_survey_probes_=0;
    double last_survey_sill_m_=0;
    std::map<Id,Litres> received_litres_;
    std::map<Id,std::map<Id,Litres>> received_from_outlet_;
    std::uint64_t revision_=0,tick_=0,next_basin_=1;
    std::uint64_t last_edit_tick_=0;
    std::uint64_t last_openings_checked_revision_=
        std::numeric_limits<std::uint64_t>::max();
};
} // namespace sandbox::rpl
