#pragma once

#include <cstdint>

namespace ts {

// Compiler builtins (GCC and clang), the standard versions only came with C++20.

inline uint16_t swap_bytes(uint16_t v) { return __builtin_bswap16(v); }
inline uint32_t swap_bytes(uint32_t v) { return __builtin_bswap32(v); }
inline uint64_t swap_bytes(uint64_t v) { return __builtin_bswap64(v); }

// v must not be 0 for these two
inline int leading_zeros(uint64_t v) { return __builtin_clzll(v); }
inline int trailing_zeros(uint64_t v) { return __builtin_ctzll(v); }

}  // namespace ts
