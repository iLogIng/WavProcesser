#pragma once

#include "wav/core/Fourcc.hpp"
#include <cstdint>
#include <ios>
#include <stdexcept>

namespace wav
{

// 本层只负责字节移动；多字节数值的字节序解释由 core/Endian.hpp 负责。

// 读游标接口：seekg/tellg 只作用于读位置，与写位置互不影响
class ByteReader {
public:
    virtual ~ByteReader() = default;
    virtual void     seekg(std::streamoff offset, std::ios_base::seekdir dir) = 0;
    virtual uint64_t tellg() const = 0;
    virtual uint64_t size() const = 0;
    virtual size_t   read(void* dst, size_t n) = 0;

    virtual void skip(uint64_t n) {
        if (n == 0) return;
        seekg(static_cast<std::streamoff>(n), std::ios::cur);
    }

    uint8_t  read_u8();
    FourCC   read_fourcc();
    void     read_exact(void* dst, size_t n);
};

inline uint8_t  ByteReader::read_u8() {
    uint8_t v;
    read_exact(&v, sizeof(v));
    return v;
}

inline FourCC ByteReader::read_fourcc() {
    FourCC v;
    read_exact(&v, sizeof(v));
    return v;
}

inline void ByteReader::read_exact(void* dst, size_t n) {
    if (read(dst, n) != n) {
        throw std::runtime_error("unexpected end of stream");
    }
}

// 顺序写接口：只要求顺序追加，不要求底层存储可定位。
// WAV 头在写第一字节前就能根据完整数据算好，因此写入器不再依赖回填。
class ByteWriter {
public:
    virtual ~ByteWriter() = default;
    virtual void     flush() = 0;
    virtual size_t   write(const void* src, size_t n) = 0;

    void write_u8(uint8_t v);
    void write_fourcc(FourCC v);
    void write_exact(const void* src, size_t n);
};

// 可定位写接口：仅随机写/回填场景需要，作为顺序写接口的可选扩展。
class SeekableByteWriter : public ByteWriter {
public:
    ~SeekableByteWriter() override = default;
    virtual void     seekp(std::streamoff offset, std::ios_base::seekdir dir) = 0;
    virtual uint64_t tellp() const = 0;
};

inline void ByteWriter::write_u8(uint8_t v) { write(&v, sizeof(v)); }
inline void ByteWriter::write_fourcc(FourCC v) { write(&v, sizeof(v)); }
inline void ByteWriter::write_exact(const void* src, size_t n) {
    if (write(src, n) != n) {
        throw std::runtime_error("short write");
    }
}
    
} // namespace wav
