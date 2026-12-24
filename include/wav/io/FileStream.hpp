#pragma once

#include "wav/io/ByteIO.hpp"

#include <fstream>
#include <filesystem>
#include <ios>
#include <stdexcept>

namespace wav
{

namespace fs = std::filesystem;

enum class OpenMode
{
    Read = std::ios::in | std::ios::binary,
    Write = std::ios::out | std::ios::binary
};

// 文件流：读、写游标各自独立，支持顺序写和可定位写。
// Read 模式只使用读游标（seekg/tellg/read/skip），
// Write 模式使用写游标（write/seekp/tellp），两者不会互相干扰。
class FileStream
    : public ByteReader
    , public SeekableByteWriter
{
public:
    FileStream(const fs::path& path, OpenMode m)
        : filePath(path)
        , mode(m)
    {
        if (mode == OpenMode::Read) {
            stream.open(path, std::ios::in | std::ios::binary);
            if (!stream) {
                throw std::runtime_error("cannot open file for reading: " + path.string());
            }
            stream.seekg(0, std::ios::end);
            sz = static_cast<uint64_t>(stream.tellg());
            stream.seekg(0, std::ios::beg);
        } else {
            stream.open(path, std::ios::out | std::ios::binary);
            if (!stream) {
                throw std::runtime_error("cannot open file for writing: " + path.string());
            }
            sz = 0;
        }
    }

    ~FileStream() = default;

    void close() {
        if (mode == OpenMode::Write) flush();
        if (stream.is_open()) stream.close();
    }

// read

    uint64_t size() const override { return sz; }
    void     seekg(std::streamoff offset, std::ios_base::seekdir dir) override {
        if (mode != OpenMode::Read) return;
        stream.clear();
        stream.seekg(offset, dir);
    }
    uint64_t tellg() const override {
        if (mode != OpenMode::Read) return 0;
        const std::streampos pos = stream.tellg();
        return pos < 0 ? 0 : static_cast<uint64_t>(pos);
    }
    size_t   read(void* dst, size_t n) override {
        if (mode != OpenMode::Read) return 0;
        stream.read(static_cast<char*>(dst), static_cast<std::streamsize>(n));
        return static_cast<size_t>(stream.gcount());
    }

// write

    void     seekp(std::streamoff offset, std::ios_base::seekdir dir) override {
        if (mode != OpenMode::Write) return;
        stream.clear();
        stream.seekp(offset, dir);
    }
    uint64_t tellp() const override {
        if (mode != OpenMode::Write) return 0;
        const std::streampos pos = stream.tellp();
        return pos < 0 ? 0 : static_cast<uint64_t>(pos);
    }
    void     flush() override {
        if (mode == OpenMode::Write && stream.is_open()) stream.flush();
    }
    size_t   write(const void* src, size_t n) override {
        if (mode != OpenMode::Write) return 0;
        stream.write(static_cast<const char*>(src), static_cast<std::streamsize>(n));
        if (!stream) return 0;
        const std::streampos end = stream.tellp();
        if (end > 0 && static_cast<uint64_t>(end) > sz) {
            sz = static_cast<uint64_t>(end);
        }
        return n;
    }

private:
    fs::path filePath;
    OpenMode mode;
    mutable std::fstream stream;
    uint64_t sz = 0;
};
    
} // namespace wav
