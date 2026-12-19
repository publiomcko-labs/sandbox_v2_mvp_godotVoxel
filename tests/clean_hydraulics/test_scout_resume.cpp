#include "clean_hydraulics/scout_resume.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT4B FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutRequest r;r.source=1;r.mouth=2;r.revision=7;r.generation=1;r.outward={1,0,0};
    ScoutScheduler q(7);
    bool available=true;float value=1;
    auto get=[&](const DependencyRoot&){FieldCell f;f.available=available;f.revision=7;f.corners.fill(value);return f;};
    ScoutResume job(r);
    auto read=job.recording(get);
    CHECK(read({0,0,0}).available&&read({1,0,0}).available&&job.seal());
    CHECK(q.submit(r)==ScoutSubmit::Accepted&&q.activate().has_value());
    CHECK(job.suspend(q)&&!q.activate());
    available=false;
    CHECK(job.resume(q,get,7,1,1)==DependencyState::Unknown&&!q.activate());
    available=true;
    CHECK(job.resume(q,get,7,1,1)==DependencyState::Pending&&!q.activate());
    CHECK(job.resume(q,get,7,1,1)==DependencyState::Ready&&q.activate().has_value());
    CHECK(job.suspend(q));value=2;
    CHECK(job.resume(q,get,7,1,2)==DependencyState::Changed&&q.size()==0);
    std::cout<<"SCOUT4B PASS"<<std::endl;
}
