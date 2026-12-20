#include "clean_hydraulics/scout_mouth_identity.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutMouthIdentity ids(4);
    Mouth a{0,1,1,0,1,1,{0,0,0}};
    Mouth b{0,1,1,2,3,1,{0,2,0}};
    const auto x=ids.identify(1,7,3,a),y=ids.identify(1,7,3,b);
    CHECK(x&&y&&x!=y);
    CHECK(ids.identify(1,7,3,b)==y&&ids.identify(1,7,3,a)==x);
    const auto z=ids.identify(1,7,4,a),w=ids.identify(2,7,3,a);
    CHECK(z&&w&&z!=x&&w!=x&&z!=w);
    CHECK(!ids.identify(1,8,3,a)&&ids.size()==4);
    CHECK(ids.identify(1,7,3,a)==x);
    CHECK(!ids.identify(0,7,3,a));
    auto current=[](std::uint64_t source,std::uint64_t revision,std::uint64_t generation){
        return source==1&&revision==7&&generation==3;
    };
    std::size_t removed=0;
    for(int i=0;i<4;++i)removed+=ids.retire_stale(current,1);
    CHECK(removed==2&&ids.size()==2);
    CHECK(ids.identify(1,7,3,a)==x);
    const auto fresh=ids.identify(1,7,4,a);
    CHECK(fresh&&*fresh>*w);
    ids.retire_all();
    CHECK(ids.size()==0);
    const auto newest=ids.identify(1,8,3,a);
    CHECK(newest&&*newest>*fresh);
    std::cout<<"SCOUT_MOUTH_IDENTITY PASS"<<std::endl;
}
