#include "fluids/transport_core.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <iostream>
#include <vector>
using namespace sandbox::fluids;
struct BenchGeometry final : GeometryProvider {
    std::vector<SegmentGeometry> describe(const Id&) const override {
        return {{1.0,0.5,0},{1.0,0.5,0},{1.0,0.5,1}};
    }
};
int main() {
    Core core(8);
    core.register_material({"hydro:water",1000,1});
    core.add_fixed_head("headwater","hydro:water",60.0);
    BenchGeometry geometry;
    for(int i=0;i<8;++i){
        Id key="line_"+std::to_string(i);
        core.add_finite("basin_"+std::to_string(i),"hydro:water",
                        CapacityCurve({{0,0},{20,5000000}}),0);
        Portal p; p.id=key;p.source="headwater";
        p.destination="basin_"+std::to_string(i);
        p.material_id="hydro:water";p.sill_m=0;p.area_m2=0.2;p.max_lps=8000;
        core.add_link(key,p,geometry);
    }
    // Add thousands of unrelated static worlds; the solver must remain O(active links).
    for(int i=0;i<6000;++i)
        core.add_finite("unrelated_static_"+std::to_string(i),"hydro:water",
                        CapacityCurve({{0,0},{1,1000}}),1000);
    using Clock=std::chrono::steady_clock;
    std::vector<double> samples;
    samples.reserve(4096);
    for(int i=0;i<4256;++i) {
        const auto start=Clock::now();
        const auto report=core.tick();
        const auto stop=Clock::now();
        assert(report.individual_reservoir_ticks==0);
        assert(report.processed_link_ticks==8);
        if(i>=160)
            samples.push_back(std::chrono::duration<double,std::milli>(stop-start).count());
        if(i%31==0)core.audit(); // outside the solver timing.
    }
    core.audit();
    std::sort(samples.begin(),samples.end());
    const double p95=samples[static_cast<std::size_t>(std::ceil(samples.size()*.95))-1];
    const double p99=samples[static_cast<std::size_t>(std::ceil(samples.size()*.99))-1];
    const double max=samples.back();
    std::cout<<"DFL2_BENCH p95_ms="<<p95<<" p99_ms="<<p99
             <<" max_ms="<<max<<" samples="<<samples.size()
             <<" active_links=8 static_reservoirs=6000 budget=8 tick_hz=20\n";
    if(p95>2.0) {
        std::cerr<<"DFL2_BENCH_FAIL: solver p95 exceeds 2ms\n";
        return 1;
    }
    std::cout<<"DFL2_BENCH_PASS\n";
}
