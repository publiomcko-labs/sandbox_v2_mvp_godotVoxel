#pragma once
#include "field_adapter.hpp"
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
    return Sdf16Capture{capture.origin,{2,2,2},capture.revision,true,capture.bytes}.read(root,revision);
}
template<class CaptureProvider> FieldCell scout_geo_read(CaptureProvider&& capture,
    const DependencyRoot& root,std::uint64_t revision){
    const auto snapshot=capture(root);
    return scout_geo_cell(snapshot,root,revision);
}
}
