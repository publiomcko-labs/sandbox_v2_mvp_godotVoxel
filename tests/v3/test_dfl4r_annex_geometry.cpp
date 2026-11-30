#include "fluids/dfl4r_annex.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::fluids;
int main() {
    auto original=[](double x,double,double){return x<0.0;};
    auto cavity=[](double x,double y,double z,double& value) {
        const bool open=(x<0.0 || (x>=0.0&&x<=4.0)) &&
            y>=-3.0 &&y<5.0&&std::abs(z)<=1.5;
        value=open?1.0:-1.0;
        return true;
    };
    auto bounded=survey_connected_annex(1.5,0.0,0.0,4.5,
        cavity,original);
    assert(bounded.certified());
    assert(bounded.source_connected &&!bounded.open_boundary);
    CapacityCurve source({{-4,0},{5,50000}});
    const auto revised=enlarged_annex_curve(source,{},bounded);
    assert(revised.maximum()>source.maximum());
    const auto again=enlarged_annex_curve(revised,bounded.new_air,bounded);
    assert(again.maximum()==revised.maximum());
    // A deep monotone carve BELOW the old lake floor is not a positive
    // bottom-knot jump or a phantom additional parcel.
    AnnexSurvey deep;
    deep.state="connected_annex";
    deep.source_connected=true;
    deep.new_air.emplace(AnnexCell{0,-10,0},420);
    const auto enlarged=enlarged_annex_curve(
        CapacityCurve({{-4,0},{5,50000}}),{},deep);
    assert(enlarged.points.front().head_m<-7.0);
    assert(enlarged.points.front().litres==0);
    assert(enlarged.maximum()==50420);
    assert(enlarged.volume_at(-7.875)==0);
    assert(enlarged.volume_at(-7.50)>0);
    assert(enlarged.volume_at(-7.125)>=420);
    auto escape=[](double x,double y,double z,double& sdf){
        sdf=(x<20.0 && y>=-3.0 && y<5.0 &&
             std::abs(z)<=1.5)?1.0:-1.0;
        return true;
    };
    const auto open=survey_connected_annex(1.5,0.0,0.0,4.5,
        escape,original);
    assert(!open.certified() &&open.open_boundary);
    auto unavailable=[](double x,double y,double z,double& sdf){
        if(x>2.0)return false;
        sdf=(y>=-3.0&&y<5.0&&std::abs(z)<=1.5)?1.0:-1.0;
        return true;
    };
    const auto unknown=survey_connected_annex(1.5,0.0,0.0,4.5,
        unavailable,original);
    assert(!unknown.certified() &&unknown.unknown);
    std::cout<<"DFL4R_ANNEX_SDF_CLASSIFICATION_PASS cells="
             <<bounded.new_air.size()<<"\n";
}
