#include "clean_hydraulics/incremental_probe.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 using A=IncrementalProbe::AutoState;using G=IncrementalProbe::CaptureGrowth;
 std::vector<std::uint8_t> small(2*2*2*2,127),large(4*2*2*2,127);
 Sdf16Capture c{{0,0,0},{2,2,2},7,true,small};
 Envelope initial{{0,0,0},{0,0,0}},allowed{{-1,0,0},{1,1,0}};
 IncrementalProbe p(c,{0,0,0},initial,16,false,true,true);
 auto run=[&](){
  IncrementalProbe::AutoStep s;int calls=0;
  do{s=p.advance_auto(allowed,7,true,256,1000);assert(++calls<10000);}while(s.state==A::Pending);
  return s;
 };
 auto a=run();assert(a.state==A::CaptureRequired&&a.work.result.capacity_ml==1000000);
 assert(!p.capture_request(allowed,8,true));assert(!p.capture_request(allowed,7,false));
 auto req=p.capture_request(allowed,7,true);assert(req);
 const Root lo{-1,0,0},hi{1,0,0};
 assert(req->lo==lo&&req->hi==hi);
 Sdf16Capture next{{-1,0,0},{4,2,2},7,true,large};
 assert(p.begin_capture_growth(next));
 G g;int calls=0;do{g=p.advance_capture_growth(7,true,1,1000);assert(++calls<100);}while(g==G::Pending);
 assert(g==G::Ready);
 auto b=run();assert(b.state==A::Limit&&b.work.result.capacity_ml==3000000);
 assert(!p.capture_request(allowed,7,true));
 assert(p.advance_auto(allowed,8,true,256,1000).state==A::Failed);
 std::cout<<"DOM8B CAPTURE REQUEST PASS\n";
}
