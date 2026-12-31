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
        if(x<=-4&&x>=-9&&std::abs(z-6)<=1)h=std::min(h,x>=-5?double(-x-3):std::max(0.0,2.0-(-x-5)*.5));
        if(x>=4&&x<=12&&std::abs(z)<=1)h=std::min(h,x<=5?double(x-3):std::max(0.0,2.0-(x-5)*.5));
        if(z<=-4&&z>=-8&&std::abs(x)<=1)h=0;
        if(edit==4&&z==-3&&std::abs(x)<=1&&y>=0&&y<=4)h=1.5;
        if(x==5&&z==0&&y==2&&edit<2)h+=double(edit)*.25;
        if(edit==3&&x>=4&&x<=6&&z>=2&&z<=3&&y>=0&&y<=4)h=std::min(h,2.0);
        if(edit==2&&x>=4&&x<=6&&z>=2&&z<=3&&y==2)h=1.0;
        auto raw=static_cast<std::uint16_t>(int(64*(y-h)));
        bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
    }
    return bytes;
}
static bool run(B& b,std::uint64_t r){
    for(int i=0;i<10000&&b.state()==B::State::Pending;++i)b.advance(r,3,true,256,2000);
    return b.state()==B::State::Ready;
}

static auto triangles(const std::vector<double>& f){
    std::vector<std::array<double,7>> out;
    for(std::size_t i=0;i<f.size();i+=7){
        std::array<std::array<double,2>,3> vertices{{{f[i],f[i+1]},{f[i+2],f[i+3]},{f[i+4],f[i+5]}}};
        std::sort(vertices.begin(),vertices.end());
        out.push_back({vertices[0][0],vertices[0][1],vertices[1][0],vertices[1][1],vertices[2][0],vertices[2][1],f[i+6]});
    }
    std::sort(out.begin(),out.end());return out;
}
static int run_case(double terminal,double plane_x=5.0){
    const Root origin{-10,-2,-10},size{30,10,30},patch_o{3,0,-2},patch_s{5,5,5};
    const B::Point seed{.125,.125,.125};
    const B::SectionCut cut{plane_x,0,1,0,2.5,2.5,2};
    const B::SectionCut other_cut{-5,6,-1,0,2.5,2.5,2};
    const auto bytes=field(origin,size,0);
    B start({origin,size,1,true,bytes},3,seed,36,B::Limits{},std::nullopt,{cut,other_cut},terminal);
    REQUIRE(run(start,1));
    ImplicitStorageRevision retained(start,true);
    const auto base=retained.cut_receipts();
    REQUIRE(base.areas.size()==2&&std::abs(base.areas[0]-start.section_cut_areas()[0])<1e-9);
    const auto original=retained.profile().ml;
    const auto stock=original.back()*85/100;
    for(int i=1;i<=3;++i){
        const int edit=i==1?-1:i==2?0:1;
        const auto local=field(patch_o,patch_s,edit);
        const auto receipt=retained.patch({patch_o,patch_s,std::uint64_t(i+1),true,local},3,{5,2,0},{5,2,0},nullptr,stock,false,true);
        std::cout<<"mouth patch "<<i<<" "<<receipt.reason<<" reused="<<receipt.reused<<" removed="<<receipt.removed<<"\n";
        REQUIRE(std::string_view(receipt.status)=="PATCHED");
        const auto edited=field(origin,size,edit);
        auto oracle_cut=cut;oracle_cut.bottom=1;
        B oracle({origin,size,std::uint64_t(i+1),true,edited},3,seed,36,B::Limits{},std::nullopt,{oracle_cut,other_cut},terminal);
        REQUIRE(run(oracle,std::uint64_t(i+1)));
        REQUIRE(retained.profile().ml==oracle.profile()->ml);
        auto revised=retained.cut_receipts();
        REQUIRE(std::abs(revised.areas[0]-oracle.section_cut_areas()[0])<1e-9);
        REQUIRE(revised.faces[1]==base.faces[1]&&revised.areas[1]==base.areas[1]);
        REQUIRE(triangles(revised.faces[0])==triangles(oracle.section_cut_faces()[0]));
        REQUIRE((i==1&&revised.areas[0]>base.areas[0])||(i==2&&std::abs(revised.areas[0]-base.areas[0])<1e-9)||(i==3&&revised.areas[0]<base.areas[0]));
        REQUIRE(receipt.reused>receipt.inserted);
        std::cout<<"cut area="<<revised.areas[0]<<" original="<<base.areas[0]<<"\n";
    }
    const auto prev=retained.cut_receipts();
    const auto stale=retained.patch({patch_o,patch_s,4,true,field(patch_o,patch_s,0)},3,{5,2,0},{5,2,0},nullptr,stock,false,true);
    REQUIRE(std::string_view(stale.status)!="PATCHED"&&retained.revision()==4&&prev.faces==retained.cut_receipts().faces);
    const Root bank_o{3,0,1},bank_s{5,5,5};
    const auto bank=field(bank_o,bank_s,2);
    const auto old_curve=retained.profile().ml;
    const auto unsafe=retained.patch({bank_o,bank_s,5,true,bank},3,{4,2,2},{6,2,3},nullptr,stock,false,true);
    std::cout<<"bank edit "<<unsafe.reason<<"\n";
    REQUIRE(std::string_view(unsafe.status)!="PATCHED"&&retained.revision()==4&&old_curve==retained.profile().ml&&prev.faces==retained.cut_receipts().faces);
    std::cout<<"HYD AUTO EDIT MOUTH CORE PASS exact_curve=true exact_area=true exact_faces=true untouched_second_cut=true local_reuse=true stale_atomic=true bank_atomic=true cap="<<retained.profile().ceiling()<<"\n";
    return 0;
}
static int bank_case(){
    const Root origin{-10,-2,-10},size{30,10,30},patch_o{3,-1,-1},patch_s{6,7,7};
    const B::Point seed{.125,.125,.125};
    const B::SectionCut cut{5,0,1,0,2.5,2.5,2};
    const B::SectionCut other_cut{-5,6,-1,0,2.5,2.5,2};
    const auto bytes=field(origin,size,0);
    B start({origin,size,1,true,bytes},3,seed,36,B::Limits{},std::nullopt,{cut,other_cut});
    REQUIRE(run(start,1));
    ImplicitStorageRevision retained(start,true);
    const auto stock=retained.profile().ml.back()*85/100;
    const auto original=retained.cut_receipts();
    // No dry bank within a clipped observation: reject atomically.
    const Root clipped_o{3,-1,-1},clipped_s{6,7,5};
    const auto blocked=retained.patch({clipped_o,clipped_s,2,true,field(clipped_o,clipped_s,3)},3,{4,0,2},{6,4,3},nullptr,stock,false,true,true);
    REQUIRE(std::string_view(blocked.status)!="PATCHED"&&retained.revision()==1&&retained.cut_receipts().faces==original.faces);
    const auto receipt=retained.patch({patch_o,patch_s,2,true,field(patch_o,patch_s,3)},3,{4,0,2},{6,4,3},nullptr,stock,false,true,true);
    std::cout<<"WIDEN "<<receipt.reason<<" banks="<<receipt.banks_widened<<" roots="<<receipt.roots<<" terminals="<<receipt.terminals<<"\n";
    REQUIRE(std::string_view(receipt.status)=="PATCHED");
    REQUIRE(receipt.banks_widened==1);
    REQUIRE(retained.cuts()[0].right>cut.right);
    auto cuts=retained.cuts();
    B oracle({origin,size,2,true,field(origin,size,3)},3,seed,36,B::Limits{},std::nullopt,cuts);
    REQUIRE(run(oracle,2));
    REQUIRE(retained.profile().ml==oracle.profile()->ml);
    REQUIRE(triangles(retained.cut_receipts().faces[0])==triangles(oracle.section_cut_faces()[0]));
    REQUIRE(retained.cut_receipts().faces[1]==original.faces[1]);
    REQUIRE(receipt.reused>receipt.inserted);
    const auto widened=retained.cuts()[0].right;
    const auto restore=retained.patch({patch_o,patch_s,3,true,field(patch_o,patch_s,0)},3,{4,0,2},{6,4,3},nullptr,stock,false,true,true);
    REQUIRE(std::string_view(restore.status)=="PATCHED"&&retained.cuts()[0].right==widened&&restore.banks_widened==0);
    REQUIRE(triangles(retained.cut_receipts().faces[0])==triangles(original.faces[0]));
    REQUIRE(retained.cut_receipts().faces[1]==original.faces[1]);
    std::cout<<"HYD AUTO EDIT BANK CORE PASS widened_m="<<widened<<" exact_curve=true exact_faces=true second_cut_unchanged=true no_dry_bank_atomic=true restored=true\n";
    return 0;
}

