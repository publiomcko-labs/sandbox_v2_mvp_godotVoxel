#include <iostream>
#include <iomanip>
#include <cstdint>
// Observers only, referenced by the temporary diagnostic copy of the header.
static bool rf22bd_trace=false;
static std::uint64_t rf22bd_target=0;
#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <set>
using namespace sandbox::rpl;
constexpr std::uint64_t kBRev=7;
constexpr double kBDt=.05;
struct Valley {
    bool bounded=false;
    double bed=0.;
    double zlo=-1.,zhi=2.;
    std::optional<double> sample(Vec3 p,std::uint64_t rev)const{
        if(rev!=kBRev&&rev!=kBRev+1)return std::nullopt;
        const double v=(p.y-bed-4.*std::abs(p.x-1.))/std::sqrt(17.);
        return bounded?std::min({v,p.z-zlo,zhi-p.z}):v;
    }
    GeometryState body(const Parcel& p,std::uint64_t rev)const{
        if(rev!=kBRev&&rev!=kBRev+1)return GeometryState::Unknown;
        const auto a=p.half_axes_m;
        const double extent=std::abs(p.position_m.x-1.)+a.x+1e-6;
        const double v=(p.position_m.y-a.y-1e-6-bed-4.*extent)/std::sqrt(17.);
        if(bounded&&(p.position_m.z-a.z-zlo<=.002001||
                     zhi-p.position_m.z-a.z<=.002001))return GeometryState::Unknown;
        return v>.002?GeometryState::Free:GeometryState::Unknown;
    }
};
static auto air=[](Vec3,std::uint64_t)->std::optional<double>{return 100.;};
static void add_source(Core& c){
    Reservoir lake;lake.id="rf22b:source";lake.material="hydro:water";
    lake.capacity=Capacity({{0,0},{1,1000},{2,2000},{3,3000}});
    lake.litres=2500;lake.terrain_revision=kBRev;c.add_reservoir(lake);
}
static void seed(Core& c,int index,double z,Litres amount=1){
    Opening o;o.id="rf22b:mouth:"+std::to_string(index);o.source="rf22b:source";
    o.throat={1.,1.6,z};o.exit=o.throat;o.outward={0,-1,0};
    o.terrain_revision=kBRev;o.sill_m=.1;o.area_m2=.15;o.coefficient=.65;
    o.target_parcel_litres=amount;o.max_lps=20.*static_cast<double>(amount);o.wet_connection_certified=true;
    c.add_opening(o);
    const auto q=c.step(kBDt,kBRev,air);
    assert(q.parcels_spawned==1&&q.emitted_litres==amount);
    c.close_opening(o.id);
    // Real owner born and debited by Core; only arrange the starting body.
    auto& p=const_cast<Parcel&>(c.parcels().back());
    const double r=equivalent_radius(amount),h=std::max(.035,r*.43);
    const double spread=std::sqrt(r*r*r/h);
    p.position_m={1.,.6,z};p.half_axes_m={spread,h,spread};
    p.velocity_mps={};p.energy_head_m=p.position_m.y;p.terrain_revision=kBRev;
    assert(c.audit("hydro:water").exact());
}
static Valley scene(const Parcel& p,bool bounded){
    return {bounded,p.position_m.y-p.half_axes_m.y-4.*p.half_axes_m.x-.0032*std::sqrt(17.),-1.,2.};
}

