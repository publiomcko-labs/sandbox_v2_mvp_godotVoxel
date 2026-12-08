#include "fluids/rpl2_basins.hpp"
#include "real_input.hpp"
#include <fstream>
#include <iostream>
#include <iomanip>
#include <cassert>
using namespace sandbox::rpl;
namespace sandbox::rpl {
struct G21RuntimeFixture {
    static Vec3 v(const std::array<double,3>& a){return {a[0],a[1],a[2]};}
    static void run(const char* file){
        std::map<std::tuple<int,int,int>,double> grid;
        std::ifstream in(file);int x,y,z;double val;
        while(in>>x>>y>>z>>val)grid[{x,y,z}]=val;
        auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=37)return std::nullopt;
            const int a=static_cast<int>(std::floor(p.x)),b=static_cast<int>(std::floor(p.y)),c=static_cast<int>(std::floor(p.z));
            double d[2][2][2];for(int i=0;i<2;++i)for(int j=0;j<2;++j)for(int k=0;k<2;++k){
                auto it=grid.find({a+i,b+j,c+k});if(it==grid.end())return std::nullopt;d[i][j][k]=it->second;
            }
            auto lerp=[](double u,double w,double t){return u+(w-u)*t;};
            const double fx=p.x-a,fy=p.y-b,fz=p.z-c;
            return lerp(lerp(lerp(d[0][0][0],d[1][0][0],fx),lerp(d[0][1][0],d[1][1][0],fx),fy),
                        lerp(lerp(d[0][0][1],d[1][0][1],fx),lerp(d[0][1][1],d[1][1][1],fx),fy),fz);
        };
        assert(real_path.size()==261&&!g21_exterior_direction(real_path));
        std::cout<<std::setprecision(17)<<"REAL_ROUNDED_DIRECTION_FAIL grid="<<grid.size()<<"\n";
        // Validate the floor witnesses with the same production sampler/column
        // algorithm. Reconstructed LOD0 residency is not historical residency.
        r14::RevisionCache cache(37);cache.next_frame(100000);
        int checked=0;double maxerr=0;bool free=true;
        for(std::size_t i=real_path.size()-10;i<real_path.size();++i){
            auto p=v(real_path[i]);auto f=r14::g20_column_floor(p,37,sdf,cache);
            auto s=sdf(p,37);if(!s||*s<=r14::g20_cut_margin)free=false;
            if(f){++checked;maxerr=std::max(maxerr,std::abs(*f-real_bed[i]));}
            std::cout<<"WITNESS i="<<i<<" floor="<<(f?*f:999.)<<" recorded="<<real_bed[i]<<" sdf="<<(s?*s:999.)<<"\n";
        }
        const bool terrain_ok=checked==10&&free&&maxerr<=.003;
        std::cout<<"TERRAIN_WITNESS_MATCH "<<terrain_ok<<" checked="<<checked<<" max_error="<<maxerr<<"\n";
        sandbox::fluids::StaticRecipe recipe;recipe.seed=20261119;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        Basin b;b.id="B";b.anchor=v(B_anchor);b.bottom_m=B_bottom;b.revision=37;b.spacing_m=.375;b.g20.initialized=true;b.g20.refined=true;
        auto& g=b.geometry;g.state="r14_spill_bounded";g.bottom_m=b.bottom_m;g.top_m=B_head+.07;
        g.physical_sill=true;g.open_boundary=true;g.spill_head_m=sill;
        // Only observed head/volume/retention anchors, not the missing curve.
        g.capacity={{B_bottom,0},{sill,123413},{B_head,153852},{g.top_m,162299}};
        auto a=v(mouth_throat),z0=v(mouth_exit);a.y=z0.y=flow_y;
        g.spill_edges.push_back({a.x,a.y,a.z,z0.x,z0.y,z0.z});g.spill_paths.push_back(real_path);
        r14::SillProof proof;proof.accepted=true;proof.candidate=0;proof.sill_m=sill;proof.flow_y=flow_y;
        proof.flow_area_m2=.0128;proof.flow_width_m=.16;proof.receiving_owner="C";proof.receiving_revision=37;proof.receiving_generation=1075;
        proof.receiving_head_m=C_head;proof.minimum_birth_certified=false;b.r14_outlets.push_back(proof);
        Reservoir rb;rb.id="B";rb.material="hydro:water";rb.terrain_revision=37;rb.litres=153852;
        rb.capacity=Capacity({{B_bottom,0},{sill,123413},{B_head,153852},{g.top_m,162299}});w.core_.add_reservoir(rb);
        Reservoir rc;rc.id="C";rc.material="hydro:water";rc.terrain_revision=37;rc.litres=16153;
        rc.capacity=Capacity({{C_bottom,0},{C_head,16153},{-1.18541991527298,36469}});w.core_.add_reservoir(rc);
        Basin c;c.id="C";c.anchor=v(C_anchor);c.bottom_m=C_bottom;c.revision=37;c.spacing_m=.375;c.g20.initialized=true;
        c.geometry.state="closed";c.geometry.bottom_m=C_bottom;c.geometry.top_m=-1.18541991527298;
        c.geometry.capacity={{C_bottom,0},{C_head,16153},{c.geometry.top_m,36469}};
        c.surface_generation=1075;
        // No invented certified footprint. Empty indices are only a
        // structural scaffold; no owner-dependent result can be historical.
        w.basins_.emplace("C",std::move(c));
        b.surface_generation=18;
        auto& owner=w.basins_.emplace("B",std::move(b)).first->second;
        assert(w.install_g20_lips(owner,37)==1);
        auto id=owner.outlets.front();auto mouth=w.core_.opening(id).geometry;
        assert(!mouth.particle_route_certified);
        std::vector<std::array<double,3>> revised;
        if(terrain_ok){
            std::cout<<"REAL_TERRAIN_RECONSTRUCTED_PREFIX BEGIN owner_indices=MISSING\n";
            auto state=w.g21_try_terminal_continuation(owner,mouth,real_path,37,sdf,revised);
            r14::diag_stage=nullptr;
            std::cout<<"REAL_TERRAIN_RECONSTRUCTED_PREFIX END state="<<static_cast<int>(state)<<" repaired="<<revised.size()<<"\n";
            // Independent birth test: not a claim the historical helper reached it.
            r14::diag_stage="ISOLATED_ORIGINAL_BIRTH";
            auto traced=[&](Vec3 p,std::uint64_t rev){auto s=sdf(p,rev);r14::diag_sample(p,rev,s,"DIRECT");return s;};
            auto birth=w.core_.probe_minimum_birth(mouth,37,traced);
            r14::diag_stage=nullptr;
            std::cout<<"ISOLATED_ORIGINAL_BIRTH state="<<static_cast<int>(birth)<<"\n";
        }else std::cout<<"REAL_PREFIX_WITHHELD terrain_witness_missing_or_mismatch\n";
        // Reproduce retry state machine, deliberately controlled. Force a
        // deterministic solid continuation, not a model of the real terrain.
        auto solid=[](Vec3,std::uint64_t)->std::optional<double>{return -.1;};
        auto key="g21_terminal_continuation_unproved:"+id;
        std::cout<<"CONTROLLED_RETRY BEGIN\n";
        w.tick_=20;w.g21_refresh_downstream(37,solid);r14::diag_stage=nullptr;
        auto n=w.survey_reasons_[key];assert(n==1);
        w.core_.suspend_opening_unknown(id);
        auto& retry=w.g21_terminal_retry_[id];retry.unknown=true;
        w.tick_=40;
        const auto& last=real_path.back();
        auto tile=std::make_pair(w.g21_owner_tile(last[0]),w.g21_owner_tile(last[2]));
        w.g21_owner_tile_epoch_[tile]=++w.g21_owner_epoch_;
        w.g21_refresh_downstream(37,solid);r14::diag_stage=nullptr;
        assert(w.survey_reasons_[key]==n);
        std::cout<<"CONTROL_UNKNOWN_BLOCKS_CHANGED_EPOCH_AND_UNKNOWN_RETRY\n";
        w.core_.recertify_opening(mouth);
        w.tick_=60;w.g21_refresh_downstream(37,solid);r14::diag_stage=nullptr;
        assert(w.survey_reasons_[key]==n+1);
        std::cout<<"CONTROL_RECERTIFICATION_RESUMES\n";
        assert(w.core_.reservoir("B").litres==153852&&w.core_.reservoir("C").litres==16153&&w.core_.audit("hydro:water").exact());
        std::cout<<"G21_CONTINUATION_FOCAL_PASS ledger=1\n";
    }
};
}
int main(int argc,char** argv){assert(argc==2);G21RuntimeFixture::run(argv[1]);}