static int new_outlet_case(){
    const Root origin{-10,-2,-10},size{30,10,30},patch_o{-3,-2,-6},patch_s{7,8,7};
    const B::Point seed{.125,.125,.125};
    const B::SectionCut cut{5,0,1,0,2.5,2.5,2};
    const B::SectionCut other_cut{-5,6,-1,0,2.5,2.5,2};
    const auto bytes=field(origin,size,0);
    B start({origin,size,1,true,bytes},3,seed,36,B::Limits{},std::nullopt,{cut,other_cut});
    REQUIRE(run(start,1));
    ImplicitStorageRevision retained(start,true);
    const auto stock=retained.profile().ml.back()*85/100;
    const auto old=retained.cut_receipts();
    const auto edited=field(patch_o,patch_s,4);
    const Root lo{-1,0,-3},hi{1,4,-3};
    auto denied=retained.patch({patch_o,patch_s,2,true,edited},3,lo,hi,nullptr,stock,false,true,true);
    REQUIRE(std::string_view(denied.status)!="PATCHED"&&retained.revision()==1);
    auto receipt=retained.patch({patch_o,patch_s,2,true,edited},3,lo,hi,nullptr,stock,false,true,true,true);
    std::cout<<"NEW OUTLET "<<receipt.reason<<" new="<<receipt.new_outlets<<" roots="<<receipt.roots<<" reused="<<receipt.reused<<" terminals="<<receipt.terminals<<"\n";
    REQUIRE(std::string_view(receipt.status)=="PATCHED"&&receipt.new_outlets==1);
    REQUIRE(retained.cuts().size()==3&&retained.cuts()[2].local_face&&retained.cuts()[2].nz==-1);
    const auto next=retained.cut_receipts();
    REQUIRE(next.faces[0]==old.faces[0]&&next.faces[1]==old.faces[1]&&next.areas[2]>0);
    REQUIRE(receipt.reused>0&&receipt.exterior_checked==0);
    B oracle({origin,size,2,true,field(origin,size,4)},3,seed,36,B::Limits{},std::nullopt,retained.cuts());
    REQUIRE(run(oracle,2)&&retained.profile().ml==oracle.profile()->ml);
    REQUIRE(triangles(next.faces[2])==triangles(oracle.section_cut_faces()[2]));
    auto global_cuts=retained.cuts();global_cuts[2].local_face=false;
    B global_oracle({origin,size,2,true,field(origin,size,4)},3,seed,36,B::Limits{},std::nullopt,global_cuts);
    REQUIRE(run(global_oracle,2)&&retained.profile().ml==global_oracle.profile()->ml);
    REQUIRE(std::abs(next.areas[2]-global_oracle.section_cut_areas()[2])<1e-9);
    auto closed=retained.patch({patch_o,patch_s,3,true,field(patch_o,patch_s,0)},3,lo,hi,nullptr,stock,false,true,true,true);
    REQUIRE(std::string_view(closed.status)=="PATCHED"&&retained.cuts().size()==3&&retained.cut_receipts().areas[2]==0);
    auto reopened=retained.patch({patch_o,patch_s,4,true,edited},3,lo,hi,nullptr,stock,false,true,true,true);
    REQUIRE(std::string_view(reopened.status)=="PATCHED"&&retained.cuts().size()==3&&reopened.new_outlets==0&&triangles(retained.cut_receipts().faces[2])==triangles(next.faces[2]));
    std::cout<<"HYD AUTO EDIT NEW OUTLET CORE PASS old_cuts_unchanged=true exact_curve=true exact_faces=true closure_keeps_id=true local_reuse=true\n";
    return 0;
}

int main(){return run_case(std::numeric_limits<double>::quiet_NaN())||run_case(2.22)||run_case(2.22,5.125)||bank_case()||new_outlet_case();}
