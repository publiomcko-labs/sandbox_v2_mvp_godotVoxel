#include "clean_hydraulics/preview_cascade.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD CASCADE CORE FAIL line="<<__LINE__<<" " #x "\n";return 1;}}while(false)
static PreviewCapacity capacity(std::int64_t ceiling,std::int64_t ml){
    PreviewCapacity p;p.floor_ticks=ceiling-1;p.ceiling_ticks=ceiling;p.ml={0,ml};return p;
}
int main(){
    PreviewCascade chain(3,capacity(30,10000));
    CHECK(chain.state().conserved&&!chain.state().full);
    CHECK(!chain.append(capacity(20,3000),24,3.0,1000));
    CHECK(chain.input(1,10001)==LedgerResult::ResourceLimit);
    CHECK(chain.input(1,10000)==LedgerResult::Accepted);
    CHECK(chain.input(1,10000)==LedgerResult::Duplicate);
    CHECK(chain.input(1,9999)==LedgerResult::CommandConflict);
    CHECK(chain.advance()&&chain.state().full&&chain.state().input==10000);
    CHECK(!chain.append(capacity(31,3000),24,3.0,1000));
    CHECK(chain.append(capacity(20,3000),24,3.0,1000));
    CHECK(chain.state().basins.size()==2&&chain.state().basins[1].stock==0);
    CHECK(chain.input(2,3000)==LedgerResult::Accepted);
    CHECK(chain.advance()&&chain.state().transit==1000&&chain.state().pending==2000);
    CHECK(!chain.append(capacity(10,2000),36,4.0,600));
    CHECK(chain.advance()&&chain.state().basins[1].stock==0);
    CHECK(chain.advance()&&chain.state().basins[1].stock==1000);
    for(int i=0;i<2;++i)CHECK(chain.advance()&&chain.state().conserved);
    CHECK(chain.state().full&&chain.state().basins[1].stock==3000&&chain.state().input==13000);
    CHECK(chain.append(capacity(10,2000),36,4.0,600));
    CHECK(chain.state().input==13000&&chain.state().basins[2].stock==0);
    CHECK(chain.input(3,2000)==LedgerResult::Accepted);
    CHECK(chain.advance()&&chain.edges()[0].packets.size()==1&&chain.edges()[1].packets.empty());
    CHECK(chain.advance()&&chain.state().basins[2].stock==0);
    CHECK(chain.advance()&&chain.edges()[1].emitted==600&&chain.state().basins[1].stock==3000);
    CHECK(chain.state().basins[1].pending==400&&chain.state().basins[2].stock==0);
    for(int i=0;i<2;++i)CHECK(chain.advance()&&chain.state().basins[2].stock==0&&chain.state().conserved);
    CHECK(chain.advance()&&chain.state().basins[2].stock==600);
    for(int i=0;i<20&&!chain.state().full;++i)CHECK(chain.advance()&&chain.state().conserved);
    const auto full=chain.state();
    CHECK(full.full&&full.basins[0].stock==10000&&full.basins[1].stock==3000&&full.basins[2].stock==2000);
    CHECK(full.input==15000&&full.total==15000&&full.transit==0&&full.pending==0);
    CHECK(chain.edges()[0].emitted==5000&&chain.edges()[0].arrived==5000&&chain.edges()[1].arrived==2000);
    CHECK(chain.append(capacity(0,1000),12,1.0,1000));
    CHECK(chain.input(4,1000)==LedgerResult::Accepted);
    for(int i=0;i<30&&!chain.state().full;++i)CHECK(chain.advance()&&chain.state().conserved);
    CHECK(chain.state().full&&chain.state().basins.size()==4&&chain.state().input==16000);
    CHECK(chain.edges()[0].arrived==6000&&chain.edges()[1].arrived==3000&&chain.edges()[2].arrived==1000);
    chain.freeze();CHECK(!chain.advance()&&chain.input(5,1)==LedgerResult::Invalid&&!chain.append(capacity(-1,10),12,1.0,1));
    CHECK(chain.state().conserved&&chain.state().full);
    std::cout<<"HYD CASCADE CORE PASS basins=4 links=3 conserved_ml="<<chain.state().total<<"\n";
}
