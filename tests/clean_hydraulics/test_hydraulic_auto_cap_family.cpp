#include "clean_hydraulics/implicit_storage_revision.hpp"
#include "clean_hydraulics/implicit_basin_view.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using B=ImplicitBasin;
using R=ImplicitStorageRevision;
using Root=B::Root;
#define REQUIRE(x) do{if(!(x)){std::cerr<<"CAP FAMILY FAIL line="<<__LINE__<<" " #x "\n";return 1;}}while(false)
static std::vector<std::uint8_t> samples(Root o,Root s,unsigned walls,bool deep=false,bool outlets=false){
    std::vector<std::uint8_t> out;
    for(int z=o[2];z<o[2]+s[2];++z)for(int x=o[0];x<o[0]+s[0];++x)for(int y=o[1];y<o[1]+s[1];++y){
        double h=5;
        if(std::abs(x)<=8&&std::abs(z)<=2)h=0;
        if(outlets&&std::abs(x)>=9&&std::abs(x)<=11&&std::abs(z)<=1)h=std::abs(x)==9?1.0:0.0;
        for(int k=0;k<3;++k)if(x==4*(k-1)&&std::abs(z)<=2)h=(walls&(1u<<k))&&y>=-1&&y<=4?3.0:.5;
        if(deep&&x==-6&&z==0&&y>=-4&&y<=1)h-=2.5;
        const auto raw=static_cast<std::uint16_t>(int(std::lround(64*(double(y)-h))));
        out.push_back(std::uint8_t(raw&255));out.push_back(std::uint8_t(raw>>8));
    }
    return out;
}
static bool run(B& b,std::uint64_t r){
    for(int i=0;i<10000&&b.state()==B::State::Pending;++i)b.advance(r,3,true,512,2000);
    return b.state()==B::State::Ready;
}
static bool oracle(const std::vector<R>& children,const Root& o,const Root& sz,std::uint64_t rev,unsigned walls,bool deep=false){
    std::set<std::pair<Root,int>> owned;
    for(const auto& child:children){
        B ref({o,sz,rev,true,samples(o,sz,walls,deep)},3,child.anchor(),36);
        if(!run(ref,rev))return false;
        const auto reference=ref.profile();
        if(!reference||child.profile().floor_ticks!=reference->floor_ticks||child.profile().ceiling_ticks!=reference->ceiling_ticks||child.parts()!=ref.settled().size())return false;
        if(child.profile().ml!=reference->ml){
            for(std::size_t i=0;i<std::min(child.profile().ml.size(),reference->ml.size());++i)
                if(child.profile().ml[i]!=reference->ml[i])
                    std::cerr<<"CAP FAMILY CURVE MISMATCH tick="<<reference->floor_ticks+std::int64_t(i)<<" retained_ml="<<child.profile().ml[i]<<" reference_ml="<<reference->ml[i]<<"\n";
            return false;
        }
        for(const auto& [root,parts]:child.retained_pieces())for(const auto& p:parts)
            if(!owned.emplace(root,p.part).second||std::find(ref.settled().begin(),ref.settled().end(),std::pair{root,p.part})==ref.settled().end())return false;
    }
    return true;
}

