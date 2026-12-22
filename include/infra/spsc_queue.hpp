#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <new>

namespace ts {

// 128 because M1 cache lines are 128 bytes, and x86 prefetches 64 byte lines in pairs.
constexpr size_t kCacheLine = 128;

// Before C++17 new ignores alignas above 16 bytes, so cache aligned types that
// go on the heap have to inherit this.
struct CacheAlignedNew {
    static void* operator new(size_t size) {
        void* p = nullptr;
        if (posix_memalign(&p, kCacheLine, size) != 0) throw std::bad_alloc();
        return p;
    }
    static void operator delete(void* p) { std::free(p); }
};

// Single producer, single consumer ring buffer.
//
// The producer writes the slot, then does a release store on tail_. The consumer
// does an acquire load on tail_ before it reads, so it always sees the whole slot.
// head_ works the same way for giving slots back.
//
// head_cache_ and tail_cache_ are local copies of the other side's index. They are
// only reloaded when the queue looks full (or empty), otherwise the cache line
// would bounce between the cores on every call.
template <class T, size_t N>
class SpscQueue : public CacheAlignedNew {
    static_assert(N >= 2 && (N & (N - 1)) == 0, "N must be a power of two");

public:
    bool try_push(const T& v) {
        const size_t tail = tail_.load(std::memory_order_relaxed);
        if (tail - head_cache_ == N) {
            head_cache_ = head_.load(std::memory_order_acquire);
            if (tail - head_cache_ == N) return false;
        }
        items_[tail & (N - 1)] = v;
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }

    bool try_pop(T& v) {
        const size_t head = head_.load(std::memory_order_relaxed);
        if (head == tail_cache_) {
            tail_cache_ = tail_.load(std::memory_order_acquire);
            if (head == tail_cache_) return false;
        }
        v = items_[head & (N - 1)];
        head_.store(head + 1, std::memory_order_release);
        return true;
    }

    bool empty() const { return head_.load(std::memory_order_acquire) == tail_.load(std::memory_order_acquire); }

private:
    alignas(kCacheLine) std::atomic<size_t> tail_{0};  // written by the producer
    size_t head_cache_ = 0;                            // producer's copy of head_
    alignas(kCacheLine) std::atomic<size_t> head_{0};  // written by the consumer
    size_t tail_cache_ = 0;                            // consumer's copy of tail_
    alignas(kCacheLine) std::array<T, N> items_{};
};

}  // namespace ts
