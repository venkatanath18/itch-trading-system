#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "itch/parser.hpp"

// MoldUDP64 is what Nasdaq wraps ITCH in when it goes out over UDP multicast.
//
// packet:  session (10 ascii bytes), sequence number of the first message (8),
//          message count (2), then the messages, each with a 2-byte length.
//          count 0 is a heartbeat, 0xFFFF is end of session
// request: session (10), first sequence number wanted (8), how many (2).
//          The re-request server answers with normal packets
namespace ts {
namespace mold {

constexpr size_t kHeaderBytes = 20;
constexpr uint16_t kEndOfSession = 0xFFFF;
constexpr size_t kMaxPacket = 1400;  // fits in a 1500 byte ethernet frame

using Session = std::array<char, 10>;

struct Header {
    Session session{};
    uint64_t sequence = 0;
    uint16_t count = 0;
};

inline void put_u16(Byte* p, uint16_t v) {
    p[0] = static_cast<Byte>(v >> 8);
    p[1] = static_cast<Byte>(v);
}

inline void put_u64(Byte* p, uint64_t v) {
    for (int i = 0; i < 8; ++i) p[i] = static_cast<Byte>(v >> (56 - 8 * i));
}

inline void write_header(Byte* p, const Header& h) {
    std::memcpy(p, h.session.data(), 10);
    put_u64(p + 10, h.sequence);
    put_u16(p + 18, h.count);
}

inline bool read_header(const Byte* p, size_t n, Header& h) {
    if (n < kHeaderBytes) return false;
    std::memcpy(h.session.data(), p, 10);
    h.sequence = itch::load_u64(p + 10);
    h.count = itch::load_u16(p + 18);
    return true;
}

// Goes through the messages of one packet. False at the end or if it's cut short.
class PacketReader {
public:
    PacketReader(const Byte* data, size_t size) : data_(data), size_(size), pos_(kHeaderBytes) {}

    bool next(const Byte*& message, uint16_t& len) {
        if (size_ - pos_ < 2) return false;
        len = itch::load_u16(data_ + pos_);
        if (len == 0 || size_ - pos_ - 2 < len) return false;
        message = data_ + pos_ + 2;
        pos_ += 2 + size_t{len};
        return true;
    }

private:
    const Byte* data_;
    size_t size_;
    size_t pos_;
};

// Packs messages into one packet.
class PacketBuilder {
public:
    explicit PacketBuilder(const Session& session) { header_.session = session; }

    void start(uint64_t sequence) {
        header_.sequence = sequence;
        header_.count = 0;
        used_ = kHeaderBytes;
    }

    // false if the message doesn't fit
    bool add(const Byte* message, uint16_t len) {
        if (used_ + 2 + len > kMaxPacket || header_.count == kEndOfSession - 1) return false;
        put_u16(buf_.data() + used_, len);
        std::memcpy(buf_.data() + used_ + 2, message, len);
        used_ += 2 + size_t{len};
        ++header_.count;
        return true;
    }

    // fills in the header, call when the packet is done
    const Byte* data() {
        write_header(buf_.data(), header_);
        return buf_.data();
    }
    size_t size() const { return used_; }
    uint16_t count() const { return header_.count; }
    uint64_t sequence() const { return header_.sequence; }

private:
    Header header_;
    std::array<Byte, kMaxPacket> buf_{};
    size_t used_ = kHeaderBytes;
};

inline Session make_session(const char* name) {
    Session s;
    s.fill(' ');
    for (size_t i = 0; i < s.size() && name[i] != '\0'; ++i) s[i] = name[i];
    return s;
}

}  // namespace mold
}  // namespace ts
