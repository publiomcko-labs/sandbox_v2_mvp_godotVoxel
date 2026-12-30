#include "clean_hydraulics/implicit_basin_view.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using Basin=ImplicitBasin;
using implicit_geometry::Point;
#define CHECK(x) do{if(!(x)){std::cerr<<"VARIABLE DISCHARGE FAIL line="<<__LINE__<<" " #x "\n";return 1;}}while(false)
static bool run(Basin& basin,int budget=256){
    for(int i=0;i<10000&&basin.state()==Basin::State::Pending;++i)basin.advance(7,3,true,std::size_t(budget),2000);
    return basin.state()==Basin::State::Ready;
}
static std::vector<std::uint8_t> terrain(bool carved=false,bool raised=false){
    std::vector<std::uint8_t> bytes;
    for(int z=-17;z<=1;++z)for(int x=-7;x<=7;++x)for(int y=10;y<=16;++y){
        // Two actual saddles at +/-5, with descending external channels.
        const double a=std::abs(x),h=12.0+.5*(a<=5?a:10-a)+.5*std::abs(z+8)-(carved&&x==5&&z==-8?.5:0)+(raised&&x==5&&z==-8?.03125:0);
        const auto raw=static_cast<std::uint16_t>(int(64*(y-h)));
        bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
    }
    return bytes;
}
// A finite saddle in a winding source: the same plane also crosses a
// separate portion of that SAME connected reservoir far outside the mouth.
// No test coordinates participate in the production algorithm.
static double winding_bed(int x,int z,bool bypass){
    double h=5;
    if(x>=-4&&x<=4&&z>=-2&&z<=9)h=0;
    if(x>=3&&x<=9&&z>=6&&z<=9)h=0; // connected remote lobe on other side
    if(x>=4&&x<=12&&std::abs(z)<=1)h=std::min(h,x<=5?double((x-3)):std::max(0.0,2.0-(x-5)*0.5));
    if(bypass&&x>=8&&x<=9&&z>=1&&z<=6)h=std::min(h,2.125);
    return h;
}
static std::vector<std::uint8_t> winding_field(const DependencyRoot& origin,const DependencyRoot& size,bool transpose,bool bypass){
    std::vector<std::uint8_t> bytes;
    for(int z=origin[2];z<origin[2]+size[2];++z)for(int x=origin[0];x<origin[0]+size[0];++x)for(int y=origin[1];y<origin[1]+size[1];++y){
        const auto raw=static_cast<std::uint16_t>(int(64*(y-winding_bed(transpose?z:x,transpose?x:z,bypass))));
        bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
    }
    return bytes;
}
static bool finite_case(bool transpose,bool bypass,int budget){
    const DependencyRoot origin{-10,-2,-10},size{30,10,30};
    const auto bytes=winding_field(origin,size,transpose,bypass);
    const Sdf16Capture field{origin,size,7,true,bytes};
    const Point seed{0.125,0.125,0.125};
    const Basin::SectionCut cut=transpose?Basin::SectionCut{0,5,0,1,2.5,2.5,2}:Basin::SectionCut{5,0,1,0,2.5,2.5,2};
    Basin base(field,3,seed,32);
    if(!run(base,budget))return false;
    Basin finite(field,3,seed,36,Basin::Limits{},std::nullopt,{cut});
    const bool ready=run(finite,budget);
    if(bypass)return !ready&&finite.state()==Basin::State::Invalid&&std::string(finite.failure().reason)=="CUT_BYPASS_REACHED";
    if(!ready){std::cerr<<"finite failure "<<finite.failure().reason<<" state="<<int(finite.state())<<" u="<<finite.failure().u<<"\n";return false;}
    const auto prior=base.profile(),next=finite.profile();
    if(!prior||!next||next->floor_ticks!=prior->floor_ticks||!std::equal(prior->ml.begin(),prior->ml.end(),next->ml.begin()))return false;
    implicit_view::WaterModel water(finite,*next);
    const Point remote=transpose?Point{7.5,0.5,8.5}:Point{8.5,0.5,7.5};
    const Point receiver=transpose?Point{0.25,1.0,10.25}:Point{10.25,1.0,0.25};
    if(!water.contains(remote)||water.contains(receiver)||!water.covers(remote[0],remote[2])||water.covers(receiver[0],receiver[2]))return false;
    // Independent analytic opening: 2 m flat base + two sloping banks.
    const double expected=0.5+0.25*0.25/3.0;
    if(std::abs(finite.section_cut_areas()[0]-expected)>1e-8){
        std::cerr<<"finite area "<<finite.section_cut_areas()[0]<<" expected "<<expected<<"\n";return false;
    }
    // Seed may itself lie on the other side of the infinite plane in a
    // winding source: identity comes from connected volume, not a sign.
    Basin remote_seed(field,3,remote,36,Basin::Limits{},std::nullopt,{cut});
    if(!run(remote_seed,budget)||remote_seed.profile()->ml.back()!=next->ml.back())return false;
    std::cout<<"HYD VARIABLE FINITE CUT CASE transpose="<<transpose<<" budget="<<budget<<" base_ml="<<prior->ml.back()<<" expanded_ml="<<next->ml.back()<<" area_m2="<<finite.section_cut_areas()[0]<<"\n";
    return true;
}
static bool finite_independent(){
    const DependencyRoot origin{-10,-2,-10},size{30,10,30};
    const auto bytes=winding_field(origin,size,false,false);
    const Sdf16Capture field{origin,size,7,true,bytes};
    // Fractional cut crosses native tetra interiors; exact ownership
    // on opposite sides must not be inferred from the shared root ID.
    const Basin::SectionCut a{5.25,0,1,0,2.5,2.5,1.875},b{5.25,0,-1,0,2.5,2.5,1.875};
    Basin left(field,3,{.125,.125,.125},36,Basin::Limits{},std::nullopt,{a});
    Basin right(field,3,{10.25,.125,.125},36,Basin::Limits{},std::nullopt,{b});
    if(!run(left)||!run(right))return false;
    implicit_view::WaterModel l(left,*left.profile()),r(right,*right.profile());
    if(l.overlaps(r)||r.overlaps(l)||!l.overlaps(l)||!r.overlaps(r))return false;
    if(!l.contains({5.125,2.1,0.25})||l.contains({5.375,2.1,0.25})||
       !r.contains({5.375,2.1,0.25})||r.contains({5.125,2.1,0.25}))return false;
    // Whole unpartitioned connected basin is the independent volume
    // oracle: two disjoint finite controls must partition it exactly.
    Basin whole(field,3,{.125,.125,.125},36);
    if(!run(whole)||std::abs(left.profile()->ml.back()+right.profile()->ml.back()-whole.profile()->ml.back())>1)return false;
    std::cout<<"HYD VARIABLE FINITE OWNERSHIP CORE PASS independent=true self_overlap=true union_ml="<<whole.profile()->ml.back()<<" exact_split=true\n";
    return true;
}
static bool finite_oblique_winding(){
    const DependencyRoot origin{-10,-2,-10},size{30,10,30};
    const auto bytes=winding_field(origin,size,false,false);
    const Sdf16Capture field{origin,size,7,true,bytes};
    const Point seed{.125,.125,.125};
    // This section is oblique to the lattice and crosses the far source
    // lobe as well. Use a known closed base level strictly below the saddle.
    const Basin::SectionCut cut{5,0,std::sqrt(1-.12*.12),.12,2.5,2.5,1.7};
    Basin base(field,3,seed,27),finite(field,3,seed,36,Basin::Limits{},std::nullopt,{cut});
    if(!run(base)||!run(finite)){
        std::cerr<<"oblique finite "<<finite.failure().reason<<" u="<<finite.failure().u<<"\n";return false;
    }
    const auto old=base.profile(),next=finite.profile();
    if(!old||!next||old->floor_ticks!=next->floor_ticks||!std::equal(old->ml.begin(),old->ml.end(),next->ml.begin()))return false;
    implicit_view::WaterModel water(finite,*next);
    if(!water.contains({8.5,.5,7.5})||water.contains({10.25,1,.25})||finite.section_cut_areas()[0]<=0)return false;
    std::cout<<"HYD VARIABLE FINITE OBLIQUE CORE PASS area_m2="<<finite.section_cut_areas()[0]<<" prefix_exact=true remote_connected=true\n";return true;
}
static bool finite_two_mouths(){
    const DependencyRoot origin{-10,-2,-10},size{30,10,30};
    std::vector<std::uint8_t> bytes;
    for(int z=origin[2];z<origin[2]+size[2];++z)for(int x=origin[0];x<origin[0]+size[0];++x)for(int y=origin[1];y<origin[1]+size[1];++y){
        double h=winding_bed(x,z,false);
        if(x>=5&&z>=4)h=x<=12&&std::abs(z-7)<=1?std::max(0.0,2-(x-5)*0.5):5.0;
        const auto raw=static_cast<std::uint16_t>(int(64*(y-h)));
        bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
    }
    const Sdf16Capture field{origin,size,7,true,bytes};
    const Point seed{.125,.125,.125};
    const std::vector<Basin::SectionCut> cuts{{5,0,1,0,2.5,2.5,2},{5,7,1,0,2.5,2.5,2}};
    Basin base(field,3,seed,32),finite(field,3,seed,36,Basin::Limits{},std::nullopt,cuts);
    if(!run(base)||!run(finite))return false;
    const auto old=base.profile(),next=finite.profile();
    if(!old||!next||old->floor_ticks!=next->floor_ticks||!std::equal(old->ml.begin(),old->ml.end(),next->ml.begin()))return false;
    const auto& areas=finite.section_cut_areas();
    if(areas.size()!=2||std::abs(areas[0]-areas[1])>1e-8||std::abs(areas[0]-(.5+.25*.25/3))>1e-8)return false;
    std::cout<<"HYD VARIABLE FINITE COPLANAR CORE PASS areas="<<areas[0]<<","<<areas[1]<<" independent=true\n";return true;
}
// Start with the same finite aperture but an incomplete remote source
// lobe. Native recapture resumes the same queue without repeating settled
// parts or counting cut facets twice. Full-capture oracle is independent.
static bool finite_resume(bool transpose,int budget){
    const DependencyRoot origin{-10,-2,-10},size{30,10,30};
    const DependencyRoot lo=transpose?DependencyRoot{-4,-2,-6}:DependencyRoot{-6,-2,-4};
    const DependencyRoot small_size=transpose?DependencyRoot{8,10,14}:DependencyRoot{14,10,8};
    const auto bytes=winding_field(origin,size,transpose,false),partial=winding_field(lo,small_size,transpose,false);
    const Sdf16Capture full{origin,size,7,true,bytes},small_field{lo,small_size,7,true,partial};
    const Basin::SectionCut cut=transpose?Basin::SectionCut{0,5,0,1,2.5,2.5,2}:Basin::SectionCut{5,0,1,0,2.5,2.5,2};
    const Point seed{.125,.125,.125};
    Basin direct(full,3,seed,36,Basin::Limits{},std::nullopt,{cut});
    Basin resumed(small_field,3,seed,36,Basin::Limits{},std::nullopt,{cut});
    if(run(resumed,budget)||resumed.state()!=Basin::State::CaptureRequired||!resumed.boundary()||resumed.profile())return false;
    const auto settled=resumed.metrics().settled_parts;
    const auto roots=resumed.metrics().root_reads;
    if(settled==0||!resumed.extend(full,3)||resumed.metrics().settled_parts!=settled||resumed.metrics().root_reads!=roots)return false;
    if(!run(resumed,budget)||!run(direct,budget)||resumed.profile()->ml!=direct.profile()->ml||
       resumed.section_cut_areas()!=direct.section_cut_areas()||resumed.section_cut_faces()!=direct.section_cut_faces()||
       resumed.metrics().root_reads!=direct.metrics().root_reads||resumed.metrics().expansions!=1)return false;
    Basin incremental(small_field,3,seed,36,Basin::Limits{},std::nullopt,{cut});
    auto next_lo=lo,next_size=small_size;
    int expansions=0;
    while(!run(incremental,budget)){
        if(incremental.state()!=Basin::State::CaptureRequired||!incremental.boundary()||expansions>=30)return false;
        auto target=incremental.boundary()->target;
        for(int a=0;a<3;++a){
            const auto high=std::max(next_lo[a]+next_size[a]-1,target[a]+1);
            next_lo[a]=std::min(next_lo[a],target[a]);
            next_size[a]=high-next_lo[a]+1;
        }
        const auto more=winding_field(next_lo,next_size,transpose,false);
        if(!incremental.extend(Sdf16Capture{next_lo,next_size,7,true,more},3))return false;
        ++expansions;
    }
    if(expansions<=4||incremental.profile()->ml!=direct.profile()->ml||
       incremental.section_cut_faces()!=direct.section_cut_faces()||incremental.metrics().root_reads!=direct.metrics().root_reads)return false;
    Basin dirty(small_field,3,seed,36,Basin::Limits{},std::nullopt,{cut});
    if(run(dirty,budget)||dirty.state()!=Basin::State::CaptureRequired)return false;
    auto changed=bytes;
    const auto index=2*(std::size_t(lo[2]-origin[2])*std::size_t(size[0])*std::size_t(size[1])+std::size_t(lo[0]-origin[0])*std::size_t(size[1])+std::size_t(lo[1]-origin[1]));
    changed[index]^=1;
    if(dirty.extend(Sdf16Capture{origin,size,7,true,changed},3)||dirty.state()!=Basin::State::Stale)return false;
    Basin stale(small_field,3,seed,36,Basin::Limits{},std::nullopt,{cut});
    if(run(stale,budget)||stale.extend(full,4)||stale.state()!=Basin::State::Stale)return false;
    std::cout<<"HYD VARIABLE FINITE RESUME CASE transpose="<<transpose<<" budget="<<budget<<" expansions="<<expansions<<" retained="<<settled<<" reads="<<roots<<" ml="<<resumed.profile()->ml.back()<<"\n";
    return true;
}
// A second actual sill lies in the same band as the terminal
// height, not at a regular tick. Integrate the final slice from native
// clipped convex pieces, keeping every previous sample identical.
static bool fractional_terminal(){
    const auto bytes=terrain(false,true);
    const Sdf16Capture field{{-7,10,-17},{15,7,19},7,true,bytes};
    const Point seed{.03125,12.125,-7.96875};
    const Basin::SectionCut left{-5,-8,-1,0,2,2,14.5},right{5,-8,1,0,2,2,14.53125};
    const double terminal=14.544875;
    Basin prior(field,3,seed,232,Basin::Limits{},std::nullopt,{left});
    Basin fractional(field,3,seed,233,Basin::Limits{},std::nullopt,{left,right},terminal);
    Basin full(field,3,seed,233,Basin::Limits{},std::nullopt,{left,right});
    if(!run(prior)||!run(fractional,17)||!run(full))return false;
    const auto old=prior.profile(),p=fractional.profile(),upper=full.profile();
    if(!old||!p||!upper||!p->fractional()||p->ceiling()!=terminal||
       p->floor_ticks!=old->floor_ticks||p->ml.size()!=old->ml.size()+1||
       !std::equal(old->ml.begin(),old->ml.end(),p->ml.begin())||
       p->ml.back()<=old->ml.back()||p->ml.back()>=upper->ml.back())return false;
    long double oracle=0;
    for(const auto& id:fractional.settled()){
        const auto* piece=fractional.piece(id.first,id.second);
        if(!piece||piece->activation>=terminal)return false;
        oracle+=piece->below(terminal);
    }
    if(std::llround(oracle*1000000.0L)!=p->ml.back()||fractional.section_cut_areas().size()!=2||
       fractional.section_cut_areas()[0]<=0||fractional.section_cut_areas()[1]<=0)return false;
    for(const auto& f:fractional.section_cut_faces())for(std::size_t j=0;j<f.size();j+=7){
        if(f[j+1]>terminal+1e-8||f[j+3]>terminal+1e-8||f[j+5]>terminal+1e-8||f[j+6]>=terminal)return false;
    }
    implicit_view::WaterModel water(fractional,*p);
    const auto top=water.water(terminal);
    if(!top||top->empty()||water.water(14.5625)||water.ceiling()!=terminal||water.contains({0,terminal+.001,-8}))return false;
    Basin invalid(field,3,seed,233,Basin::Limits{},std::nullopt,{left,right},14.5);
    Basin above(field,3,seed,233,Basin::Limits{},std::nullopt,{left,right},14.6);
    Basin uncut(field,3,seed,233,Basin::Limits{},std::nullopt,{},terminal);
    if(invalid.state()!=Basin::State::Invalid||above.state()!=Basin::State::Invalid||uncut.state()!=Basin::State::Invalid||
       fractional.raise(234,7,3,true))return false;
    std::cout<<"HYD VARIABLE FRACTIONAL TERMINAL CORE PASS prior_ml="<<old->ml.back()<<" exact_ml="<<p->ml.back()
             <<" regular_upper_ml="<<upper->ml.back()<<" cap_m="<<terminal<<" both_ports=true prefix_exact=true native_volume=true bounded_mesh=true\n";
    return true;
}
// A deeper side pocket becomes connected only ABOVE the retained
// storage cap. A lower capture frontier cannot invalidate that prefix.
static bool lower_pocket_resume(){
    const DependencyRoot low{-10,-5,-10}, full_size{30,12,30}, cropped{-10,-1,-10}, cropped_size{30,8,30};
    const auto make=[](const DependencyRoot& o,const DependencyRoot& size){
        std::vector<std::uint8_t> bytes;
        for(int z=o[2];z<o[2]+size[2];++z)for(int x=o[0];x<o[0]+size[0];++x)for(int y=o[1];y<o[1]+size[1];++y){
            double h=winding_bed(x,z,false);
            if(z>=6&&z<=9&&x>=3&&x<=5)h=2.125;
            if(z>=6&&z<=9&&x>=6&&x<=9)h=-3;
            const auto raw=static_cast<std::uint16_t>(int(64*(y-h)));
            bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
        }
        return bytes;
    };
    const auto all=make(low,full_size),truncated=make(cropped,cropped_size);
    const Sdf16Capture full{low,full_size,7,true,all},partial{cropped,cropped_size,7,true,truncated};
    const Point seed{.125,.125,.125};
    const Basin::SectionCut cut{5,0,1,0,2.5,2.5,2};
    Basin base(full,3,seed,32),direct(full,3,seed,36,Basin::Limits{},std::nullopt,{cut}),resumed(partial,3,seed,36,Basin::Limits{},std::nullopt,{cut});
    if(!run(base)||!run(direct)||run(resumed)||resumed.state()!=Basin::State::CaptureRequired||!resumed.boundary())return false;
    const auto boundary=*resumed.boundary();
    if(boundary.target[1]>=cropped[1]||boundary.activation<=2.0)return false;
    const auto retained=resumed.metrics().settled_parts;
    if(!resumed.extend(full,3)||!run(resumed)||retained==0)return false;
    const auto prior=base.profile(),next=resumed.profile(),oracle=direct.profile();
    if(!prior||!next||!oracle||next->floor_ticks!=prior->floor_ticks||next->ml!=oracle->ml||
       !std::equal(prior->ml.begin(),prior->ml.end(),next->ml.begin())||resumed.section_cut_faces()!=direct.section_cut_faces())return false;
    std::cout<<"HYD VARIABLE LOWER POCKET CORE PASS activation="<<boundary.activation<<" retained_parts="<<retained<<" exact_prefix=true direct_oracle=true ml="<<next->ml.back()<<"\n";
    return true;
}
// A remote finite aperture can have an infinite partition plane that
// passes almost exactly through a native vertical lattice edge elsewhere.
// Float32 normal coordinates (as supplied by Godot) make the wedge narrow,
// but its face portal still has positive area. The closed SDF basin is an
// independent oracle: the remote plane must change neither topology nor ml.
static bool near_lattice_cut(bool transpose,bool reverse,int budget){
    const DependencyRoot origin{-6,-2,-6},size{23,7,23};
    std::vector<std::uint8_t> bytes;
    for(int z=origin[2];z<origin[2]+size[2];++z)for(int x=origin[0];x<origin[0]+size[0];++x)for(int y=origin[1];y<origin[1]+size[1];++y){
        // One raw SDF unit offsets the flat bed from an exact half-ml
        // rounding tie without modifying the remote near-lattice plane.
        const double bed=(std::abs(x)<=2&&std::abs(z)<=2)?0.015625:4.0;
        const auto raw=static_cast<std::uint16_t>(int(64*(y-bed)));
        bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
    }
    const Sdf16Capture field{origin,size,7,true,bytes};
    const double sign=reverse?-1.0:1.0;
    const double nx=sign*(-0.16439898312091827),nz=sign*(-0.986393928527832);
    const Basin::SectionCut cut=transpose?Basin::SectionCut{-2,12,nz,nx,.5,.5,4}:Basin::SectionCut{12,-2,nx,nz,.5,.5,4};
    // Another dry section, with a distinct sign bit, exercises the same
    // event identity in a multiple-cut expansion.
    const Basin::SectionCut other=transpose?Basin::SectionCut{0,10,0,1,.5,.5,4}:Basin::SectionCut{10,0,1,0,.5,.5,4};
    const Point seed{-.125,.125,-.125},opposite{.125,.125,.125};
    Basin base(field,3,seed,35);
    Basin finite(field,3,seed,35,Basin::Limits{},std::nullopt,{other,cut});
    Basin from_other_side(field,3,opposite,35,Basin::Limits{},std::nullopt,{other,cut});
    if(!run(base,budget)||!run(finite,budget)||!run(from_other_side,budget)){
        std::cerr<<"near lattice cut "<<finite.failure().reason<<" opposite "<<from_other_side.failure().reason<<"\n";return false;
    }
    const auto expected=base.profile(),actual=finite.profile(),other_side=from_other_side.profile();
    if(!expected||!actual||!other_side||expected->floor_ticks!=actual->floor_ticks||
       expected->ml!=actual->ml||expected->ml!=other_side->ml||
       finite.section_cut_areas()!=std::vector<double>{0,0}||from_other_side.section_cut_areas()!=std::vector<double>{0,0}){
        std::cerr<<"near lattice profile mismatch expected="<<(expected?expected->ml.back():0)
                 <<" actual="<<(actual?actual->ml.back():0)<<" other="<<(other_side?other_side->ml.back():0)<<"\n";
        if(expected&&actual)for(std::size_t i=0;i<std::min(expected->ml.size(),actual->ml.size());++i)
            if(expected->ml[i]!=actual->ml[i])std::cerr<<"sample "<<i<<" expected "<<expected->ml[i]<<" got "<<actual->ml[i]<<"\n";
        return false;
    }
    // At least one traversed sub-voxel fragment genuinely had volume
    // below the old cutoff; a new portal may not be invented to pass.
    bool sliver=false;
    for(const auto& id:finite.settled()){
        const auto* part=finite.piece(id.first,id.second);
        if(!part||part->full_volume<=0)return false;
        sliver|=part->full_volume<=implicit_geometry::epsilon&&!part->portals.empty();
    }
    implicit_view::WaterModel water(finite,*actual);
    if(!sliver||!water.contains(seed)||!water.contains(opposite)||water.contains({12,.125,-2})){
        std::cerr<<"near lattice membership sliver="<<sliver<<" seed="<<water.contains(seed)
                 <<" other="<<water.contains(opposite)<<" dry="<<water.contains({12,.125,-2})<<" parts="<<finite.settled().size()<<"\n";
        return false;
    }
    std::cout<<"HYD VARIABLE NEAR LATTICE PORTAL CORE PASS transpose="<<transpose<<" reverse="<<reverse
             <<" budget="<<budget<<" ml="<<actual->ml.back()<<" prefix_exact=true real_sliver=true remote_cut_dry=true\n";
    return true;
}
int main(){
    CHECK(near_lattice_cut(false,false,17));
    CHECK(near_lattice_cut(true,false,256));
    CHECK(near_lattice_cut(false,true,256));
    CHECK(near_lattice_cut(true,true,17));
    CHECK(lower_pocket_resume());
    CHECK(fractional_terminal());
    CHECK(finite_resume(false,17));
    CHECK(finite_resume(true,256));
    std::cout<<"HYD VARIABLE FINITE RESUME CORE PASS exact_profile=true exact_faces=true no_repeated_roots=true stale_bytes=true stale_generation=true\n";
    CHECK(finite_case(false,false,256));
    CHECK(finite_case(false,false,17));
    CHECK(finite_case(true,false,256));
    CHECK(finite_case(false,true,256));
    CHECK(finite_case(true,true,17));
    CHECK(finite_independent());
    CHECK(finite_two_mouths());
    CHECK(finite_oblique_winding());
    std::cout<<"HYD VARIABLE FINITE CUT CORE PASS remote_connected=true prefix_exact=true transposed=true bypass_rejected=true budget_stable=true\n";
    const auto bytes=terrain();
    const DependencyRoot origin{-7,10,-17},size{15,7,19};
    const Sdf16Capture field{origin,size,7,true,bytes};
    const Point seed{.03125,12.125,-7.96875};
    Basin base(field,3,seed,231);CHECK(run(base));const auto prior=base.profile();CHECK(prior);
    Basin open(field,3,seed,240);CHECK(!run(open)&&open.state()==Basin::State::CaptureRequired);
    const std::vector<Basin::SectionCut> cuts{{-5,-8,-1,0,2,2,14.5},{5,-8,1,0,2,2,14.5}};
    Basin model(field,3,seed,240,Basin::Limits{},std::nullopt,cuts);
    CHECK(run(model));const auto profile=model.profile();CHECK(profile&&profile->floor_ticks==prior->floor_ticks&&profile->ml.size()>prior->ml.size());
    CHECK(std::equal(prior->ml.begin(),prior->ml.end(),profile->ml.begin()));
    CHECK(model.section_cut_areas().size()==2&&std::abs(model.section_cut_areas()[0]-.5)<1e-8&&std::abs(model.section_cut_areas()[1]-.5)<1e-8);
    // The actual cut facets are a disjoint native receipt; their
    // transverse triangle sum reconstructs the native clipped area.
    const auto& faces=model.section_cut_faces();CHECK(faces.size()==2);
    for(std::size_t port=0;port<faces.size();++port){
        const auto& f=faces[port];double sum=0;CHECK(!f.empty()&&f.size()%7==0);
        for(std::size_t j=0;j<f.size();j+=7){
            sum+=.5*std::abs((f[j+2]-f[j])*(f[j+5]-f[j+1])-(f[j+4]-f[j])*(f[j+3]-f[j+1]));
            CHECK(f[j+6]<15);
        }
        CHECK(std::abs(sum-model.section_cut_areas()[port])<1e-8);
    }
    auto duplicate=cuts;duplicate.push_back(cuts[0]);
    Basin repeated(field,3,seed,240,Basin::Limits{},std::nullopt,duplicate);
    CHECK(repeated.state()==Basin::State::Invalid);
    // A second parallel cut on the same route occludes the original
    // downstream plane. It must not be rated from its independent survey.
    auto overlap=cuts;overlap.push_back({4.9,-8,1,0,2,2,14.4});
    Basin clipped(field,3,seed,240,Basin::Limits{},std::nullopt,overlap);
    CHECK(run(clipped)&&clipped.section_cut_areas()[1]<1e-8&&clipped.section_cut_areas()[2]>.5);
    CHECK(clipped.section_cut_faces()[1].empty());
    std::cout<<"HYD VARIABLE NATIVE CUT RECEIPT CORE PASS occluded="<<clipped.section_cut_areas()[1]<<" retained="<<clipped.section_cut_areas()[2]<<" duplicate_rejected=true"<<std::endl;
    implicit_view::WaterModel render(model,*profile);
    const auto section=render.water(14.75);CHECK(section&&!section->empty());for(const auto& v:*section)CHECK(v[0]>=-5&&v[0]<=5);
    CHECK(!render.contains({5.25,14.6,-8}));
    Basin same(field,3,seed,240,Basin::Limits{},std::nullopt,cuts);CHECK(run(same,17)&&same.profile()->ml==profile->ml);
    auto narrow=cuts;narrow[0].left=.05;narrow[0].right=.05;
    Basin bad_bank(field,3,seed,240,Basin::Limits{},std::nullopt,narrow);CHECK(!run(bad_bank)&&bad_bank.state()==Basin::State::Invalid);
    CHECK(std::string(bad_bank.failure().reason).find("CUT_OUTSIDE_")==0&&bad_bank.failure().cut==0);
    auto bad=cuts;bad[1].bottom=14.9;
    Basin bad_floor(field,3,seed,240,Basin::Limits{},std::nullopt,bad);CHECK(!run(bad_floor)&&bad_floor.state()==Basin::State::Invalid);
    CHECK(std::string(bad_floor.failure().reason)=="CUT_BELOW_BOTTOM"&&bad_floor.failure().cut==1);
    auto wide=cuts;wide[0].left=33;
    Basin outside(field,3,seed,240,Basin::Limits{},std::nullopt,wide);
    CHECK(outside.state()==Basin::State::Invalid&&std::string(outside.failure().reason)=="CUT_EXTENT_UNOBSERVED");
    // Same channel, captured dry banks extended beyond 32 m.
    std::vector<std::uint8_t> wide_bytes;
    for(int z=-45;z<=30;++z)for(int x=-7;x<=7;++x)for(int y=10;y<=16;++y){
        const double a=std::abs(x),h=12.0+.5*(a<=5?a:10-a)+.5*std::abs(z+8);
        const auto raw=static_cast<std::uint16_t>(int(64*(y-h)));
        wide_bytes.push_back(std::uint8_t(raw&255));wide_bytes.push_back(std::uint8_t(raw>>8));
    }
    const Sdf16Capture wf{{-7,10,-45},{15,7,76},7,true,wide_bytes};
    wide[0].right=33;
    Basin measured_wide(wf,3,seed,240,Basin::Limits{},std::nullopt,wide);
    CHECK(run(measured_wide)&&measured_wide.profile()->ml==profile->ml);
    std::cout<<"HYD VARIABLE NATIVE BOUNDARY FOCAL PASS bank_receipt=true floor_receipt=true wide_observed=true outside_rejected=true\n";
    auto revised=cuts;revised[1].bottom=14;
    const auto carved=terrain(true);
    const Sdf16Capture carved_field{origin,size,7,true,carved};
    Basin edited(carved_field,3,seed,240,Basin::Limits{},std::nullopt,revised);CHECK(run(edited)&&edited.profile()->ml.back()>profile->ml.back()&&edited.section_cut_areas()[1]>model.section_cut_areas()[1]);
    implicit_view::WaterModel edited_water(edited,*edited.profile());CHECK(edited_water.retains_wet_connection(render,14.75,14.7));
    // An oblique cut intersects true affine tetrahedra, including full
    // roots; avoid snapping to a cardinal direction.
    auto oblique=cuts;oblique[1].nx=std::sqrt(.96);oblique[1].nz=.2;oblique[1].bottom=14.25;
    Basin angled(field,3,seed,240,Basin::Limits{},std::nullopt,oblique);CHECK(run(angled));const auto ap=angled.profile();CHECK(ap);
    implicit_view::WaterModel mesh(angled,*ap);const auto xy=mesh.water(14.8);CHECK(xy&&!xy->empty());
    for(const auto& v:*xy)CHECK(oblique[1].eval(v)>=-1e-8);
    Basin stale(field,3,seed,240,Basin::Limits{},std::nullopt,cuts);stale.advance(8,3,true,256,2000);CHECK(stale.state()==Basin::State::Stale);
    std::cout<<"HYD VARIABLE DISCHARGE CORE PASS base_ml="<<prior->ml.back()<<" high_ml="<<profile->ml.back()<<" carved_ml="<<edited.profile()->ml.back()<<" exact_prefix=true oblique=true bank_guard=true bottom_guard=true stale=true\n";
}
