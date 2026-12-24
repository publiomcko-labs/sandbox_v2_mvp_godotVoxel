#include "clean_hydraulics/implicit_basin_view.hpp"
#include "clean_hydraulics/preview_link.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using namespace sandbox::clean_hydraulics::implicit_geometry;
using Basin=ImplicitBasin;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD IMPLICIT VIEW FAIL line="<<__LINE__<<" " #x "\n";return 1;}}while(false)
struct Field {
    DependencyRoot origin,size;
    std::vector<std::uint8_t> bytes;
    template<class F> Field(DependencyRoot o,DependencyRoot s,F sample):origin(o),size(s){
        for(int z=o[2];z<o[2]+s[2];++z)for(int x=o[0];x<o[0]+s[0];++x)for(int y=o[1];y<o[1]+s[1];++y){
            const auto raw=std::uint16_t(sample(x,y,z));
            bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
        }
    }
    Sdf16Capture capture()const{return {origin,size,7,true,bytes};}
};
static double triangle_area(const std::vector<Point>& v){
    double a=0;for(std::size_t i=0;i+2<v.size();i+=3)a+=std::sqrt(norm2(cross(sub(v[i+1],v[i]),sub(v[i+2],v[i]))))*.5;return a;
}
int main(){
    // Flat free root at exact shared Y boundary contributes only below it.
    Basin::Piece p;p.full=true;p.full_volume=1;p.root={0,-1,0};p.activation=-1;
    CHECK(area(implicit_view::section(p,0))==1);
    p.root[1]=0;p.activation=0;
    CHECK(implicit_view::section(p,0).empty());
    CHECK(area(implicit_view::section(p,.5))==1);
    // Native free root enclosed by negative samples, with an internal
    // zero crossing. A planar cut at y=0.5 gives analytic half-root area.
    Basin::Piece cut;cut.root={-1,-2,0};cut.activation=-2;cut.sdf={-.5,{1,0,0}};
    double sliced=0;
    for(int i=0;i<6;++i){
        cut.part=i;cut.solid_cut=clip_polyhedron(tetrahedron(i),cut.sdf);
        if(cut.solid_cut.empty())continue;
        sliced+=area(implicit_view::section(cut,-1.5));
    }
    CHECK(std::abs(sliced-.5)<1e-8);
    // Start a signed native capture at a real lower seed. A closed trial
    // sublevel supports progressive shell and top exports without emitting
    // any internal or solid vertices or repeating pages.
    auto sample=[](int x,int y,int z){return int(std::lround(64.0*(y+1.5-(x*x+z*z)/50.0)));};
    const Field f({-17,-4,-15},{35,8,31},sample);
    Basin b(f.capture(),3,Point{0,-1.375,0},24);
    std::vector<Point> shell,top;std::size_t cursor=0,pages=0,live_pages=0;
    for(int i=0;i<200000&&b.state()==Basin::State::Pending;++i){
        b.advance(7,3,true,31,2000);
        while(cursor<b.settled().size()){
            const auto page=implicit_view::page(b,cursor,17);
            CHECK(page&&page->cursor>cursor&&page->cursor<=cursor+17&&page->total==b.settled().size());
            CHECK(page->shell.size()%3==0&&page->top.size()%3==0);
            shell.insert(shell.end(),page->shell.begin(),page->shell.end());
            top.insert(top.end(),page->top.begin(),page->top.end());
            if(!page->shell.empty()&&b.state()==Basin::State::Pending)++live_pages;
            cursor=page->cursor;++pages;
        }
    }
    CHECK(b.state()==Basin::State::Ready&&cursor==b.settled().size()&&live_pages>1&&!shell.empty()&&!top.empty());
    CHECK(std::all_of(shell.begin(),shell.end(),[](const Point& v){return v[1]<=1.5+epsilon;}));
    CHECK(std::all_of(top.begin(),top.end(),[](const Point& v){return std::abs(v[1]-1.5)<epsilon;}));
    CHECK(triangle_area(shell)>0&&triangle_area(top)>0);
    // Same owner-side rule as the Godot observer: begin small, extend
    // touched sides by a four-root page (or minimum if outside owner data),
    // retain already exported prefix and compute the same capacity.
    DependencyRoot lo{-1,-2,-1},hi{0,0,0};
    auto extent=[](DependencyRoot a,DependencyRoot z){return DependencyRoot{z[0]-a[0]+2,z[1]-a[1]+2,z[2]-a[2]+2};};
    const Field initial(lo,extent(lo,hi),sample);
    Basin grow(initial.capture(),3,Point{.03125,-1.34375,.03125},24);
    std::size_t extensions=0;
    for(int i=0;i<200000&&grow.state()!=Basin::State::Ready;++i){
        if(grow.state()==Basin::State::Pending)grow.advance(7,3,true,61,2000);
        if(grow.state()==Basin::State::CaptureRequired){
            const auto edge=grow.boundary();CHECK(edge);
            bool extended=false;
            for(int pad:{3,0}){
                auto next_lo=lo,next_hi=hi;
                bool known=true;
                for(int a=0;a<3;++a){
                    if(edge->target[a]<lo[a])next_lo[a]=edge->target[a]-pad;
                    else if(edge->target[a]>hi[a])next_hi[a]=edge->target[a]+pad;
                    if(next_lo[a]<f.origin[a]||next_hi[a]+1>=f.origin[a]+f.size[a])known=false;
                }
                if(!known)continue;
                const Field wider(next_lo,extent(next_lo,next_hi),sample);
                CHECK(grow.extend(wider.capture(),3));
                lo=next_lo;hi=next_hi;++extensions;extended=true;break;
            }
            CHECK(extended);
        }
        CHECK(grow.state()==Basin::State::Pending||grow.state()==Basin::State::Ready);
    }
    CHECK(grow.state()==Basin::State::Ready&&extensions>0&&grow.profile()&&b.profile()&&grow.profile()->ml==b.profile()->ml);
    std::cout<<"HYD IMPLICIT VIEW EXPANSION PASS expansions="<<extensions<<" parts="<<grow.settled().size()<<"\n";
    // A second extraction at a different budget must produce exactly the
    // same ordered geometry and no extra triangles.
    std::vector<Point> s2,t2;
    for(std::size_t c=0;c<cursor;){
        const auto page=implicit_view::page(b,c,512);CHECK(page&&page->cursor>c);
        s2.insert(s2.end(),page->shell.begin(),page->shell.end());t2.insert(t2.end(),page->top.begin(),page->top.end());c=page->cursor;
    }
    CHECK(s2==shell&&t2==top);
    const auto profile=b.profile();CHECK(profile&&profile->ml.back()>0);
    // Analytic paraboloid area at 3m depth. Tolerances are on the
    // piecewise-affine approximation, not an exact trilinear claim.
    const double reference=3.141592653589793*50*3;
    CHECK(std::abs(triangle_area(top)-reference)/reference<.02);
    std::cout<<"HYD IMPLICIT VIEW PAGE PASS parts="<<cursor<<" pages="<<pages<<" live_pages="<<live_pages<<" shell_triangles="<<shell.size()/3<<" top_triangles="<<top.size()/3<<" top_area_m2="<<triangle_area(top)<<" capacity_ml="<<profile->ml.back()<<"\n";
    CHECK(!implicit_view::page(b,cursor+1,17)&&!implicit_view::page(b,0,513));
    implicit_view::WaterModel water(b,*profile);
    const auto final_water=water.water(1.5),low_water=water.water(0.0);
    CHECK(final_water&&*final_water==top&&low_water&&!low_water->empty());
    CHECK(triangle_area(*low_water)<triangle_area(*final_water));
    CHECK(std::all_of(low_water->begin(),low_water->end(),[](const Point& v){return std::abs(v[1])<epsilon;}));
    CHECK(water.covers(0,0)&&!water.covers(100,100)&&water.overlaps(water)&&!water.water(2.0));
    const Field shifted({33,-4,-15},{35,8,31},[&](int x,int y,int z){return sample(x-50,y,z);});
    Basin receiver(shifted.capture(),3,Point{50,-1.375,0},24);
    for(int i=0;i<200000&&receiver.state()==Basin::State::Pending;++i)receiver.advance(7,3,true,61,2000);
    CHECK(receiver.state()==Basin::State::Ready&&receiver.profile());
    implicit_view::WaterModel other(receiver,*receiver.profile());
    CHECK(!water.overlaps(other)&&other.covers(50,0));
    PreviewCapacity cap;cap.floor_ticks=profile->floor_ticks;cap.ceiling_ticks=profile->ceiling_ticks;cap.ml=profile->ml;
    PreviewLink::Config config;config.material=2;config.source_only=true;config.mouth_tiles=0;config.source=cap;
    PreviewLink link(config);
    CHECK(!link.attach_test_receiver(cap,24,5.0,1000));
    CHECK(link.input(1,cap.maximum())==LedgerResult::Accepted&&link.advance());
    CHECK(link.state().source==cap.maximum()&&link.state().pending==0);
    CHECK(link.attach_test_receiver(cap,24,5.0,1000)&&!link.attach_test_receiver(cap,24,5.0,1000));
    CHECK(link.input(2,1000)==LedgerResult::Accepted&&link.advance());
    CHECK(link.state().transit==1000&&link.state().destination==0&&link.state().conserved);
    CHECK(link.advance()&&link.state().destination==0);
    CHECK(link.advance()&&link.state().destination==1000&&link.state().transit==0&&link.state().conserved);
    b.cancel();CHECK(!implicit_view::page(b,0,17));
    CHECK(water.water(1.5)==final_water);
    std::cout<<"HYD IMPLICIT WATER FLOW CORE PASS\n";
    std::cout<<"HYD IMPLICIT VIEW CORE PASS\n";
}
