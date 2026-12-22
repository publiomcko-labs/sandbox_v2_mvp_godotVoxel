#include "clean_hydraulics/spill_level.hpp"
#include "clean_hydraulics/scout_session.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;

int main(){
    // Continuous uniform positive SDF16: exactly the same old samples
    // occur in the grown capture. Upper halo contains FREE exterior at y=16.
    std::vector<std::uint8_t> small(2*3*2*2,127), large(4*3*2*2,127);
    Sdf16Capture a{{0,0,0},{2,3,2},7,true,small};
    Sdf16Capture b{{-1,0,0},{4,3,2},7,true,large};
    Envelope initial{{0,0,0},{0,1,0}}, wide{{-1,0,0},{1,1,0}};
    const TickPoint seed{8,8,8}, target{24,8,8}, other{-8,8,8};
    auto run=[](IncrementalProbe& p,std::size_t budget){
        IncrementalProbe::Step s;int calls=0;
        do{s=p.advance(7,true,budget,1000);assert(s.operations<=budget);assert(++calls<1000000);}while(s.result.state==DemandState::Pending);
        assert(s.result.state==DemandState::LevelReached);return s.result;
    };
    for(std::size_t budget:{1u,17u,4096u}){
        IncrementalProbe plain(a,seed,initial,16,false,true,true);
        IncrementalProbe witness(a,seed,initial,16,false,true,true,true);
        assert(!witness.observation_discovery(7,true));
        assert(run(plain,budget).capacity_ml==1000000);
        assert(run(witness,budget).capacity_ml==1000000);
        assert(plain.observation_discovery(7,true)->observed_chain(seed,7).empty());
        assert(witness.observation_discovery(7,true)->observed_chain(seed,7).size()==1);
        for(auto* p:{&plain,&witness}){
            assert(p->observation_capture_matches(a));
            assert(!p->observation_capture_matches(b));
            assert(p->begin_capture_growth(b));
            assert(!p->observation_discovery(7,true));
            auto state=IncrementalProbe::CaptureGrowth::Pending;int calls=0;
            while(state==IncrementalProbe::CaptureGrowth::Pending){
                state=p->advance_capture_growth(7,true,budget,1000);assert(++calls<100000);
            }
            assert(state==IncrementalProbe::CaptureGrowth::Ready);
            assert(p->expand_envelope(wide,7,true));
            assert(run(*p,budget).capacity_ml==3000000);
            assert(p->observation_capture_matches(b));
            assert(!p->observation_capture_matches(a));
            auto mismatch=b;mismatch.revision=8;
            assert(!p->observation_capture_matches(mismatch));
            mismatch=b;mismatch.available=false;
            assert(!p->observation_capture_matches(mismatch));
            auto changed=large;changed[0]^=1;
            mismatch=b;mismatch.bytes=changed;
            assert(!p->observation_capture_matches(mismatch));
            assert(!p->export_ready());
        }
        assert(plain.observation_discovery(7,true)->observed_chain(target,7).empty());
        const auto* d=witness.observation_discovery(7,true);
        assert(d&&d->observed_member(target,7));
        for(const auto& endpoint:{target,other}){
            auto chain=d->observed_chain(endpoint,7);
            assert(chain.size()==2&&global_lo(chain.front())==TickPoint({0,0,0}));
            assert(chain.back().root[0]==(endpoint[0]>0?1:-1));
            assert(face_connection(chain[0],b.read(chain[0].root,7),chain[1],b.read(chain[1].root,7),7)==PathState::Free);
        }
        assert(d->observed_chain(target,8).empty());
        assert(d->observed_chain(target,7,1).empty());
        assert(d->observed_chain({72,8,8},7).empty());
        assert(witness.allocation().live>plain.allocation().live);
        SpillLevel level(witness,7,11,true);
        SpillLevelState state;int calls=0;
        auto field=[&](Root root){return b.read(root,7);};
        do{state=level.advance(field,7,11,true,budget);assert(++calls<100000);}while(state==SpillLevelState::Pending);
        assert(state==SpillLevelState::Ready&&level.matches(7,11)&&!level.matches(7,12));
        bool upward=false;
        for(const auto& tile:*level.boundary()->result())
            if(tile.kind==BoundaryKind::FreeExterior&&tile.axis==1&&tile.direction==1)upward=true;
        assert(upward);
        assert(level.advance(field,7,11,false,1)==SpillLevelState::Stale);
        assert(!level.matches(7,11));
        assert(witness.advance(8,true,1,1000).result.state==DemandState::Stale);
        assert(!witness.observation_discovery(7,true));
        int drained=0;while(!witness.drain(budget,1000))assert(++drained<100000);
        assert(witness.seen_count()==0);
    }
    // Current-generation visibility and conservative topology controls.
    ScoutSession session(7);
    assert(!session.domain_visible_at(7,11));
    assert(!session.prepare_unpublished_observation(8,11));
    assert(session.prepare_unpublished_observation(7,11)&&session.domain_visible_at(7,11));
    assert(!session.prepare_unpublished_observation(7,12)&&session.domain_visible_at(7,11));
    assert(!session.domain_visible_at(8,11)&&!session.domain_visible_at(7,12));
    auto field=[&](Root root){return b.read(root,7);};
    auto& dom=session.domains();
    const std::array<double,3> point{0.5,1.5,0.5};
    assert(!dom.may_intersect_other(point,point,0));
    const CellKey receiver{{0,1,0},{0,0,0},0};
    std::map<DependencyRoot,FieldCell> reads{{receiver.root,field(receiver.root)}};
    assert(dom.begin_publication(1,{receiver},reads,7)==ClaimState::Accepted);
    assert(dom.publication_pending());
    assert(!session.prepare_unpublished_observation(7,11)&&dom.publication_pending());
    dom.cancel_publication();
    assert(dom.publish(1,{receiver},reads,field,7)==ClaimState::Accepted);
    assert(dom.may_intersect_other(point,point,0));
    assert(session.prepare_unpublished_observation(7,11));
    assert(!session.prepare_unpublished_observation(7,12)&&dom.size()==1);
    dom.suspend(1,7);
    assert(dom.may_intersect_other(point,point,0));
    std::cout<<"DOM8C RETAINED WITNESS PASS\n";
}
