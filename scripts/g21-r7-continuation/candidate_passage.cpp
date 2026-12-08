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
    static bool run(const char* file){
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
        if(grid.size()!=726||real_path.size()!=261){std::cout<<"INPUT_MISMATCH\n";return false;}
        const bool original_direction=static_cast<bool>(g21_exterior_direction(real_path));
        if(original_direction){std::cout<<"ORIGINAL_DIRECTION_UNEXPECTED\n";return false;}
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
        if(!terrain_ok)return false;
        std::size_t queries=0,unknown=0;
        auto counted=[&](Vec3 p,std::uint64_t rev){
            ++queries;auto d=sdf(p,rev);
            if(!d)++unknown;
            return d;
        };
        const auto original_birth=w.core_.probe_minimum_birth(mouth,37,counted);
        std::cout<<"ORIGINAL_BIRTH state="<<static_cast<int>(original_birth)<<
            " queries="<<queries<<" unknown="<<unknown<<std::endl;
        if(original_birth!=GeometryState::Solid)return false;
        const auto local_path=ReservoirSystem::certify_spill_path(real_path,mouth.exit.y,37,counted);
        const auto path3d=g21_certify_path_3d(real_path,37,counted);
        std::cout<<"ORIGINAL_CHAIN flat="<<static_cast<int>(local_path)
            <<" spatial="<<static_cast<int>(path3d)<<" queries="<<queries
            <<" unknown="<<unknown<<std::endl;
        Opening repaired=mouth;std::vector<std::array<double,3>> revised;
        const auto before=w.core_.reservoir("B").litres;
        const auto state=w.g21_try_terminal_continuation(owner,mouth,real_path,37,counted,revised,&repaired);
        std::cout<<"CANDIDATE_LOCAL_CONTINUATION state="<<static_cast<int>(state)
            <<" points="<<revised.size()<<" queries="<<queries<<" unknown="<<unknown
            <<" owner_indices=MISSING occupancy=EMPTY_CONTROL"<<std::endl;
        if(state!=GeometryState::Free){
            std::cout<<"PASSAGE_NOT_PROVED C_ARRIVAL=NOT_EVALUATED\n";return false;
        }
        if(revised.size()<=real_path.size()||!g21_exterior_direction(revised)||
           repaired.sill_m!=mouth.sill_m||
           w.core_.probe_minimum_birth(repaired,37,counted)!=GeometryState::Free)return false;
        std::cout<<"REPAIRED_POSE throat="<<repaired.throat.x<<","<<repaired.throat.y<<","<<repaired.throat.z
            <<" exit="<<repaired.exit.x<<","<<repaired.exit.y<<","<<repaired.exit.z
            <<" area="<<repaired.area_m2<<" width="<<repaired.weir_width_m
            <<" sill="<<repaired.sill_m<<std::endl;
        // Receiver is not independently proved: use the anonymous local
        // outlet. Production Core and MotionCore, no mass injection,
        // teleport, remap, clearance relaxation or invented C footprint.
        repaired.downstream_owner.clear();repaired.particle_route_certified=true;
        w.core_.recertify_opening(repaired);
        bool crossed=false;Litres emitted=0;int steps=0;
        for(;steps<240&&!crossed;++steps){
            const auto q=w.motion_.step(.05,37,counted);
            emitted=add_exact(emitted,q.emission.emitted_litres);
            if(emitted>0)w.core_.close_opening(id);
            for(const auto& p:w.core_.parcels()){
                if(p.source_opening!=id)continue;
                const bool exterior=ReservoirSystem::crossed_exterior_witness(revised,p.position_m,p.half_axes_m);
                crossed|=exterior;
                std::cout<<"MOVING step="<<steps<<" id="<<p.id<<" litres="<<p.litres
                    <<" center="<<p.position_m.x<<","<<p.position_m.y<<","<<p.position_m.z
                    <<" exterior="<<exterior<<" suspended="<<q.suspended
                    <<" conflicts="<<q.terrain_conflicts<<std::endl;
            }
            if(!w.core_.audit("hydro:water").exact())return false;
            if(w.core_.reservoir("B").litres!=before-emitted)return false;
        }
        const auto ledger=w.core_.audit("hydro:water");
        const bool exact=ledger.exact()&&w.core_.reservoir("C").litres==16153&&ledger.parcels==emitted;
        std::cout<<"CANDIDATE_LOCAL_MOTION steps="<<steps<<" emitted="<<emitted
            <<" crossed="<<crossed<<" ledger="<<exact<<" unknown="<<unknown
            <<" C_ARRIVAL=NOT_EVALUATED full_owner_departure=NOT_EVALUATED"<<std::endl;
        return exact&&emitted>0&&crossed;
    }
};
}
int main(int argc,char** argv){if(argc!=2)return 2;return G21RuntimeFixture::run(argv[1])?0:1;}
