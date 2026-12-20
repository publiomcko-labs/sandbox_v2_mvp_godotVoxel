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
    std::uint64_t generation=0;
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
 // GEO7 path: never accept legacy captures or a generation that changed
 // during the read. The generation provider must return zero while gated.
template<class CaptureProvider,class GenerationProvider>
FieldCell scout_geo7_read(CaptureProvider&& capture,GenerationProvider&& generation,
    const DependencyRoot& root,std::uint64_t revision,std::uint64_t expected){
    FieldCell unknown;unknown.revision=revision;
    if(!expected||generation()!=expected)return unknown;
    const auto snapshot=capture(root);
    if(snapshot.generation!=expected||generation()!=expected)return unknown;
    const auto result=scout_geo_cell(snapshot,root,revision);
    return generation()==expected?result:unknown;
}

 // Register before reading, including reads that ultimately return Unknown.
 // The runtime owns the registration lifetime and incremental cleanup.
template<class CaptureProvider,class GenerationProvider,class RegisterProvider>
FieldCell scout_geo7_owned_read(CaptureProvider&& capture,GenerationProvider&& generation,
    RegisterProvider&& retain,const DependencyRoot& root,std::uint64_t revision,
    std::uint64_t expected,std::uint64_t owner){
    FieldCell unknown;unknown.revision=revision;
    if(!owner||!expected||generation()!=expected)return unknown;
    if(!retain(owner,root,expected)||generation()!=expected)return unknown;
    return scout_geo7_read(capture,generation,root,revision,expected);
}

}