static void region(bool alone){
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},64);
    add_source(model.core());
    auto remote=[&](int i){
        seed(model.core(),i,12.5+1.5*(i/4));
        auto& p=const_cast<Parcel&>(model.core().parcels().back());
        p.position_m.x=1.+2.*(i%4);
    };
    if(!alone)for(int i=0;i<32;++i)remote(i);
    seed(model.core(),32,.5);
    rf22bd_target=model.core().parcels().back().id;
    if(!alone)for(int i=33;i<40;++i)remote(i);
    const auto v=scene(model.core().parcels().front(),false);
    auto distance=[](double x){return std::min({std::abs(x-1.),std::abs(x-3.),std::abs(x-5.),std::abs(x-7.)});};
    auto sample=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=kBRev)return std::nullopt;
        return std::min((p.y-v.bed-4.*distance(p.x))/std::sqrt(17.),
            std::max(std::min(p.z+1.,2.-p.z),p.z-10.));
    };
    std::size_t proofs=0,certified=0,selected=0,eligible=0;
    int first=-1,formation=-1;std::size_t elapsed=0;
    MotionCore::LocalFloorCertificate local=[&](const Parcel& p,std::uint64_t rev){
        if(p.id==rf22bd_target)++proofs;
        auto result=rf22b_local_floor(p,rev,sample,[&](const Parcel& at,std::uint64_t r2){
            if(r2!=kBRev)return GeometryState::Unknown;
            const auto a=at.half_axes_m;
            const double x=distance(at.position_m.x)+a.x+1e-6;
            const double clear=(at.position_m.y-a.y-1e-6-v.bed-4.*x)/std::sqrt(17.);
            const double z=std::max(std::min(at.position_m.z+1.,2.-at.position_m.z),at.position_m.z-10.)-a.z-1e-6;
            return clear>.002&&z>.002?GeometryState::Free:GeometryState::Unknown;
        });
        if(p.id==rf22bd_target&&result.status==LocalFloorStatus::Certified)++certified;
        return result;
    };
    std::cout<<"REGION_START alone="<<alone<<" target="<<rf22bd_target<<" owners="<<model.core().parcels().size()<<std::endl;
    rf22bd_trace=true;
    // 256 ticks expose the original pending priority, first eligibility
    // window, and multiple rotation windows; no blind 1000-tick replay.
    for(std::size_t now=0;now<(alone?400u:256u);++now){
        const auto before=certified;
        const auto q=model.step(kBDt,kBRev,sample,{},{},local);
        ++elapsed;
        assert(q.ledger_exact&&model.core().audit("hydro:water").exact());
        assert(q.motion.rf22b_floor_attempts<=32&&q.motion.rf22b_extensions<=16);
        auto it=std::find_if(model.core().parcels().begin(),model.core().parcels().end(),[](const Parcel& p){return p.id==rf22bd_target;});
        const bool live=it!=model.core().parcels().end();
        const bool candidate=live&&model.motion().retention_candidate(*it);
        eligible+=candidate?1u:0u;
        if(candidate&&first<0)first=static_cast<int>(now);
        if(q.surveyed&&model.last_temporal_parcel()==rf22bd_target)++selected;
        std::cout<<"REGION_STEP "<<now<<" proof="<<(certified>before)<<" candidate="<<candidate<<" attempts="<<q.motion.rf22b_floor_attempts<<" extensions="<<q.motion.rf22b_extensions<<" survey="<<q.surveyed<<" owner="<<(q.surveyed?model.last_temporal_parcel():0)<<" status="<<model.last_survey_reason()<<" formed="<<q.formed<<" absorbed="<<q.absorbed_litres<<std::endl;
        if(!live){if(q.formed&&model.last_temporal_parcel()==rf22bd_target)formation=static_cast<int>(now);break;}
    }
    rf22bd_trace=false;
    std::cout<<"REGION_RESULT alone="<<alone<<" ticks="<<elapsed<<" first="<<first<<" proofs="<<proofs<<" certified="<<certified<<" eligible="<<eligible<<" target_surveys="<<selected<<" formation="<<formation<<" ledger=exact"<<std::endl;
    assert(selected>=1);
    if(!alone)assert(selected>=2&&formation>=0);
}
template<class Sampler>
static void inspect_contact(const Basin& basin,const Parcel& p,double head,Sampler&& sample,const char* label){
    G20ContactEvidence evidence;
    const bool accepted=g20_parcel_contact(basin,p,head,kBRev,sample,&evidence);
    const auto a=p.half_axes_m;
    const double inset=std::min(.025,a.y*.2);
    const Vec3 lower=p.position_m-Vec3{0,a.y-inset,0};
    const double fy=p.position_m.y-a.y*std::sqrt(.75)+inset;
    const std::array<Vec3,5> ws={lower,Vec3{lower.x+a.x*.5,fy,lower.z},Vec3{lower.x-a.x*.5,fy,lower.z},Vec3{lower.x,fy,lower.z+a.z*.5},Vec3{lower.x,fy,lower.z-a.z*.5}};
    std::cout<<"CONTACT "<<label<<" head="<<head<<" cap_head="<<basin.geometry.top_m<<" bottom="<<basin.bottom_m<<" pose="<<p.position_m.x<<","<<p.position_m.y<<","<<p.position_m.z<<" axes="<<a.x<<","<<a.y<<","<<a.z<<" body_bottom="<<p.position_m.y-a.y<<" accepted="<<accepted<<" reason="<<static_cast<int>(evidence.reason)<<" probes="<<evidence.probes<<std::endl;
    for(std::size_t wi=0;wi<ws.size();++wi){
        const auto at=ws[wi];const double s=basin.spacing_m;
        const int cx=static_cast<int>(std::llround((at.x-basin.anchor.x)/s)),cz=static_cast<int>(std::llround((at.z-basin.anchor.z)/s));
        const auto& bounds=basin.connected_bounds;
        const bool height=at.y<=head+.5&&at.y>=basin.bottom_m-.05;
        const bool box=!basin.connected_bounds_valid||!(cx+1<bounds[0]||cx-1>bounds[1]||cz+1<bounds[2]||cz-1>bounds[3]);
        std::size_t slices=0,within_head=0,cols=0,near=0,all_cols=0;double nearest=1e9,min_local_head=1e9;
        for(std::size_t i=0;i<basin.geometry.slices.size();++i){
            const auto& layer=basin.geometry.slices[i];
            if(layer.head<at.y-.5||layer.head>at.y+.5)continue;
            ++slices;const bool level=layer.head<=head+.15;if(level)++within_head;
            for(int x=cx-1;x<=cx+1;++x)for(int z=cz-1;z<=cz+1;++z){
                if(!basin.connected_index.contains({x,static_cast<int>(i),z}))continue;
                ++all_cols;min_local_head=std::min(min_local_head,layer.head);
                if(!level)continue;
                ++cols;
                const Vec3 target{basin.anchor.x+s*x,layer.head-r14::g20_cut_margin,basin.anchor.z+s*z};
                const double d=(target-at).norm();nearest=std::min(nearest,d);if(d<=.5)++near;
            }
        }
        const auto sdf=sample(at,kBRev);
        std::cout<<"WITNESS "<<label<<" i="<<wi<<" at="<<at.x<<","<<at.y<<","<<at.z<<" sdf="<<(sdf?*sdf:-999.)<<" cell="<<cx<<","<<cz<<" height="<<height<<" bounds="<<box<<" slices="<<slices<<" within_head="<<within_head<<" all_local_cols="<<all_cols<<" min_local_head="<<min_local_head<<" admitted_cols="<<cols<<" near="<<near<<" nearest="<<nearest<<std::endl;
    }
}
static void contact(){
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},64);
    add_source(model.core());seed(model.core(),0,.5);
    const auto v=scene(model.core().parcels().front(),true);
    auto sample=[&](Vec3 p,std::uint64_t rev){return v.sample(p,rev);};
    MotionCore::LocalFloorCertificate local=[&](const Parcel& p,std::uint64_t rev){
        return rf22b_local_floor(p,rev,sample,[&](const Parcel& at,std::uint64_t r2){return v.body(at,r2);});
    };
    for(int i=0;i<400&&model.basins().empty();++i){const auto q=model.step(kBDt,kBRev,sample,{},{},local);assert(q.ledger_exact);}
    assert(model.basins().size()==1);
    const Id bid=model.basins().begin()->first;
    const auto& basin=model.basins().at(bid);const auto& owner=model.core().reservoir(bid);
    std::cout<<"DOMAIN bed_apex="<<v.bed<<" owner="<<bid<<" litres="<<owner.litres<<" max="<<owner.capacity.maximum()<<" head="<<owner.head()<<" top="<<basin.geometry.top_m<<" bottom="<<basin.bottom_m<<" anchor="<<basin.anchor.x<<","<<basin.anchor.y<<","<<basin.anchor.z<<" spacing="<<basin.spacing_m<<" bounds="<<basin.connected_bounds[0]<<","<<basin.connected_bounds[1]<<","<<basin.connected_bounds[2]<<","<<basin.connected_bounds[3]<<" index="<<basin.connected_index.size()<<" layers="<<basin.geometry.slices.size()<<std::endl;
    for(std::size_t i=0;i<basin.geometry.slices.size();++i){
        const auto& layer=basin.geometry.slices[i];std::size_t indexed=0,below=0;
        for(const auto& cell:basin.connected_index)if(cell.y==static_cast<int>(i)){
            ++indexed;if(layer.head-r14::g20_cut_margin<=owner.head())++below;
            std::cout<<"CELL "<<i<<" "<<cell.x<<" "<<cell.z<<" target_y="<<layer.head-r14::g20_cut_margin<<std::endl;
        }
        std::cout<<"LAYER "<<i<<" head="<<layer.head<<" centers="<<layer.centers_xz.size()<<" indexed="<<indexed<<" targets_below_water="<<below<<std::endl;
    }
    for(const auto& cp:basin.geometry.capacity)std::cout<<"CAPACITY_KNOT "<<cp.head_m<<" "<<cp.litres<<std::endl;
    seed(model.core(),1,.5,1);
    auto& p=const_cast<Parcel&>(model.core().parcels().back());
    p.position_m.y=v.bed+4.*p.half_axes_m.x+p.half_axes_m.y+.0032*std::sqrt(17.);
    p.energy_head_m=p.position_m.y;
    assert(v.body(p,kBRev)==GeometryState::Free);
    inspect_contact(basin,p,owner.head(),sample,"actual_head");
    inspect_contact(basin,p,basin.geometry.top_m,sample,"top_counterfactual");
    // Same actual formed domain, read-only head sweep. No capacity or
    // ownership changes, no use of hypothetical head to authorize intake.
    for(int i=0;i<=20;++i){
        const double head=owner.head()+(basin.geometry.top_m-owner.head())*i/20.;
        G20ContactEvidence e;const bool yes=g20_parcel_contact(basin,p,head,kBRev,sample,&e);
        std::cout<<"HEAD_SWEEP "<<i<<" "<<head<<" "<<yes<<" "<<static_cast<int>(e.reason)<<" probes="<<e.probes<<std::endl;
    }
    const auto id=p.id;
    const auto q=model.step(kBDt,kBRev,sample,{},{},local);
    assert(q.ledger_exact&&model.core().audit("hydro:water").exact());
    const auto it=std::find_if(model.core().parcels().begin(),model.core().parcels().end(),[&](const Parcel& at){return at.id==id;});
    std::cout<<"CONTACT_STEP absorbed="<<q.absorbed_litres<<" live="<<(it!=model.core().parcels().end())<<" head="<<model.core().reservoir(bid).head()<<" ledger=exact"<<std::endl;
    if(it!=model.core().parcels().end())inspect_contact(model.basins().at(bid),*it,model.core().reservoir(bid).head(),sample,"after_step");
}
int main(){
    std::cout<<std::setprecision(17);
    region(false);region(true);contact();
    std::cout<<"RF22BD_DIAGNOSTIC_COMPLETE"<<std::endl;
}
