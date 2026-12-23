#include "clean_hydraulics/scout_capsule_certificate.hpp"
#include <iostream>
#include <map>
using namespace sandbox::clean_hydraulics;
int main(){
    std::size_t nr,np;if(!(std::cin>>nr>>np)||nr<1||nr>64||np<1||np>8192)return 2;
    std::map<DependencyRoot,std::array<uint8_t,16>> fields;
    for(std::size_t i=0;i<nr;++i){DependencyRoot root{};for(auto& x:root)if(!(std::cin>>x))return 2;std::array<uint8_t,16> b{};for(auto& x:b){int v;if(!(std::cin>>v)||v<0||v>255)return 2;x=static_cast<uint8_t>(v);}if(!fields.emplace(root,b).second)return 2;}
    const auto get=[&](const DependencyRoot& r){auto it=fields.find(r);if(it==fields.end())return FieldCell{};return Sdf16Capture{r,{2,2,2},0,true,it->second}.read(r,0);};
    std::size_t matches=0;std::array<std::array<size_t,5>,3> counts{};int first=0;
    for(std::size_t i=0;i<np;++i){int step,kind,contact,recovery,outer,con,eligible,physical,normal_match;CapsulePoint a,b,n;if(!(std::cin>>step>>kind>>contact>>recovery>>outer>>con>>eligible>>physical>>normal_match)||kind<0||kind>2||step<1)return 2;for(auto& x:a)if(!(std::cin>>x))return 2;for(auto& x:b)if(!(std::cin>>x))return 2;for(auto& x:n)if(!(std::cin>>x))return 2;
        auto old=scout_capsule_certificate(get,a,b,contact!=0,recovery!=0||kind==0,n,0,256);
        if(int(old.capsule)==outer&&int(old.contact)==con&&int(old.eligible)==eligible&&int(old.physical)==physical&&int(old.support_normal)==normal_match)++matches;
        auto p=scout_physical_sweep(get,a,b,0,256);
        ++counts[static_cast<size_t>(kind)][static_cast<size_t>(p.capsule)];
        if (kind==2&&p.capsule!=CapsuleState::Free&&!first){first=step;std::cout<<"FIRST NONFREE APPLIED "<<step<<" state="<<int(p.capsule)<<" ops="<<p.operations<<"\n";}
        if(step>=63&&step<=66&&kind==2)std::cout<<"APPLIED "<<step<<" state="<<int(p.capsule)<<" ops="<<p.operations<<"\n";
    }
    std::cout<<"R2 EXACT REPLAY "<<matches<<"/"<<np<<"\n";
    for(size_t k=0;k<3;++k){std::cout<<"PHYSICAL "<<k;for(auto n:counts[k])std::cout<<" "<<n;std::cout<<"\n";}
    return matches==np?0:1;
}
