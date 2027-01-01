#include "clean_hydraulics/implicit_storage_revision.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using B=ImplicitBasin;
using Root=B::Root;
#define REQUIRE(x) do{if(!(x)){std::cerr<<"CAP OUTLETS FAIL line="<<__LINE__<<" " #x "\n";return 1;}}while(false)
static std::vector<std::uint8_t> field(Root o,Root s,int mode){
    std::vector<std::uint8_t> b;
    for(int z=o[2];z<o[2]+s[2];++z)for(int x=o[0];x<o[0]+s[0];++x)for(int y=o[1];y<o[1]+s[1];++y){
        double h=5.0;
        if(std::abs(x)>=1&&std::abs(x)<=4&&std::abs(z)<=2)h=0.0;
        if(std::abs(x)>=5&&std::abs(x)<=7&&std::abs(z)<=1)h=std::abs(x)==5?1.0:0.0;
        if(x==0&&std::abs(z)<=1)h=mode&&y>=-1&&y<=4?3.0:1.0;
        if(mode==2&&x==-3&&z==0&&y==0)h+=.25;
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
    const Root o{-10,-2,-5},s{21,9,11},po{-2,-2,-3},ps{5,8,7};
    const auto orig=field(o,s,0),edit=field(po,ps,1),oracle_bytes=field(o,s,1);
    const std::vector<B::SectionCut> cuts{{-plane,0,-1,0,2.5,2.5,.5},{plane,0,1,0,2.5,2.5,.5}};
    B parent({o,s,0,true,orig},3,{-3,.125,.125},36,B::Limits{},std::nullopt,cuts);
    REQUIRE(run(parent,0));
    const auto stock=parent.profile()->ml[std::size_t(25-parent.profile()->floor_ticks)];
    ImplicitStorageRevision retained(parent,true);
    const auto before=retained.cut_receipts();
    REQUIRE(before.areas[0]>0&&before.areas[1]>0);
    auto denied=retained.patch({po,ps,1,true,edit},3,{-1,-1,-2},{1,4,2},nullptr,stock,true,true);
    REQUIRE(std::string_view(denied.status)!="PATCHED"&&retained.revision()==0);
    // The same physical split is not authorized when the edit footprint
    // intersects an existing cut; it cannot prove unchanged aperture.
    auto touched=retained.patch({o,s,1,true,oracle_bytes},3,{-5,-1,-2},{1,4,2},nullptr,stock,true,true,true,true,true);
    REQUIRE(std::string_view(touched.status)!="PARTITIONED"&&retained.revision()==0);
    auto split=retained.patch({po,ps,1,true,edit},3,{-1,-1,-2},{1,4,2},nullptr,stock,true,true,true,true,true);
    std::cout<<"cut split "<<split.reason<<" children="<<split.pool_count<<" reused="<<split.reused<<" edited="<<split.inserted<<"\n";
    REQUIRE(std::string_view(split.status)=="PARTITIONED"&&retained.network_children().size()==2&&retained.revision()==1);
    const auto& children=retained.network_children();const auto& amounts=retained.network_child_stocks();
    REQUIRE(amounts[0]>0&&amounts[1]>0&&amounts[0]+amounts[1]==stock);
    implicit_view::WaterModel a(children[0],children[0].profile(),0),b(children[1],children[1].profile(),0);
    REQUIRE(!a.overlaps(b)&&a.contains({-3,.125,.125})&&b.contains({3,.125,.125}));
    for(std::size_t i=0;i<2;++i){
        auto child=children[i];
        REQUIRE(child.cuts().size()==2&&child.owned_cuts()==std::vector<std::size_t>{i});
        const auto current=child.cut_receipts();
        REQUIRE(current.areas[i]==before.areas[i]&&current.areas[1-i]==0);
        B oracle({o,s,1,true,oracle_bytes},3,child.anchor(),36,B::Limits{},std::nullopt,cuts);
        REQUIRE(run(oracle,1)&&oracle.profile()->ml==child.profile().ml);
        REQUIRE(triangles(current.faces[i])==triangles(oracle.section_cut_faces()[i]));
        REQUIRE(child.parts()==oracle.settled().size());
        // Subsequent local edit of a child, preserving the other cut mask.
        const Root mo{-4,-1,-1},ms{3,3,3};
        auto again=child.patch({mo,ms,2,true,field(mo,ms,2)},3,{-3,0,0},{-3,0,0},nullptr,amounts[i],true,true,true,true,true);
        std::cout<<"child edit "<<i<<" "<<again.reason<<"\n";
        REQUIRE(std::string_view(again.status)=="PATCHED"&&child.revision()==2);
        B next({o,s,2,true,field(o,s,2)},3,child.anchor(),36,B::Limits{},std::nullopt,cuts);
        REQUIRE(run(next,2)&&child.profile().ml==next.profile()->ml&&child.owned_cuts()==std::vector<std::size_t>{i});
    }
    std::cout<<"HYD AUTO CAP OUTLET CORE PASS plane="<<plane<<" stock_ml="<<stock<<" split="<<amounts[0]<<","<<amounts[1]<<" unique_apertures=true oracle_curve=true oracle_faces=true reedit=true no_full_capture=true\n";
    return 0;
}
int main(){if(run_case(5.0)||run_case(5.125))return 1;return 0;}
