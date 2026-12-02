#include "fluids/rpl3_adaptive_certificate.hpp"
#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <optional>

using namespace sandbox::rpl;
namespace r14=sandbox::rpl::r14;

int main(){
    // G17 regression: a previously completed *truncated* fine survey must
    // extend from the next SDF layer, preserving the entire earlier C(h)
    // prefix, visited-work counters and revisioned lattice. Changed
    // revision or grid spacing must still invalidate it.
    {
        sandbox::fluids::R14IncrementalDomain grid;
        constexpr double floor=0.055,step=0.375;
        grid.reset(7,0.0,0.0,floor,floor+2*step,step,12,
                   8192,floor+1.0);
        grid.ready=true;
        grid.phase=sandbox::fluids::R14IncrementalDomain::Phase::Ready;
        grid.layer=1;
        grid.completed_layers=2;
        grid.steps_total=235;
        grid.cert.state="domain_bounded_closed";
        grid.cert.capacity.push_back({floor+step,120});
        grid.cert.capacity.push_back({floor+2*step,260});
        sandbox::fluids::DomainFootprint lower;
        lower.head=floor+step;lower.centers_xz={{0.0,0.0}};
        grid.cert.slices.push_back(lower);
        lower.head=floor+2*step;
        grid.cert.slices.push_back(lower);
        grid.prepare(7,0.0,0.0,floor,floor+4*step,step,
                     12,8192,floor+1.0);
        assert(grid.configured && !grid.ready);
        assert(grid.phase==sandbox::fluids::R14IncrementalDomain::Phase::Seed);
        assert(grid.layer==2 && grid.completed_layers==3);
        assert(grid.steps_total==235);
        assert(grid.cert.capacity.size()==3);
        assert(grid.cert.capacity[2].litres==260);
        assert(grid.cert.slices.size()==2);
        assert(grid.cert.state=="domain_extending_retained_prefix");
        grid.prepare(8,0.0,0.0,floor,floor+4*step,step,
                     12,8192,floor+1.0);
        assert(grid.revision==8);
        assert(grid.steps_total==0);
        assert(grid.cert.capacity.size()==1);
    }
    auto bowl=[](Vec3 p,std::uint64_t)->std::optional<double>{
        const double radial=std::hypot(p.x,p.z);
        return p.y-(radial>=3.0&&radial<5.0?2.2:
                    radial>=5.0?-1.0:0.0);
    };
    r14::RevisionCache cache(7);
    r14::IncrementalCertificate progress;
    r14::SurveyResult result;
    bool queue_seen=false,front_seen=false;
    std::size_t ticks=0,largest_work=0;
    for(;ticks<5000;++ticks){
        cache.next_frame(1200);
        result=r14::certify({0,1.3,0},7,bowl,cache,9.0,0.75,&progress);
        largest_work=std::max(largest_work,cache.frame_queries());
        queue_seen|=progress.coarse.steps_total>10;
        front_seen|=!progress.coarse.frontier.empty();
        assert(cache.frame_queries()<=1200);
        if(result.certified())break;
        assert(result.status.find("PENDING")==0);
    }
    assert(ticks<5000 && result.certified());
    assert(queue_seen && front_seen && progress.coarse.resumes>2);
    assert(progress.coarse.completed_layers>0);
    assert(result.domain.capacity.size()>=2);
    const std::size_t resume_count=progress.coarse.resumes;
    const std::size_t exterior_done=progress.coarse_external.finished.size();
    if(result.status=="SPILL_CERTIFIED"){
        assert(exterior_done>0);
        assert(progress.coarse_external.next_candidate==exterior_done);
        for(std::size_t i=0;i<exterior_done;++i){
            assert(progress.coarse_external.finished[i].candidate==i);
            assert(!progress.coarse_external.finished[i].pending);
        }
    }
    cache.next_frame(1200);
    const auto repeat=r14::certify({0,1.3,0},7,bowl,cache,9.0,0.75,
                                   &progress);
    assert(repeat.certified());
    // A completed geometric certificate is event-only. Reading it on
    // another tick must NOT restart or advance any geometry work.
    assert(progress.coarse.resumes==resume_count);
    if(result.status=="SPILL_CERTIFIED"){
        // Exterior verification completed in prior ticks must remain a
        // one-time physical proof; no repeated 64-candidate traversal.
        assert(progress.coarse_external.finished.size()==exterior_done);
        assert(progress.coarse_external.next_candidate==exterior_done);
    }
    assert(repeat.domain.capacity.back().litres==
           result.domain.capacity.back().litres);
    // Retention is a separate certificate: fully surveyed lower closed
    // slices may contain water while the upper exterior remains pending.
    // Their volume must not include an unresolved breached frontier.
    {
        r14::RevisionCache cache_retained(7);
        r14::IncrementalCertificate prefix;
        bool retained_seen=false;
        for(int n=0;n<5000;++n){
            cache_retained.next_frame(450);
            const auto partial=r14::certify({0,1.3,0},7,bowl,
                    cache_retained,9.0,0.75,&prefix);
            if(partial.retained_certified()){
                retained_seen=true;
                assert(!partial.certified());
                assert(!partial.domain.physical_sill);
                assert(!partial.domain.open_boundary);
                assert(partial.domain.spill_edges.empty());
                assert(partial.domain.capacity.back().litres>0);
                assert(partial.domain.top_m>=partial.domain.bottom_m);
                break;
            }
            if(partial.certified())break;
        }
        assert(retained_seen);
    }
    // Even after partial work, one edit invalidates the SDF and resets the
    // entire frontier. A new geological state can never inherit old rock.
    auto lower=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        const double radial=std::hypot(p.x,p.z);
        const double bottom=rev==8?-0.4:0.0;
        return p.y-(radial>=3&&radial<5?2.2:
                    radial>=5?-1.0:bottom);
    };
    cache.next_frame(1200);
    auto next=r14::certify({0,1.3,0},8,lower,cache,9.0,0.75,&progress);
    assert(progress.coarse.revision==8);
    assert(next.revision==8);
    // UNKNOWN never enters the persistent solid set and can recover on
    // the SAME revision, without terrain editing or a new stream.
    bool online=false;
    auto loading=[&](Vec3 p,std::uint64_t)->std::optional<double>{
        if(!online && p.x>1.0)return std::nullopt;
        return bowl(p,7);
    };
    r14::RevisionCache streaming(7);
    r14::IncrementalCertificate pending;
    for(int n=0;n<20;++n){
        streaming.next_frame(700);
        auto v=r14::certify({0,1.3,0},7,loading,streaming,
                             9.0,0.75,&pending);
        assert(!v.certified());
    }
    const auto prior=pending.coarse.steps_total;
    online=true;
    bool recovered=false;
    for(int n=0;n<5000;++n){
        streaming.next_frame(1000);
        auto v=r14::certify({0,1.3,0},7,loading,streaming,
                             9.0,0.75,&pending);
        if(v.certified()){recovered=true;break;}
    }
    assert(recovered && pending.coarse.steps_total>=prior);
    // The old hard 350k point cache became permanently PENDING_BUDGET.
    // FIFO eviction is bounded and re-reading an evicted position probes
    // SDF authoritatively again (not UNKNOWN, not SOLID).
    r14::RevisionCache bounded(4);
    auto plane=[](Vec3 p,std::uint64_t)->std::optional<double>{
        return p.y;
    };
    bounded.next_frame(250000);
    for(int k=0;k<240100;++k){
        auto q=bounded.at({double(k)/1000.0,2.5,0},4,plane);
        assert(q && *q==2.5);
    }
    assert(bounded.evictions()>0);
    assert(bounded.cached_samples()<=240000);
    bounded.next_frame(10);
    assert(bounded.at({0.0,2.5,0},4,plane));
    assert(!bounded.pending_budget());
    // Long known-free passage with more samples than one frame's CPU/SDF
    // budget: return PENDING at an exact segment and finish on the same
    // revision without ever restarting at the first path point.
    sandbox::fluids::DomainCertificate long_rock;
    long_rock.spill_edges.push_back({0,0,0,0.75,0,0});
    long_rock.spill_exits.push_back({600,0,0,600.75,0,0});
    std::vector<std::array<double,3>> long_path;
    for(int n=0;n<=800;++n)
        long_path.push_back({0.75*n,0.5,0.0});
    long_rock.spill_paths.push_back(std::move(long_path));
    r14::RevisionCache path_cache(7);
    r14::ExteriorCursor cursor;
    r14::SillProof long_proof;
    std::size_t incomplete=0;
    for(int tick=0;tick<1000;++tick){
        path_cache.next_frame(60);
        long_proof=r14::prove_exterior(long_rock,0,7,plane,
                                      path_cache,0.75,0.20,&cursor);
        assert(path_cache.frame_queries()<=60);
        if(!long_proof.pending)break;
        ++incomplete;
    }
    assert(incomplete>=20);
    assert(!long_proof.pending);
    assert(cursor.path_ready);
    assert(cursor.path_segment==long_rock.spill_paths[0].size());
    assert(cursor.profile_index==6);
    assert(long_proof.bed_m.size()==6);
    assert(long_proof.reason=="NO_DISTINCT_EXTERNAL_DROP");
    std::cout<<"R14_EXTERNAL_PATH_CURSOR_PASS resumed="<<incomplete<<"\\n";
    std::cout<<"RPL3_R14_INCREMENTAL_PASS ticks="<<ticks
             <<" frame_queries_max="<<largest_work
             <<" resumed="<<progress.coarse.resumes
             <<" evictions="<<bounded.evictions()<<'\n';
}
