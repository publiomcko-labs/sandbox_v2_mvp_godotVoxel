#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;
// Reduced rev7 B51 witness: translated lattice, measured notch and adjacent
// beds, simplified enclosing walls and a separate lower roofed outlet.
// The retained prefix is a fixture, not a claim of full-world volume.
int main(){
    using sandbox::fluids::DomainCertificate;
    constexpr double top=0.403760163775241,sill=0.159635,spacing=0.375;
    DomainCertificate cert;cert.state="r14_spill_bounded";
    cert.physical_sill=true;cert.open_boundary=true;
    cert.bottom_m=-0.30;cert.top_m=top;cert.spill_head_m=sill;
    cert.capacity={{-0.30,0},{top,350}};
    cert.slices.push_back({top,350,{}});
    for(int x=0;x<=4;++x)for(int z=-1;z<=0;++z)
        if(x||z)cert.slices.back().centers_xz.emplace_back(x*spacing,z*spacing);
    cert.spill_paths.push_back({{1.125,0.20,-0.375},{1.5,0.20,-0.375},{1.875,0.20,-0.375},{2.25,0.20,-0.375}});
    auto terrain=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        constexpr std::array<double,5> south{0.2736463765,0.0787415246,-0.0392513908,-0.13,-0.2233425554};
        constexpr std::array<double,5> north{0.0815594452,-0.0844817254,-0.1,-0.1,-0.1};
        const double x=std::clamp(p.x/0.375,0.0,4.0);
        const int i=std::min(3,static_cast<int>(x));
        const double t=x-i,z=std::clamp((p.z+0.375)/0.375,0.0,1.0);
        const double floor=(north[i]*(1-t)+north[i+1]*t)*(1-z)+(south[i]*(1-t)+south[i+1]*t)*z;
        const double basin=std::min({p.y-floor,p.x+0.24,1.74-p.x,p.z+0.615,0.24-p.z});
        const double bed=0.159635-0.42*std::min(1.0,std::abs(p.x-1.75));
        const double outlet=std::min({p.x-1.10,2.8-p.x,p.y-bed,0.35-p.y,0.15-std::abs(p.z+0.375)});
        return std::max(basin,outlet);
    };
    RevisionCache cache(7);G21SurchargeWork work;bool ready=false;
    for(int i=0;i<500&&!ready&&!work.blocked;++i){
        cache.next_frame(1800);
        ready=work.advance(cert,{0,0,0},spacing,7,terrain,cache);
    }
    std::cout<<"S0_REDUCED state="<<work.state<<" depth="<<work.depth
        <<" to="<<work.escape_to.x<<","<<work.escape_to.y<<","<<work.escape_to.z
        <<" search="<<work.lateral_escape.search_queue.size()<<" bank="<<work.lateral_columns<<std::endl;
#ifdef G21_EXPECT_REJECTED
    assert(!ready&&work.blocked&&work.state=="NO_PROVED_LATERAL_ESCAPE_OR_OWNER");
    assert(std::abs(work.escape_to.x)<1e-8&&std::abs(work.escape_to.z)<1e-8);
    assert(cert.capacity.back().litres==350);
    std::cout<<"S0_REDUCED_BASELINE_REPRODUCED\n";
#else
    assert(ready);
    auto extended=cert;work.commit(extended);
    assert(r14_same_retained_prefix(cert,extended));
    assert(extended.capacity.back().litres>350);
    assert(extended.spill_paths==cert.spill_paths);
    assert(work.layer.visited.contains({0,0,0}));
    std::cout<<"S1_REDUCED_BANK_PASS\n";
    // The new classification is not a volume concession for an open
    // microdepression: retain the same nominal sill and a high notch,
    // then open the unowned south edge into a real descending channel.
    G20Flood cut;cut.anchor={0,0,0};cut.bottom=top;cut.spacing=spacing;
    cut.levels={10};cut.visited={{0,0,-1},{1,0,0}};
    const auto q=cut.world({0,0,0});
    auto passage=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        const double channel=std::min({p.x+0.24,0.24-p.x,p.z+0.10,
            p.y-(0.2736463765-0.8*std::max(0.0,p.z))});
        return std::max(*terrain(p,rev),channel);
    };
    RevisionCache open_cache(7);open_cache.next_frame(1800);
    const auto open=g21_enclosed_bank_notch(cert,cut,{0,0,0},7,passage,open_cache);
    assert(open&&!*open);
    // A low floor in a closed-looking footprint is not a high bank.
    auto low=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return std::min({p.y+0.10,p.x+0.24,0.24-p.x,0.24-std::abs(p.z)});
    };
    RevisionCache low_cache(7);low_cache.next_frame(1800);
    const auto low_result=g21_enclosed_bank_notch(cert,cut,{0,0,0},7,low,low_cache);
    assert(low_result&&!*low_result);
    // UNKNOWN is not rock; retry the actual known geometry, unchanged.
    auto unknown=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(p.z>q.z+0.02)return std::nullopt;
        return terrain(p,rev);
    };
    RevisionCache unk_cache(7);unk_cache.next_frame(1800);
    assert(!g21_enclosed_bank_notch(cert,cut,{0,0,0},7,unknown,unk_cache));
    assert(unk_cache.pending_unknown());
    unk_cache.next_frame(1800);
    const auto resumed=g21_enclosed_bank_notch(cert,cut,{0,0,0},7,terrain,unk_cache);
    assert(resumed&&*resumed);
    std::cout<<"S1_BANK_PASSAGE_NEGATIVE_UNKNOWN_RESUME_PASS\n";
    // Two adjoining omitted high-bank cells: the single-cell proof
    // cannot close either one, so prove the entire finite complement.
    auto multiple=cert;
    multiple.slices.back().centers_xz.clear();
    for(int x=0;x<=4;++x)for(int z=-1;z<=0;++z)
        if(z||x>=2)multiple.slices.back().centers_xz.emplace_back(x*spacing,z*spacing);
    auto two_notches=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        const double ridge=0.2736463765-0.60*std::max(0.0,p.x-0.375)
                                        -0.52*std::max(0.0,-p.z);
        return std::min(*terrain(p,rev),p.y-ridge);
    };
    G21SurchargeWork patch;RevisionCache patch_cache(7);bool patched=false;
    for(int i=0;i<1200&&!patched&&!patch.blocked;++i){
        patch_cache.next_frame(1800);
        patched=patch.advance(multiple,{0,0,0},spacing,7,two_notches,patch_cache);
    }
    std::cout<<"S1_MULTICELL state="<<patch.state<<" bank="<<patch.lateral_columns<<std::endl;
    assert(patched&&patch.layer.visited.contains({0,0,0})&&patch.layer.visited.contains({1,0,0}));
    auto expanded=multiple;patch.commit(expanded);
    assert(r14_same_retained_prefix(multiple,expanded)&&expanded.spill_paths==multiple.spill_paths);
    std::cout<<"S1_ENCLOSED_PATCH_PASS\n";
#endif
}
