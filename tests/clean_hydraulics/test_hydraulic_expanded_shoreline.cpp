#include "clean_hydraulics/implicit_basin_view.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using Basin=ImplicitBasin;
using implicit_geometry::Point;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD SHORELINE FAIL line="<<__LINE__<<" " #x "\n";return 1;}}while(false)
static bool run(Basin& basin){
    for(int i=0;i<2000&&basin.state()==Basin::State::Pending;++i)basin.advance(7,3,true,256,2000);
    return basin.state()==Basin::State::Ready;
}
static double area(const std::vector<Point>& vertices){
    double total=0;
    for(std::size_t i=0;i<vertices.size();i+=3)
        total+=std::abs(implicit_geometry::cross(implicit_geometry::sub(vertices[i+1],vertices[i]),implicit_geometry::sub(vertices[i+2],vertices[i]))[1])*.5;
    return total;
}
int main(){
    const DependencyRoot origin{-5,11,-16},size{11,6,17};
    std::vector<std::uint8_t> bytes;
    for(int z=-16;z<=0;++z)for(int x=-5;x<=5;++x)for(int y=11;y<=16;++y){
        const double h=12.0+.5*std::abs(x)+.5*std::abs(z+8);
        const auto raw=static_cast<std::uint16_t>(int(64*(y-h)));
        bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
    }
    const Sdf16Capture field{origin,size,7,true,bytes};
    const Point seed{.03125,12.125,-7.96875};
    Basin base(field,3,seed,231);
    CHECK(run(base));
    const auto old=base.profile();CHECK(old);
    Basin open(field,3,seed,240);
    CHECK(!run(open)&&open.state()==Basin::State::CaptureRequired&&!open.profile());
    const Basin::OutletCuts cuts{-5,5,-10,-6,231};
    Basin partition(field,3,seed,240,Basin::Limits{},cuts);
    CHECK(run(partition)&&partition.metrics().cut_left>0&&partition.metrics().cut_right>0);
    auto profile=partition.profile();CHECK(profile&&profile->floor_ticks==old->floor_ticks);
    CHECK(std::equal(old->ml.begin(),old->ml.end(),profile->ml.begin()));
    implicit_view::WaterModel expanded(partition,*profile);
    const auto low=expanded.water(14.4375),high=expanded.water(15.0),mid=expanded.water(14.75);
    CHECK(low&&high&&mid&&area(*high)>area(*mid)&&area(*mid)>area(*low));
    CHECK(double(profile->ml.back()-old->ml.back())>area(*low)*.5625*1000000);
    for(const auto& v:*high)CHECK(v[0]>=-5&&v[0]<=5);
    Basin narrow(field,3,seed,240,Basin::Limits{},Basin::OutletCuts{-5,5,-8,-7,231});
    CHECK(!run(narrow)&&narrow.state()==Basin::State::CaptureRequired);
    Basin higher(field,3,seed,240,Basin::Limits{},Basin::OutletCuts{-5,5,-10,-6,233});
    CHECK(!run(higher)&&higher.state()==Basin::State::CaptureRequired);
    Basin stale(field,3,seed,240,Basin::Limits{},cuts);
    stale.advance(8,3,true,256,2000);
    CHECK(stale.state()==Basin::State::Stale&&!stale.profile());
    std::cout<<"HYD SHORELINE CORE PASS base_ml="<<old->ml.back()<<" limit_ml="<<profile->ml.back()<<" base_area="<<area(*low)<<" peak_area="<<area(*high)<<" cuts="<<partition.metrics().cut_left<<","<<partition.metrics().cut_right<<" lower_guard=true bank_guard=true stale=true\n";
}
