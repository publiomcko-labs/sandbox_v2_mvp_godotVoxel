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
static std::vector<std::uint8_t> terrain(bool carved=false){
    std::vector<std::uint8_t> bytes;
    for(int z=-17;z<=1;++z)for(int x=-7;x<=7;++x)for(int y=10;y<=16;++y){
        // Two actual saddles at +/-5, with descending external channels.
        const double a=std::abs(x),h=12.0+.5*(a<=5?a:10-a)+.5*std::abs(z+8)-(carved&&x==5&&z==-8?.5:0);
        const auto raw=static_cast<std::uint16_t>(int(64*(y-h)));
        bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
    }
    return bytes;
}
int main(){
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
