#include "clean_hydraulics/implicit_storage_revision.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using B=ImplicitBasin;
using Root=B::Root;
#define REQUIRE(x) do{if(!(x)){std::cerr<<"WET SADDLE FAIL line="<<__LINE__<<" " #x "\n";return 1;}}while(false)
static std::vector<std::uint8_t> samples(Root o,Root s,int depth,bool transpose,double wall=0,bool compression=false){
    std::vector<std::uint8_t> b;
    for(int z=o[2];z<o[2]+s[2];++z)for(int x=o[0];x<o[0]+s[0];++x)for(int y=o[1];y<o[1]+s[1];++y){
        const int u=transpose?z:x,v=transpose?x:z;
        const double h=-.5+double(std::min((u+2)*(u+2),(u-2)*(u-2))+v*v)/4;
        const double d=(y>=-4&&y<=2)?double(depth==-9?4:depth)*std::max(0.,1.-double(std::abs(u+2))/2)*std::max(0.,1.-double(std::abs(v))/3)-
            (depth==-9&&u==0&&std::abs(v)<=1?.5:0.):0.;
        const double bump=compression&&y>=-4&&y<=2&&u==2&&v==0?.125:0.;
        auto raw=static_cast<std::uint16_t>(int(std::lround(64*(y-h+d-bump-((y>=-4&&y<=2&&u==0&&std::abs(v)<=2)?wall:0)))));
        b.push_back(std::uint8_t(raw&255));b.push_back(std::uint8_t(raw>>8));
    }
    return b;
}
static bool run(B& b,std::uint64_t r){
    for(int k=0;k<10000&&b.state()==B::State::Pending;++k)b.advance(r,3,true,512,2000);
    return b.state()==B::State::Ready;
}
static auto canonical(const std::vector<double>& faces){
    std::vector<std::array<double,7>> out;
    for(std::size_t i=0;i<faces.size();i+=7){
        std::array<std::array<double,2>,3> tri{{{faces[i],faces[i+1]},{faces[i+2],faces[i+3]},{faces[i+4],faces[i+5]}}};
        std::sort(tri.begin(),tri.end());out.push_back({tri[0][0],tri[0][1],tri[1][0],tri[1][1],tri[2][0],tri[2][1],faces[i+6]});
    }
    std::sort(out.begin(),out.end());return out;
}
static int focal(bool transpose){
    const Root o{-8,-5,-8},sz{17,10,17};
    const Root po=transpose?Root{-3,-5,-4}:Root{-4,-5,-3},ps=transpose?Root{7,9,5}:Root{5,9,7};
    const Root lo=transpose?Root{-2,-4,-3}:Root{-3,-4,-2},hi=transpose?Root{2,2,-1}:Root{-1,2,2};
    const auto old=samples(o,sz,0,transpose),patch=samples(po,ps,4,transpose),updated=samples(o,sz,4,transpose);
    const B::Point seed=transpose?B::Point{0,-.25,-2}:B::Point{-2,-.25,0};
    B parent({o,sz,0,true,old},3,seed,24);
    REQUIRE(run(parent,0));ImplicitStorageRevision retained(parent,true);
    const auto stock=parent.profile()->ml[std::size_t(10-parent.profile()->floor_ticks)];
    auto r=retained.patch({po,ps,1,true,patch},3,lo,hi,nullptr,stock,true,true,true,true,true);
    std::cerr<<"wet saddle result "<<r.status<<" "<<r.reason<<" old="<<r.old_head<<" new="<<r.new_head<<" sill="<<r.split_sill<<" reused="<<r.reused<<" inserted="<<r.inserted<<"\n";
    REQUIRE(std::string_view(r.status)=="PARTITIONED"&&std::string_view(r.reason)=="WET_SADDLE_CHILDREN");
    REQUIRE(retained.network_children().size()==2&&retained.network_wet_sill()&&std::abs(*retained.network_wet_sill()-.5)<1e-9&&r.reused>0);
    const auto& amounts=retained.network_child_stocks();
    REQUIRE(amounts[0]>0&&amounts[1]>0&&amounts[0]+amounts[1]==stock);
    const auto& children=retained.network_children();
    std::set<std::pair<Root,int>> ids;
    for(std::size_t k=0;k<2;++k){
        const auto& child=children[k];
        const auto& cut=child.cuts().front();
        REQUIRE(cut.local_face&&child.owned_cuts().size()==1);
        B oracle({o,sz,1,true,updated},3,child.anchor(),24,B::Limits{},std::nullopt,{cut});
        REQUIRE(run(oracle,1)&&oracle.profile()->ml==child.profile().ml);
        const auto receipts=child.cut_receipts();
        REQUIRE(receipts.areas[0]>0&&std::abs(receipts.areas[0]-oracle.section_cut_areas()[0])<1e-8);
        REQUIRE(canonical(receipts.faces[0])==canonical(oracle.section_cut_faces()[0]));
        for(const auto& [root,pieces]:child.retained_pieces())for(const auto& piece:pieces)
            REQUIRE(ids.emplace(root,piece.part).second);
        implicit_view::WaterModel water(child,child.profile(),0);
        REQUIRE(water.contains(child.anchor())&&!water.contains(children[1-k].anchor()));
        auto copy=child;
        auto guard=copy.patch({po,ps,2,true,patch},3,lo,hi,nullptr,amounts[k],true,true,true,true,true);
        REQUIRE(std::string_view(guard.reason)=="WET_SADDLE_JOINT_EDIT_REQUIRED"&&copy.revision()==1);
        REQUIRE(std::string_view(copy.disjoint({90,0,90},{91,1,91},2,3).status)=="PATCHED");
    }
    implicit_view::WaterModel a(children[0],children[0].profile(),0),b(children[1],children[1].profile(),0);
    REQUIRE(!a.overlaps(b));
    B oracle({o,sz,1,true,updated},3,children[0].anchor(),24);REQUIRE(run(oracle,1));
    REQUIRE(ids.size()==oracle.settled().size());
    for(const auto& id:oracle.settled())REQUIRE(ids.contains(id));
    // Sequential terrain edits with the existing IDs and current stock.
    // Oracle captures are test-only; the producer receives just the patch.
    auto pair=children;
    const Root qo=transpose?Root{-3,-5,-1}:Root{-1,-5,-3};
    const Root qs=transpose?Root{7,9,3}:Root{3,9,7};
    const Root qlo=transpose?Root{-2,-4,0}:Root{0,-4,-2};
    const Root qhi=transpose?Root{2,2,0}:Root{0,2,2};
    std::uint64_t revision=1;
    std::array<std::int64_t,2> current{amounts[0]+245054,amounts[1]-245054};
    for(double wall:{.25,2.0,-.25,0.0}){
        const auto local=samples(qo,qs,4,transpose,wall);
        const auto full=samples(o,sz,4,transpose,wall);
        ImplicitStorageRevision::Receipt receipt;
        auto next=pair[0].patch_wet_pair(pair[1],{qo,qs,++revision,true,local},3,qlo,qhi,current,receipt);
        std::cerr<<"joint wall="<<wall<<" outcome="<<receipt.status<<" "<<receipt.reason<<" sill="<<receipt.split_sill<<" reused="<<receipt.reused<<"\n";
        REQUIRE(next.size()==2&&std::string_view(receipt.status)=="WET_PAIR_PATCHED"&&receipt.reused>0);
        REQUIRE(pair[0].revision()==revision-1&&pair[1].revision()==revision-1);
        const bool closed=wall==2.0;
        REQUIRE(std::string_view(receipt.reason)==(closed?"WET_SADDLE_CLOSED":"WET_SADDLE_OPEN"));
        if(!closed)REQUIRE(std::abs(receipt.split_sill-(.5+wall))<1e-9);
        for(std::size_t k=0;k<2;++k){
            B oracle_child({o,sz,revision,true,full},3,next[k].anchor(),24,B::Limits{},std::nullopt,{next[k].cuts()[0]});
            REQUIRE(run(oracle_child,revision)&&oracle_child.profile()->ml==next[k].profile().ml);
            REQUIRE(canonical(next[k].cut_receipts().faces[0])==canonical(oracle_child.section_cut_faces()[0]));
            REQUIRE(current[k]<=next[k].profile().ml.back());
        }
        REQUIRE(pair[0].patch_wet_pair(pair[0],{qo,qs,revision,true,local},3,qlo,qhi,current,receipt).empty());
        pair=std::move(next);
    }
    std::cout<<"HYD AUTO WET SADDLE LIFECYCLE CORE PASS transpose="<<transpose<<" exact_curves=true closed_reopened=true stock_preserved=true no_full_capture=true\n";
    std::cout<<"HYD AUTO WET SADDLE CORE PASS transpose="<<transpose<<" stock_ml="<<stock<<" split="<<amounts[0]<<","<<amounts[1]<<" sill="<<r.split_sill<<" exact_curves=true exact_faces=true dry_ownership=true no_full_capture=true joint_edit_guard=true\n";
    return 0;
}
static int displaced_guard(){
    const Root o{-8,-5,-8},sz{17,10,17},po{-4,-5,-3},ps{6,9,7};
    const auto original=samples(o,sz,0,false),raised=samples(po,ps,-9,false);
    B parent({o,sz,0,true,original},3,{-2,-.25,0},24);REQUIRE(run(parent,0));
    ImplicitStorageRevision retained(parent,true);
    const auto prior=retained.profile().ml;
    const auto stock=parent.profile()->ml[std::size_t(10-parent.profile()->floor_ticks)];
    const auto r=retained.patch({po,ps,1,true,raised},3,{-3,-4,-2},{0,2,2},nullptr,stock,true,true,true,true,true);
    std::cerr<<"displaced guard "<<r.reason<<" old="<<r.old_head<<" new="<<r.new_head<<"\n";
    REQUIRE(std::string_view(r.reason)=="WET_SADDLE_DISPLACED_STOCK_UNPROVEN"&&retained.revision()==0&&retained.profile().ml==prior&&retained.network_children().empty());
    std::cout<<"HYD AUTO WET SADDLE DISPLACED GUARD PASS no_partial_commit=true\n";
    return 0;
}
// Simultaneous excavation of the left well and a small interior
// compression of the right well. Allocation must include the displaced
// old water, not scale only the surviving geometric overlaps.
static int interior_displacement(bool transpose){
    const Root o{-8,-5,-8},sz{17,10,17};
    const Root po=transpose?Root{-3,-5,-4}:Root{-4,-5,-3},ps=transpose?Root{7,9,9}:Root{9,9,7};
    const Root lo=transpose?Root{-2,-4,-3}:Root{-3,-4,-2},hi=transpose?Root{2,2,3}:Root{3,2,2};
    const auto original=samples(o,sz,0,transpose);
    const auto local=samples(po,ps,4,transpose,0,true);
    const auto full=samples(o,sz,4,transpose,0,true);
    const B::Point seed=transpose?B::Point{0,-.25,-2}:B::Point{-2,-.25,0};
    B parent({o,sz,0,true,original},3,seed,24);REQUIRE(run(parent,0));
    ImplicitStorageRevision retained(parent,true);
    const auto stock=parent.profile()->ml[std::size_t(10-parent.profile()->floor_ticks)];
    const auto r=retained.patch({po,ps,1,true,local},3,lo,hi,nullptr,stock,true,true,true,true,true);
    std::cerr<<"interior displacement transpose="<<transpose<<" "<<r.status<<" "<<r.reason<<" old="<<r.old_head<<" new="<<r.new_head<<"\n";
    REQUIRE(std::string_view(r.status)=="PARTITIONED"&&retained.network_children().size()==2);
    const auto& shares=retained.network_child_stocks();
    REQUIRE(shares[0]+shares[1]==stock&&std::abs(shares[0]-shares[1])<=1);
    const auto& children=retained.network_children();
    std::int64_t displaced_ml=0;
    for(std::size_t i=0;i<children.size();++i){
        const auto& child=children[i];
        B oracle({o,sz,1,true,full},3,child.anchor(),24,B::Limits{},std::nullopt,child.cuts());
        REQUIRE(run(oracle,1)&&oracle.profile()->ml==child.profile().ml);
        for(const auto j:child.owned_cuts())REQUIRE(canonical(child.cut_receipts().faces[j])==canonical(oracle.section_cut_faces()[j]));
        if(child.anchor()[transpose?2:0]>0){
            // The old right-hand stock is strictly greater than the
            // surviving right-hand volume at the old head, proving that
            // the compressed volume was retained rather than discarded.
            displaced_ml=shares[i]-child.profile().ml[std::size_t(10-child.profile().floor_ticks)];
            REQUIRE(displaced_ml>0);
        }
    }
    REQUIRE(displaced_ml>0);
    std::cout<<"HYD AUTO WET INTERIOR DISPLACEMENT CORE PASS transpose="<<transpose<<" stock_ml="<<stock<<" shares="<<shares[0]<<","<<shares[1]<<" displaced_ml="<<displaced_ml<<" old_ownership=true exact_curves=true no_full_capture=true\n";
    return 0;
}
// Several basins on flat and orthogonal native seams, with irregular
// affine floor slopes and dry inter-seam banks. Patch all wells, not the
// entire retained terrain; compare every child against an independent oracle.
static std::vector<std::uint8_t> multi_samples(Root o,Root s,int depth,bool grid,double wall=0){
    std::vector<std::uint8_t> out;
    for(int z=o[2];z<o[2]+s[2];++z)for(int x=o[0];x<o[0]+s[0];++x)for(int y=o[1];y<o[1]+s[1];++y){
        const int dx=grid?std::min(std::abs(x+2),std::abs(x-2)):std::min({std::abs(x+4),std::abs(x),std::abs(x-4)});
        const int dz=grid?std::min(std::abs(z+2),std::abs(z-2)):std::abs(z);
        const double h=-.5+double(dx*dx+dz*dz)/4;
        const double d=(y>=-4&&y<=2)?double(depth)*std::max(0.,1.-double(dx)/2)*std::max(0.,1.-double(dz)/2):0.;
        const double barrier=y>=-4&&y<=2&&x==(grid?0:-2)&&std::abs(z+(grid?2:0))<=2&&(!grid||z<0)?wall:0.;
        auto raw=static_cast<std::uint16_t>(int(std::lround(64*(y-h+d-barrier))));
        out.push_back(std::uint8_t(raw&255));out.push_back(std::uint8_t(raw>>8));
    }
    return out;
}
static int multi(bool grid){
    const Root o{-9,-5,-9},sz{19,10,19};
    const Root po=grid?Root{-4,-5,-4}:Root{-6,-5,-2};
    const Root ps=grid?Root{9,9,9}:Root{13,9,5};
    const Root lo{po[0]+1,-4,po[2]+1},hi{po[0]+ps[0]-2,2,po[2]+ps[2]-2};
    const auto old=multi_samples(o,sz,0,grid),local=multi_samples(po,ps,8,grid),full=multi_samples(o,sz,8,grid);
    const B::Point seed=grid?B::Point{-2,-.25,-2}:B::Point{-4,-.25,0};
    B parent({o,sz,0,true,old},3,seed,24);REQUIRE(run(parent,0));
    ImplicitStorageRevision r(parent,true);
    const auto stock=parent.profile()->ml[std::size_t(10-parent.profile()->floor_ticks)];
    const auto receipt=r.patch({po,ps,1,true,local},3,lo,hi,nullptr,stock,true,true,true,true,true);
    std::cerr<<"multi grid="<<grid<<" "<<receipt.status<<" "<<receipt.reason<<" children="<<receipt.pool_count<<" old="<<receipt.old_head<<" new="<<receipt.new_head<<"\n";
    REQUIRE(std::string_view(receipt.status)=="PARTITIONED");
    const auto& children=r.network_children();
    REQUIRE(children.size()==(grid?4u:3u)&&r.network_wet_links().size()==(grid?4u:2u));
    REQUIRE(std::accumulate(r.network_child_stocks().begin(),r.network_child_stocks().end(),std::int64_t{0})==stock);
    std::set<std::pair<Root,int>> ids;
    for(const auto& child:children){
        B oracle({o,sz,1,true,full},3,child.anchor(),24,B::Limits{},std::nullopt,child.cuts());
        REQUIRE(run(oracle,1)&&oracle.profile()->ml==child.profile().ml);
        const auto faces=child.cut_receipts();
        for(const auto j:child.owned_cuts())REQUIRE(canonical(faces.faces[j])==canonical(oracle.section_cut_faces()[j]));
        for(const auto& [root,pieces]:child.retained_pieces())for(const auto& p:pieces)REQUIRE(ids.emplace(root,p.part).second);
    }
    B whole({o,sz,1,true,full},3,children[0].anchor(),24);REQUIRE(run(whole,1)&&whole.settled().size()==ids.size());
    auto current=children;
    const auto amounts=r.network_child_stocks();
    const int plane=grid?0:-2,center=grid?-2:0;
    const Root qo{plane-1,-5,center-3},qs{3,9,7};
    const Root qlo{plane,-4,center-2},qhi{plane,2,center+2};
    std::uint64_t epoch=1;
    for(double wall:{2.0,-.25,0.}){
        const auto patch=multi_samples(qo,qs,8,grid,wall);
        const auto oracle_field=multi_samples(o,sz,8,grid,wall);
        ++epoch;
        std::vector<const ImplicitStorageRevision*> siblings;
        for(const auto& child:current)siblings.push_back(&child);
        ImplicitStorageRevision::Receipt edit_receipt;
        std::vector<ImplicitStorageRevision::WetLink> links;
        auto next=current[0].patch_wet_family(siblings,amounts,{qo,qs,epoch,true,patch},3,qlo,qhi,edit_receipt,links);
        std::cerr<<"multi edit grid="<<grid<<" wall="<<wall<<" "<<edit_receipt.status<<" "<<edit_receipt.reason<<" children="<<next.size()<<"\n";
        REQUIRE(next.size()==current.size()&&links.size()==r.network_wet_links().size());
        int closed=0,lowered=0;
        for(const auto& link:links){closed+=link.closed;lowered+=!link.closed&&link.sill<.5-1e-9;}
        REQUIRE(closed==(wall==2.0?1:0)&&lowered==(wall<0?1:0));
        for(std::size_t k=0;k<next.size();++k){
            REQUIRE(current[k].revision()==epoch-1&&next[k].revision()==epoch);
            B oracle({o,sz,epoch,true,oracle_field},3,next[k].anchor(),24,B::Limits{},std::nullopt,next[k].cuts());
            REQUIRE(run(oracle,epoch)&&oracle.profile()->ml==next[k].profile().ml);
            for(const auto j:next[k].owned_cuts())REQUIRE(canonical(next[k].cut_receipts().faces[j])==canonical(oracle.section_cut_faces()[j]));
        }
        // A subset must never revise a family independently.
        siblings.pop_back();
        REQUIRE(current[0].patch_wet_family(siblings,amounts,{qo,qs,epoch,true,patch},3,qlo,qhi,edit_receipt,links).empty());
        current=std::move(next);
    }
    // Re-edit with every reservoir actually submerged at 1.25 m,
    // as used by the Godot common-pool lifecycle (not the low-stock
    // independent fixture). The close must preserve room and exact
    // child controls, allowing a quiet component below the 1.5 m cap.
    std::vector<std::int64_t> submerged;
    std::vector<const ImplicitStorageRevision*> siblings;
    for(const auto& child:current){
        siblings.push_back(&child);
        submerged.push_back(child.profile().ml[std::size_t(20-child.profile().floor_ticks)]);
    }
    const auto sealed=multi_samples(qo,qs,8,grid,2.0);
    ImplicitStorageRevision::Receipt high_receipt;
    std::vector<ImplicitStorageRevision::WetLink> high_links;
    auto high=current[0].patch_wet_family(siblings,submerged,{qo,qs,++epoch,true,sealed},3,qlo,qhi,high_receipt,high_links);
    std::cerr<<"submerged reedit "<<grid<<" "<<high_receipt.status<<" "<<high_receipt.reason<<"\n";
    REQUIRE(high.size()==current.size()&&high_links.size()==r.network_wet_links().size());
    for(std::size_t k=0;k<high.size();++k){
        const auto& p=high[k].profile();
        REQUIRE(submerged[k]<p.ml[std::size_t(23-p.floor_ticks)]);
    }
    std::cout<<"HYD AUTO WET MULTI SUBMERGED CORE PASS grid="<<grid<<" stable_owners=true stock_room=true\n";
    std::cout<<"HYD AUTO WET MULTI LIFECYCLE CORE PASS grid="<<grid<<" selective_close_reopen=true exact_curves=true stock_preserved=true incomplete_family_guard=true\n";
    std::cout<<"HYD AUTO WET MULTI CORE PASS grid="<<grid<<" children="<<children.size()<<" saddles="<<r.network_wet_links().size()<<" stock_ml="<<stock<<" exact_curves=true dry_ownership=true full_capture=false\n";
    return 0;
}
static int wet_outlet(double plane){
    const Root o{-8,-5,-8},sz{17,10,17},po{-4,-5,-3},ps{5,9,7};
    const std::vector<B::SectionCut> cuts{{plane,0,1,0,3,3,.5,false}};
    const auto old=samples(o,sz,0,false),edit=samples(po,ps,4,false),full=samples(o,sz,4,false);
    B parent({o,sz,0,true,old},3,{-2,-.25,0},24,B::Limits{},std::nullopt,cuts);
    REQUIRE(run(parent,0));
    ImplicitStorageRevision retained(parent,true);
    const auto initial=retained.cut_receipts();
    const auto stock=parent.profile()->ml[std::size_t(10-parent.profile()->floor_ticks)];
    const auto receipt=retained.patch({po,ps,1,true,edit},3,{-3,-4,-2},{-1,2,2},nullptr,stock,true,true,true,true,true);
    std::cerr<<"wet external plane="<<plane<<" "<<receipt.status<<" "<<receipt.reason<<" children="<<receipt.pool_count<<"\n";
    REQUIRE(std::string_view(receipt.status)=="PARTITIONED"&&retained.network_children().size()==2);
    const auto& children=retained.network_children();
    const auto& stocks=retained.network_child_stocks();
    REQUIRE(stocks[0]+stocks[1]==stock&&children[0].owned_cuts()==std::vector<std::size_t>{1}&&children[1].owned_cuts()==(std::vector<std::size_t>{0,1}));
    REQUIRE(std::abs(children[1].cut_receipts().areas[0]-initial.areas[0])<1e-8);
    for(const auto& child:children){
        B oracle({o,sz,1,true,full},3,child.anchor(),24,B::Limits{},std::nullopt,child.cuts());
        REQUIRE(run(oracle,1)&&oracle.profile()->ml==child.profile().ml);
        for(const auto j:child.owned_cuts())REQUIRE(canonical(child.cut_receipts().faces[j])==canonical(oracle.section_cut_faces()[j]));
    }
    const Root qo{-1,-5,-3},qs{3,9,7};
    ImplicitStorageRevision::Receipt repaired;
    std::vector<ImplicitStorageRevision::WetLink> links;
    auto current=children;
    std::uint64_t epoch=1;
    for(double wall:{.25,2.0,-.25}){
        const auto local=samples(qo,qs,4,false,wall);
        auto next=current[0].patch_wet_family({&current[0],&current[1]},stocks,{qo,qs,++epoch,true,local},3,{0,-4,-2},{0,2,2},repaired,links);
        REQUIRE(next.size()==2&&links.size()==1&&links[0].closed==(wall==2.0)&&next[1].cut_receipts().areas[0]==children[1].cut_receipts().areas[0]);
        if(!links[0].closed)REQUIRE(std::abs(links[0].sill-(.5+wall))<1e-9);
        current=std::move(next);
    }
    std::cout<<"HYD AUTO WET OUTLET CORE PASS plane="<<plane<<" unique_owner=true joint_reedit=true close_reopen=true exact_outlet=true stock_ml="<<stock<<"\n";
    return 0;
}
// True wet staircase: neither global X nor Z plane is a physical
// separator. The central segment joins the other two at wet corners.
static std::vector<std::uint8_t> bent_samples(Root o,Root s,bool edited,double wall=0,bool grow=false,bool squeeze=false){
    std::vector<std::uint8_t> bytes;
    for(int z=o[2];z<o[2]+s[2];++z)for(int x=o[0];x<o[0]+s[0];++x)for(int y=o[1];y<o[1]+s[1];++y){
        double h=std::max(-.5,2.0*(std::max(std::abs(x),std::abs(z))-4)-.5);
        const bool ridge=(z<=0&&x==0)||(z==0&&x>=0&&x<=2)||(z>=0&&x==2);
        if(ridge)h=std::max(h,.5);
        const double excavation=edited&&x<0&&y>=-5&&y<=2?4.0*std::max(0.0,1.-double(std::abs(x+2))/3)*std::max(0.,1.-double(std::abs(z))/4):0.;
        const double change=x==0&&z>=-3&&z<=-2&&y>=-4&&y<=2?wall:0.;
        const double extra=grow&&x==-5&&z==-2&&y>=-4&&y<=2?1.25:0.;
        const double bump=squeeze&&x==3&&z==-2&&y>=-4&&y<=2?.125:0.;
        const auto raw=static_cast<std::uint16_t>(int(std::lround(64*(y-h+excavation-change+extra-bump))));
        bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
    }
    return bytes;
}
static int bent_family(){
    const Root o{-7,-7,-7},sz{15,12,15};
    const Root po{-6,-6,-5},ps{7,10,11};
    const auto original=bent_samples(o,sz,false),local=bent_samples(po,ps,true),full=bent_samples(o,sz,true);
    B parent({o,sz,0,true,original},3,{-2,-.25,0},24);REQUIRE(run(parent,0));
    ImplicitStorageRevision retained(parent,true);
    const auto stock=parent.profile()->ml[std::size_t(10-parent.profile()->floor_ticks)];
    const auto receipt=retained.patch({po,ps,1,true,local},3,{-5,-5,-4},{-1,2,4},nullptr,stock,true,true,true,true,true);
    std::cerr<<"BENT "<<receipt.status<<" "<<receipt.reason<<" old="<<receipt.old_head<<" new="<<receipt.new_head<<" children="<<receipt.pool_count<<" links="<<retained.network_wet_links().size()<<"\n";
    REQUIRE(std::string_view(receipt.status)=="PARTITIONED"&&retained.network_children().size()==2&&retained.network_wet_links().size()>=3);
    auto current=retained.network_children();
    const auto amounts=retained.network_child_stocks();
    REQUIRE(amounts[0]+amounts[1]==stock);
    std::set<std::pair<Root,int>> owned;
    for(const auto& child:current){
        B oracle({o,sz,1,true,full},3,child.anchor(),24,B::Limits{},std::nullopt,child.cuts());
        REQUIRE(run(oracle,1)&&oracle.profile()->ml==child.profile().ml);
        for(const auto j:child.owned_cuts()){
            REQUIRE(child.cuts()[j].joined_face&&child.cuts()[j].local_face);
            REQUIRE(canonical(child.cut_receipts().faces[j])==canonical(oracle.section_cut_faces()[j]));
        }
        for(const auto& [root,items]:child.retained_pieces())for(const auto& p:items)REQUIRE(owned.emplace(root,p.part).second);
    }
    B oracle_whole({o,sz,1,true,full},3,current[0].anchor(),24);REQUIRE(run(oracle_whole,1)&&oracle_whole.settled().size()==owned.size());
    for(const auto& id:oracle_whole.settled())REQUIRE(owned.contains(id));
    const Root qo{-1,-5,-4},qs{3,9,4};
    std::uint64_t epoch=1;
    const auto base_receipts=current[0].cut_receipts();
    const auto base_cuts=current[0].cuts();
    for(const double wall:{2.0,-.25,0.0}){
        const auto patch=bent_samples(qo,qs,true,wall);
        const auto reference=bent_samples(o,sz,true,wall);
        ImplicitStorageRevision::Receipt revised;
        std::vector<ImplicitStorageRevision::WetLink> links;
        auto next=current[0].patch_wet_family({&current[0],&current[1]},amounts,{qo,qs,++epoch,true,patch},3,{0,-4,-3},{0,2,-2},revised,links);
        std::cerr<<"BENT REEDIT wall="<<wall<<" "<<revised.status<<" "<<revised.reason<<" n="<<next.size()<<"\n";
        REQUIRE(next.size()==2&&links.size()==retained.network_wet_links().size());
        for(const auto& child:next){
            B oracle({o,sz,epoch,true,reference},3,child.anchor(),24,B::Limits{},std::nullopt,child.cuts());
            REQUIRE(run(oracle,epoch)&&oracle.profile()->ml==child.profile().ml);
            for(const auto j:child.owned_cuts())REQUIRE(canonical(child.cut_receipts().faces[j])==canonical(oracle.section_cut_faces()[j]));
        }
        const auto new_receipts=next[0].cut_receipts();
        for(const auto& link:links){
            const auto& c=base_cuts[link.ca];
            const auto before=base_receipts.areas[link.ca],after=new_receipts.areas[link.ca];
            if(c.x==0&&std::abs(c.nx)==1&&c.z<0){
                REQUIRE(wall>0?after<before:wall<0?after>before:std::abs(after-before)<1e-8);
            }else REQUIRE(std::abs(after-before)<1e-8);
        }
        current=std::move(next);
    }
    // A previously dry column grows inside the retained observation.
    // Independent rooted candidates assign it once and preserve the
    // original seam inventory. Compare both owners to full test oracles.
    const Root go{-6,-5,-3},gs{3,9,3};
    for(bool growing:{true,false}){
        const auto patch=bent_samples(go,gs,true,0,growing);
        const auto reference=bent_samples(o,sz,true,0,growing);
        ImplicitStorageRevision::Receipt revised;
        std::vector<ImplicitStorageRevision::WetLink> links;
        auto next=current[0].patch_wet_family({&current[0],&current[1]},amounts,{go,gs,++epoch,true,patch},3,{-5,-4,-2},{-5,2,-2},revised,links);
        std::cerr<<"BENT GROW "<<growing<<" "<<revised.status<<" "<<revised.reason<<"\n";
        REQUIRE(next.size()==2&&links.size()==retained.network_wet_links().size());
        std::set<std::pair<Root,int>> geometry;
        for(const auto& child:next){
            B oracle({o,sz,epoch,true,reference},3,child.anchor(),24,B::Limits{},std::nullopt,child.cuts());
            REQUIRE(run(oracle,epoch)&&oracle.profile()->ml==child.profile().ml);
            for(const auto& [root,items]:child.retained_pieces())for(const auto& p:items)REQUIRE(geometry.emplace(root,p.part).second);
        }
        B whole({o,sz,epoch,true,reference},3,next[0].anchor(),24);REQUIRE(run(whole,epoch)&&whole.settled().size()==geometry.size());
        if(growing)REQUIRE(geometry.size()>owned.size());else REQUIRE(geometry==owned);
        current=std::move(next);
    }
    // The same nonplanar division with a simultaneous interior squeeze.
    // Physical owner share must be identical to the uncompressed case.
    const Root co{-6,-6,-5},cs{11,10,11};
    const auto compressed=bent_samples(co,cs,true,0,false,true);
    const auto compressed_full=bent_samples(o,sz,true,0,false,true);
    ImplicitStorageRevision squeeze_model(parent,true);
    const auto squeezed=squeeze_model.patch({co,cs,1,true,compressed},3,{-5,-5,-4},{3,2,4},nullptr,stock,true,true,true,true,true);
    std::cerr<<"BENT SQUEEZE "<<squeezed.status<<" "<<squeezed.reason<<"\n";
    REQUIRE(std::string_view(squeezed.status)=="PARTITIONED"&&squeeze_model.network_child_stocks()==amounts);
    std::int64_t displacement=0;
    for(std::size_t k=0;k<2;++k){
        const auto& child=squeeze_model.network_children()[k];
        B oracle({o,sz,1,true,compressed_full},3,child.anchor(),24,B::Limits{},std::nullopt,child.cuts());
        REQUIRE(run(oracle,1)&&oracle.profile()->ml==child.profile().ml);
        if(child.anchor()[0]>0)displacement=amounts[k]-child.profile().ml[std::size_t(10-child.profile().floor_ticks)];
    }
    REQUIRE(displacement>0);
    std::cout<<"HYD AUTO WET BENT GROW COMPRESSION CORE PASS exact_new_columns=true restored_geometry=true interior_displaced_ml="<<displacement<<" preserved_stock=true\n";
    std::cout<<"HYD AUTO WET BENT FAMILY CORE PASS children=2 segments="<<retained.network_wet_links().size()<<" stock_ml="<<stock<<" exact_curves=true exhaustive_ownership=true joint_reedit=true no_full_capture=true\n";
    return 0;
}
// A closed contour surrounds the central reservoir. The outside owner
// is an annulus; no intersection of global half-spaces can describe it.
static std::vector<std::uint8_t> contour_samples(Root o,Root s,bool edited,double wall=0){
    std::vector<std::uint8_t> bytes;
    for(int z=o[2];z<o[2]+s[2];++z)for(int x=o[0];x<o[0]+s[0];++x)for(int y=o[1];y<o[1]+s[1];++y){
        const int radius=std::max(std::abs(x),std::abs(z));
        double h=std::max(-.5,2.0*(radius-4)-.5);
        if(radius==2)h=.5;
        const double excavation=edited&&radius<2&&y>=-9&&y<=2?8.0:0.;
        const double change=x==2&&std::abs(z)<=1&&y>=-4&&y<=2?wall:0.;
        const auto raw=static_cast<std::uint16_t>(int(std::lround(64*(y-h+excavation-change))));
        bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
    }
    return bytes;
}
static int contour_family(){
    const Root o{-7,-11,-7},sz{15,16,15},po{-3,-10,-3},ps{7,14,7};
    const auto original=contour_samples(o,sz,false),local=contour_samples(po,ps,true),full=contour_samples(o,sz,true);
    B parent({o,sz,0,true,original},3,{0,-.25,0},24);REQUIRE(run(parent,0));
    ImplicitStorageRevision retained(parent,true);
    const auto stock=parent.profile()->ml[std::size_t(9-parent.profile()->floor_ticks)];
    const auto receipt=retained.patch({po,ps,1,true,local},3,{-2,-9,-2},{2,2,2},nullptr,stock,true,true,true,true,true);
    std::cerr<<"CONTOUR "<<receipt.status<<" "<<receipt.reason<<" old="<<receipt.old_head<<" new="<<receipt.new_head<<" children="<<receipt.pool_count<<" links="<<retained.network_wet_links().size()<<"\n";
    REQUIRE(std::string_view(receipt.status)=="PARTITIONED"&&retained.network_children().size()==2&&retained.network_wet_links().size()==4);
    const auto& current=retained.network_children();
    const auto amounts=retained.network_child_stocks();
    REQUIRE(amounts[0]+amounts[1]==stock);
    std::set<std::pair<Root,int>> geometry;
    for(const auto& child:current){
        B oracle({o,sz,1,true,full},3,child.anchor(),24,B::Limits{},std::nullopt,child.cuts());
        REQUIRE(run(oracle,1)&&oracle.profile()->ml==child.profile().ml);
        for(const auto j:child.owned_cuts())REQUIRE(child.cuts()[j].joined_face&&canonical(child.cut_receipts().faces[j])==canonical(oracle.section_cut_faces()[j]));
        for(const auto& [root,items]:child.retained_pieces())for(const auto& p:items)REQUIRE(geometry.emplace(root,p.part).second);
    }
    B whole({o,sz,1,true,full},3,current[0].anchor(),24);REQUIRE(run(whole,1)&&whole.settled().size()==geometry.size());
    // Verify the annular owner is a single control on all four sides.
    implicit_view::WaterModel inner(current[0],current[0].profile(),0),outer(current[1],current[1].profile(),0);
    REQUIRE(inner.contains({0,-.25,0})&&!outer.contains({0,-.25,0}));
    for(const auto& at:std::array<B::Point,4>{{{-3,0,0},{3,0,0},{0,0,-3},{0,0,3}}})REQUIRE(outer.contains(at)&&!inner.contains(at));
    const Root qo{1,-5,-2},qs{3,9,5};
    const auto patch=contour_samples(qo,qs,true,.25),reference=contour_samples(o,sz,true,.25);
    ImplicitStorageRevision::Receipt changed;
    std::vector<ImplicitStorageRevision::WetLink> links;
    const auto next=current[0].patch_wet_family({&current[0],&current[1]},amounts,{qo,qs,2,true,patch},3,{2,-4,-1},{2,2,1},changed,links);
    std::cerr<<"CONTOUR REEDIT "<<changed.status<<" "<<changed.reason<<"\n";
    REQUIRE(next.size()==2&&links.size()==4);
    for(const auto& child:next){
        B oracle({o,sz,2,true,reference},3,child.anchor(),24,B::Limits{},std::nullopt,child.cuts());
        REQUIRE(run(oracle,2)&&oracle.profile()->ml==child.profile().ml);
        for(const auto j:child.owned_cuts())REQUIRE(canonical(child.cut_receipts().faces[j])==canonical(oracle.section_cut_faces()[j]));
    }
    const auto old_sections=current[0].cut_receipts(),new_sections=next[0].cut_receipts();
    for(const auto& link:links){
        const auto& c=current[0].cuts()[link.ca];
        const double before=old_sections.areas[link.ca],after=new_sections.areas[link.ca];
        if(c.x==2&&std::abs(c.nx)==1)REQUIRE(after<before);
        else REQUIRE(std::abs(after-before)<1e-8);
    }
    std::cout<<"HYD AUTO WET CONTOUR FAMILY CORE PASS children=2 segments=4 stock_ml="<<stock<<" annular_owner=true exact_curves=true joint_reedit=true no_full_capture=true\n";
    return 0;
}
int main(){return focal(false)||focal(true)||displaced_guard()||interior_displacement(false)||interior_displacement(true)||multi(false)||multi(true)||wet_outlet(4.0)||wet_outlet(4.125)||bent_family()||contour_family();}
