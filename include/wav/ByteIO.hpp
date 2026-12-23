#pragma once

#include "wav/Fourcc.hpp"
#include <cstdint>
#include <ios>
#include <stdexcept>

namespace wav
{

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
    uint16_t read_u16();
    uint32_t read_u32();
    FourCC   read_fourcc();
    void     read_exact(void* dst, size_t n);
};

inline uint8_t  ByteReader::read_u8() {
    uint8_t v;
    read_exact(&v, sizeof(v));
    return v;
}

inline uint16_t ByteReader::read_u16() {
    uint16_t v;
    read_exact(&v, sizeof(v));
    return v;
}

inline uint32_t ByteReader::read_u32() {
    uint32_t v;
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

// 写游标接口：seekp/tellp 只作用于写位置，与读位置互不影响
class ByteWriter {
public:
    virtual ~ByteWriter() = default;
    virtual void     seekp(std::streamoff offset, std::ios_base::seekdir dir) = 0;
    virtual uint64_t tellp() const = 0;
    virtual void     flush() = 0;
    virtual size_t   write(const void* src, size_t n) = 0;

    void write_u8(uint8_t v);
    void write_u16(uint16_t v);
    void write_u32(uint32_t v);
    void write_fourcc(FourCC v);
};

inline void ByteWriter::write_u8(uint8_t v) { write(&v, sizeof(v)); }
inline void ByteWriter::write_u16(uint16_t v) { write(&v, sizeof(v)); }
inline void ByteWriter::write_u32(uint32_t v) { write(&v, sizeof(v)); }
inline void ByteWriter::write_fourcc(FourCC v) { write(&v, sizeof(v)); }
    
} // namespace wav
