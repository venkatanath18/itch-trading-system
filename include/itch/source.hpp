#pragma once

#include <stdexcept>
#include <string>

#include "common/chunked_reader.hpp"
#include "itch/parser.hpp"

namespace ts {
namespace itch {

// Reads the day message by message. A message is only valid until the next call
// to next().
class MessageSource {
public:
    explicit MessageSource(const std::string& path, size_t chunk_bytes = size_t{256} << 20)
        : reader_(path, chunk_bytes), cursor_(nullptr, 0) {}

    bool next(RawMessage& m) {
        while (!cursor_.next(m)) {
            if (cursor_.status() == Status::BadLength) throw std::runtime_error("bad message length in the file");
            reader_.consume(cursor_.offset());
            if (!reader_.fill()) {
                if (reader_.size() != 0) throw std::runtime_error("the file ends inside a message");
                return false;
            }
            cursor_ = Cursor(reader_.data(), reader_.size());
        }
        return true;
    }

    double read_seconds() const { return reader_.read_seconds(); }
    size_t file_size() const { return reader_.file_size(); }

private:
    ChunkedReader reader_;
    Cursor cursor_;
};

// same thing for bytes in memory, used in the tests
class BufferSource {
public:
    BufferSource(const Byte* data, size_t size) : cursor_(data, size) {}
    bool next(RawMessage& m) { return cursor_.next(m); }

private:
    Cursor cursor_;
};

// runs a whole file through a handler
template <class Handler>
uint64_t replay_file(const std::string& path, Handler& h) {
    MessageSource source(path);
    RawMessage m;
    uint64_t n = 0;
    while (source.next(m)) {
        if (dispatch(m.data, m.len, h) != Status::Ok) throw std::runtime_error("message failed to decode");
        ++n;
    }
    return n;
}

}  // namespace itch
}  // namespace ts
