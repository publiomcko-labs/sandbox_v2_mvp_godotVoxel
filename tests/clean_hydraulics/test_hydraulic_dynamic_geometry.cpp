#include "clean_hydraulics/implicit_basin_view.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using Basin=ImplicitBasin;
using implicit_geometry::Point;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD DYNAMIC GEOMETRY FAIL line="<<__LINE__<<" " #x "\n";return 1;}}while(false)
static bool settle(Basin& b){for(int i=0;i<2000&&b.state()==Basin::State::Pending;++i)b.advance(7,3,true,256,2000);return b.state()==Basin::State::Ready;}
static double height(int x,int z){
    return std::min({12.0+.5*std::abs(x),13.0+.5*std::abs(x+8),13.0+.5*std::abs(x-8),13.0+.5*std::abs(x+14)})+.5*std::abs(z+8);
}
static std::vector<std::uint8_t> field(int lo,int hi){
    std::vector<std::uint8_t> b;
    for(int z=-16;z<=0;++z)for(int x=lo;x<=hi;++x)for(int y=10;y<=16;++y){
        const auto raw=static_cast<std::uint16_t>(int(64*(y-height(x,z))));
        b.push_back(std::uint8_t(raw&255));b.push_back(std::uint8_t(raw>>8));
    }
    return b;
}
static double width(const std::vector<Point>& vs,double plane){
    double w=0;
    for(std::size_t i=0;i<vs.size();i+=3)for(std::size_t j=0;j<3;++j){
        const auto& a=vs[i+j];const auto& b=vs[i+(j+1)%3];
        if(std::abs(a[0]-plane)<.0002&&std::abs(b[0]-plane)<.0002)w+=std::abs(a[2]-b[2]);
    }
    return w;
}
int main(){
    const std::array<std::array<int,4>,4> bounds{{{{0,-5,5,12}},{{-8,-11,-5,13}},{{8,5,17,13}},{{-14,-23,-11,13}}}};
    std::vector<implicit_view::WaterModel> models;
    for(std::size_t i=0;i<bounds.size();++i){
        const auto& b=bounds[i];const Point seed{double(b[0]),double(b[3])+.25,-8.0};
        auto base_bytes=field(b[0]-8,b[0]+8);
        const Sdf16Capture original{{b[0]-8,10,-16},{17,7,17},7,true,base_bytes};
        Basin base(original,3,seed,231);CHECK(settle(base));auto p=base.profile();CHECK(p);
        auto bytes=field(b[1],b[2]);const Sdf16Capture cut{{b[1],10,-16},{b[2]-b[1]+1,7,17},7,true,bytes};
        Basin expanded(cut,3,seed,240,Basin::Limits{},Basin::OutletCuts{b[1],b[2],-9,-7,231});
        CHECK(settle(expanded));auto v=expanded.profile();CHECK(v&&v->floor_ticks==p->floor_ticks&&v->ml.size()>p->ml.size());
        CHECK(std::equal(p->ml.begin(),p->ml.end(),v->ml.begin()));
        CHECK((expanded.metrics().cut_left>0)==(i!=3));
        CHECK((expanded.metrics().cut_right>0)==(i!=2));
        models.emplace_back(expanded,*v);
        for(std::size_t j=0;j<i;++j)CHECK(!models[i].overlaps(models[j]));
        std::cout<<"HYD DYNAMIC GEOMETRY CORE basin="<<i<<" cap_ml="<<p->ml.back()<<" limit_ml="<<v->ml.back()<<" cuts="<<expanded.metrics().cut_left<<","<<expanded.metrics().cut_right<<"\n";
    }
    for(const auto& edge:std::array<std::array<int,3>,3>{{{{0,1,-5}},{{0,2,5}},{{1,3,-11}}}}){
        for(double h:{14.4375,14.75,15.0}){
            const auto a=models[std::size_t(edge[0])].water(h),b=models[std::size_t(edge[1])].water(h);CHECK(a&&b);
            const double w=width(*a,edge[2]);CHECK(std::abs(w-width(*b,edge[2]))<.0002);
            CHECK((h<14.5&&w<.0002)||(h>14.5&&w>.0002));
        }
    }
    std::cout<<"HYD DYNAMIC GEOMETRY CORE PASS baseline_curves=true reciprocal=true overlap=false\n";
}
