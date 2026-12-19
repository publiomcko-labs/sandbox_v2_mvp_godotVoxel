#include "clean_hydraulics/extension.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 const CellKey a{{1,1,1},{0,0,0},0},b{{2,1,1},{0,0,0},0},c{{3,1,1},{0,0,0},0},diagonal{{2,2,1},{0,0,0},0};
 auto free=[](const Root&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
 auto unknown=[&](const Root& r){auto f=free(r);f.available=false;return f;};
 DomainExtension x({a},{b,c},7),y({a},{b,c},7);assert(x.advance(unknown,7,1)==PathState::Unknown);assert(!x.result());
 while(x.advance(free,7,1)==PathState::Pending){}assert(y.advance(free,7,100)==PathState::Free);assert(x.result()&&*x.result()==*y.result());
 CapacityCurve old({a},7),now(*x.result(),7);assert(now.millilitres(32)==3000000);assert(old.millilitres(32)==1000000);
 assert(x.advance(free,8,1)==PathState::Stale);assert(!x.result());
 DomainExtension bad({a},{diagonal},7);assert(bad.advance(free,7,100)==PathState::Inconclusive);
 BoundaryScan scan({a},Envelope{{0,0,0},{4,4,4}},7);assert(scan.advance(free,7,4096)==BoundaryState::Complete);
 BoundaryTile tile{{31,20,20},0,1,BoundaryKind::FreeExterior};
 ExteriorRoute route(scan,tile,{{32,20,20},{33,20,20},{48,20,20}});assert(route.advance(unknown,7,100)==PathState::Unknown);
 PathState s;do{s=route.advance(free,7,1);}while(s==PathState::Pending);assert(s==PathState::Free);assert(route.advance(free,8,1)==PathState::Stale);
 auto wall=[&](const Root& r){auto f=free(r);if(r[0]>=2)f.corners.fill(-1);return f;};
 ExteriorRoute blocked(scan,tile,{{32,20,20},{33,20,20}});assert(blocked.advance(wall,7,100)==PathState::Blocked);
 bool rejected=false;try{ExteriorRoute invalid(scan,tile,{{31,20,20},{33,20,20}});(void)invalid;}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
 std::cout<<"DOM4C PASS\n";
}
