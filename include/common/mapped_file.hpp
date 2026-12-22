#pragma once

#include <cstddef>
#include <string>

#include "common/types.hpp"

namespace ts {

// Read-only mmap of a whole file.
class MappedFile {
public:
    explicit MappedFile(const std::string& path);
    ~MappedFile();
    MappedFile(const MappedFile&) = delete;
    MappedFile& operator=(const MappedFile&) = delete;

    const Byte* data() const { return data_; }
    size_t size() const { return size_; }

    // touch every page so the next pass doesn't wait for the disk
    // (only helps if the file fits in memory)
    void touch_pages() const;

private:
    const Byte* data_ = nullptr;
    size_t size_ = 0;
};

}  // namespace ts
