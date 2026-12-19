#include "clean_hydraulics/ledger_admission.hpp"
#include <chrono>
#include <algorithm>
#include <iostream>
#include <cstdlib>
using namespace sandbox::clean_hydraulics;
using Clock=std::chrono::steady_clock;
using R=LedgerResult;
static void require(bool ok){if(!ok)std::abort();}
static void report(const char* name,std::vector<double>& samples){
    std::sort(samples.begin(),samples.end());
    double sum=0;for(double v:samples)sum+=v;
    std::cout<<name<<" n="<<samples.size()<<" mean_us="<<sum/static_cast<double>(samples.size())
             <<" p50_us="<<samples[samples.size()/2]<<" p95_us="<<samples[samples.size()*95/100]
             <<" p99_us="<<samples[samples.size()*99/100]<<" max_us="<<samples.back()<<"\n";
}
template<class F> static void measure(std::vector<double>& s,F f){
    const auto start=Clock::now();const auto result=f();const auto end=Clock::now();
    require(result==R::Accepted);
    s.push_back(std::chrono::duration<double,std::micro>(end-start).count());
}
int main(){
    constexpr std::uint64_t n=30000;
    LedgerAdmission l;
    const LedgerAccount a{1,1,LedgerOwner::Stock},b{1,2,LedgerOwner::Stock};
    require(l.geometry(a,{1000,true})==R::Accepted&&l.geometry(b,{1000,true})==R::Accepted);
    require(l.input(a,1000)==R::Accepted);
    std::vector<double> reserve,dispatch,deliver,topology;
    for(auto* s:{&reserve,&dispatch,&deliver})s->reserve(n);
    topology.reserve(4000);
    for(std::uint64_t id=1;id<=n;++id){
        const auto src=id%2?a:b,dst=id%2?b:a;
        measure(reserve,[&]{return l.reserve(id,{src,dst,1000});});
        measure(dispatch,[&]{return l.dispatch(id);});
        measure(deliver,[&]{return l.deliver(id);});
    }
    for(std::uint64_t id=1;id<=4000;++id){
        const auto src=id%2?a:b,dst=id%2?b:a;
        const std::vector<Ledger::Transfer> plan{{src,dst,1000}};
        measure(topology,[&]{return l.redistribute(id,plan);});
    }
    require(l.ledger().audit(1).total==1000&&l.ledger().balance(a)==1000&&l.ledger().balance(b)==0);
    report("reserve",reserve);report("dispatch",dispatch);report("deliver",deliver);report("redistribute",topology);
    std::cout<<"LEDGER5B PASS\n";
}
