#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>

namespace velaire {

// A waiting line between two threads, with no locks. One thread only calls
// push() and one other thread only calls pop(). Nobody ever waits: a full or
// empty line returns false right away.
//
// The page pushes messages like "play a hitsound". The audio thread pops them.
template <typename T, std::size_t Capacity>
class RingBuffer {
  static_assert(Capacity > 0 && (Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");
  static_assert(std::is_trivially_copyable<T>::value,
                "T must be plain data, so copying it never allocates");
#if defined(__cpp_lib_atomic_is_always_lock_free)
  static_assert(std::atomic<std::size_t>::is_always_lock_free,
                "Atomic size_t must be lock-free");
#elif defined(ATOMIC_POINTER_LOCK_FREE)
  static_assert(ATOMIC_POINTER_LOCK_FREE == 2,
                "Atomic size_t must be lock-free");
#endif

 public:
  // Adds one item at the back. If the line is full, changes nothing and returns false.
  // Only the producer thread may call this.
  bool push(const T& item) {
    const std::size_t written = written_.load(std::memory_order_relaxed);
    const std::size_t read = read_.load(std::memory_order_acquire);
    if (written - read == Capacity) return false;
    slots_[written & kMask] = item;
    written_.store(written + 1, std::memory_order_release);
    return true;
  }

  // Takes the oldest item, puts it in `out`, and returns true.
  // If the line is empty, changes nothing and returns false.
  // Only the consumer thread may call this.
  bool pop(T& out) {
    const std::size_t read = read_.load(std::memory_order_relaxed);
    const std::size_t written = written_.load(std::memory_order_acquire);
    if (written == read) return false;
    out = slots_[read & kMask];
    read_.store(read + 1, std::memory_order_release);
    return true;
  }

 private:
  static constexpr std::size_t kMask = Capacity - 1;  // 7 for 8 slots, which is 0111 in binary

  std::array<T, Capacity> slots_{};

  // Both only go up. alignas keeps them 128 bytes apart, so the two threads
  // don't fight over the same piece of CPU cache.
  alignas(128) std::atomic<std::size_t> written_{0};  // items ever pushed. Only push() changes it.
  alignas(128) std::atomic<std::size_t> read_{0};     // items ever popped. Only pop() changes it.
};

}  // namespace velaire
