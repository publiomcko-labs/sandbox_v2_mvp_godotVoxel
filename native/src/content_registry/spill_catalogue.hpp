#pragma once
#include "fluid_binding.hpp"
#include "../clean_hydraulics/scout_sink.hpp"

namespace sandbox::content {
// Immutable, pinned world+seed-scoped mod records, NOT live mass-disposal
// authorization. Only explicitly opted-in DOM8C observation uses them.
// WorldSession constructs the complete list; the caller cannot inject or
// omit entries from this provenance class. Geometry/GEO epoch remains
// separately proven by the existing trace/lease.
inline std::optional<std::vector<clean_hydraulics::ScoutSinkDeclaration>> spill_catalogue(
    const Snapshot& snapshot,const std::string& world,std::int64_t seed,
    std::uint64_t revision,std::uint64_t generation){
    if(!identifier(world)||seed<0||!generation)return {};
    std::vector<clean_hydraulics::ScoutSinkDeclaration> sinks;
    for(std::size_t i=0;i<snapshot.records.size();++i){
        const auto& record=snapshot.records[i];
        if(record.type!="spill_observation_sink")continue;
        const auto& d=record.data;
        try{
            (void)validate_spill_observation_sink(d);
            if(str(d.at("world"))!=world||spill_integer(d.at("seed"),0,2147483000)!=seed)continue;
            if(sinks.size()==256)return {};
            const auto material=fluid_id(snapshot,str(d.at("material")));
            if(!material)return {};
            clean_hydraulics::CellKey cell;
            cell.level=static_cast<int>(spill_integer(d.at("level"),0,4));
            for(std::size_t a=0;a<3;++a){
                cell.root[a]=static_cast<int32_t>(spill_integer(d.at("root").at(a),-134217728,134217726));
                cell.offset[a]=static_cast<int>(spill_integer(d.at("offset").at(a),0,15));
            }
            (void)clean_hydraulics::edge(cell);
            sinks.push_back({static_cast<std::uint64_t>(i)+1,material,revision,generation,cell,true,true});
        }catch(const std::exception&){return {};}
    }
    return sinks;
}
}
