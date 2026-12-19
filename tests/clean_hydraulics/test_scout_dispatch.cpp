#include "clean_hydraulics/scout_dispatch.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT4D FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    std::vector<std::uint64_t> baseline;
    for(std::size_t limit:{1u,7u,4096u}){
        ScoutScheduler q(7);ScoutBudget budget;ScoutDispatch d(q,budget);
        ScoutRequest r;r.source=1;r.mouth=1;r.revision=7;r.generation=1;r.outward={1,0,0};
        CHECK(q.submit(r)==ScoutSubmit::Accepted);r.mouth=2;CHECK(q.submit(r)==ScoutSubmit::Accepted);
        std::vector<std::uint64_t> trace;std::size_t n=0;
        const auto t=ScoutBudget::Clock::time_point{};
        auto now=[&]{return t;};
        auto work=[&](const ScoutRequest& a){trace.push_back(a.mouth);++n;return n%5==0?ScoutWork::Complete:ScoutWork::Continue;};
        for(int i=0;i<20&&q.size();++i){budget.begin_frame(t);d.advance(work,now,limit);}
        CHECK(q.size()==0&&trace.size()==10);
        if(baseline.empty())baseline=trace;else CHECK(trace==baseline);
        CHECK(q.submit(r)==ScoutSubmit::Accepted);
        budget.begin_frame(t);
        CHECK(d.advance([](const ScoutRequest&){return ScoutWork::Suspend;},now,limit)==1);
        for(int i=0;i<100;++i)CHECK(d.advance(work,now,limit)==0);
        CHECK(trace.size()==10);
        d.observe(8);CHECK(q.size()==0);
    }
    std::cout<<"SCOUT4D PASS"<<std::endl;
}
