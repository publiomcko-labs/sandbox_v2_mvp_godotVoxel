#include "clean_hydraulics/implicit_basin_view.hpp"
#include "clean_hydraulics/preview_cascade.hpp"
#include <iostream>
#include <string_view>
using namespace sandbox::clean_hydraulics;
using namespace sandbox::clean_hydraulics::implicit_geometry;
using implicit_view::WaterModel;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD LARGE PROFILE FAIL line="<<__LINE__<<" "<<#x<<"\n";return 1;}}while(false)
static std::vector<std::uint8_t> field(){
    std::vector<std::uint8_t> bytes;
    for(int z=-26;z<=26;++z)for(int x=-26;x<=26;++x)for(int y=-5;y<=3;++y){
        const int floor=x==0?0:-3;
        const int raw=64*std::min({24-std::abs(x),24-std::abs(z),y-floor});
        const auto v=static_cast<std::uint16_t>(raw);
        bytes.push_back(std::uint8_t(v&255));bytes.push_back(std::uint8_t(v>>8));
    }
    return bytes;
}
static std::optional<WaterModel> model(const Sdf16Capture& f,Point seed,int ceiling){
    ImplicitBasin basin(f,3,seed,ceiling);
    for(int i=0;i<20000&&basin.state()==ImplicitBasin::State::Pending;++i)basin.advance(7,3,true,512,5000);
    const char* reason=nullptr;
    auto p=basin.profile(&reason);
    if(!p){if(auto boundary=basin.boundary())std::cerr<<"boundary="<<boundary->target[0]<<","<<boundary->target[1]<<","<<boundary->target[2]<<" activation="<<boundary->activation<<"\n";std::cerr<<"profile reason="<<reason<<" state="<<int(basin.state())<<"\n";return {};}
    return WaterModel(basin,std::move(*p));
}
static PreviewCapacity capacity(const WaterModel& m){
    const auto& p=m.profile();PreviewCapacity c;c.floor_ticks=p.floor_ticks;c.ceiling_ticks=p.ceiling_ticks;c.ml=p.ml;c.implicit_sdf=true;return c;
}
int main(){
    const auto bytes=field();
    const Sdf16Capture f{{-26,-5,-26},{53,9,53},7,true,bytes};
    const auto a=model(f,{-12,-2.5,0},-1),b=model(f,{12,-2.5,0},-1),expanded=model(f,{12,-2.5,0},16);
    CHECK(a&&b&&expanded&&!a->overlaps(*b));
    CHECK(expanded->profile().ml.back()>4096000000LL);
    auto joined=expanded->coalesce(*a,*b,0);
    CHECK(joined);
    const auto old=a->profile().ml.back()+b->profile().ml.back();
    const auto final=capacity(*joined);
    CHECK(final.valid()&&final.maximum()>old&&final.maximum()>4096000000LL);
    auto legacy=final;legacy.implicit_sdf=false;CHECK(!legacy.valid());
    CHECK(final.ml[std::size_t(-1-final.floor_ticks)]==old);
    PreviewCascade chain(2,capacity(*a));
    std::uint64_t cmd=0;
    auto fill=[&](){
        for(int i=0;i<200000&&!chain.state().full;++i){
            const auto amount=std::min<std::int64_t>(100000,chain.state().remaining);
            if(amount>0&&chain.input(++cmd,amount)!=LedgerResult::Accepted)return false;
            if(!chain.advance())return false;
        }
        return chain.state().full&&chain.state().conserved;
    };
    CHECK(fill()&&chain.append(capacity(*b),120,5.,100000));
    CHECK(fill()&&chain.state().total==old&&chain.merge_tail(final));
    CHECK(chain.state().total==old&&chain.source_identity()==1&&chain.source_group()==3);
    CHECK(fill()&&chain.state().tick>65536&&chain.state().total==final.maximum());
    CHECK(chain.input(1,100000)==LedgerResult::CommandConflict);
    CHECK(chain.state().total==final.maximum()&&chain.state().conserved);
    // Recent receipts retain exact replay behavior. Retired commands fail
    // closed; ordinary Ledger keeps its original out-of-order contract.
    Ledger rolling(Ledger::ReceiptPolicy::MonotonePreview);
    Ledger exact;
    const LedgerAccount src{2,1,LedgerOwner::Pending},dst{2,1,LedgerOwner::Stock};
    for(std::uint64_t i=1;i<=Ledger::preview_receipts+2;++i){
        CHECK(rolling.input_once(i,src,1)==LedgerResult::Accepted);
        CHECK(rolling.transfer(i,{{src,dst,1}})==LedgerResult::Accepted);
    }
    const auto last=Ledger::preview_receipts+2;
    CHECK(rolling.input_once(last,src,1)==LedgerResult::Duplicate);
    CHECK(rolling.transfer(last,{{src,dst,1}})==LedgerResult::Duplicate);
    CHECK(rolling.input_once(1,src,1)==LedgerResult::CommandConflict);
    CHECK(rolling.transfer(1,{{src,dst,1}})==LedgerResult::CommandConflict);
    CHECK(rolling.balance(dst)==std::int64_t(last));
    CHECK(exact.input_once(2,src,1)==LedgerResult::Accepted&&exact.input_once(1,src,1)==LedgerResult::Accepted);
    std::cout<<"HYD LARGE PROFILE CORE PASS old_ml="<<old<<" final_ml="<<final.maximum()<<" ticks="<<chain.state().tick<<" receipts="<<Ledger::preview_receipts<<" conserved=true\n";
}
