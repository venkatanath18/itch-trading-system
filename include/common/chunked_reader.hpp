#pragma once

#include <cstddef>
#include <string>

#include "common/types.hpp"

namespace ts {

// Reads a file in big chunks into one reused buffer. Not mmap, because the day
// is bigger than the RAM and every page would fault while parsing.
// consume() says how much was used. The rest (a message cut by the end of the
// chunk) is moved to the front before the next read.
class ChunkedReader {
public:
    ChunkedReader(const std::string& path, size_t chunk_bytes);
    ~ChunkedReader();
    ChunkedReader(const ChunkedReader&) = delete;
    ChunkedReader& operator=(const ChunkedReader&) = delete;

    // keeps the unused tail and reads the next chunk, false if there's nothing left
    bool fill();

    const Byte* data() const { return buffer_; }
    size_t size() const { return size_; }
    void consume(size_t n) { consumed_ = n; }

    double read_seconds() const { return read_seconds_; }
    size_t file_size() const { return file_size_; }

private:
    int fd_ = -1;
    Byte* buffer_ = nullptr;
    size_t capacity_ = 0;
    size_t chunk_ = 0;
    size_t size_ = 0;
    size_t consumed_ = 0;
    size_t file_size_ = 0;
    double read_seconds_ = 0;
};

}  // namespace ts
