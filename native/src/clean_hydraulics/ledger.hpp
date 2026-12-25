#pragma once
#include <cstdint>
#include <cstddef>
#include <limits>
#include <map>
#include <optional>
#include <tuple>
#include <vector>
namespace sandbox::clean_hydraulics {
enum class LedgerOwner : std::uint8_t { Stock, Transit, Pending };
struct LedgerAccount {
    std::uint64_t material=0, owner=0;
    LedgerOwner kind=LedgerOwner::Stock;
    bool operator<(const LedgerAccount& b) const {
        return std::tie(material,kind,owner)<std::tie(b.material,b.kind,b.owner);
    }
    bool operator==(const LedgerAccount&) const = default;
    bool valid() const {
        return material&&owner&&(kind==LedgerOwner::Stock||kind==LedgerOwner::Transit||kind==LedgerOwner::Pending);
    }
};
enum class LedgerResult { Accepted, Invalid, Insufficient, Overflow, ResourceLimit, Duplicate, CommandConflict };
class Ledger {
public:
    using Volume=std::int64_t;
    static constexpr std::size_t account_limit=65536, material_limit=256;
    struct Transfer { LedgerAccount from, to; Volume volume; bool operator==(const Transfer&) const = default; };
    static constexpr std::size_t batch_limit=256, history_limit=65536;
    struct Audit { Volume incoming=0, outgoing=0, total=0; };
    enum class ReceiptPolicy { Exact, MonotonePreview };
    static constexpr std::size_t preview_receipts=4096;
private:
    ReceiptPolicy policy_=ReceiptPolicy::Exact;
    std::uint64_t input_watermark_=0,transfer_watermark_=0;
    bool rolling()const{return policy_==ReceiptPolicy::MonotonePreview;}
    std::map<LedgerAccount,Volume> accounts_;
    std::uint64_t version_=1;
    void changed(){if(version_!=0){if(version_==std::numeric_limits<std::uint64_t>::max())version_=0;else ++version_;}}
    std::map<std::uint64_t,std::vector<Transfer>> history_, topology_history_;
    std::map<std::uint64_t,Audit> audit_;
    std::map<std::uint64_t,std::pair<LedgerAccount,Volume>> input_history_;
    static bool fits(Volume a,Volume b){return b<=std::numeric_limits<Volume>::max()-a;}
public:
    Ledger()=default;
    explicit Ledger(ReceiptPolicy policy):policy_(policy){}
    std::uint64_t version()const{return version_;}
    Volume balance(const LedgerAccount& k) const {
        const auto it=accounts_.find(k);return it==accounts_.end()?0:it->second;
    }
    // Bounded by material_limit, not by the number of stock accounts.
    bool has_other_stock(std::uint64_t owner,std::uint64_t material) const {
        for(const auto& entry:audit_)
            if(entry.first!=material&&balance({entry.first,owner,LedgerOwner::Stock})>0)return true;
        return false;
    }
    Audit audit(std::uint64_t material) const {
        const auto it=audit_.find(material);return it==audit_.end()?Audit{}:it->second;
    }
    std::size_t accounts() const {return accounts_.size();}
    // Ordered batch: intermediate balances must remain nonnegative.
    // Stage only touched accounts; commit via allocation-free node insertion.
    LedgerResult transfer(std::uint64_t command,const std::vector<Transfer>& batch,bool topology=false){
        auto& history=topology?topology_history_:history_;
        if(!command||batch.empty())return LedgerResult::Invalid;
        if(batch.size()>batch_limit)return LedgerResult::ResourceLimit;
        const auto prior=history.find(command);
        if(prior!=history.end())return prior->second==batch?LedgerResult::Duplicate:LedgerResult::CommandConflict;
        if(!topology&&rolling()&&command<=transfer_watermark_)return LedgerResult::CommandConflict;
        if((topology||!rolling())&&history.size()>=(topology?4096:history_limit))return LedgerResult::ResourceLimit;
        std::map<LedgerAccount,Volume> staged;
        auto touch=[&](const LedgerAccount& k)->Volume&{
            return staged.try_emplace(k,balance(k)).first->second;
        };
        for(const auto& t:batch){
            if(!t.from.valid()||!t.to.valid()||t.from.material!=t.to.material||t.from==t.to||t.volume<=0)return LedgerResult::Invalid;
            auto& from=touch(t.from);auto& to=touch(t.to);
            if(from<t.volume)return LedgerResult::Insufficient;
            if(!fits(to,t.volume))return LedgerResult::Overflow;
            from-=t.volume;to+=t.volume;
        }
        auto count=accounts_.size();
        for(const auto& [k,v]:staged){
            if(accounts_.count(k)){if(!v)--count;}
            else if(v)++count;
        }
        if(count>account_limit)return LedgerResult::ResourceLimit;
        history.emplace(command,batch);
        while(!staged.empty()){
            auto node=staged.extract(staged.begin());
            auto it=accounts_.find(node.key());
            if(it!=accounts_.end()){
                if(node.mapped())it->second=node.mapped();else accounts_.erase(it);
            }else if(node.mapped())accounts_.insert(std::move(node));
        }
        if(!topology&&rolling()){
            transfer_watermark_=command;
            if(history.size()>preview_receipts)history.erase(history.begin());
        }
        changed();return LedgerResult::Accepted;
    }
    std::optional<LedgerResult> input_receipt(std::uint64_t command,const LedgerAccount& k,Volume v)const{
        const auto it=input_history_.find(command);
        if(it==input_history_.end()){
            if(rolling()&&command<=input_watermark_)return LedgerResult::CommandConflict;
            return {};
        }
        return it->second==std::make_pair(k,v)?LedgerResult::Duplicate:LedgerResult::CommandConflict;
    }
    LedgerResult input_once(std::uint64_t command,const LedgerAccount& k,Volume v){
        if(!command||!k.valid()||v<=0)return LedgerResult::Invalid;
        if(const auto prior=input_receipt(command,k,v))return *prior;
        if(!rolling()&&input_history_.size()>=history_limit)return LedgerResult::ResourceLimit;
        auto it=input_history_.emplace(command,std::make_pair(k,v)).first;
        try{
            const auto result=input(k,v);
            if(result!=LedgerResult::Accepted)input_history_.erase(it);
            else if(rolling()){
                input_watermark_=command;
                if(input_history_.size()>preview_receipts)input_history_.erase(input_history_.begin());
            }
            return result;
        }catch(...){input_history_.erase(it);throw;}
    }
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
        changed();return LedgerResult::Accepted;
    }
    LedgerResult output(const LedgerAccount& k,Volume v){
        if(!k.valid()||v<=0)return LedgerResult::Invalid;
        auto it=accounts_.find(k);
        if(it==accounts_.end()||it->second<v)return LedgerResult::Insufficient;
        auto& a=audit_.at(k.material);
        if(!fits(a.outgoing,v))return LedgerResult::Overflow;
        it->second-=v;a.outgoing+=v;a.total-=v;
        if(it->second==0)accounts_.erase(it);
        changed();return LedgerResult::Accepted;
    }
};
}
