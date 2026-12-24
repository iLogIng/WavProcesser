#pragma once

#include "wav/io/ByteIO.hpp"

#include <algorithm>
#include <cstring>
#include <ios>
#include <utility>
#include <vector>

namespace wav
{

// 内存流：读游标 readPos 与写游标 writePos 完全独立。
// 写入按 writePos 随机写（必要时扩容），因此支持 seekp 后回填（back-patch）。
class MemoryStream
    : public ByteReader
    , public SeekableByteWriter
{
public:
    MemoryStream() = default;

    explicit MemoryStream(std::vector<uint8_t> buffer)
        : data(std::move(buffer))
    {}

    ~MemoryStream() = default;

// read

    void     seekg(std::streamoff offset, std::ios_base::seekdir dir) override {
        readPos = resolve(readPos, offset, dir);
    }
    uint64_t tellg() const override { return readPos; }
    uint64_t size() const override { return data.size(); }
    size_t   read(void* dst, size_t n) override {
        if (readPos >= data.size()) return 0;
        const uint64_t avail = data.size() - readPos;
        const size_t   real  = static_cast<size_t>(std::min<uint64_t>(n, avail));
        std::memcpy(dst, data.data() + readPos, real);
        readPos += real;
        return real;
    }

// write

    void     seekp(std::streamoff offset, std::ios_base::seekdir dir) override {
        writePos = resolve(writePos, offset, dir);
    }
    uint64_t tellp() const override { return writePos; }
    void     flush() override {}
    size_t   write(const void* src, size_t n) override {
        if (n == 0) return 0;
        const uint64_t end = writePos + n;
        if (end > data.size()) {
            data.resize(static_cast<size_t>(end));
        }
        std::memcpy(data.data() + writePos, src, n);
        writePos = end;
        return n;
    }

// 只读访问底层字节
    const std::vector<uint8_t>& bytes() const { return data; }

private:
    uint64_t resolve(uint64_t cur, std::streamoff offset, std::ios_base::seekdir dir) const {
        std::streamoff target = 0;
        switch (dir) {
            case std::ios::beg: target = offset; break;
            case std::ios::cur: target = static_cast<std::streamoff>(cur) + offset; break;
            case std::ios::end: target = static_cast<std::streamoff>(data.size()) + offset; break;
            default: return cur;
        }
        return target < 0 ? 0 : static_cast<uint64_t>(target);
    }

    std::vector<uint8_t> data;
    uint64_t readPos  = 0;
    uint64_t writePos = 0;
};
    
} // namespace wav
