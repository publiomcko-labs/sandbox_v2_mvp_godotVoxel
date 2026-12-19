#include "clean_hydraulics/mouth.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 const Envelope e{{0,0,0},{2,2,2}};const CellKey a{{1,1,1},{0,0,0},0};
 auto free=[](const Root&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
 BoundaryScan b({a},e,7);bool rejected=false;try{MouthScan bad(b);(void)bad;}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
 assert(b.advance(free,7,4096)==BoundaryState::Complete);MouthScan fast(b),slow(b);
 assert(fast.advance(7,4096)==BoundaryState::Complete);while(slow.advance(7,1)==BoundaryState::Pending){}assert(*fast.result()==*slow.result());assert(fast.result()->size()==6);
 for(const auto& m:*fast.result()){assert(m.area_tiles==256);assert(m.sill_upper-m.sill_lower==(m.axis==1?0:1));assert(m.sill_lower==(m.axis==1?m.plane:16));}
 assert(slow.advance(8,1)==BoundaryState::Stale);assert(!slow.result());assert(slow.advance(7,1)==BoundaryState::Stale);
 BoundaryScan edge({a},Envelope{{1,1,1},{1,1,1}},7);assert(edge.advance(free,7,4096)==BoundaryState::Complete);MouthScan none(edge);assert(none.advance(7,1)==BoundaryState::Complete);assert(none.result()->empty());
 const CellKey c{{1,1,1},{0,0,0},4},d{{1,1,1},{0,2,0},4};BoundaryScan separated({c,d},e,7);assert(separated.advance(free,7,100)==BoundaryState::Complete);MouthScan separate(separated);assert(separate.advance(7,100)==BoundaryState::Complete);assert(separate.result()->size()==12);
 std::cout<<"DOM4B PASS\n";
}
