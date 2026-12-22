#pragma once

#include <cstdint>

namespace ts {

using Byte = unsigned char;   // raw bytes
using Price = uint32_t;      // 4 implied decimals like in ITCH, $12.34 is 123400
using Qty = uint32_t;        // shares
using OrderRef = uint64_t;   // unique within a day
using Timestamp = uint64_t;  // nanoseconds since midnight
using Locate = uint16_t;     // Nasdaq's number for the stock, index into the books

enum class Side : uint8_t { Buy = 0, Sell = 1 };

constexpr Price kPriceScale = 10000;  // $1.0000
constexpr Price kMaxPrice = 0xFFFFFFFFu;
constexpr Timestamp kNanosPerSecond = 1'000'000'000;

// Reg NMS rule 612: whole cents at $1 and above
constexpr Price tick_size(Price price) { return price >= kPriceScale ? 100 : 1; }

constexpr Side opposite(Side s) { return s == Side::Buy ? Side::Sell : Side::Buy; }

constexpr Timestamp hms(unsigned h, unsigned m, unsigned s) {
    return (Timestamp{h} * 3600 + Timestamp{m} * 60 + s) * kNanosPerSecond;
}

}  // namespace ts
