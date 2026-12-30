#include "clean_hydraulics/implicit_storage_revision.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using B=ImplicitBasin;
using Root=B::Root;
#define REQUIRE(x) do { if(!(x)){std::cerr<<"AUTO EDIT FAIL " << __LINE__ << " " #x "\n";return 1;} }while(false)
static std::vector<std::uint8_t> field(Root o,Root s,int edit){
    std::vector<std::uint8_t> bytes;
    for(int z=o[2];z<o[2]+s[2];++z)for(int x=o[0];x<o[0]+s[0];++x)for(int y=o[1];y<o[1]+s[1];++y){
        double h=5;
        if(x>=-4&&x<=4&&z>=-2&&z<=9)h=0;
        if(x>=3&&x<=9&&z>=6&&z<=9)h=0;
        if(x>=4&&x<=12&&std::abs(z)<=1)h=std::min(h,x<=5?double(x-3):std::max(0.0,2.0-(x-5)*.5));
        if(x==-2&&z==4&&y==0)h+=double(edit)*.25;
        auto raw=static_cast<std::uint16_t>(int(64*(y-h)));
        bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
    }
    return bytes;
}
static bool run(B& b,std::uint64_t r){
    for(int i=0;i<10000&&b.state()==B::State::Pending;++i)b.advance(r,3,true,256,2000);
    return b.state()==B::State::Ready;
}
static int run_case(double terminal){
    const Root origin{-10,-2,-10},size{30,10,30},patch_o{-4,-1,2},patch_s{5,4,5};
    const B::Point seed{.125,.125,.125};
    const B::SectionCut cut{5,0,1,0,2.5,2.5,2};
    const auto bytes=field(origin,size,0);
    B start({origin,size,1,true,bytes},3,seed,36,B::Limits{},std::nullopt,{cut},terminal);
    REQUIRE(run(start,1));
    ImplicitStorageRevision retained(start,true);
    const auto original=retained.profile().ml;
    const auto stock=original.back()*85/100;
    for(int i=1;i<=3;++i){
        const int edit=i==2?0:1;
        auto local=field(patch_o,patch_s,edit);
        auto receipt=retained.patch({patch_o,patch_s,std::uint64_t(i+1),true,local},3,{-2,0,4},{-2,0,4},nullptr,stock,false);
        std::cout<<"patch "<<i<<" "<<receipt.reason<<" reused="<<receipt.reused<<"\n";
        REQUIRE(std::string_view(receipt.status)=="PATCHED");
        auto fresh=field(origin,size,edit);
        B oracle({origin,size,std::uint64_t(i+1),true,fresh},3,seed,36,B::Limits{},std::nullopt,{cut},terminal);
        REQUIRE(run(oracle,std::uint64_t(i+1)));
        REQUIRE(retained.profile().ml==oracle.profile()->ml);
        REQUIRE(receipt.reused>receipt.inserted);
        implicit_view::WaterModel model(retained,retained.profile(),0);
        REQUIRE(model.contains({.125,.125,.125})&&!model.contains({10.25,1,.25}));
    }
    auto disjoint=retained.disjoint({100,100,100},{101,101,101},5,3);
    REQUIRE(std::string_view(disjoint.reason)=="DISJOINT_REUSED");
    REQUIRE(retained.revision()==5);
    const Root cut_o{3,0,-2},cut_s{5,5,5};
    auto edited_cut=field(cut_o,cut_s,1);
    const std::size_t offset=2*(std::size_t(2)*5*5+std::size_t(2)*5+2);
    edited_cut[offset]=16;edited_cut[offset+1]=0;
    const auto before=retained.profile().ml;
    const auto veto=retained.patch({cut_o,cut_s,6,true,edited_cut},3,{5,2,0},{5,2,0},nullptr,stock,false);
    REQUIRE(std::string_view(veto.reason)=="CUT_SECTION_RECONCILE_REQUIRED");
    REQUIRE(retained.revision()==5&&retained.profile().ml==before);
    std::cout<<"HYD AUTO EDIT CUT CORE PASS sequential=true oracle=true reuse=true disjoint=true cap="<<retained.profile().ceiling()<<"\n";
    return 0;
}
int main(){return run_case(std::numeric_limits<double>::quiet_NaN())||run_case(2.22);}
