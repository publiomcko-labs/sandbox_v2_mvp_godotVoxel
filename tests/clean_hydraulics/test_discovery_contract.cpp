#include "clean_hydraulics/demand.hpp"
#include <cassert>
#include <iostream>
#include <queue>
using namespace sandbox::clean_hydraulics;
using P=TickPoint;
int main(){
    const Envelope e{{0,0,0},{1,1,0}};
    // Continuous trilinear field with a sloped floor and lateral constriction.
    auto field=[](Root r){FieldCell f;f.available=true;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=float(r[1]+y)-0.125f-0.25f*float(r[0]+x);
        return f;};
    const P seed{0,12,0};
    // Independent dense graph traversal; eligibility uses the same geometric
    // proof contract, but no priority queue or adaptive face enumeration.
    auto reference=[&](int h){
        std::set<P> eligible, reached;
        for(int x=0;x<32;++x)for(int y=0;y<h;++y)for(int z=0;z<16;++z){
            P p{x,y,z};Root r{x/16,y/16,z/16};CellKey k{r,{0,0,0},0};
            for(;;){const auto b=classify(field(r),box_of(k),7);const auto lo=global_lo(k);const int s=edge(k);
                if(b.state==Geometry::Free){if(lo[1]+s<=h)eligible.insert(p);break;}
                if(b.state!=Geometry::Mixed||k.level==4)break;
                ++k.level;for(int i=0;i<3;++i)if(p[i]>=lo[i]+s/2)k.offset[i]+=s/2;
            }
        }
        std::queue<P> q;if(eligible.count(seed)){q.push(seed);reached.insert(seed);}
        while(!q.empty()){auto p=q.front();q.pop();for(int i=0;i<3;++i)for(int d:{-1,1}){auto n=p;n[i]+=d;if(eligible.count(n)&&reached.insert(n).second)q.push(n);}}
        return reached;
    };
    DemandDiscovery a(seed,e,7),b(seed,e,7);
    for(int h:{16,24,32}){
        const auto expected=reference(h);assert(!expected.empty());
        for(auto* d:{&a,&b}){DemandState s;int calls=0;do{s=d->advance(field,7,h,d==&a?1u:4096u);assert(++calls<1000000);}while(s==DemandState::Pending);assert(s==DemandState::LevelReached);
            std::set<P> actual;for(const auto& entry:d->admitted()){const auto lo=entry.first;const int n=edge(entry.second);for(int x=0;x<n;++x)for(int y=0;y<n;++y)for(int z=0;z<n;++z)assert(actual.insert({lo[0]+x,lo[1]+y,lo[2]+z}).second);}
            assert(actual==expected);
        }
        assert(a.admitted()==b.admitted());
    }
    assert(a.advance(field,8,32,1)==DemandState::Stale);
    std::cout<<"DOM2D PASS\n";
}
