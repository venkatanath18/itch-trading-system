#pragma once

#include <cstdint>

namespace ts {

// Compiler builtins (GCC and clang) for what C++20 has in <bit>.

inline uint16_t swap_bytes(uint16_t v) { return __builtin_bswap16(v); }
inline uint32_t swap_bytes(uint32_t v) { return __builtin_bswap32(v); }
inline uint64_t swap_bytes(uint64_t v) { return __builtin_bswap64(v); }

// Zero bits above the highest set bit, and below the lowest. v must not be 0.
inline int leading_zeros(uint64_t v) { return __builtin_clzll(v); }
inline int trailing_zeros(uint64_t v) { return __builtin_ctzll(v); }

}  // namespace ts
