#include "clean_hydraulics/extension.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 const Envelope e{{0,0,0},{3,3,3}};
 const CellKey a{{1,1,1},{0,0,0},0}, b{{2,1,1},{0,0,0},0};
 // Continuous field: positive inside source, crossing zero in the right neighbor.
 auto field=[](const Root& r){FieldCell f;f.available=true;f.revision=7;
 for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y){const auto gx=r[0]+x;f.corners[z*4+x*2+y]=gx<=2?1.0f:-32.0f;}
 return f;};
 auto free=[](const Root&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
 BoundaryScan open({a},e,7), closed({a},e,7);
 assert(open.advance(free,7,4096)==BoundaryState::Complete);
 assert(closed.advance(field,7,4096)==BoundaryState::Complete);
 MouthScan m(open), n(closed);assert(m.advance(7,4096)==BoundaryState::Complete);assert(n.advance(7,4096)==BoundaryState::Complete);
 assert(m.result()->size()==6);assert(n.result()->size()==5);
 // Lower opening on an otherwise free snapshot: compare lateral sill coordinates.
 const CellKey low{{1,0,1},{0,0,0},0};
 BoundaryScan lower({low},e,7);assert(lower.advance(free,7,4096)==BoundaryState::Complete);
 MouthScan lm(lower);assert(lm.advance(7,4096)==BoundaryState::Complete);
 for(const auto& mouth:*lm.result())if(mouth.axis==0)assert(mouth.sill_lower==0);
 for(const auto& mouth:*m.result())if(mouth.axis==0)assert(mouth.sill_lower==16);
 DomainExtension ext({a},{b},7);assert(ext.advance(free,7,4096)==PathState::Free);
 CapacityCurve before({a},7),after(*ext.result(),7);
 for(std::int64_t h=0;h<=48;++h)assert(after.millilitres(h)>=before.millilitres(h));
 BoundaryScan joined(*ext.result(),e,7);assert(joined.advance(free,7,4096)==BoundaryState::Complete);assert(joined.result()->size()==2560);
 BoundaryTile tile{{31,20,20},0,1,BoundaryKind::FreeExterior};
 ExteriorRoute route(open,tile,{{32,20,20},{33,20,20},{48,20,20}});
 assert(route.advance(field,7,4096)==PathState::Blocked);
 assert(open.advance(free,8,1)==BoundaryState::Stale);assert(!open.result());
 assert(m.advance(8,1)==BoundaryState::Stale);assert(!m.result());
 assert(ext.advance(free,8,1)==PathState::Stale);assert(!ext.result());
 std::cout<<"DOM4D PASS\n";
}
