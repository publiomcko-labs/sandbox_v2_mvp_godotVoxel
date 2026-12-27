#include "clean_hydraulics/implicit_storage_revision.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using B=ImplicitBasin;
using Root=B::Root;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD STORAGE FAIL line="<<__LINE__<<" "<<#x<<"\n";return 1;}}while(false)
struct Field {
    Root origin,size;std::vector<std::uint8_t> bytes;
    template<class F> Field(Root o,Root s,F f):origin(o),size(s){
        for(int z=o[2];z<o[2]+s[2];++z)for(int x=o[0];x<o[0]+s[0];++x)for(int y=o[1];y<o[1]+s[1];++y){
            const auto v=std::uint16_t(f(x,y,z));bytes.push_back(std::uint8_t(v&255));bytes.push_back(std::uint8_t(v>>8));
        }
    }
    Sdf16Capture read(std::uint64_t rev=0,bool valid=true)const{return {origin,size,rev,valid,bytes};}
};
static bool run(B& b,std::uint64_t rev){for(int i=0;i<10000&&b.state()==B::State::Pending;++i)b.advance(rev,3,true,512,2000);return b.state()==B::State::Ready;}
static double area(const std::vector<B::Point>& p){using namespace implicit_geometry;double a=0;for(std::size_t i=0;i<p.size();i+=3)a+=std::abs(cross(sub(p[i+1],p[i]),sub(p[i+2],p[i]))[1])*.5;return a;}
int main(){
    // Wide sloping natural-like bowl; edit a small area away from the
    // original minimum, with identical outer halo.
    const Root o{-16,-4,-16},s{33,9,33},lo{3,-2,-1},hi{5,1,1},po{2,-3,-2},ps{5,6,5};
    const B::Point seed{0,-1.875,0};
    const auto base=[](int x,int y,int z){return int(std::lround(64.0*(y+2.0-(x*x+z*z)/32.0)));};
    const auto edit=[&](int x,int y,int z,int dose){
        return base(x,y,z)+((x>=lo[0]&&x<=hi[0]&&y>=lo[1]&&y<=hi[1]&&z>=lo[2]&&z<=hi[2])?dose:0);
    };
    const Field f(o,s,base);
    B b(f.read(),3,seed,24);CHECK(run(b,0));ImplicitStorageRevision storage(b);
    const auto prior=storage.profile();const auto old_parts=storage.parts();
    auto patch=[&](int dose,std::uint64_t rev){Field local(po,ps,[&](int x,int y,int z){return edit(x,y,z,dose);});return storage.patch(local.read(rev),3,lo,hi);};
    const auto check_oracle=[&](int dose,std::uint64_t rev){
        Field full(o,s,[&](int x,int y,int z){return edit(x,y,z,dose);});B oracle(full.read(rev),3,seed,24);
        if(!run(oracle,rev)||oracle.profile()->floor_ticks!=storage.profile().floor_ticks||oracle.profile()->ml!=storage.profile().ml)return false;
        implicit_view::WaterModel model(oracle,*oracle.profile());
        for(double h:{-0.5,0.0,0.5,1.25,1.5}){
            const auto a=storage.section(h),c=model.water(h);
            if(!a||!c||std::abs(area(*a)-area(*c))>1e-8)return false;
        }
        return true;
    };
    const auto excavate=patch(32,1);std::cerr<<"excavate: "<<excavate.reason<<" roots="<<excavate.roots<<" terminals="<<excavate.terminals<<"\n";
    CHECK(std::string_view(excavate.status)=="PATCHED"&&excavate.new_ml>excavate.old_ml&&excavate.reused>old_parts/2&&check_oracle(32,1));
    const auto deposit=patch(-20,2);std::cerr<<"deposit: "<<deposit.reason<<"\n";
    CHECK(std::string_view(deposit.status)=="PATCHED"&&deposit.new_ml<prior.ml.back()&&check_oracle(-20,2));
    const auto snapshot=storage.profile();
    const auto disjoint=storage.disjoint({100,0,100},{102,2,102},3,3);
    CHECK(std::string_view(disjoint.reason)=="DISJOINT_REUSED"&&disjoint.roots==0&&storage.profile().ml==snapshot.ml);
    CHECK(std::string_view(storage.disjoint({100,0,100},{102,2,102},5,3).reason)=="EPOCH_GAP");
    Field unknown(po,ps,base);CHECK(std::string_view(storage.patch(unknown.read(4,false),3,lo,hi).reason)=="UNKNOWN_CAPTURE");
    CHECK(std::string_view(storage.patch(unknown.read(4),4,lo,hi).reason)=="EPOCH_GAP");
    auto halo=unknown;halo.bytes[0]^=1;
    CHECK(std::string_view(storage.patch(halo.read(4),3,lo,hi).reason)=="INTERNAL_HALO_CHANGED");
    CHECK(storage.revision()==3&&storage.profile().ml==snapshot.ml);
    // A changed sample inside a wider capture but outside the committed
    // edit bounds is still rejected and identifies the actual sample.
    Field outside({1,-3,-2},{6,6,5},[&](int x,int y,int z){
        return edit(x,y,z,-20)+(x==2&&y==0&&z==0?1:0);
    });
    const auto unexpected=storage.patch(outside.read(4),3,lo,hi);
    CHECK(std::string_view(unexpected.reason)=="OUTSIDE_DECLARED_EDIT_BOUNDS"&&unexpected.sample_known&&unexpected.sample==(Root{2,0,0})&&unexpected.raw_after==unexpected.raw_before+1&&storage.revision()==3);
    // A solid plug crossing a narrow tunnel changes boundary terminal
    // connectivity and must not publish a partial reservoir or lose stock.
    const auto tunnel=[](int x,int y,int z){return (x>=-5&&x<=5&&y==0&&z==0)?64:-64;};
    Field t({-8,-3,-3},{17,7,7},tunnel);B channel(t.read(),3,{-4.0,0.0,0.0},16);CHECK(run(channel,0));
    ImplicitStorageRevision narrow(channel);
    Field plug({-2,-2,-2},{5,5,5},[&](int x,int y,int z){return x==0&&y==0&&z==0?-64:tunnel(x,y,z);});
    const auto refused=narrow.patch(plug.read(1),3,{0,0,0},{0,0,0});
    CHECK(std::string_view(refused.reason)=="TOPOLOGY_RECONCILE"&&narrow.revision()==0&&narrow.profile().ml==channel.profile()->ml);
    // A real brush's padded bounds can extend above the original cap
    // capture. Changed top-face samples do not create a hydraulic exit.
    ImplicitStorageRevision clipped(b);
    const Root clo{3,-2,-1},chi{5,6,1},cpo{2,-3,-2},cps{5,8,5};
    const auto carve=[&](int x,int y,int z){
        return base(x,y,z)+((x>=clo[0]&&x<=chi[0]&&y>=clo[1]&&y<=chi[1]&&z>=clo[2]&&z<=chi[2])?32:0);
    };
    Field clip_patch(cpo,cps,carve),clip_full(o,s,carve);
    const auto cr=clipped.patch(clip_patch.read(1),3,clo,chi);
    std::cerr<<"clip: "<<cr.reason<<" samples="<<cr.retained_boundary_samples<<" roots="<<cr.roots<<"\n";
    B clip_oracle(clip_full.read(1),3,seed,24);
    CHECK(std::string_view(cr.status)=="PATCHED"&&cr.retained_boundary_samples>0&&cr.reused>0&&run(clip_oracle,1)&&clip_oracle.profile()->ml==clipped.profile().ml);
    implicit_view::WaterModel clip_model(clip_oracle,*clip_oracle.profile());
    for(double h:{-0.5,0.0,0.5,1.25,1.5}){
        const auto a=clipped.section(h),c=clip_model.water(h);
        CHECK(a&&c&&std::abs(area(*a)-area(*c))<1e-8);
    }
    // A new opening to unobserved terrain is not a closed envelope.
    ImplicitStorageRevision open_edge(channel);
    Field breach({4,-2,-2},{5,5,5},[&](int x,int y,int z){return x>=6&&y==0&&z==0?64:tunnel(x,y,z);});
    const auto br=open_edge.patch(breach.read(1),3,{5,-1,-1},{9,1,1});
    std::cerr<<"breach: "<<br.reason<<" samples="<<br.retained_boundary_samples<<"\n";
    CHECK(std::string_view(br.reason)=="RETAINED_BOUNDARY_OPEN_BELOW_CAP"&&open_edge.revision()==0&&open_edge.profile().ml==channel.profile()->ml);
    std::cout<<"HYD STORAGE CLIPPED BOUNDARY CORE PASS changed="<<cr.changed_samples<<" boundary="<<cr.retained_boundary_samples<<" exact_oracle=true surface=true open_rejected=true\n";
    std::cout<<"HYD STORAGE REVISION CORE PASS base_ml="<<prior.ml.back()<<" excavated_ml="<<excavate.new_ml<<" deposited_ml="<<deposit.new_ml<<" dirty_roots="<<excavate.roots<<" reused_parts="<<excavate.reused<<" original_parts="<<old_parts<<" exact_oracle=true surface=true topology_rejected=true stale=true disjoint=true\n";
}
