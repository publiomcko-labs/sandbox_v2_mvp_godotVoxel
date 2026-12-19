#pragma once
#include <cstdint>
#include <cstddef>
#include <limits>
#include <map>
#include <tuple>
namespace sandbox::clean_hydraulics {
enum class LedgerOwner : std::uint8_t { Stock, Transit, Pending };
struct LedgerAccount {
    std::uint64_t material=0, owner=0;
    LedgerOwner kind=LedgerOwner::Stock;
    bool operator<(const LedgerAccount& b) const {
        return std::tie(material,kind,owner)<std::tie(b.material,b.kind,b.owner);
    }
    bool valid() const {
        return material&&owner&&(kind==LedgerOwner::Stock||kind==LedgerOwner::Transit||kind==LedgerOwner::Pending);
    }
};
enum class LedgerResult { Accepted, Invalid, Insufficient, Overflow, ResourceLimit };
class Ledger {
public:
    using Volume=std::int64_t;
    static constexpr std::size_t account_limit=65536, material_limit=256;
    struct Audit { Volume incoming=0, outgoing=0, total=0; };
private:
    std::map<LedgerAccount,Volume> accounts_;
    std::map<std::uint64_t,Audit> audit_;
    static bool fits(Volume a,Volume b){return b<=std::numeric_limits<Volume>::max()-a;}
public:
    Volume balance(const LedgerAccount& k) const {
        const auto it=accounts_.find(k);return it==accounts_.end()?0:it->second;
    }
    Audit audit(std::uint64_t material) const {
        const auto it=audit_.find(material);return it==audit_.end()?Audit{}:it->second;
    }
    std::size_t accounts() const {return accounts_.size();}
    LedgerResult input(const LedgerAccount& k,Volume v){
        if(!k.valid()||v<=0)return LedgerResult::Invalid;
        const auto old=balance(k);const auto a=audit(k.material);
        if(!fits(old,v)||!fits(a.incoming,v)||!fits(a.total,v))return LedgerResult::Overflow;
        if((!accounts_.count(k)&&accounts_.size()>=account_limit)||
           (!audit_.count(k.material)&&audit_.size()>=material_limit))return LedgerResult::ResourceLimit;
        auto [it,inserted]=audit_.try_emplace(k.material);
        try {accounts_.try_emplace(k,old).first->second=old+v;}
        catch(...){if(inserted)audit_.erase(it);throw;}
        it->second.incoming+=v;it->second.total+=v;
        return LedgerResult::Accepted;
    }
    LedgerResult output(const LedgerAccount& k,Volume v){
        if(!k.valid()||v<=0)return LedgerResult::Invalid;
        auto it=accounts_.find(k);
        if(it==accounts_.end()||it->second<v)return LedgerResult::Insufficient;
        auto& a=audit_.at(k.material);
        if(!fits(a.outgoing,v))return LedgerResult::Overflow;
        it->second-=v;a.outgoing+=v;a.total-=v;
        if(it->second==0)accounts_.erase(it);
        return LedgerResult::Accepted;
    }
};
}
