#include "clean_hydraulics/implicit_storage_revision.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using B=ImplicitBasin;
using Root=B::Root;
#define REQUIRE(x) do{if(!(x)){std::cerr<<"CAP PARTITION FAIL line="<<__LINE__<<" " #x "\n";return 1;}}while(false)
static std::vector<std::uint8_t> field(Root o,Root s,int mode){
    std::vector<std::uint8_t> b;
    for(int z=o[2];z<o[2]+s[2];++z)for(int x=o[0];x<o[0]+s[0];++x)for(int y=o[1];y<o[1]+s[1];++y){
        double h=5.0;
        if(std::abs(x)>=1&&std::abs(x)<=5&&std::abs(z)<=2)h=0.0;
        if(x==0&&std::abs(z)<=1)h=mode&&y>=-1&&y<=4?3.0:1.0;
        if(mode==2&&x==-3&&z==0&&y==0)h+=.25;
        const auto raw=static_cast<std::uint16_t>(int(std::lround((y-h)*64)));
        b.push_back(std::uint8_t(raw&255));b.push_back(std::uint8_t(raw>>8));
    }
    return b;
}
static bool run(B& b,std::uint64_t r){
    for(int i=0;i<10000&&b.state()==B::State::Pending;++i)b.advance(r,3,true,512,2000);
    return b.state()==B::State::Ready;
}
int main(){
    const Root o{-8,-2,-5},s{17,9,11},po{-2,-2,-3},ps{5,8,7};
    const auto orig=field(o,s,0),edit=field(po,ps,1),oracle_bytes=field(o,s,1);
    B parent({o,s,0,true,orig},3,{-3,.125,.125},36);
    REQUIRE(run(parent,0));
    const auto stock=parent.profile()->ml[std::size_t(25-parent.profile()->floor_ticks)];
    ImplicitStorageRevision old(parent);
    auto legacy=old.patch({po,ps,1,true,edit},3,{-1,-1,-2},{1,4,2},nullptr,stock,true);
    REQUIRE(std::string_view(legacy.reason)=="SPLIT_REQUIRES_STOCK_PARTITION"&&old.revision()==0);
    auto split=old.patch({po,ps,1,true,edit},3,{-1,-1,-2},{1,4,2},nullptr,stock,true,false,false,false,true);
    std::cout<<"split="<<split.reason<<" count="<<split.pool_count<<" stock="<<stock<<" reused="<<split.reused<<" edited="<<split.inserted<<"\n";
    REQUIRE(std::string_view(split.status)=="PARTITIONED"&&old.network_children().size()==2&&old.revision()==1);
    const auto& children=old.network_children();const auto& amounts=old.network_child_stocks();
    REQUIRE(amounts.size()==2&&amounts[0]>0&&amounts[1]>0&&amounts[0]+amounts[1]==stock);
    REQUIRE(children[0].anchor()[0]<0&&children[1].anchor()[0]>0);
    implicit_view::WaterModel a(children[0],children[0].profile(),0),b(children[1],children[1].profile(),0);
    REQUIRE(!a.overlaps(b)&&a.contains({-3,.125,.125})&&b.contains({3,.125,.125})&&!a.contains({3,.125,.125})&&!b.contains({-3,.125,.125}));
    for(std::size_t i=0;i<2;++i){
        const auto& child=children[i];
        B oracle({o,s,1,true,oracle_bytes},3,child.anchor(),36);
        REQUIRE(run(oracle,1)&&child.profile().ml==oracle.profile()->ml);
        REQUIRE(child.parts()==oracle.settled().size()&&amounts[i]<child.profile().ml.back());
    }
    // The completed child is an actual independently editable control.
    auto child=children[0];
    const Root mo{-4,-1,-1},ms{3,3,3};
    auto local=field(mo,ms,2);
    auto again=child.patch({mo,ms,2,true,local},3,{-3,0,0},{-3,0,0},nullptr,amounts[0],true);
    REQUIRE(std::string_view(again.status)=="PATCHED"&&child.revision()==2&&children[1].revision()==1&&!child.partition());
    auto fresh=field(o,s,2);
    B oracle({o,s,2,true,fresh},3,child.anchor(),36);
    REQUIRE(run(oracle,2)&&child.profile().ml==oracle.profile()->ml);
    auto sibling=children[1];
    const auto unchanged=sibling.patch({mo,ms,2,true,local},3,{-3,0,0},{-3,0,0},nullptr,amounts[1],true);
    REQUIRE(std::string_view(unchanged.status)=="PATCHED"&&sibling.revision()==2&&sibling.profile().ml==children[1].profile().ml);
    implicit_view::WaterModel left_after(child,child.profile(),0),right_after(sibling,sibling.profile(),0);
    REQUIRE(!left_after.overlaps(right_after));
    ImplicitStorageRevision dry(parent);
    const auto dry_stock=parent.profile()->ml[std::size_t(8-parent.profile()->floor_ticks)];
    const auto dry_split=dry.patch({po,ps,1,true,edit},3,{-1,-1,-2},{1,4,2},nullptr,dry_stock,true,false,false,false,true);
    REQUIRE(std::string_view(dry_split.status)=="PARTITIONED"&&dry.network_child_stocks()==std::vector<std::int64_t>({dry_stock,0}));
    REQUIRE(dry.network_children()[1].profile().ml.back()>0);
    ImplicitStorageRevision overfull(parent);
    const auto denied=overfull.patch({po,ps,1,true,edit},3,{-1,-1,-2},{1,4,2},nullptr,parent.profile()->ml.back(),true,false,false,false,true);
    REQUIRE(std::string_view(denied.reason)=="CAP_SPLIT_CHILD_CAPACITY_EXCEEDED"&&overfull.revision()==0&&overfull.network_children().empty());
    REQUIRE(!old.section(1.5)&&std::string_view(old.disjoint({100,100,100},{101,101,101},2,3).status)!="PATCHED");
    std::cout<<"HYD AUTO CAP PARTITION GUARDS PASS dry_child=true cap_overflow_rejected=true stale_parent_rejected=true\n";
    std::cout<<"HYD AUTO CAP PARTITION CORE PASS children=2 stock_ml="<<stock<<" child_a="<<amounts[0]<<" child_b="<<amounts[1]<<" dry_geometry_oracle=true disjoint=true subsequent_edit=true no_new_capture=true\n";
    return 0;
}
