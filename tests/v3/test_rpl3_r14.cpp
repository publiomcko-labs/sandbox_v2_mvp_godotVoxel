#include "fluids/rpl3_adaptive_certificate.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <optional>
#include <set>
using namespace sandbox::rpl;
namespace r14=sandbox::rpl::r14;
static std::optional<double> plane(Vec3 p,std::uint64_t){
    return p.y;
}
int main(){
    r14::RevisionCache cache(7);
    cache.next_frame(50000);
    const auto floor=r14::real_bed({0,2.2,0},7,plane,cache);
    assert(floor.known && std::abs(floor.bottom_m)<0.04);
    assert(cache.queries()>0);
    const auto before=cache.queries();
    const auto duplicate=r14::real_bed({0,2.2,0},7,plane,cache);
    assert(duplicate.known && cache.queries()==before);
    assert(cache.cache_hits()>0);
    cache.next_frame(1);
    auto next=cache.at({20,0.5,12},7,plane);
    assert(next && *next>0);
    auto pending=cache.at({20,0.7,12},7,plane);
    assert(!pending && cache.pending_budget());
    // UNKNOWN is not solid, nor an implicitly certified barrier.
    cache.next_frame(100);
    auto unknown=[](Vec3 p,std::uint64_t)->std::optional<double>{
        if(p.x>1)return std::nullopt;
        return p.y;
    };
    auto result=cache.at({2,0.5,0},7,unknown);
    assert(!result && cache.pending_unknown());
    sandbox::fluids::DomainCertificate cert;
    cert.spill_head_m=1.0;
    cert.spill_edges.push_back({0,1.20,0,1,1.20,0});
    cert.spill_exits.push_back({2,1.20,0,3,1.20,0});
    cert.spill_paths.push_back({{0,1.2,0},{1,1.2,0},{2,1.2,0},{3,1.2,0}});
    auto real_down=[](Vec3 p,std::uint64_t)->std::optional<double>{
        const double floor=(p.x>2)?-0.27*(p.x-2):0.0;
        return p.y-floor;
    };
    r14::RevisionCache downhill(8);downhill.next_frame(50000);
    const auto physical=r14::prove_exterior(cert,0,8,real_down,downhill,0.75);
    assert(physical.accepted && physical.drop_m>0.30 &&
           physical.bed_m.size()==6);
    r14::RevisionCache shelf(8);shelf.next_frame(50000);
    auto flat=r14::prove_exterior(cert,0,8,plane,shelf,0.75);
    assert(!flat.accepted && !flat.pending &&
           flat.reason=="NO_DISTINCT_EXTERNAL_DROP");
    // Real vertical cavern-isolation test: rock between two air intervals
    // prevents line proof even when a deeper chamber exists at same XZ.
    r14::RevisionCache ceiling(8);ceiling.next_frame(50000);
    auto layered=[](Vec3 p,std::uint64_t)->std::optional<double>{
        if(p.x>0.5 && p.x<1.5 && p.y>1.0 && p.y<2.0)return -1.0;
        return p.y;
    };
    cert.spill_head_m=1.5;
    auto blocked=r14::prove_exterior(cert,0,8,layered,ceiling,0.75);
    assert(!blocked.accepted);
    // A true basin can contain two independent SDF crests at different
    // elevations in the same first escaping stratum. The R14-specific
    // survey retains the full ordered candidate set; it must not discard
    // all but one arbitrary lowest 5cm band as R13 did.
    auto two_lips=[](Vec3 p,std::uint64_t)->std::optional<double>{
        const double r=std::hypot(p.x,p.z);
        double bed=0.0;
        if(r>2.7 && r<4.8)bed=p.x>0.0?1.18:1.43;
        else if(r>=4.8)bed=-1.0;
        return p.y-bed;
    };
    std::vector<double> heights;
    auto probe=[&](double x,double y,double z,double& value){
        value=*two_lips({x,y,z},7);return true;
    };
    auto no_source=[](double,double,double){return false;};
    const auto domain=sandbox::fluids::survey_r14_domain(
        0,0,0.06,8.0,0.75,12,8192,heights,probe,no_source,1.5);
    assert(domain.physical_sill && !heights.empty());
    assert(heights.size()==domain.spill_edges.size());
    for(std::size_t k=1;k<heights.size();++k)
        assert(heights[k]+1e-9>=heights[k-1]);
    assert(std::abs(domain.spill_head_m-heights[0])<1e-6);
    // Physical ring beyond the initial 9m rectangle: the first search
    // boundary is OPEN, but it is not an outlet or a rock barrier.  R14
    // must keep ownership pending until the next bounded window is probed.
    auto far_ring=[](Vec3 p,std::uint64_t)->std::optional<double>{
        const double radius=std::hypot(p.x,p.z);
        const double bed=radius>=10.0 && radius<=14.0?2.25:
                         radius>14.0?-1.0:0.0;
        return p.y-bed;
    };
    r14::RevisionCache wider(7);
    r14::SurveyResult wide;
    for(int attempt=0;attempt<100;++attempt){
        wider.next_frame(2500);
        wide=r14::certify({0.0,1.2,0.0},7,far_ring,wider);
        if(wide.certified())break;
    }
    if(!wide.certified() || wide.rectangle_radius<18)
        std::cerr<<"R14_MID_RING_STATUS="<<wide.status
                 <<" radius="<<wide.rectangle_radius
                 <<" domain="<<wide.domain.state
                 <<" spacing="<<wide.spacing_m
                 <<" queries="<<wider.queries()
                 <<" hits="<<wider.cache_hits()
                 <<" candidates="<<wide.candidates.size()<<"\\n";
    assert(wide.certified() && wide.rectangle_radius>=18);
    assert(wide.bed.known && wide.domain.capacity.size()>=2);
    // A much larger physical bowl must not be mistaken for a false wall
    // at the old 18m horizon. Incremental revision caching is expected to
    // prove the actual rock-supported ring near 25m, or remain PENDING if
    // the bounded evidence budget really cannot be completed.
    auto distant_ring=[](Vec3 p,std::uint64_t)->std::optional<double>{
        const double radius=std::hypot(p.x,p.z);
        const double bed=radius>=24.0 && radius<=26.0?2.25:
                         radius>26.0?-1.0:0.0;
        return p.y-bed;
    };
    r14::RevisionCache large(7);
    r14::SurveyResult large_result;
    for(int n=0;n<130;++n){
        large.next_frame(2500);
        large_result=r14::certify({0,1.2,0},7,distant_ring,large);
        if(large_result.certified())break;
    }
    if(!large_result.certified() || large_result.rectangle_radius<32){
        std::cerr<<"R14_FAR_RING_STATUS="<<large_result.status
                 <<" radius="<<large_result.rectangle_radius
                 <<" probes="<<large.queries()
                 <<" cache_hits="<<large.cache_hits()
                 <<" known_capacity="<<large_result.domain.capacity.size()
                 <<" last_reason="<<large_result.domain.state
                 <<" candidates="<<large_result.candidates.size()<<"\\n";
    }
    // The ring begins exactly at 24m: a 32-cell rectangle already reaches
    // its REAL controlling rock crest, and the independent 5m exterior
    // profile certifies the actual drop beyond it. No need to expand to 48.
    assert(large_result.certified() &&
           large_result.rectangle_radius>=32);
    assert(large_result.domain.spill_head_m>1.0);
    std::set<std::size_t> unique_sill_ordinals;
    for(const auto& proof:large_result.candidates){
        assert(proof.candidate<large_result.domain.spill_edges.size());
        assert(unique_sill_ordinals.insert(proof.candidate).second);
    }
    bool externally_proven=false;
    for(const auto& lip:large_result.candidates)
        externally_proven|=lip.accepted && lip.drop_m>=0.30;
    assert(externally_proven);
    // Narrow 46cm SDF channel between 2m rock banks. It is truly
    // connected (a 20L parcel fits) but can be invisible at the coarse
    // 75cm survey grid.  The correct controlling sill is near 0m, NOT
    // the surrounding 2m rock wall discovered by the coarse sweep.
    auto narrow=[](Vec3 p,std::uint64_t)->std::optional<double>{
        const double radius=std::hypot(p.x,p.z);
        double bed=0.0;
        if(radius>=3.0 && radius<=4.0){
            const bool through=p.x>2.4 && std::abs(p.z-0.375)<0.23;
            bed=through?0.0:2.0;
        }else if(radius>4.0)bed=-1.0;
        return p.y-bed;
    };
    r14::RevisionCache fine(7);
    r14::SurveyResult thin;
    for(int attempt=0;attempt<80;++attempt){
        fine.next_frame(2500);
        thin=r14::certify({0,1.2,0},7,narrow,fine);
        if(thin.certified() || thin.status=="PENDING_OPEN_CHANNEL")break;
    }
    const bool truthful_low=thin.certified() &&
        thin.domain.spill_head_m<=0.85;
    const bool truthful_open=thin.status=="PENDING_OPEN_CHANNEL" &&
        thin.spacing_m<0.40 &&
        thin.domain.state=="domain_unbounded_at_floor";
    if(!truthful_low && !truthful_open)
        std::cerr<<"R14_NARROW_CHANNEL_NOT_FOUND state="<<thin.status
                 <<" selected_sill="<<thin.domain.spill_head_m
                 <<" radius="<<thin.rectangle_radius
                 <<" grid="<<thin.spacing_m<<"\\n";
    // A genuine at-floor channel is an OPEN connected domain, not a finite
    // pond with a fictional 2m spill. Both truthful outcomes are allowed;
    // neither may mint a high-sill owner at the coarse rock bank.
    assert(truthful_low || truthful_open);
    // As long as SDF is unbounded on an open plain, even a known floor is
    // NOT permission to mint a new finite reservoir at the work horizon.
    r14::RevisionCache plain(7);
    r14::SurveyResult no_basin;
    for(int attempt=0;attempt<30;++attempt){
        plain.next_frame(2500);
        no_basin=r14::certify({0.0,1.2,0.0},7,plane,plain);
        if(no_basin.status=="PENDING_OPEN_FRONTIER")break;
    }
    assert(!no_basin.certified());
    // Previously UNKNOWN coordinates remain unsampled, not cached as rock.
    bool online=false;
    r14::RevisionCache resident(7);
    resident.next_frame(100);
    auto streamed=[&](Vec3 p,std::uint64_t)->std::optional<double>{
        if(!online)return std::nullopt;
        return p.y;
    };
    assert(!resident.at({32.0,1.0,6.0},7,streamed));
    online=true;resident.next_frame(100);
    const auto recovered=resident.at({32.0,1.0,6.0},7,streamed);
    assert(recovered && *recovered>0.9);
    std::cout<<"RPL3_R14_GEOMETRY_FOCAL_PASS bed="<<floor.bottom_m
             <<" downhill_drop="<<physical.drop_m
             <<" unknown_and_budget=retained cache_hits="<<cache.cache_hits()<<"\n";
}
