#pragma once
#include <cstddef>
#include <memory>
#include <algorithm>
namespace sandbox::clean_hydraulics {
struct AllocationStats { std::size_t live=0,peak=0; };
template<class T> struct MeteredAllocator {
    using value_type=T;
    AllocationStats* stats=nullptr;
    MeteredAllocator() noexcept=default;
    explicit MeteredAllocator(AllocationStats* s) noexcept:stats(s){}
    template<class U> MeteredAllocator(const MeteredAllocator<U>& a) noexcept:stats(a.stats){}
    T* allocate(std::size_t n){auto p=std::allocator<T>{}.allocate(n);if(stats){stats->live+=n*sizeof(T);stats->peak=std::max(stats->peak,stats->live);}return p;}
    void deallocate(T* p,std::size_t n) noexcept {if(stats)stats->live-=n*sizeof(T);std::allocator<T>{}.deallocate(p,n);}
    template<class U> bool operator==(const MeteredAllocator<U>& a)const noexcept{return stats==a.stats;}
};
struct DiscoveryCounters {std::size_t face_tiles=0,queue_pops=0,classifications=0,root_requests=0,queue_cache_hits=0,queue_tree_checks=0,queue_batched_entries=0;};
}
