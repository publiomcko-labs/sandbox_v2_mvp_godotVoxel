#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <mutex>

namespace geo7 {
inline std::atomic<uint64_t> next_storage_identity{1};
inline uint64_t allocate_storage_identity() {
 auto value = next_storage_identity.load(std::memory_order_relaxed);
 while (value != 0 && value < static_cast<uint64_t>(INT64_MAX)) {
  if (next_storage_identity.compare_exchange_weak(value, value + 1, std::memory_order_relaxed)) return value;
 }
 return 0;
}
// Standalone journal; never acquire storage locks while holding its mutex.
template<std::size_t Capacity = 4096>
class Journal {
 static_assert(Capacity > 0);
public:
 struct Block { int32_t x, y, z; };
 struct State { uint64_t generation; bool writing, pending, exhausted; uint64_t identity; };
 struct Batch { std::array<Block, Capacity> blocks{}; std::size_t count=0; State state{}; bool global=false; };
private:
 mutable std::mutex mutex_;
 std::array<Block, Capacity> blocks_{};
 std::size_t head_=0, count_=0, writers_=0;
 const uint64_t identity_=allocate_storage_identity();
 uint64_t generation_=1;
 bool global_=false, exhausted_=false;
 void bump() {
  if (generation_ == std::numeric_limits<uint64_t>::max()) exhausted_=true;
  else ++generation_;
 }
 State state_locked() const { return {exhausted_ ? 0 : generation_, writers_ != 0, global_ || count_ != 0, exhausted_ || identity_ == 0, identity_}; }
 void begin() { std::lock_guard<std::mutex> lock(mutex_); ++writers_; bump(); }
 void end(Block b, bool global) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (global || count_ == Capacity) { global_=true; head_=0; count_=0; }
  else if (!global_) { blocks_[(head_+count_)%Capacity]=b; ++count_; }
  bump(); --writers_;
 }
public:
 class Mutation {
  Journal &owner_;
  Block block_;
  bool global_;
 public:
  Mutation(Journal &owner, Block block, bool global=false):owner_(owner),block_(block),global_(global){owner_.begin();}
  ~Mutation(){owner_.end(block_,global_);}
  Mutation(const Mutation&)=delete;
  Mutation& operator=(const Mutation&)=delete;
 };
 State state() const { std::lock_guard<std::mutex> lock(mutex_); return state_locked(); }
 // Single consumer. A global marker supersedes all prior regional records.
 void drain(Batch &out, std::size_t limit) {
  std::lock_guard<std::mutex> lock(mutex_);
  out.count=0; out.global=false;
  if (writers_ == 0 && limit != 0) {
   if (global_) { out.global=true; global_=false; }
   else while (count_ && out.count<limit) {
    out.blocks[out.count++]=blocks_[head_]; head_=(head_+1)%Capacity; --count_;
   }
  }
  out.state=state_locked();
 }
 static bool usable(State before, State after) {
  return before.identity!=0 && before.identity==after.identity && before.generation!=0 && before.generation==after.generation &&
   !before.writing && !after.writing && !before.pending && !after.pending &&
   !before.exhausted && !after.exhausted;
 }
};
}
