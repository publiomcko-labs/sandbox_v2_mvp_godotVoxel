#include "clean_hydraulics/adaptive.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
void check(bool b) {if(!b) throw std::runtime_error("DOM1B assertion");}
int main(){
 FieldCell f; f.available=true; f.revision=7; f.corners.fill(1);
 Refinement a({-1,0,0},7); check(a.advance(f,7,1)==RefineState::Complete); check(a.result()->size()==1); check(global_lo(a.result()->front().key)[0]==-16);
 f.corners.fill(-1); Refinement solid({0,0,0},7); check(solid.advance(f,7,1)==RefineState::Complete); check(solid.result()->front().bounds.state==Geometry::Solid);
 for(int i=0;i<8;++i) f.corners[i]=(i&2)?1.0f:-1.0f;
 Refinement b({-1,-2,0},7), c({-1,-2,0},7); check(b.advance(f,7,0)==RefineState::Pending); check(!b.result());
 check(b.advance(f,7,10000)==RefineState::Complete);
 check(c.advance(f,7,1)==RefineState::Pending); auto n=c.pending_count(); f.available=false; check(c.advance(f,7,10)==RefineState::Unknown); check(c.pending_count()==n); f.available=true;
 while(c.advance(f,7,1)==RefineState::Pending) {} check(c.result()!=nullptr); check(b.result()->size()==c.result()->size());
 std::array<int,4096> coverage{}; std::size_t mixed=0;
 for(std::size_t i=0;i<b.result()->size();++i){const auto& l=(*b.result())[i]; check(l.key==(*c.result())[i].key); check(l.bounds.state==(*c.result())[i].bounds.state); const auto q=box_of(l.key); if(l.bounds.state==Geometry::Mixed){++mixed;check(l.key.level==4);} for(int x=q.lo[0];x<q.hi[0];++x)for(int y=q.lo[1];y<q.hi[1];++y)for(int z=q.lo[2];z<q.hi[2];++z)++coverage[x*256+y*16+z];}
 for(int v:coverage) { check(v==1); } check(mixed>0);
 check(c.advance(f,8,1)==RefineState::Stale); check(!c.result()); check(c.advance(f,7,1)==RefineState::Stale);
 Refinement limited({0,0,0},7,1); check(limited.advance(f,7,100)==RefineState::ResourceLimit); check(!limited.result());
 Refinement invalid({0,0,0},7); f.corners[0]=std::numeric_limits<float>::quiet_NaN(); check(invalid.advance(f,7,1)==RefineState::Unknown);
 std::cout<<"DOM1B PASS\n";
}
