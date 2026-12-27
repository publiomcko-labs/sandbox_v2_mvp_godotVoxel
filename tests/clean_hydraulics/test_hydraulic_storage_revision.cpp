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
    CHECK(std::string_view(refused.reason)=="SPLIT_REQUIRES_STOCK_PARTITION"&&narrow.revision()==0&&narrow.profile().ml==channel.profile()->ml);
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
    CHECK(std::string_view(br.reason)=="NEW_OUTLET_OR_UNOBSERVED_ENVELOPE"&&br.frontier_known&&open_edge.revision()==0&&open_edge.profile().ml==channel.profile()->ml);
    // A lower interior route is cut but an unchanged exterior detour
    // keeps both sides connected. Local boundary equivalence fails; exact
    // rooted reconciliation updates affected activation labels rather
    // than rebuilding the rest of the reservoir.
    const Root ro{-8,-3,-4},rs{17,7,11},rp{-2,-2,-2},rz{5,5,5};
    const B::Point rseed{-4.0,-0.125,0.0};
    const auto ring=[](int x,int y,int z){
        if(y!=0||x<-5||x>5)return -64;
        if(z==0)return 64;
        if(z==3||(std::abs(x)==4&&z>0&&z<3))return 16;
        return -64;
    };
    const auto ring_edit=[&](int x,int y,int z,bool closed){return closed&&x==0&&y==0&&z==0?-64:ring(x,y,z);};
    Field rf(ro,rs,ring);B rb(rf.read(),3,rseed,16);CHECK(run(rb,0));
    ImplicitStorageRevision reconcile(rb);
    const auto exact_ring=[&](bool closed,std::uint64_t rev){
        Field full(ro,rs,[&](int x,int y,int z){return ring_edit(x,y,z,closed);});B oracle(full.read(rev),3,rseed,16);
        if(!run(oracle,rev)){std::cerr<<"oracle status "<<int(oracle.state())<<"\n";return false;}
        if(oracle.profile()->floor_ticks!=reconcile.profile().floor_ticks||oracle.profile()->ml!=reconcile.profile().ml){
            std::cerr<<"oracle curve floor "<<oracle.profile()->floor_ticks<<" "<<reconcile.profile().floor_ticks<<" last "<<oracle.profile()->ml.back()<<" "<<reconcile.profile().ml.back()<<"\n";
            for(std::size_t i=0;i<std::min(oracle.profile()->ml.size(),reconcile.profile().ml.size());++i)if(oracle.profile()->ml[i]!=reconcile.profile().ml[i])std::cerr<<"tick "<<i<<" "<<oracle.profile()->ml[i]<<" "<<reconcile.profile().ml[i]<<"\n";
            return false;
        }
        implicit_view::WaterModel model(oracle,*oracle.profile());
        for(double h:{-0.25,0.0,0.25,0.75,1.0}){
            const auto a=reconcile.section(h),c=model.water(h);
            if(!a||!c||std::abs(area(*a)-area(*c))>1e-8){std::cerr<<"area at "<<h<<" "<<bool(a)<<" "<<bool(c)<<" "<<(a?area(*a):0)<<" "<<(c?area(*c):0)<<"\n";return false;}
        }
        return true;
    };
    std::size_t relabelled=0;
    for(std::uint64_t rev=1;rev<=4;++rev){
        Field local(rp,rz,[&](int x,int y,int z){return ring_edit(x,y,z,rev%2==1);});
        const auto rr=reconcile.patch(local.read(rev),3,{0,0,0},{0,0,0});
        std::cerr<<"ring "<<rev<<": "<<rr.reason<<" checked="<<rr.exterior_checked<<" relabelled="<<rr.exterior_relabelled<<" reused="<<rr.reused<<"\n";
        CHECK(std::string_view(rr.reason)=="LOCAL_ROOTED_RECONCILE"&&rr.reused>0&&rr.exterior_checked>0&&exact_ring(rev%2==1,rev));
        relabelled+=rr.exterior_relabelled;
    }
    CHECK(relabelled>0&&reconcile.profile().ml==rb.profile()->ml);
    // Also cover the owner-like case where the original Scout seed is
    // inside the second brush's analysis box. It stays anchored and must
    // be the only source of the exact connectivity solve.
    const B::Point inside_seed{0.0,-0.125,0.0};
    B inside_basin(rf.read(),3,inside_seed,16);CHECK(run(inside_basin,0));
    ImplicitStorageRevision inside_edit(inside_basin);
    const auto offset_cut=[&](int x,int y,int z){return x==2&&y==0&&z==0?-64:ring(x,y,z);};
    Field inner_patch({-1,-2,-2},{5,5,5},offset_cut),inner_full(ro,rs,offset_cut);
    B inner_oracle(inner_full.read(1),3,inside_seed,16);
    const auto ir=inside_edit.patch(inner_patch.read(1),3,{2,0,0},{2,0,0});
    std::cerr<<"seed inside: "<<ir.reason<<" exterior="<<ir.exterior_checked<<"\n";
    CHECK(std::string_view(ir.reason)=="LOCAL_ROOTED_RECONCILE"&&run(inner_oracle,1)&&inside_edit.profile().ml==inner_oracle.profile()->ml);
    ImplicitStorageRevision seed_guard(inside_basin);
    Field blocked_seed(rp,rz,[&](int x,int y,int z){return ring_edit(x,y,z,true);});
    CHECK(std::string_view(seed_guard.patch(blocked_seed.read(1),3,{0,0,0},{0,0,0}).reason)=="SEED_BLOCKED_REQUIRES_RELOCATION"&&seed_guard.revision()==0);
    // Newly connected previously dry space beyond the local frontier must
    // request a bounded extension, not silently truncate the new volume.
    const auto divided=[&](int x,int y,int z){return x==0&&y==0&&z==0?-64:tunnel(x,y,z);};
    Field df({-8,-3,-3},{17,7,7},divided);B db(df.read(),3,{-4.0,0.0,0.0},16);CHECK(run(db,0));
    ImplicitStorageRevision growing(db);
    Field join(rp,rz,tunnel);
    const auto need=growing.patch(join.read(1),3,{0,0,0},{0,0,0});
    std::cerr<<"new frontier: "<<need.reason<<" known="<<need.frontier_known<<"\n";
    CHECK(std::string_view(need.reason)=="RECONCILE_EXPAND"&&need.frontier_known&&growing.revision()==0);
    Field expanded({-2,-2,-2},{10,5,5},tunnel);
    const auto enlarged=growing.patch(expanded.read(1),3,{0,0,0},{0,0,0});
    std::cerr<<"expanded: "<<enlarged.reason<<" newly_connected="<<enlarged.newly_connected<<"\n";
    CHECK(std::string_view(enlarged.status)=="PATCHED"&&enlarged.newly_connected>0&&enlarged.reused>0&&growing.profile().ml==channel.profile()->ml);
    // Reproduce the driver's point edit and directional one-round
    // expansion schedule used by the native Godot focal.
    ImplicitStorageRevision driven(db);
    Root a{-1,-1,-1},last{1,1,1};
    std::size_t expansions=0;
    for(int retry=0;retry<5;++retry){
        Root sz{};for(int axis=0;axis<3;++axis)sz[axis]=last[axis]-a[axis]+1;
        Field capture(a,sz,tunnel);
        const auto rr=driven.patch(capture.read(1),3,{0,0,0},{0,0,0});
        if(std::string_view(rr.status)=="PATCHED")break;
        CHECK(std::string_view(rr.reason)=="RECONCILE_EXPAND"&&rr.frontier_known&&driven.revision()==0);
        const Root envelope_lo{-8,-3,-3},envelope_hi{8,3,3};
        for(int axis=0;axis<3;++axis){
            if(rr.frontier[axis]<a[axis])a[axis]=std::max(envelope_lo[axis],rr.frontier[axis]-2);
            else if(rr.frontier[axis]>=last[axis])last[axis]=std::min(envelope_hi[axis],rr.frontier[axis]+3);
        }
        ++expansions;
    }
    CHECK(expansions>0&&expansions<=4&&driven.revision()==1&&driven.profile().ml==channel.profile()->ml);
    // A split whose detached side lies entirely inside the local patch
    // also must not be collapsed into the remaining stock account.
    ImplicitStorageRevision local_split(channel);
    Field local_plug({-2,-2,-2},{10,5,5},[&](int x,int y,int z){return x==0&&y==0&&z==0?-64:tunnel(x,y,z);});
    const auto local_refused=local_split.patch(local_plug.read(1),3,{0,0,0},{0,0,0});
    CHECK(std::string_view(local_refused.reason)=="SPLIT_REQUIRES_STOCK_PARTITION"&&local_split.revision()==0);
    // An unchanged exterior face which becomes reachable after a new
    // interior connection is a potential outlet, not implicit storage.
    const auto outlet=[](int x,int y,int z){return x>=-5&&y==0&&z==0?64:-64;};
    const auto blocked_outlet=[&](int x,int y,int z){return x==0&&y==0&&z==0?-64:outlet(x,y,z);};
    Field out_initial({-8,-3,-3},{17,7,7},blocked_outlet);B out_basin(out_initial.read(),3,{-4.0,0.0,0.0},16);CHECK(run(out_basin,0));
    ImplicitStorageRevision outlet_guard(out_basin);
    Field out_patch({-2,-2,-2},{11,5,5},outlet);
    const auto out_refused=outlet_guard.patch(out_patch.read(1),3,{0,0,0},{0,0,0});
    std::cerr<<"outlet: "<<out_refused.reason<<"\n";
    CHECK(std::string_view(out_refused.reason)=="NEW_OUTLET_OR_UNOBSERVED_ENVELOPE"&&out_refused.frontier_known&&outlet_guard.revision()==0);
    // A deepening brush intersects the old lower sample envelope. Prove
    // rooted closure below it, then publish only with a matching new slab.
    const Root bo{-9,-1,-9},bs{19,6,19},blo{1,-2,-1},bhi{3,0,1};
    const B::Point bseed{0,-0.25,0};
    const auto bowl=[](int x,int y,int z){return int(std::lround(64.0*(y+0.5-(x*x+z*z)/16.0)));};
    const auto deep=[&](int x,int y,int z,int dose){return x>=1&&x<=3&&z>=-1&&z<=1&&y>=-2&&y<=0?std::max(bowl(x,y,z),dose):bowl(x,y,z);};
    Field bf(bo,bs,bowl);B bb(bf.read(),3,bseed,16);CHECK(run(bb,0));
    ImplicitStorageRevision lower(bb);
    Field bottom({0,-1,-2},{5,3,5},[&](int x,int y,int z){return deep(x,y,z,64);});
    const auto reach=lower.patch(bottom.read(1),3,blo,bhi);
    std::cerr<<"lower frontier "<<reach.reason<<" y="<<reach.frontier[1]<<"\n";
    CHECK(std::string_view(reach.reason)=="NEW_OUTLET_OR_UNOBSERVED_ENVELOPE"&&reach.frontier_known&&reach.frontier[1]==-2&&lower.revision()==0);
    Field ext({0,-3,-2},{5,5,5},[&](int x,int y,int z){return deep(x,y,z,64);});
    const auto request=lower.patch(ext.read(1),3,blo,bhi);
    std::cerr<<"lower request "<<request.reason<<"\n";
    CHECK(std::string_view(request.reason)=="LOWER_ENVELOPE_SLAB_REQUIRED"&&lower.revision()==0);
    // If the new lower face itself remains reachable, do not mistake
    // the observation extent for solid terrain or request a commit slab.
    Field open_lower({0,-3,-2},{5,5,5},[&](int x,int y,int z){
        return x==2&&y==-3&&z==0?64:deep(x,y,z,64);
    });
    const auto still_open=lower.patch(open_lower.read(1),3,blo,bhi);
    CHECK(std::string_view(still_open.reason)=="NEW_OUTLET_OR_UNOBSERVED_ENVELOPE"&&still_open.frontier_known&&still_open.frontier[1]==-4&&lower.revision()==0);
    Field slab(request.slab_origin,request.slab_size,[&](int x,int y,int z){return deep(x,y,z,64);});
    auto bad_slab=slab;bad_slab.bytes[4]^=1;
    const auto bad=bad_slab.read(1);
    CHECK(std::string_view(lower.patch(ext.read(1),3,blo,bhi,&bad).reason)=="LOWER_SLAB_UNCHANGED_SEAM_MISMATCH"&&lower.revision()==0);
    const auto stale_slab=slab.read(0);
    CHECK(std::string_view(lower.patch(ext.read(1),3,blo,bhi,&stale_slab).reason)=="LOWER_SLAB_UNAVAILABLE_OR_SHAPE"&&lower.revision()==0);
    const auto sl=slab.read(1);const auto grown=lower.patch(ext.read(1),3,blo,bhi,&sl);
    std::cerr<<"lower commit "<<grown.reason<<" added="<<grown.added_samples<<"\n";
    CHECK(std::string_view(grown.reason)=="LOCAL_LOWER_ENVELOPE_EXTENDED"&&grown.lower_added_m==2&&grown.added_samples>0&&grown.new_ml>grown.old_ml&&grown.reused>0);
    const auto lower_oracle=[&](int dose,std::uint64_t rev){
        Field full({-9,-3,-9},{19,8,19},[&](int x,int y,int z){return deep(x,y,z,dose);});
        B oracle(full.read(rev),3,bseed,16);
        if(!run(oracle,rev)||oracle.profile()->floor_ticks!=lower.profile().floor_ticks||oracle.profile()->ml!=lower.profile().ml)return false;
        implicit_view::WaterModel model(oracle,*oracle.profile());
        for(double h:{-0.25,0.0,0.5,1.0}){
            const auto a=lower.section(h),c=model.water(h);
            if(!a||!c||std::abs(area(*a)-area(*c))>1e-8)return false;
        }
        return true;
    };
    CHECK(lower_oracle(64,1));
    Field again({0,-3,-2},{5,5,5},[&](int x,int y,int z){return deep(x,y,z,32);});
    const auto after_grow=lower.patch(again.read(2),3,blo,bhi);
    CHECK(std::string_view(after_grow.status)=="PATCHED"&&lower_oracle(32,2));
    const auto isolated=[&](int x,int y,int z,int dose){return x==7&&y==-1&&z==0?dose:bowl(x,y,z);};
    Field isolated_field(bo,bs,[&](int x,int y,int z){return isolated(x,y,z,64);});
    B isolated_basin(isolated_field.read(),3,bseed,16);CHECK(run(isolated_basin,0));
    ImplicitStorageRevision isolated_edit(isolated_basin);
    Field isolated_patch({6,-1,-1},{3,3,3},[&](int x,int y,int z){return isolated(x,y,z,32);});
    const auto isolated_result=isolated_edit.patch(isolated_patch.read(1),3,{7,-1,0},{7,-1,0});
    CHECK(std::string_view(isolated_result.status)=="PATCHED"&&isolated_edit.profile().ml==isolated_basin.profile()->ml);
    std::cout<<"HYD STORAGE LOWER ENVELOPE CORE PASS depth="<<grown.lower_added_m<<" samples="<<grown.added_samples<<" reused="<<grown.reused<<" exact_oracle=true subsequent_edit=true disconnected_portal=true seam_guard=true\n";
    std::cout<<"HYD STORAGE RECONCILE CORE PASS revisions=4 relabelled="<<relabelled<<" expanded_parts="<<enlarged.newly_connected<<" expansions="<<expansions<<" exact_oracle=true exterior_reused=true splits_guarded=true frontier_guarded=true outlet_guarded=true seed_guarded=true\n";
    std::cout<<"HYD STORAGE CLIPPED BOUNDARY CORE PASS changed="<<cr.changed_samples<<" boundary="<<cr.retained_boundary_samples<<" exact_oracle=true surface=true open_rejected=true\n";
    std::cout<<"HYD STORAGE REVISION CORE PASS base_ml="<<prior.ml.back()<<" excavated_ml="<<excavate.new_ml<<" deposited_ml="<<deposit.new_ml<<" dirty_roots="<<excavate.roots<<" reused_parts="<<excavate.reused<<" original_parts="<<old_parts<<" exact_oracle=true surface=true topology_rejected=true stale=true disjoint=true\n";
}
