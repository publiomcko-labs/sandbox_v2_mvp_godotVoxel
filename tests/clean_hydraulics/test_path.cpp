#include "clean_hydraulics/path.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
FieldCell field(float v){FieldCell f;f.available=true;f.revision=7;f.corners.fill(v);return f;}
int main(){
 auto air=[](auto){return field(1);};
 auto run=[](auto& p,auto get,std::size_t budget){PathState s;do{s=p.advance(get,7,budget);}while(s==PathState::Pending);return s;};
 SegmentProof a({-15,1,1},{33,1,1},7),b({-15,1,1},{33,1,1},7);
 assert(run(a,air,1)==PathState::Free);assert(run(b,air,100)==PathState::Free);
 auto wall=[](auto r){return field(r[0]==0?-1.f:1.f);};
 SegmentProof c({-15,1,1},{33,1,1},7);assert(run(c,wall,3)==PathState::Blocked);
 SegmentProof d({-15,1,1},{33,1,1},7);assert(run(d,[](auto){return FieldCell{};},2)==PathState::Unknown);assert(run(d,air,2)==PathState::Free);assert(d.advance(air,8,1)==PathState::Stale);
 SegmentProof e({0,1,1},{0,15,1},7);assert(run(e,[](auto r){return r[0]<0?FieldCell{}:field(1);},10)==PathState::Unknown);
 SegmentProof f({1,1,1},{15,1,1},7);assert(run(f,[](auto){return field(.0001f);},100)==PathState::Inconclusive);
 CellKey k{{-1,0,0},{0,0,0},0},l{{0,0,0},{0,0,0},2};
 assert(face_connection(k,field(1),l,field(1),7)==PathState::Free);
 l.root[1]=1;assert(face_connection(k,field(1),l,field(1),7)==PathState::Inconclusive);
 l.root[1]=0;assert(face_connection(k,field(1),l,FieldCell{},7)==PathState::Unknown);
 std::cout<<"DOM1C PASS\n";
}
