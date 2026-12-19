#pragma once
#include "discovery.hpp"
namespace sandbox::clean_hydraulics {
enum class FaceKind { Connected, Solid, Mixed, SearchLimit, Unknown, ExplicitOutlet };
enum class DomainKind { Pending, Unknown, Stale, ResourceLimit, NoFreeSeed, Inconclusive, ClosedCandidate, OutletCandidate };
struct FaceKey { Root cell; int axis; int direction; };
struct FrontierSummary {
    DomainKind kind=DomainKind::Pending;
    std::array<std::size_t,6> faces{};
    std::size_t descending_faces=0;
};
// Outlet evidence is supplied by the caller, not inferred from the envelope.
// True must mean a certified exterior continuation for this exact face/revision.
// This is a snapshot diagnostic, not a live terrain or reservoir certificate.
template<class OutletProof> FrontierSummary inspect_frontier(const Discovery& d,std::uint64_t revision,OutletProof&& outlet) {
    FrontierSummary s;
    if(revision!=d.revision()||d.state()==DiscoveryState::Stale){s.kind=DomainKind::Stale;return s;}
    switch(d.state()) {
    case DiscoveryState::Pending:return s;
    case DiscoveryState::Unknown:s.kind=DomainKind::Unknown;return s;
    case DiscoveryState::ResourceLimit:s.kind=DomainKind::ResourceLimit;return s;
    case DiscoveryState::Stale:s.kind=DomainKind::Stale;return s;
    case DiscoveryState::Complete:break;
    }
    if(d.settled().empty()){s.kind=d.mixed().empty()?DomainKind::NoFreeSeed:DomainKind::Inconclusive;return s;}
    for(const auto& entry:d.settled()) {
        const auto& p=entry.first;
        for(int axis=0;axis<3;++axis)for(int direction:{-1,1}) {
            auto q=p;const auto v=std::int64_t(p[axis])+direction;
            FaceKind k=FaceKind::Unknown;
            if(v<d.envelope().lo[axis]||v>d.envelope().hi[axis]) {
                k=outlet(FaceKey{p,axis,direction},revision)?FaceKind::ExplicitOutlet:FaceKind::SearchLimit;
            } else {
                q[axis]=static_cast<std::int32_t>(v);
                if(d.settled().count(q))k=FaceKind::Connected;
                else if(d.blocked().count(q))k=FaceKind::Solid;
                else if(d.mixed().count(q))k=FaceKind::Mixed;
            }
            ++s.faces[static_cast<std::size_t>(k)];
            if(axis==1&&direction==-1&&(k==FaceKind::Connected||k==FaceKind::ExplicitOutlet))++s.descending_faces;
        }
    }
    const auto n=[&](FaceKind k){return s.faces[static_cast<std::size_t>(k)];};
    if(n(FaceKind::Unknown))s.kind=DomainKind::Unknown;
    else if(n(FaceKind::Mixed)||n(FaceKind::SearchLimit))s.kind=DomainKind::Inconclusive;
    else if(n(FaceKind::ExplicitOutlet))s.kind=DomainKind::OutletCandidate;
    else s.kind=DomainKind::ClosedCandidate;
    return s;
}
}
