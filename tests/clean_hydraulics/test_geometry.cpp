#include "clean_hydraulics/geometry.hpp"
#include <iostream>
#include <cstdlib>
using namespace sandbox::clean_hydraulics;
void check(bool ok,const char* name){if(!ok){std::cerr<<"FAIL "<<name<<'\n';std::exit(1);}}
int main(){
 FieldCell c; c.available=true;c.revision=7; Box b;
 c.corners.fill(1);check(classify(c,b,7).state==Geometry::Free,"free");
 c.corners.fill(-1);check(classify(c,b,7).state==Geometry::Solid,"solid");
 c.corners.fill(0);check(classify(c,b,7).state==Geometry::Solid,"zero");
 c.corners={-1,-1,1,1,-1,-1,1,1};check(classify(c,b,7).state==Geometry::Mixed,"transition");
 Box right{{12,0,0},{16,16,16}};check(classify(c,right,7).state==Geometry::Free,"subcell free");
 Box left{{0,0,0},{4,16,16}};check(classify(c,left,7).state==Geometry::Solid,"subcell solid");
 check(classify(c,b,8).state==Geometry::Unknown,"stale");
 c.available=false;check(classify(c,b,7).state==Geometry::Unknown,"unavailable");c.available=true;
 check(classify(c,Box{{-1,0,0},{16,16,16}},7).state==Geometry::Unknown,"invalid box");
 c.corners[0]=std::numeric_limits<float>::quiet_NaN();check(classify(c,b,7).state==Geometry::Unknown,"nan");
 c.corners.fill(0.0001f);check(classify(c,b,7).state==Geometry::Mixed,"guard");
 std::cout<<"DOM1A PASS\n";
}
