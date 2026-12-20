#pragma once
#include "scout_job.hpp"
#include "scout_dom.hpp"
namespace sandbox::clean_hydraulics {
// The orchestrator must advance epoch on stock or availability changes.
template<class Provider>
ScoutWork scout_ledger_destination(ScoutJob& job,Provider& get,DomainPublication& dom,
    const Ledger& ledger,const std::vector<ScoutSinkDeclaration>& sinks,
    std::uint64_t revision,std::uint64_t epoch){
    const auto& request=job.request();
    dom.observe(revision);
    const auto source=dom.token(request.source);
    const auto generation=source?source->generation:0;
    auto level=[&](std::uint64_t id,DomainLifecycle::Token token)->std::optional<std::int64_t>{
        const auto current=dom.token(id);
        if(!current||current->authority!=token.authority||current->generation!=token.generation||current->revision!=token.revision)return {};
        return scout_ledger_level(dom,ledger,id,request.material,revision);
    };
    return job.advance_destination(get,dom,level,request.material,sinks,revision,generation,epoch);
}
}
