#include "clean_hydraulics/scout_session.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD PROC EPOCH FAIL line="<<__LINE__<<" "<<#x<<"\n";return 1;}}while(false)
int main(){
    ScoutSession s(0);
    CHECK(!s.prepare_unpublished_observation(2,4985)); // former real failure
    CHECK(s.prepare_empty_preview_observation(2,4985));
    CHECK(s.prepare_unpublished_observation(2,4985)&&s.domain_visible_at(2,4985));
    CHECK(s.prepare_empty_preview_observation(2,4985)); // idempotent
    CHECK(!s.prepare_unpublished_observation(2,4986));
    CHECK(s.prepare_empty_preview_observation(2,4986)); // streaming only
    CHECK(s.prepare_empty_preview_observation(3,4986)); // edit only
    CHECK(!s.prepare_empty_preview_observation(2,4986));
    CHECK(!s.prepare_empty_preview_observation(3,4985));
    CHECK(!s.prepare_empty_preview_observation(3,0));
    CHECK(s.budget().reserve(100,1024,true));
    CHECK(!s.prepare_empty_preview_observation(3,4987));
    CHECK(s.budget().release(100));
    CHECK(s.budget().reserve_storage(101,1024));
    CHECK(!s.prepare_empty_preview_observation(3,4987));
    CHECK(s.budget().release_storage(101));
    CHECK(s.prepare_empty_preview_observation(3,4987));

    const CellKey cell{{0,0,0},{0,0,0},0};
    FieldCell f;f.available=true;f.revision=3;f.corners.fill(1.0f);
    std::map<DependencyRoot,FieldCell> reads{{cell.root,f}};
    CHECK(s.domains().begin_publication(1,{cell},reads,3)==ClaimState::Accepted);
    CHECK(!s.prepare_empty_preview_observation(4,4988)&&s.domains().publication_pending());
    s.domains().cancel_publication();
    CHECK(s.domains().publish(1,{cell},reads,[&](auto){return f;},3)==ClaimState::Accepted);
    CHECK(!s.prepare_empty_preview_observation(4,4988));
    CHECK(s.revision()==3&&s.domains().size()==1&&s.ledger().accounts()==0);
    // A session with actual topology is not reset even at its current epoch.
    CHECK(!s.prepare_empty_preview_observation(3,4987));
    CHECK(s.admit_stock(1,1,1,1000,[](std::uint64_t){return std::optional<FluidProperties>{FluidProperties{1000.0,0.2}};})==LedgerResult::Accepted);
    CHECK(!s.prepare_empty_preview_observation(4,4988));
    CHECK(s.ledger().balance({1,1,LedgerOwner::Stock})==1000);
    CHECK(s.begin_availability_recovery(3,4988));
    CHECK(!s.prepare_empty_preview_observation(3,4988));
    CHECK(s.finish_availability_recovery(3,4988));
    CHECK(s.domains().size()==1);
    ScoutSession closing(0);
    closing.begin_close();
    CHECK(!closing.prepare_empty_preview_observation(1,1));
    std::cout<<"HYD PROC EPOCH CORE PASS\n";
}