static int outlet_family(double plane){
    const Root o{-13,-2,-5},sz{27,9,11};
    const std::vector<B::SectionCut> cuts{{-plane,0,-1,0,2.5,2.5,.5},{plane,0,1,0,2.5,2.5,.5}};
    const auto bytes=samples(o,sz,0,false,true);
    B base({o,sz,0,true,bytes},3,{-6,.25,0},36,B::Limits{},std::nullopt,cuts);
    REQUIRE(run(base,0));
    R parent(base,true);
    const auto stock=base.profile()->ml[std::size_t(25-base.profile()->floor_ticks)];
    const auto original=parent.cut_receipts();
    const Root po{-1,-2,-3},ps{7,8,7};
    const auto split=parent.patch({po,ps,1,true,samples(po,ps,6,false,true)},3,{0,-1,-2},{4,4,2},nullptr,stock,true,true,true,true,true);
    std::cerr<<"CUT INITIAL "<<split.status<<" "<<split.reason<<"\n";
    REQUIRE(std::string_view(split.status)=="PARTITIONED"&&parent.network_children().size()==3);
    auto current=parent.network_children();auto amounts=parent.network_child_stocks();
    auto oracle_cuts=[&](const std::vector<R>& result,std::uint64_t rev,unsigned walls){
        std::set<std::pair<Root,int>> owners;
        std::set<std::size_t> apertures;
        for(const auto& c:result){
            const auto field=samples(o,sz,walls,false,true);
            B ref({o,sz,rev,true,field},3,c.anchor(),36,B::Limits{},std::nullopt,cuts);
            if(!run(ref,rev)||c.profile().ml!=ref.profile()->ml||c.parts()!=ref.settled().size())return false;
            for(const auto& [root,parts]:c.retained_pieces())for(const auto& q:parts)
                if(!owners.emplace(root,q.part).second||std::find(ref.settled().begin(),ref.settled().end(),std::pair{root,q.part})==ref.settled().end())return false;
            const auto receipt=c.cut_receipts();
            for(const auto j:c.owned_cuts()){
                if(!apertures.insert(j).second||std::abs(receipt.areas[j]-original.areas[j])>1e-8||receipt.faces[j].size()!=ref.section_cut_faces()[j].size())return false;
                // Compare triangle coordinates and activation to independent fresh geometry.
                auto triangles=[](const std::vector<double>& f){
                    std::vector<std::array<double,7>> t;
                    for(std::size_t k=0;k<f.size();k+=7){
                        std::array<std::array<double,2>,3> v{{{f[k],f[k+1]},{f[k+2],f[k+3]},{f[k+4],f[k+5]}}};
                        std::sort(v.begin(),v.end());t.push_back({v[0][0],v[0][1],v[1][0],v[1][1],v[2][0],v[2][1],f[k+6]});
                    }
                    std::sort(t.begin(),t.end());return t;
                };
                if(triangles(receipt.faces[j])!=triangles(ref.section_cut_faces()[j]))return false;
            }
        }
        return apertures.size()==2;
    };
    REQUIRE(oracle_cuts(current,1,6));
    std::uint64_t rev=1;
    amounts[0]+=1000;amounts.back()-=500;
    const auto total=std::accumulate(amounts.begin(),amounts.end(),std::int64_t{0});
    auto edit=[&](int x,unsigned walls,std::size_t count){
        const Root a{x-1,-2,-3},ss{3,8,7};
        const auto field=samples(a,ss,walls,false,true);
        std::vector<const R*> siblings;for(const auto& c:current)siblings.push_back(&c);
        R::Receipt r;
        auto next=current[0].reconcile_cap_family(siblings,amounts,{a,ss,rev+1,true,field},3,{x,-1,-2},{x,4,2},r);
        std::cerr<<"CUT FAMILY x="<<x<<" "<<r.status<<" "<<r.reason<<" count="<<next.models.size()<<"\n";
        if(next.models.size()!=count||!oracle_cuts(next.models,rev+1,walls)||std::accumulate(next.stocks.begin(),next.stocks.end(),std::int64_t{0})!=total)return false;
        current=std::move(next.models);amounts=std::move(next.stocks);++rev;return true;
    };
    REQUIRE(edit(-4,7,4));
    // Two independent unions in ONE revision, with both external cut
    // receipts preserved and the sealed center remaining independent.
    {
        const Root a{-5,-2,-3},ss{11,8,7};
        const auto simultaneous=samples(a,ss,2,false,true);
        std::vector<const R*> family;for(const auto& c:current)family.push_back(&c);
        R::Receipt r;
        const auto next=current[0].reconcile_cap_family(family,amounts,{a,ss,rev+1,true,simultaneous},3,{-4,-1,-2},{4,4,2},r);
        REQUIRE(next.models.size()==2&&next.parents[0].size()==2&&next.parents[1].size()==2);
        REQUIRE(oracle_cuts(next.models,rev+1,2));
        for(std::size_t i=0;i<2;++i){
            REQUIRE(next.models[i].owned_cuts().size()==1);
            std::int64_t sum=0;for(const auto j:next.parents[i])sum+=amounts[j];
            REQUIRE(sum==next.stocks[i]);
        }
    }
    // A footprint touching an external aperture cannot be mistaken for
    // unchanged-cut topology. Neither its stock nor owner may publish.
    const Root touch_o{7,-2,-3},touch_s{5,8,7};const auto touch=samples(touch_o,touch_s,7,false,true);
    std::vector<const R*> siblings;for(const auto& c:current)siblings.push_back(&c);
    R::Receipt guard;
    REQUIRE(current[0].reconcile_cap_family(siblings,amounts,{touch_o,touch_s,rev+1,true,touch},3,{8,-1,-2},{10,4,2},guard).models.empty());
    REQUIRE(std::string_view(guard.reason)=="CAP_FAMILY_CUT_TOUCHED");
    REQUIRE(edit(4,3,3));
    REQUIRE(edit(-4,2,2));
    REQUIRE(edit(0,0,1));
    REQUIRE(current[0].owned_cuts().size()==2);
    std::cout<<"HYD AUTO CAP FAMILY OUTLET CORE PASS plane="<<plane<<" stock_ml="<<total<<" nested_split=true partial_rejoin=true full_rejoin=true unique_apertures=true exact_curves=true exact_faces=true parallel_rejoins=true cut_edit_guard=true conserved=true\n";
    return 0;
}

