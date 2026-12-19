#include "clean_hydraulics/scout_dependencies.hpp"
#include "clean_hydraulics/scout_section.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT3D FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    bool available=true;float value=1;
    auto get=[&](const DependencyRoot&){FieldCell f;f.available=available;f.revision=7;f.corners.fill(value);return f;};
    ScoutDependencies deps(7);
    auto read=deps.recording(get);
    CHECK(scout_section(read,{16,8,8},0,2,7).tiles==25);
    CHECK(deps.size()==2);
    CHECK(deps.seal()&&!deps.usable());
    CHECK(deps.revalidate(get,7,1)==DependencyState::Pending);
    CHECK(deps.revalidate(get,7,1)==DependencyState::Ready&&deps.usable());
    deps.invalidate(7);available=false;
    CHECK(!deps.usable()&&deps.revalidate(get,7,10)==DependencyState::Unknown);
    available=true;value=2;
    CHECK(deps.revalidate(get,7,10)==DependencyState::Changed&&!deps.usable());
    ScoutDependencies limited(7,1);
    auto limited_read=limited.recording(get);
    CHECK(scout_section(limited_read,{16,8,8},0,2,7).state==ScoutSectionState::PendingUnknown);
    CHECK(!limited.seal());
    ScoutDependencies incomplete(7);
    auto missing=incomplete.recording(get);
    available=false;
    CHECK(!missing({0,0,0}).available&&!incomplete.seal());
    std::cout<<"SCOUT3D PASS"<<std::endl;
}
