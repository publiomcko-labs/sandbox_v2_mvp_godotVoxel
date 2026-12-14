#include "fluids/rpl1_motion.hpp"
#include <cassert>
#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace sandbox::rpl {
struct RF2Fixture {
    struct Totals {std::size_t saved=0,reference_hits=0,candidate_hits=0,sdf=0,quiet=0,collisions=0;};
    static bool same(Vec3 a,Vec3 b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
    static void seed(Core& c,Litres amount,Vec3 position,Vec3 direction){
        c.add_material({"hydro:water"});
        Reservoir lake;lake.id="lake";lake.material="hydro:water";
        lake.capacity=Capacity({{0,0},{1,1000},{2,2000},{3,3000}});
        lake.litres=2500;lake.terrain_revision=7;c.add_reservoir(lake);
        Opening mouth;mouth.id="rf2";mouth.source="lake";
        mouth.throat=position;mouth.exit=position;mouth.outward=direction;
        mouth.terrain_revision=7;mouth.sill_m=.1;mouth.area_m2=amount==20?.30:.15;
        mouth.coefficient=.65;mouth.target_parcel_litres=amount;
        mouth.max_lps=static_cast<double>(amount)*20.0;
        mouth.wet_connection_certified=true;c.add_opening(mouth);
        auto air=[](Vec3,std::uint64_t)->std::optional<double>{return 100.;};
        auto out=c.step(.05,7,air);
        assert(out.parcels_spawned==1&&out.emitted_litres==amount);
        c.close_opening(mouth.id);
        assert(c.audit("hydro:water").exact());
    }
    static void equal(const Core& a,const Core& b,const MotionCore& ma,const MotionCore& mb){
        assert(a.audit("hydro:water").exact()&&b.audit("hydro:water").exact());
        assert(a.reservoir("lake").litres==b.reservoir("lake").litres);
        assert(a.parcels().size()==b.parcels().size());
        for(std::size_t i=0;i<a.parcels().size();++i){
            const auto& x=a.parcels()[i];const auto& y=b.parcels()[i];
            assert(x.id==y.id&&x.litres==y.litres&&x.material==y.material&&x.source_opening==y.source_opening);
            assert(same(x.position_m,y.position_m)&&same(x.velocity_mps,y.velocity_mps)&&same(x.half_axes_m,y.half_axes_m)&&same(x.forward,y.forward));
            assert(x.energy_head_m==y.energy_head_m&&x.terrain_revision==y.terrain_revision&&x.relay_hops==y.relay_hops);
            const double volume=4*pi*y.half_axes_m.x*y.half_axes_m.y*y.half_axes_m.z/3;
            assert(std::abs(volume-y.litres/1000.0)<1e-10);
            const auto& s=ma.state(x.id);const auto& t=mb.state(y.id);
            assert(s.phase==t.phase&&s.quiet_contact_ticks==t.quiet_contact_ticks&&s.blocked_contact_ticks==t.blocked_contact_ticks&&s.supported==t.supported&&s.channel_shape_locked==t.channel_shape_locked);
            assert(s.realized_transport_mps==t.realized_transport_mps&&same(s.surface_normal,t.surface_normal)&&s.last_relay_tick==t.last_relay_tick);
            const auto& h=s.retention;const auto& k=t.retention;
            assert(h.valid==k.valid&&h.current_known==k.current_known&&h.current_floor==k.current_floor&&h.ever_floor==k.ever_floor&&h.age_s==k.age_s&&h.revision==k.revision&&h.resets==k.resets);
            assert(same(h.minimum,k.minimum)&&same(h.current,k.current)&&std::string(h.reason)==k.reason&&std::string(h.last_reset_reason)==k.last_reset_reason);
            assert(ma.retention_candidate(x.id)==mb.retention_candidate(y.id));
        }
    }
    template<class Sample>
    static MotionReport pair(Core& a,Core& b,MotionCore& ma,MotionCore& mb,Sample&& sample,std::uint64_t rev,Totals& total){
        std::vector<Vec3> calls_a,calls_b;
        auto sa=[&](Vec3 p,std::uint64_t r){assert(r==rev);calls_a.push_back(p);return sample(p,r);};
        auto sb=[&](Vec3 p,std::uint64_t r){assert(r==rev);calls_b.push_back(p);return sample(p,r);};
        const auto x=ma.step_impl<true,false>(.05,rev,sa);
        const auto y=mb.step_impl<true,true>(.05,rev,sb);
        assert(calls_a.size()==calls_b.size());
        for(std::size_t i=0;i<calls_a.size();++i)assert(same(calls_a[i],calls_b[i]));
        assert(x.sdf_queries==y.sdf_queries&&x.sdf_cache_hits==y.sdf_cache_hits+y.rf2_refinement_saved_lookups&&x.rf2_refinement_saved_lookups==0);
        assert(x.substeps==y.substeps&&x.moved==y.moved&&x.collisions==y.collisions&&x.suspended==y.suspended&&x.resumed==y.resumed&&x.settling==y.settling);
        assert(x.blocked_contacts==y.blocked_contacts&&x.energy_limited==y.energy_limited&&x.narrowing_morphs==y.narrowing_morphs&&x.offcentre_supports==y.offcentre_supports&&x.stalled_velocity_reconciled==y.stalled_velocity_reconciled&&x.work_deferred==y.work_deferred&&x.terrain_conflicts==y.terrain_conflicts);
        assert(x.emission.emitted_litres==0&&y.emission.emitted_litres==0);
        equal(a,b,ma,mb);
        total.saved+=y.rf2_refinement_saved_lookups;total.reference_hits+=x.sdf_cache_hits;total.candidate_hits+=y.sdf_cache_hits;total.sdf+=y.sdf_queries;total.collisions+=y.collisions;
        return y;
    }
    static Totals wall(Litres amount){
        Core a(16,1),b(16,1);
        seed(a,amount,{.25,1.6,.25},{0,-1,0});seed(b,amount,{.25,1.6,.25},{0,-1,0});
        MotionCore ma(a),mb(b);ma.enable_stream_growth();mb.enable_stream_growth();
        const auto initial=b.parcels().front().position_m;
        // Real planar SDF, lateral clearance is valid for the initial body
        // (2mm) but below even the finest original refinement margin (2.5mm).
        // No vertical air-to-rock crossing, no fabricated floor or receiver.
        const double edge=initial.x+b.parcels().front().half_axes_m.x+.0022;
        auto sdf=[&](Vec3 p,std::uint64_t)->std::optional<double>{return edge-p.x;};
        Totals total;
        for(int i=0;i<80;++i){
            auto q=pair(a,b,ma,mb,sdf,7,total);
            const auto& p=b.parcels().front();const auto& s=mb.state(p.id);
            assert(p.litres==amount&&same(p.position_m,initial)&&q.work_deferred==0);
            assert(!mb.retention_candidate(p.id)&&!s.retention.current_floor);
            if(p.velocity_mps.norm()<=.001)++total.quiet;
        }
        const auto retained=total;
        if(amount<=5){assert(retained.saved>0&&retained.quiet>=40&&retained.collisions>=40);}
        else assert(retained.saved==0);
        // Same-revision residency loss/recovery and a real revision change
        // must be re-evaluated; there is no cross-tick observation cache.
        auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
        auto q=pair(a,b,ma,mb,unknown,7,total);
        assert(q.suspended==1&&same(b.parcels().front().position_m,initial));
        auto free=[](Vec3,std::uint64_t)->std::optional<double>{return 100.;};
        q=pair(a,b,ma,mb,free,7,total);
        assert(q.resumed==1&&b.parcels().front().position_m.y<initial.y);
        const auto before=b.parcels().front().position_m;
        q=pair(a,b,ma,mb,free,8,total);
        assert(b.parcels().front().position_m.y<before.y&&b.parcels().front().terrain_revision==8);
        std::cout<<"RF2_WALL volume="<<amount<<" quiet="<<retained.quiet<<" collisions="<<retained.collisions<<" sdf="<<retained.sdf<<" reference_hits="<<retained.reference_hits<<" candidate_hits="<<retained.candidate_hits<<" saved="<<retained.saved<<'\n';
        return retained;
    }
    static void transport(){
        Core a(16,1),b(16,1);
        seed(a,3,{.25,1.6,.25},{1,0,0});seed(b,3,{.25,1.6,.25},{1,0,0});
        MotionCore ma(a),mb(b);ma.enable_stream_growth();mb.enable_stream_growth();
        const auto start=b.parcels().front().position_m;
        auto free=[](Vec3,std::uint64_t)->std::optional<double>{return 100.;};
        Totals t;for(int i=0;i<4;++i)pair(a,b,ma,mb,free,7,t);
        assert(b.parcels().front().position_m.x>start.x&&t.saved==0);
    }
    static void supported(){
        Core a(16,1),b(16,1);
        seed(a,5,{.25,.55,.25},{0,-1,0});seed(b,5,{.25,.55,.25},{0,-1,0});
        MotionCore ma(a),mb(b);ma.enable_stream_growth();mb.enable_stream_growth();
        auto floor=[](Vec3 p,std::uint64_t)->std::optional<double>{return p.y;};
        Totals t;for(int i=0;i<85;++i)pair(a,b,ma,mb,floor,7,t);
        assert(b.parcels().size()==1&&b.reservoir("lake").litres==2495);
    }
    static void observation_contract(){
        std::mt19937 gen(123);std::size_t saved=0,comparisons=0;
        for(int trial=0;trial<10000;++trial){
            std::array<std::optional<double>,17> samples{};
            for(auto& value:samples){const int v=static_cast<int>(gen()%20);if(v!=0)value=(v-5)*.001;}
            RF2RefinementObservation<GeometryState> proof;
            for(double margin:{.012,.008,.006,.004,.0025,.002,.004}){
                auto original=[&](auto& obs){bool solid=false,unknown=false;
                    for(auto value:samples){obs.record(value);if(!value)unknown=true;else if(*value<=margin)solid=true;}
                    return solid?GeometryState::Solid:unknown?GeometryState::Unknown:GeometryState::Free;};
                RF2RefinementObservation<GeometryState> reference;
                assert(proof.evaluate(margin,original,saved)==original(reference));++comparisons;
            }
        }
        RF2RefinementObservation<GeometryState> invalid;
        auto no_samples=[](auto&){return GeometryState::Solid;};const auto before=saved;
        assert(invalid.evaluate(.01,no_samples,saved)==GeometryState::Solid);
        assert(invalid.evaluate(.002,no_samples,saved)==GeometryState::Solid&&saved==before);
        std::cout<<"RF2_OBSERVATION_CONTRACT_PASS comparisons="<<comparisons<<'\n';
    }
    static void run(){
        observation_contract();Totals sum;
        for(Litres amount:{1,3,5}){const auto q=wall(amount);sum.saved+=q.saved;sum.reference_hits+=q.reference_hits;sum.candidate_hits+=q.candidate_hits;sum.sdf+=q.sdf;sum.quiet+=q.quiet;}
        wall(20);transport();supported();
        assert(sum.reference_hits==sum.candidate_hits+sum.saved&&sum.saved>0);
        std::cout<<"RF2_FOCAL_PASS quiet="<<sum.quiet<<" raw_sdf="<<sum.sdf<<" reference_hits="<<sum.reference_hits<<" candidate_hits="<<sum.candidate_hits<<" saved="<<sum.saved<<" ledger=exact physical=identical\n";
    }
};
} // namespace sandbox::rpl
int main(){sandbox::rpl::RF2Fixture::run();}