int main(){
    // Same half-mL publication on double (MSVC) and extended precision.
    // Values outside the roundoff band still round normally; no allowed
    // difference between retained and independently discovered curves.
    REQUIRE(implicit_volume_ml((227812.5L-1e-9L)/1000000.0L)==227813);
    REQUIRE(implicit_volume_ml((415937.5L+1e-9L)/1000000.0L)==415938);
    REQUIRE(implicit_volume_ml(227812.49L/1000000.0L)==227812);
    REQUIRE(implicit_volume_ml(227812.51L/1000000.0L)==227813);
    std::cout<<"HYD IMPLICIT CAPACITY ROUNDING GUARDS PASS half_up=true outside_roundoff_band=true\n";
    Root o{-11,-2,-5},sz{23,9,11};
    B base({o,sz,0,true,samples(o,sz,0)},3,{-6,.25,0},36);REQUIRE(run(base,0));
    R parent(base,true);
    const auto initial=base.profile()->ml[std::size_t(24-base.profile()->floor_ticks)];
    const Root po{-1,-2,-3},ps{7,8,7};
    const auto split=parent.patch({po,ps,1,true,samples(po,ps,6)},3,{0,-1,-2},{4,4,2},nullptr,initial,true,true,true,true,true);
    std::cerr<<"INITIAL "<<split.status<<" "<<split.reason<<" children="<<parent.network_children().size()<<"\n";
    REQUIRE(std::string_view(split.status)=="PARTITIONED"&&parent.network_children().size()==3);
    auto current=parent.network_children();auto stock=parent.network_child_stocks();
    REQUIRE(oracle(current,o,sz,1,6));
    stock[0]+=12345;stock[1]-=2345;
    const auto total=std::accumulate(stock.begin(),stock.end(),std::int64_t{0});
    std::uint64_t rev=1;unsigned walls=6;bool deep=false;
    auto edit=[&](int x,unsigned next_walls,std::size_t expected,std::size_t merges,std::size_t splits)->bool{
        const Root a{x-1,-2,-3},s{3,8,7};
        std::vector<const R*> refs;for(const auto& c:current)refs.push_back(&c);
        R::Receipt proof;
        auto next=current.front().reconcile_cap_family(refs,stock,{a,s,rev+1,true,samples(a,s,next_walls,deep)},3,{x,-1,-2},{x,4,2},proof);
        std::cerr<<"FAMILY x="<<x<<" "<<proof.status<<" "<<proof.reason<<" count="<<next.models.size()<<"\n";
        if(next.models.size()!=expected||proof.reused==0||!oracle(next.models,o,sz,rev+1,next_walls,deep))return false;
        if(std::accumulate(next.stocks.begin(),next.stocks.end(),std::int64_t{0})!=total)return false;
        std::vector<int> usage(stock.size(),0);std::vector<std::int64_t> inherited(stock.size(),0);
        std::size_t joined=0,divided=0;
        for(std::size_t k=0;k<next.parents.size();++k){
            const auto& p=next.parents[k];if(p.size()>1){++joined;std::int64_t sum=0;for(auto i:p){++usage[i];sum+=stock[i];}if(sum!=next.stocks[k])return false;}
            else{++usage[p[0]];inherited[p[0]]+=next.stocks[k];}
        }
        for(std::size_t i=0;i<usage.size();++i){if(usage[i]>1)++divided;if(inherited[i]&&inherited[i]!=stock[i])return false;}
        if(joined!=merges||divided!=splits)return false;
        for(const auto& c:current)if(c.revision()!=rev)return false;
        current=std::move(next.models);stock=std::move(next.stocks);++rev;walls=next_walls;return true;
    };
    // Missing sibling and duplicate sibling cannot authorize any subset.
    R::Receipt guard;const auto short_samples=samples({-5,-2,-3},{3,8,7},7);const auto short_capture=Sdf16Capture{{-5,-2,-3},{3,8,7},2,true,short_samples};
    REQUIRE(current[0].reconcile_cap_family({&current[0],&current[1]},{stock[0],stock[1]},short_capture,3,{-4,-1,-2},{-4,4,2},guard).models.empty());
    REQUIRE(current[0].reconcile_cap_family({&current[0],&current[1],&current[1]},stock,short_capture,3,{-4,-1,-2},{-4,4,2},guard).models.empty());
    REQUIRE(edit(-4,7,4,0,1));
    // Extend the actual lower observation only where newly connected
    // free terrain crosses the old floor. The new shared slab is checked
    // against the old seam and the local patch for every independent owner.
    const Root go{-7,-5,-1},gs{3,8,3},so{-11,-5,-5},ss{23,4,11};
    const auto local_bytes=samples(go,gs,walls,true),slab_data=samples(so,ss,walls,true);
    const Sdf16Capture lower{go,gs,rev+1,true,local_bytes};
    const Sdf16Capture slab{so,ss,rev+1,true,slab_data};
    std::vector<const R*> refs;for(const auto& c:current)refs.push_back(&c);
    R::Receipt growth;
    const Root io{-8,-2,-2},is{5,5,5};
    const auto initial_patch=samples(io,is,walls,true);
    REQUIRE(current.front().reconcile_cap_family(refs,stock,{io,is,rev+1,true,initial_patch},3,{-7,-4,-1},{-5,1,1},growth).models.empty());
    std::cerr<<"LOWER FRONTIER "<<growth.reason<<" frontier="<<growth.frontier_known<<" y="<<growth.frontier[1]<<"\n";
    REQUIRE(growth.frontier_known&&growth.frontier[1]<o[1]);
    auto missing=current.front().reconcile_cap_family(refs,stock,lower,3,{-6,-4,0},{-6,1,0},growth);
    std::cerr<<"MISSING SLAB "<<growth.reason<<" frontier="<<growth.frontier_known<<" sample="<<growth.sample_known<<" at="<<growth.sample[0]<<","<<growth.sample[1]<<","<<growth.sample[2]<<" axis="<<growth.axis<<" raw="<<growth.raw_before<<","<<growth.raw_after<<"\n";
    REQUIRE(missing.models.empty()&&std::string_view(growth.reason)=="LOWER_ENVELOPE_SLAB_REQUIRED");
    auto corrupted=slab_data; // Change the retained seam, not an unconstrained new sample.
    const std::size_t seam=2*std::size_t(ss[1]-1);
    corrupted[seam]^=1;
    const Sdf16Capture invalid_slab{so,ss,rev+1,true,corrupted};
    REQUIRE(current.front().reconcile_cap_family(refs,stock,lower,3,{-6,-4,0},{-6,1,0},growth,&invalid_slab).models.empty());
    auto expanded=current.front().reconcile_cap_family(refs,stock,lower,3,{-6,-4,0},{-6,1,0},growth,&slab);
    std::cerr<<"GROWTH "<<growth.status<<" "<<growth.reason<<" count="<<expanded.models.size()<<"\n";
    REQUIRE(expanded.models.size()==4&&expanded.stocks==stock);
    o[1]=-5;sz[1]+=3;deep=true;++rev;
    REQUIRE(oracle(expanded.models,o,sz,rev,walls,deep));
    bool deep_curve=false;
    for(const auto& model:expanded.models){
        const auto& p=model.profile();
        if(p.floor_ticks!=-40)continue;
        REQUIRE(p.ml[18]==227813&&p.ml[22]==415938);
        deep_curve=true;
    }
    REQUIRE(deep_curve);
    current=std::move(expanded.models);

    // Concurrent openings of the outer two seams produce two separate
    // connected unions; the unopened center wall is not a common pool.
    {
        std::vector<const R*> siblings;for(const auto& child:current)siblings.push_back(&child);
        const Root a{-5,-2,-3},s{11,8,7};const auto update=samples(a,s,2,deep);
        R::Receipt proof;
        auto simultaneous=current.front().reconcile_cap_family(siblings,stock,{a,s,rev+1,true,update},3,{-4,-1,-2},{4,4,2},proof);
        REQUIRE(simultaneous.models.size()==2&&simultaneous.parents[0].size()==2&&simultaneous.parents[1].size()==2);
        REQUIRE(oracle(simultaneous.models,o,sz,rev+1,2,deep));
        for(std::size_t k=0;k<simultaneous.models.size();++k){
            std::int64_t sum=0;for(const auto index:simultaneous.parents[k])sum+=stock[index];
            REQUIRE(sum==simultaneous.stocks[k]);
        }
    }
    {
        std::vector<const R*> siblings;for(const auto& child:current)siblings.push_back(&child);
        auto low=stock;
        for(std::size_t i=0;i<current.size();++i)if(current[i].anchor()[0]>0)low[i]=5;
        const Root a{3,-2,-3},s{3,8,7};const auto update=samples(a,s,3,deep);
        R::Receipt rejected;
        REQUIRE(current.front().reconcile_cap_family(siblings,low,{a,s,rev+1,true,update},3,{4,-1,-2},{4,4,2},rejected).models.empty());
    }
    REQUIRE(edit(4,3,3,1,0));
    REQUIRE(edit(-4,2,2,1,0));
    REQUIRE(edit(0,0,1,1,0));
    REQUIRE(walls==0&&current.size()==1);
    std::cout<<"HYD AUTO CAP FAMILY CORE PASS stock_ml="<<total<<" nested_split=true lower_extension=true partial_rejoin=true independent_rejoins=true parallel_rejoins=true full_rejoin=true exact_curves=true lineage_guard=true low_saddle_guard=true slab_guard=true current_stocks=true no_full_capture=true\n";
    if(outlet_family(9.0)||outlet_family(9.125))return 1;
    return 0;
}
