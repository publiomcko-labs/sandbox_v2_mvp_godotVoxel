#include "fluids/dfl4_partition.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <numeric>
using namespace sandbox::fluids;
static std::vector<DomainFootprint> two_pockets_with_neck() {
    // Physical test independent of any solver route: two broad cavities
    // connected only by a 0.75m-thick neck, 3 floors of real air cells.
    std::vector<DomainFootprint> slices;
    for(int y=0;y<3;++y) {
        DomainFootprint layer;
        layer.head=0.75*(y+1);
        for(int x=-4;x<=4;++x) {
            for(int z=-2;z<=2;++z) {
                if(std::abs(x)<=1 && z!=0)continue;
                layer.centers_xz.emplace_back(x*0.75,z*0.75);
            }
        }
        slices.push_back(std::move(layer));
    }
    return slices;
}
int main() {
    const auto old=two_pockets_with_neck();
    const auto full=[](double,double,double,double& sdf) {
        sdf=1.0;return true;
    };
    const auto wall=[](double x,double,double,double& sdf) {
        sdf=std::abs(x)<0.3?-1.0:1.0;
        return true;
    };
    auto contiguous=partition_old_wet_footprint(
        old,0,0,0,0.75,2.25,4096,full);
    assert(contiguous.known());
    assert(contiguous.components.size()==1);
    const auto post=partition_old_wet_footprint(
        old,0,0,0,0.75,2.25,4096,wall);
    assert(post.known());
    assert(post.state=="split");
    assert(post.components.size()==2);
    assert(post.total_capacity<contiguous.total_capacity);
    const Litres mass=std::min<Litres>(18000,post.total_capacity);
    const auto share=apportion_partition(post,mass);
    assert(share.valid);
    assert(share.assigned.size()==2);
    assert(share.assigned[0]>0 && share.assigned[1]>0);
    assert(share.displacement==0);
    assert(share.assigned[0]+share.assigned[1]==mass);
    const auto overflow=apportion_partition(
        post,post.total_capacity+731);
    assert(overflow.valid && overflow.displacement==731);
    assert(std::accumulate(overflow.assigned.begin(),
                overflow.assigned.end(),Litres{0})==post.total_capacity);
    const auto unknown=partition_old_wet_footprint(
        old,0,0,0,0.75,2.25,4096,
        [](double x,double,double,double& sdf) {
            if(x>0.75)return false;
            sdf=1;return true;
        });
    assert(!unknown.known());
    std::cout<<"DFL4_C_SDF_SPLIT_PARTITION_PASS components="<<
        post.components.size()<<" total="<<post.total_capacity
        <<" head_ownership="<<mass<<"\n";
}
