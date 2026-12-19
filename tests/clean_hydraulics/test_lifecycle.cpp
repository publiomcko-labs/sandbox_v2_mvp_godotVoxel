#include "clean_hydraulics/lifecycle.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 DomainLifecycle d(7), other(7);
 auto initial=d.token(); assert(!d.certify(initial));
 d.observe(7,true); assert(!d.certify(initial));
 auto work=d.token(); assert(!d.certify(other.token())); assert(d.certify(work));
 auto valid=d.token(); assert(d.usable(valid)); assert(!d.usable(work));
 for(int i=0;i<100;++i)d.observe(7,true);
 assert(d.usable(valid));
 d.observe(7,false); assert(d.state()==DomainState::Suspended); assert(!d.usable(valid));
 auto suspended=d.token(); d.observe(7,true); assert(d.state()==DomainState::Discovering); assert(!d.certify(suspended)); assert(!d.usable(valid));
 assert(d.certify(d.token())); auto restored=d.token(); assert(d.usable(restored));
 d.observe(8,true); assert(d.state()==DomainState::Stale); assert(!d.usable(restored));
 d.observe(7,true); assert(d.state()==DomainState::Stale); assert(!d.restart(7)); assert(d.restart(8)); assert(!d.certify(d.token()));
 d.observe(8,true); assert(d.certify(d.token())); assert(d.usable(d.token())); assert(!d.usable(restored));
 std::cout<<"DOM5A PASS\n";
}
