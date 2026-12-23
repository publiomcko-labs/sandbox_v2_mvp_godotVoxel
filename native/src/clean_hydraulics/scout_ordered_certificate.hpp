#pragma once
#include "scout_capsule_certificate.hpp"
namespace sandbox::clean_hydraulics {
// Observation ownership is not water/reservoir ownership. The existing
// GEO7 lease and exact raw SDF16 read set remain live until consumption.
class ScoutOrderedCertificate {
    std::uint64_t rev_,gen_;
    ScoutGeoLease lease_;
    ScoutDependencies deps_;
    std::map<DependencyRoot,std::array<std::uint8_t,16>> bytes_;
    std::size_t pieces_=0,steps_=0,eligible_=0,free_=0,supported_=0,recovery_supported_=0,penetration_=0,blocked_=0,limits_=0,ops_=0;
    std::array<std::size_t,3> physical_blocked_{},physical_free_{},by_kind_{};
    std::array<std::size_t,3> first_penetration_{};
    std::size_t normal_matches_=0;
    bool failed_=false,sealed_=false,retiring_=false,saw_cast_=false,have_anchor_=false;
    CapsulePoint anchor_{},previous_{};
    template<class Capture,class Current,class Retain>
    FieldCell read(Capture& capture,Current& current,Retain& retain,const DependencyRoot& root){
        const auto checked=[&](const DependencyRoot& r){
            auto snap=capture(r);
            if(!snap.available||snap.origin!=r||snap.revision!=rev_||snap.generation!=gen_||snap.bytes.size()!=16){failed_=true;return ScoutGeoCapture{};}
            std::array<std::uint8_t,16> exact{};std::copy(snap.bytes.begin(),snap.bytes.end(),exact.begin());
            const auto it=bytes_.find(r);
            if(it==bytes_.end()){
                if(sealed_||bytes_.size()>=32768){failed_=true;return ScoutGeoCapture{};}
                bytes_.emplace(r,exact);
            }else if(it->second!=exact){failed_=true;return ScoutGeoCapture{};}
            return snap;
        };
        const auto field=lease_.read(checked,current,retain,root);
        if(!field.available)failed_=true;
        return field;
    }
    bool order(std::size_t step,int kind,const CapsulePoint& a,const CapsulePoint& b){
        const auto near=[](const CapsulePoint& x,const CapsulePoint& y){return cap_norm(cap_sub(x,y))<=0.00001;};
        if(!cap_finite(a)||!cap_finite(b)||step!=steps_+1||step>20000||kind<0||kind>2)return false;
        if(!have_anchor_){anchor_=previous_=a;have_anchor_=true;}
        if(kind==0||kind==1){
            if(saw_cast_||!near(a,previous_))return false;
            previous_=b;if(kind==1)saw_cast_=true;
        }else{
            if(!saw_cast_||!near(a,anchor_))return false;
            ++steps_;saw_cast_=false;anchor_=previous_=b;
        }
        return true;
    }
public:
    ScoutOrderedCertificate(std::uint64_t owner,std::uint64_t revision,std::uint64_t generation)
        :rev_(revision),gen_(generation),lease_(owner,revision,generation),deps_(revision){}
    ScoutOrderedCertificate(const ScoutOrderedCertificate&)=delete;
    ScoutOrderedCertificate& operator=(const ScoutOrderedCertificate&)=delete;
    template<class Capture,class Current,class Retain>
    CapsuleEvidence piece(Capture&& capture,Current&& current,Retain&& retain,
        std::size_t step,int kind,const CapsulePoint& a,const CapsulePoint& b,bool contact,bool recovery,const CapsulePoint& normal,std::size_t budget){
        if(sealed_||retiring_||failed_||current()!=gen_||pieces_>=8192||!order(step,kind,a,b)){
            failed_=true;return {};
        }
        const auto provider=[&](const DependencyRoot& root){return read(capture,current,retain,root);};
        auto recording=deps_.recording(provider);
        auto evidence=scout_capsule_certificate(recording,a,b,contact,recovery||kind==0,normal,rev_,budget);
        if(current()!=gen_||evidence.capsule==CapsuleState::Unknown)failed_=true;
        ++pieces_;ops_+=evidence.operations;
        const auto index=static_cast<std::size_t>(kind);
        ++by_kind_[index];
        if(evidence.physical==CapsuleState::Blocked){++physical_blocked_[index];if(!first_penetration_[index])first_penetration_[index]=step;}
        if(evidence.physical==CapsuleState::Free)++physical_free_[index];
        if(evidence.support_normal)++normal_matches_;
        if(evidence.eligible)++eligible_;
        if(evidence.capsule==CapsuleState::Free)++free_;
        if(evidence.capsule==CapsuleState::Blocked)++blocked_;
        if(evidence.capsule==CapsuleState::Limit)++limits_;
        if(evidence.contact==CapsuleContact::Supported)++supported_;
        if(evidence.contact==CapsuleContact::RecoverySupported)++recovery_supported_;
        if(evidence.contact==CapsuleContact::PenetrationRecovery)++penetration_;
        return evidence;
    }
    // Pre/post applied chord guard: owns exact reads, but does not advance
    // the ordered movement or certify a preview as an actual piece.
    template<class Capture,class Current,class Retain>
    CapsuleEvidence physical_sweep(Capture&& capture,Current&& current,Retain&& retain,
        const CapsulePoint& a,const CapsulePoint& b,std::size_t budget){
        if(sealed_||retiring_||failed_||current()!=gen_){failed_=true;return {};}
        const auto provider=[&](const DependencyRoot& root){return read(capture,current,retain,root);};
        auto recording=deps_.recording(provider);
        auto evidence=scout_physical_sweep(recording,a,b,rev_,budget);
        if(current()!=gen_||evidence.capsule==CapsuleState::Unknown)failed_=true;
        if(failed_)return {};
        return evidence;
    }
    bool seal(std::size_t expected_steps,std::size_t expected_pieces,std::uint64_t current_rev,std::uint64_t current_gen){
        if(failed_||sealed_||retiring_||saw_cast_||!steps_||steps_!=expected_steps||pieces_!=expected_pieces||current_rev!=rev_||current_gen!=gen_){
            failed_=true;return false;
        }
        sealed_=deps_.seal();if(!sealed_)failed_=true;return sealed_;
    }
    template<class Capture,class Current,class Retain>
    DependencyState revalidate(Capture&& capture,Current&& current,Retain&& retain,std::uint64_t revision,std::size_t budget){
        if(revision!=rev_||current()!=gen_){failed_=true;return DependencyState::Stale;}
        if(failed_||!sealed_||retiring_)return DependencyState::Changed;
        const auto provider=[&](const DependencyRoot& root){return read(capture,current,retain,root);};
        const auto status=deps_.revalidate(provider,revision,budget);
        if(failed_||current()!=gen_)return current()!=gen_?DependencyState::Stale:DependencyState::Changed;
        return status;
    }
    bool usable(std::uint64_t rev,std::uint64_t gen)const{return rev==rev_&&gen==gen_&&!failed_&&!retiring_&&deps_.usable();}
    bool full(std::uint64_t rev,std::uint64_t gen)const{return usable(rev,gen)&&pieces_>0&&eligible_==pieces_;}
    void fail(){failed_=true;}
    void retire(){retiring_=true;lease_.retire();}
    template<class Release> std::size_t drain(Release&& release,std::size_t budget){return lease_.drain(release,budget);}
    bool drained()const{return lease_.drained();}
    std::uint64_t revision()const{return rev_;}
    std::uint64_t generation()const{return gen_;}
    std::size_t roots()const{return lease_.size();}
    std::size_t pieces()const{return pieces_;}
    std::size_t steps()const{return steps_;}
    std::size_t eligible()const{return eligible_;}
    std::size_t free()const{return free_;}
    std::size_t supported()const{return supported_;}
    std::size_t recovery_supported()const{return recovery_supported_;}
    std::size_t penetration()const{return penetration_;}
    std::size_t blocked()const{return blocked_;}
    std::size_t limits()const{return limits_;}
    std::size_t operations()const{return ops_;}
    const std::array<std::size_t,3>& physical_blocked()const{return physical_blocked_;}
    const std::array<std::size_t,3>& physical_free()const{return physical_free_;}
    const std::array<std::size_t,3>& by_kind()const{return by_kind_;}
    const std::array<std::size_t,3>& first_penetration()const{return first_penetration_;}
    std::size_t normal_matches()const{return normal_matches_;}
    const std::map<DependencyRoot,std::array<std::uint8_t,16>>& exact_bytes()const{return bytes_;}
};
}
