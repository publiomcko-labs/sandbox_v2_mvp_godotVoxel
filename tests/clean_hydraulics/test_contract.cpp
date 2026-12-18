#include "clean_hydraulics/path.hpp"
#include <iostream>
#include <stdexcept>
using namespace sandbox::clean_hydraulics;
void check(bool v){if(!v)throw std::runtime_error("DOM1D contract failed");}
FieldCell field(float v){FieldCell f;f.available=true;f.revision=7;f.corners.fill(v);return f;}
int main(){
 auto air=[](auto){return field(1);};
 auto run=[](SegmentProof& p,auto get,std::size_t budget){for(int i=0;i<100000;++i){auto s=p.advance(get,7,budget);if(s!=PathState::Pending)return s;}throw std::runtime_error("budget exhausted");};
 for(int x=-16;x<=16;x+=8){SegmentProof a({x,-16,0},{x,16,0},7),b({x,16,0},{x,-16,0},7);check(run(a,air,1)==PathState::Free);check(run(b,air,127)==PathState::Free);}
 SegmentProof zero({0,0,0},{0,0,0},7);check(run(zero,[](auto r){return r[0]<0?FieldCell{}:field(1);},3)==PathState::Unknown);check(run(zero,air,3)==PathState::Free);
 SegmentProof stale({1,1,1},{15,15,15},7);check(stale.advance(air,8,0)==PathState::Stale);check(stale.advance(air,7,100)==PathState::Stale);
 auto f=field(1);f.corners[0]=-1;Refinement r({-1,0,0},7),s({-1,0,0},7);while(r.advance(f,7,1)==RefineState::Pending){}while(s.advance(f,7,100)==RefineState::Pending){}check(r.result()&&s.result());check(r.result()->size()==s.result()->size());int volume=0;for(std::size_t i=0;i<r.result()->size();++i){const auto& a=(*r.result())[i];const auto& b=(*s.result())[i];check(a.key==b.key&&a.bounds.state==b.bounds.state);int e=edge(a.key);volume+=e*e*e;}check(volume==4096);
 Refinement limited({0,0,0},7,1);check(limited.advance(f,7,100)==RefineState::ResourceLimit);check(!limited.result());
 CellKey a{{0,0,0},{0,0,0},0},b{{1,1,0},{0,0,0},0};check(face_connection(a,field(1),b,field(1),7)==PathState::Inconclusive);b.root={1,0,0};check(face_connection(a,field(1),b,field(0),7)==PathState::Blocked);
 std::cout<<"DOM1D PASS\n";
}
