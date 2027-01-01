#include "clean_hydraulics/implicit_storage_revision.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using B=ImplicitBasin;
using Root=B::Root;
#define REQUIRE(x) do{if(!(x)){std::cerr<<"CAP REJOIN FAIL line="<<__LINE__<<" " #x "\n";return 1;}}while(false)
static std::vector<std::uint8_t> field(Root o,Root s,int mode){
    std::vector<std::uint8_t> b;
    for(int z=o[2];z<o[2]+s[2];++z)for(int x=o[0];x<o[0]+s[0];++x)for(int y=o[1];y<o[1]+s[1];++y){
        double h=5.0;
        if(std::abs(x)>=1&&std::abs(x)<=4&&std::abs(z)<=2)h=0.0;
        if(std::abs(x)>=5&&std::abs(x)<=7&&std::abs(z)<=1)h=std::abs(x)==5?1.0:0.0;
        if(x==0&&std::abs(z)<=1)h=(mode==1||mode==2)&&y>=-1&&y<=4?3.0:1.0;
        if(mode>=2&&x==-3&&z==0&&y==0)h+=.25;
        const auto raw=static_cast<std::uint16_t>(int(std::lround((y-h)*64)));
        b.push_back(std::uint8_t(raw&255));b.push_back(std::uint8_t(raw>>8));
    }
    return b;
}
static bool run(B& b,std::uint64_t r){
    for(int i=0;i<10000&&b.state()==B::State::Pending;++i)b.advance(r,3,true,512,2000);
    if(b.state()!=B::State::Ready)std::cerr<<"native basin state="<<int(b.state())<<" reason="<<b.failure().reason<<" cut="<<b.failure().cut<<"\n";
    return b.state()==B::State::Ready;
}
static auto triangles(const std::vector<double>& f){
    std::vector<std::array<double,7>> out;
    for(std::size_t i=0;i<f.size();i+=7){
        std::array<std::array<double,2>,3> v{{{f[i],f[i+1]},{f[i+2],f[i+3]},{f[i+4],f[i+5]}}};
        std::sort(v.begin(),v.end());
        out.push_back({v[0][0],v[0][1],v[1][0],v[1][1],v[2][0],v[2][1],f[i+6]});
    }
    std::sort(out.begin(),out.end());return out;
}
static int run_case(double plane){
    const Root o{-10,-2,-5},sz{21,9,11},po{-2,-2,-3},ps{5,8,7},mo{-4,-1,-1},ms{3,3,3};
    const auto original=field(o,sz,0),wall=field(po,ps,1),mound=field(mo,ms,2),reopen=field(po,ps,3),whole=field(o,sz,3);
    std::vector<B::SectionCut> cuts;
    if(plane>0)cuts={{-plane,0,-1,0,2.5,2.5,.5},{plane,0,1,0,2.5,2.5,.5}};
    B parent({o,sz,0,true,original},3,{-3,.125,.125},36,B::Limits{},std::nullopt,cuts);
    REQUIRE(run(parent,0));
    const auto stock=parent.profile()->ml[std::size_t(25-parent.profile()->floor_ticks)];
    using R=ImplicitStorageRevision;
    R retained(parent,true);
    const auto split=retained.patch({po,ps,1,true,wall},3,{-1,-1,-2},{1,4,2},nullptr,stock,true,true,true,true,true);
    REQUIRE(std::string_view(split.status)=="PARTITIONED"&&retained.network_children().size()==2);
    auto left=retained.network_children()[0],right=retained.network_children()[1];
    const auto amounts=retained.network_child_stocks();
    // Independent current balances, NOT historical pre-split stock.
    const std::vector<std::int64_t> live{amounts[0]+123456,amounts[1]-76543};
    REQUIRE(std::string_view(left.patch({mo,ms,2,true,mound},3,{-3,0,0},{-3,0,0},nullptr,live[0],true,true,true,true,true).status)=="PATCHED");
    REQUIRE(std::string_view(right.patch({mo,ms,2,true,mound},3,{-3,0,0},{-3,0,0},nullptr,live[1],true,true,true,true,true).status)=="PATCHED");
    const Sdf16Capture f{po,ps,3,true,reopen};
    const std::vector<const R*> family{&left,&right};
    R::Receipt receipt;
    REQUIRE(!left.rejoin({&left,&left},live,f,3,{-1,-1,-2},{1,4,2},receipt));
    REQUIRE(!left.rejoin({&left},live,f,3,{-1,-1,-2},{1,4,2},receipt));
    REQUIRE(!left.rejoin(family,{5,7},f,3,{-1,-1,-2},{1,4,2},receipt));
    std::cout<<"low guard "<<receipt.reason<<"\n";
    REQUIRE(std::string_view(receipt.reason)=="REJOIN_WET_SADDLE_PENDING");
    REQUIRE(left.revision()==2&&right.revision()==2);
    auto merged=left.rejoin(family,live,f,3,{-1,-1,-2},{1,4,2},receipt);
    std::cout<<"rejoin plane="<<plane<<" reason="<<receipt.reason<<" head="<<receipt.new_head<<" saddle="<<receipt.split_sill<<" reused="<<receipt.reused<<" inserted="<<receipt.inserted<<"\n";
    REQUIRE(merged&&std::string_view(receipt.status)=="REJOINED"&&merged->revision()==3&&left.revision()==2&&right.revision()==2);
    REQUIRE(receipt.new_head>receipt.split_sill&&receipt.reused>0&&receipt.inserted>0);
    B oracle({o,sz,3,true,whole},3,merged->anchor(),36,B::Limits{},std::nullopt,cuts);
    REQUIRE(run(oracle,3)&&merged->profile().ml==oracle.profile()->ml&&merged->parts()==oracle.settled().size());
    const auto new_cuts=merged->cut_receipts();
    for(std::size_t i=0;i<cuts.size();++i)REQUIRE(triangles(new_cuts.faces[i])==triangles(oracle.section_cut_faces()[i]));
    implicit_view::WaterModel water(*merged,merged->profile(),0);
    REQUIRE(water.contains(left.anchor())&&water.contains(right.anchor()));
    // Reopening is reversible and never recycles the retired child IDs
    // (the latter is the ledger test). A fresh native family is created.
    const auto again=merged->patch({po,ps,4,true,wall},3,{-1,-1,-2},{1,4,2},nullptr,live[0]+live[1],true,true,true,true,true);
    REQUIRE(std::string_view(again.status)=="PARTITIONED"&&merged->network_children().size()==2);
    REQUIRE(std::accumulate(merged->network_child_stocks().begin(),merged->network_child_stocks().end(),std::int64_t{0})==live[0]+live[1]);
    std::cout<<"HYD AUTO CAP REJOIN CORE PASS plane="<<plane<<" parent_ml="<<stock<<" live_ml="<<live[0]+live[1]<<" exact_curve=true exact_cuts=true current_child_edit=true resplit=true local_reuse=true submerged_saddle=true\n";
    return 0;
}
int main(){if(run_case(0.0)||run_case(5.0)||run_case(5.125))return 1;return 0;}
