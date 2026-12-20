#include "availability_journal.hpp"
#include <cassert>
#include <thread>
#include <atomic>
int main() {
 using J=geo7::Journal<2>;
 J j;
 J::Batch b;
 auto initial=j.state();
 assert(J::usable(initial,initial));
 J other;
 assert(initial.identity != 0 && other.state().identity != 0);
 assert(initial.generation == other.state().generation);
 assert(!J::usable(initial,other.state()));
 { J::Mutation reset(other,{0,0,0},true); assert(!J::usable(other.state(),other.state())); }
 J::Batch reset_batch;
 other.drain(reset_batch,2);
 assert(reset_batch.global && reset_batch.state.identity == other.state().identity);
 assert(!J::usable(initial,other.state()));
 { J::Mutation m(j,{1,2,3}); assert(j.state().writing); j.drain(b,2); assert(b.count==0); }
 assert(!J::usable(initial,j.state()));
 { J::Mutation m(j,{1,2,3}); }
 j.drain(b,1); assert(b.count==1 && b.state.pending);
 j.drain(b,1); assert(b.count==1 && !b.state.pending);
 assert(J::usable(j.state(),j.state()));
 for(int i=0;i<3;++i){ J::Mutation m(j,{i,0,0}); }
 j.drain(b,2); assert(b.global && !b.state.pending);
 { J::Mutation m(j,{0,0,0},true); }
 { J::Mutation m(j,{0,0,1}); }
 j.drain(b,2); assert(b.global);
 std::atomic<bool> entered{false}, release{false};
 std::thread t([&]{J::Mutation m(j,{4,0,0}); entered=true; while(!release.load()) std::this_thread::yield();});
 while(!entered.load()) std::this_thread::yield();
 {J::Mutation m(j,{5,0,0});}
 j.drain(b,2); assert(b.count==0 && b.state.writing && b.state.pending);
 release=true; t.join();
 j.drain(b,2); assert(b.count==2 && !b.state.writing && !b.state.pending);
}
