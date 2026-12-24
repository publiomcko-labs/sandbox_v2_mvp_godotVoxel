#include "clean_hydraulics/incremental_probe.hpp"
#include "clean_hydraulics/surface_basin.hpp"
#include "clean_hydraulics/preview_link.hpp"
#include "clean_hydraulics/spill_level.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do { if(!(x)){std::cerr<<"HYD LAB PROFILE FAIL line="<<__LINE__<<" "<<#x<<"\n";return 1;} }while(false)
int main(){
    // 20 mixed roots; a flat SDF zero at 2.5 ticks forces one connected
    // FREE tick layer below ceiling 4, requiring 5120 unit leaves.
    std::vector<std::uint8_t> bytes(6*2*5*2);
    for(std::size_t i=0;i<bytes.size();i+=4){
        bytes[i]=216;bytes[i+1]=255; // -40
        bytes[i+2]=216;bytes[i+3]=0;
    }
    const Sdf16Capture capture{{0,0,0},{6,2,5},7,true,bytes};
    const Envelope envelope{{0,0,0},{4,0,3}};
    IncrementalProbe p(capture,{8,3,8},envelope,4,false,true,true,true);
    std::vector<CellKey> cells;std::int64_t ceiling=0;
    CHECK(!p.preview_profile_cells(cells,ceiling,7,true,PreviewCapacity::max_cells));
    IncrementalProbe::Step step;
    int calls=0;
    do {
        step=p.advance(7,true,4096,2000);
        CHECK(++calls<3000);
    }while(step.result.state==DemandState::Pending);
    CHECK(step.result.state==DemandState::LevelReached);
    std::cout<<"HYD LAB PROFILE DISCOVERY leaves="<<step.result.leaves<<" capacity="<<step.result.capacity_ml<<" calls="<<calls<<"\n";
    CHECK(step.result.leaves==5120);
    Envelope old_env;
    CHECK(!p.observation_cells(cells,old_env,ceiling,7,true,4096));
    CHECK(!p.observation_cells(cells,old_env,ceiling,7,true,65536));
    CHECK(!p.preview_profile_cells(cells,ceiling,8,true,65536));
    CHECK(!p.preview_profile_cells(cells,ceiling,7,false,65536));
    CHECK(!p.preview_profile_cells(cells,ceiling,7,true,4096));
    CHECK(!p.preview_profile_cells(cells,ceiling,7,true,65537));
    CHECK(p.preview_profile_cells(cells,ceiling,7,true,PreviewCapacity::max_cells));
    CHECK(cells.size()==5120&&ceiling==4&&!p.export_ready());
    auto profile=preview_capacity(cells,ceiling,7);
    CHECK(profile&&profile->cells.size()==5120*4&&profile->maximum()==1250000);
    CHECK(profile->maximum()==step.result.capacity_ml);
    PreviewLink::Config c;c.source_only=true;c.material=3;c.source=*profile;c.mouth_tiles=0;
    PreviewLink link(c);
    CHECK(link.input(1,1300000)==LedgerResult::Accepted&&link.advance());
    CHECK(link.state().conserved&&link.state().source==1250000&&link.state().pending==50000&&link.state().transit==0&&link.state().destination==0);
    CHECK(!p.preview_profile_cells(cells,ceiling,7,true,4096)&&cells.size()==5120);
    cells.push_back(cells.front());
    CHECK(!preview_capacity(cells,ceiling,7));
    p.advance(8,true,1,1000);
    CHECK(!p.preview_profile_cells(cells,ceiling,7,true,65536));
    while(!p.drain(4096,1000)){}
    // A fully FREE root straddles the chosen real-rim height. Diagnostic
    // clipping must admit the entire volume below that height, not defer
    // the coarse root and invent a lateral boundary inside the water.
    std::vector<std::uint8_t> free_bytes(3*2*2*2,0);
    for(std::size_t i=0;i<free_bytes.size();i+=2)free_bytes[i]=127;
    const Sdf16Capture free_capture{{0,0,0},{3,2,2},7,true,free_bytes};
    IncrementalProbe clipped(free_capture,{8,1,8},{{0,0,0},{1,0,0}},6,false,true,true,true,true);
    calls=0;
    do {
        step=clipped.advance(7,true,4096,2000);
        CHECK(++calls<3000);
    }while(step.result.state==DemandState::Pending);
    CHECK(step.result.state==DemandState::LevelReached&&step.result.capacity_ml==750000);
    CHECK(clipped.preview_profile_cells(cells,ceiling,7,true,PreviewCapacity::max_cells));
    CHECK(ceiling==6);
    for(const auto& cell:cells)CHECK(global_lo(cell)[1]+edge(cell)<=6);
    auto clipped_profile=preview_capacity(cells,ceiling,7);
    CHECK(clipped_profile&&clipped_profile->maximum()==750000);
    CHECK(!clipped.raise_ceiling(7,7,true)&&!clipped.seal_level(7,true)&&!clipped.export_ready());
    {
        SpillLevel level(clipped,7,1,true);
        auto provider=[&](const Root& root){return free_capture.read(root,7);};
        auto state=SpillLevelState::Pending;
        calls=0;
        while(state==SpillLevelState::Pending){
            state=level.advance(provider,7,1,true,256);
            CHECK(++calls<3000);
        }
        CHECK(state==SpillLevelState::Ready);
        CHECK(level.contains_source({8,5,8})&&!level.contains_source({8,6,8}));
    }
    while(!clipped.drain(4096,1000)){}
    // 17x16 roots = 69,632 actual FREE unit leaves, exceeding even
    // the old entire discovery-record budget. Signed coords exercise floor division.
    const Root wide_origin{-9,-2,-8},wide_size{18,2,17};
    std::vector<std::uint8_t> wide_bytes(18*2*17*2);
    for(std::size_t i=0;i<wide_bytes.size();i+=4){
        wide_bytes[i]=216;wide_bytes[i+1]=255;
        wide_bytes[i+2]=216;wide_bytes[i+3]=0;
    }
    const Sdf16Capture wide_capture{wide_origin,wide_size,7,true,wide_bytes};
    const Envelope wide_env{wide_origin,{7,-2,7}};
    const TickPoint wide_seed{-8,-29,-8};
    constexpr std::int64_t wide_ceiling=-28;
    auto wide_field=[&](const Root& root){return wide_capture.read(root,7);};
    {
        DemandDiscovery old_budget(wide_seed,wide_env,7,65536,nullptr,true,true,true,true,true,true);
        auto state=DemandState::Pending;
        while(state==DemandState::Pending)state=old_budget.advance(wide_field,7,wide_ceiling,4096);
        CHECK(state==DemandState::ResourceLimit&&old_budget.seen_count()==65536);
    }
    IncrementalProbe wide(wide_capture,wide_seed,{{-3,-2,-3},{2,-2,2}},wide_ceiling,false,true,true,true,true);
    CHECK(wide.seen_limit()==262144&&wide.preview_cell_limit()==262144);
    // Retain and reopen the same frontier through successive expansions.
    calls=0;
    std::size_t peak_records=0,prior_cells=0;
    IncrementalProbe::AutoStep a;
    do{
        a=wide.advance_auto(wide_env,7,true,256,2000);
        CHECK(a.work.operations<=256&&wide.admitted_count()>=prior_cells);
        prior_cells=wide.admitted_count();
        peak_records=std::max(peak_records,wide.seen_count());
        CHECK(++calls<30000);
    }while(a.state==IncrementalProbe::AutoState::Pending);
    CHECK(a.state==IncrementalProbe::AutoState::Limit&&a.work.result.state==DemandState::LevelReached);
    CHECK(a.work.result.leaves==69632&&a.work.result.capacity_ml==17000000&&peak_records>65536);
    CHECK(!wide.preview_profile_cells(cells,ceiling,7,true,65536));
    CHECK(wide.preview_profile_cells(cells,ceiling,7,true,PreviewCapacity::max_lab_cells)&&cells.size()==69632&&ceiling==wide_ceiling);
    CHECK(!preview_capacity(cells,ceiling,7));
    auto wide_profile=preview_capacity(cells,ceiling,7,PreviewCapacity::max_lab_cells);
    CHECK(wide_profile&&wide_profile->maximum()==17000000);
    CHECK(!wide.export_ready()&&!wide.seal_level(7,true)&&!wide.raise_ceiling(wide_ceiling+1,7,true));
    {
        SpillLevel level(wide,7,1,true);
        auto state=SpillLevelState::Pending;
        calls=0;
        while(state==SpillLevelState::Pending){
            state=level.advance(wide_field,7,1,true,256);
            CHECK(++calls<30000);
        }
        CHECK(state==SpillLevelState::Ready&&level.contains_source(wide_seed));
        CHECK(!level.contains_source({wide_seed[0],wide_ceiling,wide_seed[2]}));
        CHECK(level.advance(wide_field,7,2,true,256)==SpillLevelState::Stale);
    }
    PreviewLink::Config wide_config;wide_config.source_only=true;wide_config.material=3;wide_config.source=*wide_profile;wide_config.mouth_tiles=0;
    PreviewLink wide_link(wide_config);
    CHECK(wide_link.input(1,17000000)==LedgerResult::Accepted&&wide_link.advance());
    CHECK(wide_link.state().source==17000000&&wide_link.state().conserved&&wide_link.state().transit==0);
    while(!wide.drain(4096,2000)){}
    std::cout<<"HYD LAB LARGE DOM CORE PASS leaves=69632 capacity_ml=17000000 peak_records="<<peak_records<<"\n";
    // Differential: the new fixed-level queue must discover precisely the
    // same maximal FREE leaves as the historical point queue. Test a signed
    // irregular bowl with mixed slopes and a non-dyadic rim, plus large
    // completely empty regions where one face patch should replace 256 ticks.
    {
        const Envelope e{{-2,-1,-2},{1,1,1}};
        const TickPoint seed{-8,1,-8};
        constexpr std::int64_t h=27;
        auto field=[&](const Root& root){
            FieldCell f;f.available=true;f.revision=7;
            for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y){
                const double wx=root[0]+x+0.5,wz=root[2]+z+0.5;
                const double floor=-0.40+0.20*wx*wx+0.14*wz*wz+0.04*wx*wz;
                f.corners[z*4+x*2+y]=static_cast<float>(root[1]+y-floor);
            }
            return f;
        };
        auto free_field=[](const Root&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1.0f);return f;};
        auto face_connected=[](const CellKey& a,const CellKey& b){
            const auto x=global_lo(a),y=global_lo(b);const int sa=edge(a),sb=edge(b);
            for(int axis=0;axis<3;++axis){
                if(x[axis]+sa!=y[axis]&&y[axis]+sb!=x[axis])continue;
                bool overlaps=true;
                for(int j=0;j<3;++j)if(j!=axis&&(x[j]+sa<=y[j]||y[j]+sb<=x[j]))overlaps=false;
                if(overlaps)return true;
            }
            return false;
        };
        for(int scenario=0;scenario<2;++scenario){
            auto provider=[&](const Root& root){return scenario==0?field(root):free_field(root);};
            DemandDiscovery legacy(seed,e,7,DemandDiscovery::max_records,nullptr,true,true,true,true,true,true);
            DemandDiscovery adaptive(seed,e,7,DemandDiscovery::max_records,nullptr,true,true,true,true,true,true,true);
            DemandDiscovery batched(seed,e,7,DemandDiscovery::max_records,nullptr,true,true,true,true,true,true,true);
            auto state=DemandState::Pending;std::size_t old_calls=0,new_calls=0;
            while(state==DemandState::Pending){state=legacy.advance(provider,7,h,1);CHECK(++old_calls<4000000);}
            CHECK(state==DemandState::LevelReached);
            state=DemandState::Pending;
            while(state==DemandState::Pending){state=adaptive.advance(provider,7,h,1);CHECK(++new_calls<4000000);}
            CHECK(state==DemandState::LevelReached);
            state=DemandState::Pending;
            while(state==DemandState::Pending)state=batched.advance(provider,7,h,256);
            CHECK(state==DemandState::LevelReached);
            CHECK(adaptive.admitted()==legacy.admitted()&&batched.admitted()==legacy.admitted());
            CHECK(adaptive.activation_rewinds()==0&&batched.activation_rewinds()==0);
            CHECK(adaptive.touches_envelope_at_level()==legacy.touches_envelope_at_level());
            CHECK(adaptive.unresolved_mixed()==legacy.unresolved_mixed());
            std::size_t coarse=0,fine=0;std::int64_t volume=0;
            for(const auto& item:adaptive.admitted()){
                const auto& k=item.second;const auto n=edge(k);
                CHECK(global_lo(k)[1]+n<=h&&classify(provider(k.root),box_of(k),7).state==Geometry::Free);
                volume+=std::int64_t(n)*n*n;
                if(n==16)++coarse;
                if(n==1)++fine;
            }
            CHECK(coarse>0&&fine>0);
            const auto target=adaptive.admitted().rbegin()->first;
            const auto chain=adaptive.observed_chain(target,7);
            CHECK(!chain.empty()&&global_lo(chain.back())==target);
            for(std::size_t i=1;i<chain.size();++i)CHECK(face_connected(chain[i-1],chain[i]));
            CHECK(!adaptive.observed_member(target,8));
            CHECK(new_calls<old_calls);
            DemandDiscovery compact(seed,e,7,262144,nullptr,true,true,true,true,true,true,true,true);
            state=DemandState::Pending;std::size_t compact_ops=0;
            while(state==DemandState::Pending){state=compact.advance(provider,7,h,1);CHECK(++compact_ops<4000000);}
            CHECK(state==DemandState::LevelReached);
            CHECK(compact.activation_rewinds()==0&&compact.touches_envelope_at_level()==adaptive.touches_envelope_at_level());
            std::vector<CellKey> compact_cells,old_cells;
            for(const auto& item:adaptive.admitted())old_cells.push_back(item.second);
            for(const auto& item:compact.admitted())compact_cells.push_back(item.second);
            auto old_profile=preview_capacity(old_cells,h,7,262144);
            auto compact_profile=preview_capacity(compact_cells,h,7,262144,true);
            CHECK(old_profile&&compact_profile&&old_profile->ml==compact_profile->ml);
            for(int x=-32;x<32;++x)for(int y=-16;y<h;++y)for(int z=-32;z<32;++z){
                const TickPoint point{x,y,z};
                CHECK(adaptive.observed_member(point,7)==compact.observed_member(point,7));
            }
            CHECK(compact_cells.size()<old_cells.size()&&compact_ops<new_calls);
            std::cout<<"HYD LAB COMPACT DIFF case="<<scenario<<" old_cells="<<old_cells.size()<<" new_cells="<<compact_cells.size()<<" old_ops="<<new_calls<<" new_ops="<<compact_ops<<"\n";

            std::cout<<"HYD LAB ADAPTIVE DIFF case="<<scenario<<" leaves="<<adaptive.admitted().size()<<" coarse="<<coarse<<" fine="<<fine<<" volume_ticks="<<volume<<" old_ops="<<old_calls<<" new_ops="<<new_calls<<" old_faces="<<legacy.counters().face_tiles<<" new_patches="<<adaptive.counters().face_tiles<<" rewinds="<<adaptive.activation_rewinds()<<"\n";
            while(!adaptive.drain_one()){}
            CHECK(adaptive.seen_count()==0&&adaptive.pending()==0&&adaptive.admitted().empty());
        }
        DemandDiscovery unknown(seed,e,7,100,nullptr,true,true,true,true,true,true,true);
        auto missing=[](const Root&){return FieldCell{};};
        auto failed=DemandState::Pending;
        while(failed==DemandState::Pending)failed=unknown.advance(missing,7,h,1);
        CHECK(failed==DemandState::Unknown);
        DemandDiscovery stale(seed,e,7,100,nullptr,true,true,true,true,true,true,true);
        CHECK(stale.advance(field,8,h,1)==DemandState::Stale);
        DemandDiscovery limited(seed,e,7,2,nullptr,true,true,true,true,true,true,true);
        auto stopped=DemandState::Pending;
        while(stopped==DemandState::Pending)stopped=limited.advance(free_field,7,h,1);
        CHECK(stopped==DemandState::ResourceLimit&&limited.seen_count()<=2);
        std::cout<<"HYD LAB ADAPTIVE FRONTIER CORE PASS\n";
    }
    // Owner scenario: signed rim survey required 35 x 8 x 31 SDF
    // samples. Its width alone used to reject the DOM before any search.
    const Envelope owner_env{{-49,-4,-43},{-16,2,-14}};
    CHECK(IncrementalProbe::envelope_shape_allowed(owner_env,true));
    CHECK(!IncrementalProbe::envelope_shape_allowed(owner_env,false));
    CHECK(IncrementalProbe::snapshot_shape_allowed({64,64,64},true));
    CHECK(!IncrementalProbe::snapshot_shape_allowed({65,64,64},true));
    CHECK(!IncrementalProbe::snapshot_shape_allowed({2,1,2},true));
    // Grow a signed 31-root corridor to 34 roots through the actual
    // capture request / byte-check / frontier reopening path.
    const Root start_origin{-49,-2,-43},start_size{32,2,2};
    const Envelope start_env{start_origin,{-19,-2,-43}};
    const Envelope long_env{start_origin,{-16,-2,-43}};
    const TickPoint long_seed{-49*16+8,-2*16+1,-43*16+8};
    std::vector<std::uint8_t> start_bytes(32*2*2*2,0);
    for(std::size_t i=0;i<start_bytes.size();i+=2)start_bytes[i]=127;
    const Sdf16Capture start_capture{start_origin,start_size,7,true,start_bytes};
    auto capture_for=[&](const Envelope& e,std::vector<std::uint8_t>& bytes){
        Root size{};for(int i=0;i<3;++i)size[i]=e.hi[i]-e.lo[i]+2;
        bytes.assign(static_cast<std::size_t>(size[0])*size[1]*size[2]*2,0);
        for(std::size_t i=0;i<bytes.size();i+=2)bytes[i]=127;
        return Sdf16Capture{e.lo,size,7,true,bytes};
    };
    using A=IncrementalProbe::AutoState;
    using G=IncrementalProbe::CaptureGrowth;
    {
        IncrementalProbe legacy(start_capture,long_seed,start_env,-16,false,true,true,true);
        do{a=legacy.advance_auto(long_env,7,true,256,2000);}while(a.state==A::Pending);
        CHECK(a.state==A::Rejected);
        while(!legacy.drain(4096,2000)){}
    }
    {
        IncrementalProbe enlarged(start_capture,long_seed,start_env,-16,false,true,true,true,true);
        int captures=0;calls=0;
        do{
            a=enlarged.advance_auto(long_env,7,true,256,2000);
            CHECK(a.work.operations<=256&&++calls<30000);
            if(a.state==A::CaptureRequired){
                auto request=enlarged.capture_request(long_env,7,true);
                CHECK(request&&request->hi[0]>-19&&request->lo==start_origin);
                std::vector<std::uint8_t> next_bytes;
                auto next=capture_for(*request,next_bytes);
                CHECK(enlarged.begin_capture_growth(next));
                auto state=G::Pending;
                while(state==G::Pending)state=enlarged.advance_capture_growth(7,true,17,2000);
                CHECK(state==G::Ready);
                ++captures;
                a.state=A::Pending;
            }
        }while(a.state==A::Pending);
        CHECK(captures==3&&a.state==A::Limit&&a.work.result.leaves==34&&a.work.result.capacity_ml==34000000);
        CHECK(enlarged.preview_profile_cells(cells,ceiling,7,true,PreviewCapacity::max_lab_cells)&&cells.size()==34);
        CHECK(!enlarged.export_ready()&&!enlarged.seal_level(7,true));
        auto last_capture=capture_for(long_env,start_bytes);
        CHECK(enlarged.observation_capture_matches(last_capture));
        start_bytes[0]=126;CHECK(!enlarged.observation_capture_matches(last_capture));start_bytes[0]=127;
        {
            SpillLevel level(enlarged,7,1,true);
            auto provider=[&](const Root& root){return last_capture.read(root,7);};
            auto state=SpillLevelState::Pending;calls=0;
            while(state==SpillLevelState::Pending){state=level.advance(provider,7,1,true,256);CHECK(++calls<30000);}
            CHECK(state==SpillLevelState::Ready&&level.contains_source(long_seed));
        }
        while(!enlarged.drain(4096,2000)){}
    }
    std::cout<<"HYD LAB WIDE CAPTURE CORE PASS samples=8680 roots=34 capacity_ml=34000000\n";
    std::cout<<"HYD LAB CLIPPED DOM CORE PASS capacity_ml=750000\n";

    // Exact signed slab with an odd ceiling; compare membership, full
    // capacity curve and every external boundary tile, not just volume.
    {
        const Envelope e{{-8,0,-8},{-1,0,-1}};
        const TickPoint seed{-1,0,-1};
        auto field=[](const Root&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1.f);return f;};
        DemandDiscovery old(seed,e,7,262144,nullptr,true,true,true,true,true,true,true);
        DemandDiscovery compact(seed,e,7,262144,nullptr,true,true,true,true,true,true,true,true);
        const int h=11;
        std::size_t old_ops=0,new_ops=0;
        auto state=DemandState::Pending;
        while(state==DemandState::Pending){state=old.advance(field,7,h,1);CHECK(++old_ops<2000000);}
        CHECK(state==DemandState::LevelReached);
        state=DemandState::Pending;
        while(state==DemandState::Pending){state=compact.advance(field,7,h,1);CHECK(++new_ops<10000);}
        CHECK(state==DemandState::LevelReached&&compact.admitted().size()==1);
        const auto k=compact.admitted().begin()->second;
        CHECK(edge(k)==128&&extent(k,1)==h&&compact.touches_envelope_at_level());
        CHECK(compact.observed_chain(seed,7).size()==1&&!compact.observed_member(seed,8));
        CHECK(!compact.observed_member({-1,h,-1},7)&&!compact.observed_member({0,0,-1},7));
        std::vector<CellKey> legacy,merged;
        for(const auto& it:old.admitted())legacy.push_back(it.second);
        for(const auto& it:compact.admitted())merged.push_back(it.second);
        auto a=preview_capacity(legacy,h,7,262144),b=preview_capacity(merged,h,7,262144,true);
        CHECK(a&&b&&a->ml==b->ml&&b->cell_stride==5&&b->maximum()==44000000);
        CHECK(!preview_capacity(merged,h,7,262144));
        auto bad=merged;bad.push_back(legacy.front());CHECK(!preview_capacity(bad,h,7,262144,true));
        bad=merged;bad.push_back(k);CHECK(!preview_capacity(bad,h,7,262144,true));
        CHECK(new_ops<old_ops/100);
        BoundaryScan before(old,e,7,1048576),after(compact,e,7,1048576);
        auto scan=[&](BoundaryScan& x){
            auto status=BoundaryState::Pending;
            while(status==BoundaryState::Pending)status=x.advance(field,7,4096);
            return status;
        };
        CHECK(scan(before)==BoundaryState::Complete&&scan(after)==BoundaryState::Complete);
        auto key=[](const BoundaryTile& t){return std::tuple{t.inside,t.axis,t.direction,t.kind};};
        std::set<decltype(key(BoundaryTile{}))> x,y;
        for(const auto& t:*before.result())x.insert(key(t));
        for(const auto& t:*after.result())y.insert(key(t));
        CHECK(x==y&&x.size()==before.result()->size()&&y.size()==after.result()->size());
        MouthScan mouths(after,true);
        auto mouth_state=BoundaryState::Pending;
        while(mouth_state==BoundaryState::Pending)mouth_state=mouths.advance(7,4096);
        CHECK(mouth_state==BoundaryState::Complete&&mouths.result()->size()==1);
        CHECK(mouths.result()->front().axis==1&&mouths.result()->front().area_tiles==128*128);

        std::cout<<"HYD LAB COMPACT SLAB old_cells="<<legacy.size()<<" new_cells="<<merged.size()<<" old_ops="<<old_ops<<" new_ops="<<new_ops<<" capacity_ml="<<b->maximum()<<"\n";
        while(!compact.drain_one()){}
        CHECK(compact.seen_count()==0&&compact.admitted().empty());
    }
    // Actual 2/4/8m cubes when all constituent root layers have the same
    // maximal horizontal partition. A signed, shallow cap is also tested.
    for(int n:{2,4,8}){
        const Envelope e{{-n,-n,-n},{-1,-1,-1}};
        const TickPoint seed{-1,-1,-1};
        auto field=[](const Root&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1.f);return f;};
        DemandDiscovery compact(seed,e,7,262144,nullptr,true,true,true,true,true,true,true,true);
        auto state=DemandState::Pending;
        while(state==DemandState::Pending)state=compact.advance(field,7,0,256);
        CHECK(state==DemandState::LevelReached&&compact.admitted().size()==1);
        const auto k=compact.admitted().begin()->second;
        CHECK(edge(k)==16*n&&extent(k,1)==16*n&&compact.observed_member({-16*n,-16*n,-16*n},7));
        CHECK(!compact.observed_member({0,-1,-1},7));
        const auto profile=preview_capacity({k},0,7,262144,true);
        CHECK(profile&&profile->maximum()==std::int64_t(n)*n*n*1000000);
    }
    // An unavailable root cannot be crossed via a speculative macro.
    {
        const Envelope e{{0,0,0},{1,0,1}};
        auto field=[](const Root& r){FieldCell f;f.available=r[0]==0;f.revision=7;f.corners.fill(1.f);return f;};
        DemandDiscovery compact({1,1,1},e,7,262144,nullptr,true,true,true,true,true,true,true,true);
        auto state=DemandState::Pending;
        while(state==DemandState::Pending)state=compact.advance(field,7,11,1);
        CHECK(state==DemandState::Unknown);
        CHECK(!compact.observed_member({1,1,1},7));
    }
    {
        std::vector<std::int32_t> runs;
        for(int z=0;z<16;++z)append_visual_run(runs,CellKey{{0,0,0},{0,0,z},4});
        CHECK(runs==std::vector<std::int32_t>({0,0,0,1,1,16}));
        append_visual_run(runs,CellKey{{0,0,1},{0,0,1},4});
        CHECK(runs.size()==12); // a gap is never bridged.
    }
    // Fixed 12.5 cm surface: compare integrated rows against independently
    // sampled conservative corner floors. Negative coordinates, island and
    // open edge are distinct controls.
    {
        const DependencyRoot origin{-17,-1,-17},size{35,5,35};
        std::vector<uint8_t> data(std::size_t(size[0]*size[1]*size[2]*2));
        auto fixture=[&](bool open,bool island){
            for(int z=0;z<size[2];++z)for(int x=0;x<size[0];++x)for(int y=0;y<size[1];++y){
                const bool wall=(!open&&(x==0||z==0||x==size[0]-1||z==size[2]-1))||(island&&x>=17&&x<=18&&z>=17&&z<=18);
                const int value=(origin[1]+y)*64-(wall?128:16);
                const auto idx=std::size_t(2*((z*size[0]+x)*size[1]+y));
                data[idx]=uint8_t(value&255);data[idx+1]=uint8_t((value>>8)&255);
            }
        };
        auto run=[&](bool open,bool island,std::size_t budget){
            fixture(open,island);
            SurfaceBasin basin(Sdf16Capture{origin,size,7,true,data},{-16,10,-16},16);
            int calls=0;
            while(std::string_view(basin.status())=="PENDING"&&++calls<2000000)basin.advance(budget,2000);
            return basin;
        };
        auto b=run(false,false,256);
        CHECK(std::string_view(b.status())=="READY"&&b.admitted()>60000);
        auto profile=b.profile();
        CHECK(profile&&profile->cell_stride==6&&profile->cells.size()/6<b.admitted()/8);
        CHECK(b.reads()<std::size_t(size[0]*size[1]*size[2])&&b.tested()<80000);
        // sum of individual conservative footprint columns equals merged rows.
        std::int64_t volume_ticks=0,columns=0;
        for(std::size_t i=0;i<profile->cells.size();i+=6){
            const auto& r=profile->cells;
            columns+=r[i+5]/2;
            volume_ticks+=std::int64_t(r[i+3])*r[i+4]*r[i+5];
        }
        CHECK(columns==std::int64_t(b.admitted())&&profile->maximum()==volume_ticks*1000000/4096);
        // Independent analytical reference: bilinear floor height of the
        // given flat bottom and 1m-wide sloped walls, rounded upward.
        auto height=[](int x,int z){
            const int u=std::min(x/8,33),v=std::min(z/8,33);
            const double a=(x-u*8)/8.0,beta=(z-v*8)/8.0;
            auto vertex=[](int i,int j){return i==0||j==0||i==34||j==34?2.0:0.25;};
            return (1-beta)*((1-a)*vertex(u,v)+a*vertex(u+1,v))+beta*((1-a)*vertex(u,v+1)+a*vertex(u+1,v+1));
        };
        std::int64_t reference=0,reference_columns=0;
        for(int x=0;x<272;++x)for(int z=0;z<272;++z){
            const auto h=std::max({height(x,z),height(x+1,z),height(x,z+1),height(x+1,z+1)});
            const auto floor=int(std::ceil((h*16+0.0001)/2))*2;
            if(floor<16){reference+=4*(16-floor);++reference_columns;}
        }
        CHECK(reference==volume_ticks&&reference_columns==columns);
        CHECK(b.runs(true).size()<profile->cells.size());
        auto again=run(false,false,1);
        CHECK(again.profile()&&again.profile()->cells==profile->cells&&again.profile()->ml==profile->ml);
        auto island=run(false,true,256);
        CHECK(island.profile()&&island.profile()->maximum()<profile->maximum()&&!island.contains({8,15,8}));
        auto open=run(true,false,256);
        CHECK(std::string_view(open.status())=="SEARCH_LIMIT"&&!open.profile()&&open.edge_axis()>=0);
        fixture(false,false);
        for(int z=0;z<size[2];++z)for(int x=0;x<size[0];++x){
            const auto idx=std::size_t(2*((z*size[0]+x)*size[1]));
            data[idx]=16;data[idx+1]=0; // free below solid floor: unsupported
        }
        SurfaceBasin complex(Sdf16Capture{origin,size,7,true,data},{-16,10,-16},16);
        CHECK(std::string_view(complex.status())=="UNSUPPORTED_VERTICAL_GEOMETRY"&&!complex.profile());
        auto duplicate=profile->cells;duplicate.insert(duplicate.begin(),profile->cells.begin(),profile->cells.begin()+6);
        CHECK(!preview_surface_capacity(duplicate,16));
        std::cout<<"HYD LAB SURFACE 12.5CM CORE PASS columns="<<b.admitted()<<" rows="<<profile->cells.size()/6<<" perimeter_rows="<<b.runs(true).size()/6<<" sdf_reads="<<b.reads()<<" capacity_ml="<<profile->maximum()<<"\n";
    }
    std::cout<<"HYD LAB COMPACT MACRO CORE PASS\n";
    std::cout<<"HYD LAB PROFILE CORE PASS leaves=5120 capacity_ml=1250000\n";
}
