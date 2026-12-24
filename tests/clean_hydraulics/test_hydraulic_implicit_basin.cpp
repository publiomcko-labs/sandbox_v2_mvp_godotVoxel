#include "clean_hydraulics/implicit_basin.hpp"
#include <iostream>
#include <string_view>
using namespace sandbox::clean_hydraulics;
using namespace sandbox::clean_hydraulics::implicit_geometry;
using Basin=ImplicitBasin;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD IMPLICIT FAIL line="<<__LINE__<<" " #x "\n";return 1;}}while(false)

struct Fixture {
    DependencyRoot origin,size;
    std::vector<uint8_t> bytes;
    template<class F> Fixture(DependencyRoot o,DependencyRoot s,F field):origin(o),size(s){
        for(int z=o[2];z<o[2]+s[2];++z)for(int x=o[0];x<o[0]+s[0];++x)for(int y=o[1];y<o[1]+s[1];++y){
            const int raw=field(x,y,z);const auto v=static_cast<std::uint16_t>(raw);
            bytes.push_back(uint8_t(v&255));bytes.push_back(uint8_t(v>>8));
        }
    }
    Sdf16Capture capture(std::uint64_t rev=7,bool available=true)const{return {origin,size,rev,available,bytes};}
};
static bool run(Basin& b,std::size_t budget=256){
    for(int i=0;i<1000000&&b.state()==Basin::State::Pending;++i)b.advance(7,3,true,budget,2000);
    return b.state()==Basin::State::Ready;
}
static bool near(double a,double b){return std::abs(a-b)<1e-9;}
static std::int64_t capacity(const Basin& b){const auto p=b.profile();return p?p->ml.back():-1;}
int main(){
    // Analytic clipping of a native root, with no cube tessellation.
    for(double h:{0.125,0.25,0.5,0.75,1.0}){
        double slab=0,slope=0,whole=0;
        for(int t=0;t<6;++t){
            const auto p=tetrahedron(t);
            whole+=volume(p);
            slab+=volume(clip_polyhedron(clip_polyhedron(p,[](const Point& v){return v[1]-0.25;}),[h](const Point& v){return h-v[1];}));
            slope+=volume(clip_polyhedron(clip_polyhedron(p,[](const Point& v){return v[1]-v[0];}),[h](const Point& v){return h-v[1];}));
        }
        CHECK(near(whole,1)&&near(slab,std::max(0.0,h-.25))&&near(slope,h*h*.5));
    }
    // A single positive native sample is surrounded by negative samples.
    // Exactly 24 conforming tetrahedra meet at that vertex. Each retains
    // 1/8 of its volume, so the clipped connected volume is 0.5 m^3.
    auto single=[](int x,int y,int z){return x==0&&y==0&&z==0?64:-64;};
    const Fixture f({-2,-2,-2},{5,5,5},single);
    const Point seed{0,-0.375,0};
    Basin basin(f.capture(),3,seed,16);
    CHECK(run(basin)&&capacity(basin)==500000);
    const auto p=basin.profile();
    CHECK(p&&p->ml.front()==0&&std::is_sorted(p->ml.begin(),p->ml.end()));
    CHECK(basin.metrics().root_reads==8&&basin.metrics().settled_parts==24&&basin.metrics().free_roots==0);
    Basin one(f.capture(),3,seed,16);
    CHECK(run(one,1)&&one.profile()->ml==p->ml&&one.settled()==basin.settled());
    // Progressive rise: preserve previously settled pieces and deferred
    // portals, and resume with the same final result.
    Basin rise(f.capture(),3,seed,-4);
    CHECK(run(rise)&&capacity(rise)>0&&capacity(rise)<500000);
    const auto prev=rise.metrics().settled_parts;
    const auto reads=rise.metrics().root_reads;
    CHECK(rise.raise(0,7,3,true)&&run(rise,1));
    const auto mid=capacity(rise);
    CHECK(mid>0&&mid<500000&&rise.metrics().settled_parts>=prev&&rise.metrics().root_reads>=reads);
    CHECK(rise.raise(16,7,3,true)&&run(rise)&&rise.profile()->ml==p->ml&&rise.settled()==basin.settled());
    // Disconnected horizontal and vertical cavities: empty space elsewhere
    // under the same ceiling is not owned by the seed.
    auto separated=[](int x,int y,int z){return ((x==0&&y==0&&z==0)||(x==2&&y==0&&z==0)||(x==0&&y==2&&z==0))?64:-64;};
    const Fixture holes({-2,-2,-2},{7,7,5},separated);
    Basin cavity(holes.capture(),3,seed,48);
    CHECK(run(cavity)&&capacity(cavity)==500000&&cavity.metrics().settled_parts==24);
    // Add a high connector between two lower lobes. A low sublevel
    // cannot pre-admit the downstream lobe; raising connects it.
    auto saddle=[](int x,int y,int z){return ((x==0&&y==0&&z==0)||(x==2&&y==0&&z==0)||(x==1&&y==1&&z==0)||(x==2&&y==1&&z==0))?64:-64;};
    const Fixture two({-2,-2,-2},{7,6,5},saddle);
    Basin linked(two.capture(),3,seed,0);
    CHECK(run(linked));
    const auto before=capacity(linked);CHECK(before>0);
    auto contains_second=[](const Basin& b){
        return std::any_of(b.settled().begin(),b.settled().end(),[](const auto& id){return id.first[0]>=2;});
    };
    CHECK(!contains_second(linked));
    CHECK(linked.raise(32,7,3,true)&&run(linked)&&contains_second(linked)&&capacity(linked)>before+500000);
    // An exposed capture side is not a mouth, solid wall or final volume.
    // Extend exact overlapping samples and retain the settled frontier.
    const Fixture crop({-2,-2,-2},{3,5,5},single);
    Basin expanding(crop.capture(),3,Point{-0.125,0,0},16);
    CHECK(!run(expanding)&&expanding.state()==Basin::State::CaptureRequired&&expanding.boundary()&&!expanding.profile());
    CHECK(expanding.boundary()->target[0]==0);
    const auto settled_before=expanding.metrics().settled_parts;
    CHECK(settled_before>0&&expanding.extend(f.capture(),3)&&run(expanding));
    CHECK(capacity(expanding)==500000&&expanding.metrics().expansions==1&&expanding.metrics().settled_parts==24&&expanding.metrics().root_reads==8);
    Basin changed(crop.capture(),3,Point{-0.125,0,0},16);
    CHECK(!run(changed)&&changed.state()==Basin::State::CaptureRequired);
    auto bad=f;bad.bytes[0]^=1;
    CHECK(!changed.extend(bad.capture(),3)&&changed.state()==Basin::State::Stale&&!changed.profile());
    // A positive face exactly at the ceiling is deferred, not called an
    // opening: it has no positive volume below that ceiling.
    const Fixture top({-2,-2,-2},{5,3,5},single);
    Basin topcut(top.capture(),3,seed,0);
    CHECK(run(topcut)&&capacity(topcut)>0);
    CHECK(topcut.raise(1,7,3,true)&&!run(topcut)&&topcut.state()==Basin::State::CaptureRequired&&topcut.boundary()->target[1]==0);
    // Free native roots are one implicit piece; field and resource guards.
    auto cube=[](int x,int y,int z){return x>=-2&&x<=2&&y>=-2&&y<=2&&z>=-2&&z<=2?64:-64;};
    const Fixture block({-4,-4,-4},{9,9,9},cube);
    Basin large(block.capture(),3,Point{0,0,0},48);
    CHECK(run(large)&&large.metrics().free_roots==64&&large.metrics().generated_parts<large.metrics().root_reads*6);
    CHECK(large.piece({0,0,0},-1)&&large.piece({0,0,0},-1)->solid_cut.empty());
    const auto lp=large.profile();CHECK(lp&&lp->ml.back()>64000000);
    Basin stale(f.capture(),3,seed,16);stale.advance(8,3,true,1,1000);
    CHECK(stale.state()==Basin::State::Stale&&!stale.profile());
    Basin generation(f.capture(),3,seed,16);generation.advance(7,4,true,1,1000);
    CHECK(generation.state()==Basin::State::Stale);
    Basin unknown(f.capture(),3,seed,16);unknown.advance(7,3,false,1,1000);
    CHECK(unknown.state()==Basin::State::Unknown&&!unknown.profile());
    Basin cancelled(f.capture(),3,seed,16);cancelled.cancel();
    CHECK(cancelled.advance(7,3,true,256,1000)==0&&cancelled.state()==Basin::State::Cancelled);
    Basin blocked(f.capture(),3,Point{1.5,1.5,1.5},16);
    CHECK(blocked.state()==Basin::State::SeedBlocked);
    Basin::Limits limits;limits.roots=1;
    Basin limited(f.capture(),3,seed,16,limits);
    CHECK(!run(limited)&&limited.state()==Basin::State::ResourceLimit&&!limited.profile());
    // A procedural-like smooth depression with the actual previously
    // reported 35 x 8 x 31 envelope size. Continuous reference (a paraboloid)
    // V=pi*50*depth^2/2; native sampling and piecewise affine integration
    // introduce an approximation, which is tested, not claimed exact.
    auto smooth=[](int x,int y,int z){
        return int(std::lround(64.0*(y+1.5-(x*x+z*z)/50.0)));
    };
    const Fixture realistic({-17,-4,-15},{35,8,31},smooth);
    const auto start=std::chrono::steady_clock::now();
    Basin terrain(realistic.capture(),3,Point{0,-1.375,0},24);
    CHECK(run(terrain));
    const auto volume_ml=capacity(terrain);
    const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count();
    const double reference=3.141592653589793*50.0*3.0*3.0/2.0*1000000;
    CHECK(std::abs(double(volume_ml)-reference)/reference<0.02);
    CHECK(terrain.metrics().root_reads<7140&&terrain.metrics().generated_parts<terrain.metrics().root_reads*6);
    std::cout<<"HYD IMPLICIT BOWL PASS samples=8680 roots="<<terrain.metrics().root_reads<<" full="<<terrain.metrics().free_roots<<" parts="<<terrain.metrics().generated_parts<<" volume_ml="<<volume_ml<<" analytic_reference_ml="<<std::llround(reference)<<" elapsed_ms="<<elapsed<<"\n";
    // Native root approximation is explicit for non-affine sample patterns.
    CHECK(basin.metrics().non_affine_roots>0);
    std::cout<<"HYD IMPLICIT ANALYTIC PASS volume_ml=500000 slope_and_slab=true\n";
    std::cout<<"HYD IMPLICIT CONNECTIVITY PASS detached_surface_and_cave=true saddle=true progressive=true\n";
    std::cout<<"HYD IMPLICIT CAPTURE PASS retained_parts="<<settled_before<<" reads="<<expanding.metrics().root_reads<<" changed_overlap_rejected=true\n";
    std::cout<<"HYD IMPLICIT COMPACT PASS native_roots="<<large.metrics().root_reads<<" full_roots="<<large.metrics().free_roots<<" parts="<<large.metrics().generated_parts<<" settled="<<large.metrics().settled_parts<<" capacity_ml="<<lp->ml.back()<<"\n";
    std::cout<<"HYD IMPLICIT CORE PASS\n";
}
