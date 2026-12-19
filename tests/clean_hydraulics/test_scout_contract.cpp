#include "clean_hydraulics/scout.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    ScoutRequest r; r.source=1;r.mouth=2;r.generation=1;r.outward={1,0,0};r.speed=2;
    assert(r.valid());
    ScoutLifecycle s(r);
    assert(s.state()==ScoutState::Running);
    assert(s.observe(0,1,false)==ScoutState::PendingUnknown);
    assert(s.observe(0,1,true)==ScoutState::PendingUnknown);
    assert(!s.resume(0,1,false));
    assert(s.resume(0,1,true));
    assert(s.observe(1,1,true)==ScoutState::Stale);
    assert(!s.resume(0,1,true));
    ScoutLifecycle g(r);assert(g.observe(0,2,true)==ScoutState::Stale);
    auto bad=r;bad.source=0;assert(!bad.valid());
    bad=r;bad.generation=0;assert(!bad.valid());
    bad=r;bad.outward={0,0,0};assert(!bad.valid());
    bad=r;bad.outward={1,1,0};assert(!bad.valid());
    bad=r;bad.speed=std::numeric_limits<double>::quiet_NaN();assert(!bad.valid());
    bad=r;bad.params.gravity=0;assert(!bad.valid());
    bad=r;bad.params.step_m=0.01;assert(!bad.valid());
    bad=r;bad.params.impact_retention=1.1;assert(!bad.valid());
    bad=r;bad.params.max_roots=32769;assert(!bad.valid());
    bad=r;bad.start[0]=std::numeric_limits<std::int64_t>::max();assert(!bad.valid());
    ScoutLifecycle invalid(bad);assert(invalid.observe(0,1,true)==ScoutState::Invalid);
    std::cout<<"SCOUT1A PASS\n";
}
