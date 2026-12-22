#pragma once

#include <cstdint>
#include <vector>

#include "common/types.hpp"

namespace ts {

constexpr uint32_t kNil = 0xFFFFFFFFu;

// Order ref -> index in the order pool. Two versions, timings in results/book.md.

// Hash table with linear probing, at most half full. Key 0 means empty (ITCH
// never uses ref 0). Erase shifts the cluster back, with tombstones the probes
// would get longer during the day.
// Spread = true: Fibonacci hashing.
// Spread = false: ref mod size. Refs that arrive together stay close in memory,
// but clusters can get long.
template <bool Spread>
class HashIndexT {
public:
    static constexpr const char* name = Spread ? "hash table" : "hash table (ref mod size)";

    HashIndexT(size_t max_orders, uint64_t /*max_ref*/) {
        size_t capacity = 1;  // next power of two >= 2 * max_orders
        shift_ = 64;          // 64 - log2(capacity)
        while (capacity < 2 * max_orders) {
            capacity *= 2;
            --shift_;
        }
        slots_.assign(capacity, Slot{0, kNil});
        mask_ = capacity - 1;
        max_size_ = max_orders;
    }

    uint32_t find(OrderRef key) const {
        for (size_t i = home(key);; i = (i + 1) & mask_) {
            const Slot& s = slots_[i];
            if (s.key == key) return s.value;
            if (s.key == 0) return kNil;
        }
    }

    // false if the key is 0 or already there, or if the table is full
    bool insert(OrderRef key, uint32_t value) {
        if (key == 0 || size_ >= max_size_) return false;
        for (size_t i = home(key);; i = (i + 1) & mask_) {
            if (slots_[i].key == key) return false;
            if (slots_[i].key == 0) {
                slots_[i] = Slot{key, value};
                ++size_;
                return true;
            }
        }
    }

    // returns the removed value, or kNil if not found
    uint32_t erase(OrderRef key) {
        if (key == 0) return kNil;
        size_t i = home(key);
        while (slots_[i].key != key) {
            if (slots_[i].key == 0) return kNil;
            i = (i + 1) & mask_;
        }
        const uint32_t value = slots_[i].value;
        size_t hole = i;
        for (size_t j = (i + 1) & mask_; slots_[j].key != 0; j = (j + 1) & mask_) {
            // j can move into the hole if its probe path goes through it
            const size_t from_home = (j - home(slots_[j].key)) & mask_;
            const size_t from_hole = (j - hole) & mask_;
            if (from_home >= from_hole) {
                slots_[hole] = slots_[j];
                hole = j;
            }
        }
        slots_[hole] = Slot{0, kNil};
        --size_;
        return value;
    }

    size_t size() const { return size_; }
    size_t memory_bytes() const { return slots_.size() * sizeof(Slot); }

private:
    struct Slot {
        OrderRef key;
        uint32_t value;
    };

    size_t home(OrderRef key) const {
        return Spread ? static_cast<size_t>((key * 0x9E3779B97F4A7C15ull) >> shift_) : static_cast<size_t>(key) & mask_;
    }

    std::vector<Slot> slots_;
    size_t mask_ = 0;
    unsigned shift_ = 0;
    size_t size_ = 0;
    size_t max_size_ = 0;
};

using HashIndex = HashIndexT<true>;
using LocalHashIndex = HashIndexT<false>;

// One slot for every possible ref, 4 bytes each. Needs the largest ref of the day
// up front, day_summary finds it.
class FlatIndex {
public:
    static constexpr const char* name = "flat array";

    FlatIndex(size_t /*max_orders*/, uint64_t max_ref) : slots_(max_ref + 1, kNil) {}

    uint32_t find(OrderRef key) const { return key < slots_.size() ? slots_[key] : kNil; }

    bool insert(OrderRef key, uint32_t value) {
        if (key == 0 || key >= slots_.size() || slots_[key] != kNil) return false;
        slots_[key] = value;
        ++size_;
        return true;
    }

    uint32_t erase(OrderRef key) {
        if (key >= slots_.size()) return kNil;
        const uint32_t value = slots_[key];
        if (value != kNil) --size_;
        slots_[key] = kNil;
        return value;
    }

    size_t size() const { return size_; }
    size_t memory_bytes() const { return slots_.size() * sizeof(uint32_t); }

private:
    std::vector<uint32_t> slots_;
    size_t size_ = 0;
};

}  // namespace ts
