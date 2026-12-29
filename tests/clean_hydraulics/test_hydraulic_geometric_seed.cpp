#include "clean_hydraulics/implicit_basin_view.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using Basin=ImplicitBasin;
using implicit_geometry::Point;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD GEOMETRIC DOM SEED FAIL line="<<__LINE__<<" " #x "\n";return 1;}}while(false)
static bool run(Basin& b){
    for(int i=0;i<10000&&b.state()==Basin::State::Pending;++i)b.advance(7,3,true,256,2000);
    return b.state()==Basin::State::Ready;
}
static bool prefix(const Basin::Profile& a,const Basin::Profile& b){
    return a.floor_ticks==b.floor_ticks&&a.ml.size()<=b.ml.size()&&std::equal(a.ml.begin(),a.ml.end(),b.ml.begin());
}
int main(){
    // Frozen fixture from variable-discharge core. Two free points in the
    // same basin need not select the same initial affine piece/activation.
    std::vector<std::uint8_t> bytes;
    for(int z=-17;z<=1;++z)for(int x=-7;x<=7;++x)for(int y=10;y<=16;++y){
        const double a=std::abs(x),h=12.0+.5*(a<=5?a:10-a)+.5*std::abs(z+8);
        const auto raw=static_cast<std::uint16_t>(int(64*(y-h)));
        bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
    }
    const Sdf16Capture field{{-7,10,-17},{15,7,19},7,true,bytes};
    const Point dom_seed{.03125,12.125,-7.96875};
    const Point route_rest{-.75,12.87,-8.75};
    const std::vector<Basin::SectionCut> cuts{{-5,-8,-1,0,2,2,14.5},{5,-8,1,0,2,2,14.5}};
    Basin base(field,3,dom_seed,231);CHECK(run(base));const auto prior=base.profile();CHECK(prior);
    implicit_view::WaterModel shape(base,*prior);
    CHECK(shape.contains(route_rest)&&shape.contains(dom_seed));
    Basin wrong(field,3,route_rest,240,Basin::Limits{},std::nullopt,cuts);
    CHECK(run(wrong));const auto mismatch=wrong.profile();CHECK(mismatch&&!prefix(*prior,*mismatch));
    Basin same(field,3,dom_seed,240,Basin::Limits{},std::nullopt,cuts);
    CHECK(run(same));const auto corrected=same.profile();CHECK(corrected&&prefix(*prior,*corrected)&&corrected->ml.back()>prior->ml.back());
    std::cout<<"HYD GEOMETRIC DOM SEED CORE PASS old_floor_ticks="<<prior->floor_ticks<<" shifted_floor_ticks="<<mismatch->floor_ticks<<" exact_prefix=true route_rest_inside=true capacity_ml="<<prior->ml.back()<<"\n";
}
