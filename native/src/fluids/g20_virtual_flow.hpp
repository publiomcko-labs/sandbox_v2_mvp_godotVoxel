#pragma once
// G20.3 — revisioned geometric virtual sections and conservative owner
// transfer. There is no mass-owning lattice and no artificial emitter.
#include "g20_cut_geometry.hpp"
namespace sandbox::rpl::r14 {
struct G20WetSection {
    Vec3 a{},b{};
    double low_m=0,high_m=0,width_m=0;
};
struct G20InterfaceReceipt {
    std::vector<G20WetSection> sections;
    std::uint64_t revision=0;
    bool geometry_dirty=true;
    std::string state="PENDING_SECTION";
    double area_m2=0,head_a=0,head_b=0,residual_litres=0;
    Litres a_to_b=0,b_to_a=0;
    Litres relay_a_to_b=0,relay_b_to_a=0; // subset of total accepted interface flow
    std::size_t queries=0;
};
using G20FaceKey=std::array<std::int64_t,4>;
inline G20FaceKey g20_face_key(const std::array<double,3>& a,
                               const std::array<double,3>& b){
    return {std::llround(a[0]*1000000),std::llround(a[2]*1000000),
            std::llround(b[0]*1000000),std::llround(b[2]*1000000)};
}
inline std::vector<G20WetSection> g20_match_virtual_faces(
        const DomainCertificate& a,const DomainCertificate& b,double spacing){
    std::vector<G20WetSection> result;
    if(!a.virtual_partition||!b.virtual_partition||a.unknown||b.unknown)return result;
    std::multimap<G20FaceKey,const sandbox::fluids::DomainInterfaceFace*> reverse;
    for(const auto& f:b.virtual_faces)reverse.emplace(g20_face_key(f.outside,f.inside),&f);
    for(const auto& f:a.virtual_faces){
        const auto range=reverse.equal_range(g20_face_key(f.inside,f.outside));
        for(auto it=range.first;it!=range.second;++it){
            const auto& other=*it->second;
            const double low=std::max(f.low_m,other.low_m);
            const double high=std::min(f.high_m,other.high_m);
            if(high-low<=0.002)continue;
            result.push_back({{f.inside[0],0,f.inside[2]},
                {f.outside[0],0,f.outside[2]},low,high,spacing});
        }
    }
    return result;
}
struct G20MergeReceipt {
    Id owner_a,owner_b,material;
    std::uint64_t revision=0,geometry_revision_a=0,geometry_revision_b=0;
    double head_a=0,head_b=0,wet_area_m2=0,merged_head=0;
    Litres litres_a=0,litres_b=0,merged_litres=0,merged_capacity=0,direct_before=0,displaced_litres=0;
    std::size_t sections=0,wet_sections=0,probes=0,owners_before=0,owners_after=0;
};
struct G20AreaProof {
    GeometryState state=GeometryState::Solid;
    double area_m2=0;
    std::size_t probes=0,wet_sections=0;
};
// Count only sampled mutually wet portions. A virtual boundary alone has
// zero flow authority. Reprobe the actual passage even at unchanged revision
// because terrain residency can change independently of revision.
template<class Sampler>
G20AreaProof g20_wet_section_area(const std::vector<G20WetSection>& sections,
        double head_a,double head_b,std::uint64_t rev,Sampler&& sdf,
        std::size_t max_sections=16){
    G20AreaProof out;
    std::size_t tested=0;
    for(const auto& s:sections){
        const double wet_top=std::min({s.high_m,head_a,head_b});
        const double h=wet_top-s.low_m;
        if(h<0.005||s.width_m<=0)continue;
        if(tested++>=max_sections)break;
        const Vec3 d=unit(s.b-s.a),side{-d.z,0,d.x};
        const double half=s.width_m*0.25;
        bool clear=true;
        for(double t:{0.0,0.25,0.5,0.75,1.0}){
            if(!clear)break;
            for(double y:{0.2,0.5,0.8}){
                if(!clear)break;
                for(double dx:{-half,0.0,half}){
                    Vec3 p=s.a+(s.b-s.a)*t+side*dx;
                    p.y=s.low_m+h*y;
                    ++out.probes;
                    const auto v=sdf(p,rev);
                    if(!v||!std::isfinite(*v)){
                        out.state=GeometryState::Unknown;out.area_m2=0;return out;
                    }
                    if(*v<=g20_cut_margin){clear=false;break;}
                }
            }
        }
        // Only the inset rectangular section is credited, not the whole
        // square between centre samples or an unprobed exterior strip.
        if(clear){out.area_m2+=2*half*h*0.6;++out.wet_sections;}
    }
    if(out.area_m2>0)out.state=GeometryState::Free;
    return out;
}
// Never move enough water to invert the head difference. A residual below
// one integer litre waits rather than oscillating between the owners.
inline Litres g20_equalization_limit(const Reservoir& from,const Reservoir& to){
    if(from.material!=to.material||from.kind!=ReservoirKind::Finite||
       to.kind!=ReservoirKind::Finite||from.head()<=to.head())return 0;
    Litres low=0,high=std::min(from.litres,to.capacity.maximum()-to.litres);
    while(low<high){
        const Litres mid=low+(high-low)/2+1;
        if(from.capacity.head(from.litres-mid)>=to.capacity.head(to.litres+mid))
            low=mid;else high=mid-1;
    }
    return low;
}
inline Litres g20_flow_amount(const Reservoir& from,const Reservoir& to,
            double area,double dt,double& residual){
    const Litres limit=g20_equalization_limit(from,to);
    if(limit<=0||!std::isfinite(area)||area<=0||dt<=0){residual=0;return 0;}
    const double delta=from.head()-to.head();
    const double demand=0.62*area*std::sqrt(2*gravity_mps2*delta)*1000.0*dt+residual;
    if(!std::isfinite(demand)||demand<0||demand>1e12){residual=0;return 0;}
    const auto whole=static_cast<Litres>(std::floor(demand));
    residual=demand-static_cast<double>(whole);
    return std::min(limit,whole);
}
} // namespace sandbox::rpl::r14
