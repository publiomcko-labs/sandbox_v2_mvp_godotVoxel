#pragma once
#include "dependencies.hpp"
#include <span>
namespace sandbox::clean_hydraulics {
// GEO capture contract: exactly one 2x2x2 native root, ZXY, little endian.
// Coordinates are terrain-local, not world coordinates.
struct ScoutGeoCapture {
    DependencyRoot origin{};
    std::uint64_t revision=0;
    bool available=false;
    std::span<const std::uint8_t> bytes{};
};
inline FieldCell scout_geo_cell(const ScoutGeoCapture& capture,
    const DependencyRoot& root,std::uint64_t revision){
    FieldCell result;result.revision=revision;
    if(!capture.available||capture.origin!=root||capture.revision!=revision||
        capture.bytes.size()!=16)return result;
    for(std::size_t i=0;i<8;++i){
        const int raw=int(capture.bytes[2*i])+256*int(capture.bytes[2*i+1]);
        const int signed_raw=raw>=32768?raw-65536:raw;
        result.corners[i]=std::max(float(signed_raw)/32767.0f,-1.0f)*(1.0f/0.002f);
    }
    result.available=true;return result;
}
template<class CaptureProvider> FieldCell scout_geo_read(CaptureProvider&& capture,
    const DependencyRoot& root,std::uint64_t revision){
    const auto snapshot=capture(root);
    return scout_geo_cell(snapshot,root,revision);
}
}
