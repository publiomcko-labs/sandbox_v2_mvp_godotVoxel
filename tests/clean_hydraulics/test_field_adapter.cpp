#include "clean_hydraulics/field_adapter.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    std::vector<std::uint8_t> bytes(3*2*2*2);
    for(std::size_t i=0;i<bytes.size()/2;++i){bytes[2*i]=static_cast<std::uint8_t>(i+1);}
    Sdf16Capture c{{-3,4,5},{3,2,2},7,true,bytes};
    auto f=c.read({-2,4,5},7);assert(f.available);
    for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)assert(f.corners[z*4+x*2+y]==float(z*6+(1+x)*2+y+1)/32767.0f*500.0f);
    assert(!c.read({-1,4,5},7).available);assert(!c.read({-2,4,5},8).available);
    c.available=false;assert(!c.read({-2,4,5},7).available);c.available=true;
    c.bytes=std::span<const std::uint8_t>(bytes).first(2);assert(!c.read({-2,4,5},7).available);c.bytes=bytes;
    bytes[0]=0;bytes[1]=128;assert(c.read({-3,4,5},7).corners[0]==-500.0f);
    auto get=[&](const DependencyRoot& r){return c.read(r,7);};
    RecordingField rec(7,2);assert(rec.read({-3,4,5},get).available);assert(rec.read({-3,4,5},get).available);assert(rec.reads()->size()==1);
    assert(!rec.read({99,4,5},get).available);assert(rec.reads()->size()==1);
    assert(rec.read({-2,4,5},get).available);bytes[0]=1;bytes[1]=0;assert(!rec.read({-3,4,5},get).available);assert(rec.failed()&&!rec.reads());
    RecordingField limited(7,1);assert(limited.read({-3,4,5},get).available);assert(!limited.read({-2,4,5},get).available);assert(limited.failed());
    std::cout<<"DOM6A PASS\n";
}
