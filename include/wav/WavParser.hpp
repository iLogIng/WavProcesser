#pragma once

#include "wav/ByteIO.hpp"
#include "wav/Fourcc.hpp"
#include "wav/WavLayout.hpp"
#include "wav/WavModel.hpp"
#include "wav/AudioData.hpp"

#include <array>
#include <iosfwd>
#include <sstream>
#include <stdexcept>
#include <vector>

class WavParser
{
private:
    size_t mayPadding(size_t v) { return v & 0x01 ? v + 1 : v; }

    void parseRIFF()
    {
        auto& riff = file.RIFF();
        stream.read((char*)&riff, sizeof(riff));
    }
    void parseFmtChunk(size_t offset, const ChunkHeader& chead)
    {
        FmtInfoBlockEx exfmt;
        // fmt

        file.push_chunk({
            .id = chead.id,
            .kind = ChunkEntity::Kind::Fmt,
            .offset = offset,
            .payload = chead.data_size,
        });

        const uint32_t sz = chead.data_size;

        // fmt
        if (sz >= 16)
            stream.read((char*)&exfmt.baseFmt, 16);
        // exfmt
        if (sz >= 18)
            stream.read((char*)&exfmt.cbsize, 2);
        if (sz >= 20)
            stream.read((char*)&exfmt.validBitsPerSample, 2);
        if (sz >= 24)
            stream.read((char*)&exfmt.channelMask, 4);
        if (sz >= 40)
            stream.read((char*)&exfmt.subFormatGUID, 16);

        stream.seekg(static_cast<std::streamoff>(offset) + sizeof(ChunkHeader) + mayPadding(sz), std::ios::beg);

        if (sz > 16) {
            file.exfmt(exfmt);
        }
        else {
            file.fmt(exfmt.baseFmt);
        }
    }
    void parseDataChunk(size_t offset, const ChunkHeader& chead)
    {
        // data
        file.push_chunk({
            .id = chead.id,
            .kind = ChunkEntity::Kind::Data,
            .offset = offset,
            .payload = chead.data_size,
        });
        file.audioDataSize(file.audioDataSize() + chead.data_size);
        stream.seekg(
            mayPadding(chead.data_size),
            std::ios::cur
        );
    }
    void parseOtherChunk(size_t offset, const ChunkHeader& chead) {
        file.push_chunk({
            .id = chead.id,
            .kind = ChunkEntity::Kind::Other,
            .offset = offset,
            .payload = chead.data_size,
        });

        stream.seekg(mayPadding(chead.data_size), std::ios::cur);
    }
public:
    WavParser(const WavParser&) = delete;
    WavParser& operator =(const WavParser&) = delete;

    WavParser(WavParser&&) = default;
    WavParser& operator =(WavParser&&) = default;

    WavParser(ByteReader& reader)
        : stream(reader)
    { }

    void parse() {

        // RIFF
        parseRIFF();
        ChunkHeader chead;
        size_t offset = stream.tellg();
        while (stream.read(reinterpret_cast<char*>(&chead), sizeof(chead))) {
            if (chead.id == ChunkID::kFmt) {
                // fmt
                parseFmtChunk(offset, chead);
            }
            else if (chead.id == ChunkID::kData) {
                // data
                parseDataChunk(offset, chead);
            }
            else {
                // other
                parseOtherChunk(offset, chead);
            }
            offset = stream.tellg();
        }
    }

    const WavFile& wavFile() const { return file; }

    double duration() const { return file.duration(); }

    std::string fmtString();

    bool isFloatFormat() const {
        const FmtInfoBlock& fmt = file.fmt();
        switch (fmt.compressionCode) {
            case 1:                 // WAVE_FORMAT_PCM
                return false;
            case 3:                 // WAVE_FORMAT_IEEE_FLOAT
                return true;
            case 0xFFFE: {          // WAVE_FORMAT_EXTENSIBLE
                const auto& guid = file.exfmt().subFormatGUID;
                // GUID 前 4 字节小端表示格式码：03 00 00 00 为 IEEE float
                return guid[0] == 0x03 && guid[1] == 0x00
                    && guid[2] == 0x00 && guid[3] == 0x00;
            }
            default:
                throw std::runtime_error("unsupported WAV compression code");
        }
    }

    AudioDataBuffer loadAudio();

private:
    ByteReader& stream;
    WavFile file;
};

AudioDataBuffer
WavParser::loadAudio() {
    if (file.chunkEntities().empty())
        throw std::runtime_error("WavParser::loadAudio: parse() has not been called");

    const FmtInfoBlock& fmt = file.fmt();
    if (fmt.channels == 0)
        throw std::runtime_error("invalid WAV: channels is 0");
    if (fmt.blockAlign == 0)
        throw std::runtime_error("invalid WAV: blockAlign is 0");

    const bool isFloat = isFloatFormat();
    SampleType st;
    switch (fmt.bitsPerSample) {
        case 8:
            st = SampleType::U8; break;
        case 16:
            st = SampleType::S16; break;
        case 24:
            st = SampleType::S24; break;
        case 32:
            st = isFloat ? SampleType::F32 : SampleType::S32; break;
        case 64:
            st = SampleType::F64; break;
        default:
            throw std::runtime_error("unsupported WAV bit depth");
    }
    if (isFloat && fmt.bitsPerSample != 32 && fmt.bitsPerSample != 64)
        throw std::runtime_error("unsupported floating-point WAV bit depth");

    AudioDataBuffer buffer(st, fmt.channels, fmt.sampleRate);
    buffer.reserve(file.audioDataSize());

    std::vector<uint8_t> chunk;
    for (const auto& c : file.chunkEntities()) {
        if (c.id != ChunkID::kData)
            continue;
        stream.seekg(static_cast<std::streamoff>(c.data()), std::ios::beg);
        chunk.resize(c.payload);
        if (stream.read(chunk.data(), chunk.size()) != chunk.size())
            throw std::runtime_error("unexpected end of file while reading data chunk");
        buffer.append(chunk.data(), chunk.size());
    }
    return buffer;
}

std::string
WavParser::fmtString() {
    const WavFormat& format = file.wavFormat();
    const RiffHeader& riff = file.RIFF();
    std::stringstream stream;
    double time = duration();
    size_t min = time / 60;
    double sec = (time - min * 60);
    stream
        << "Time:\n"
        << '\t' << min << '\'' << sec << '\n';
    stream
        << "RIFF:\n"
        << "\triff id:            "       << to_string(riff.riff_id) << '\n'
        << "\tfile size:          "       << riff.riff_size << "B\n"
        << "\twave id:            "       << to_string(riff.wave_id) << '\n';
    for (const auto& c : file.chunkEntities()) { stream
        << to_string(c.id)                << " chunk:\n"
        << "\toffset:             "       << c.offset << '\n'
        << "\tpayload:            "       << c.payload << "B\n";
if (c.id == ChunkID::kFmt) { stream
        << "\tcompression code:   "       << format.fmt().compressionCode << '\n'
        << "\tchannels:           "       << format.fmt().channels << '\n'
        << "\tsampleRate:         "       << format.fmt().sampleRate << "Hz\n"
        << "\tbytesPerSec:        "       << format.fmt().bytesPerSec << "B/s\n"
        << "\tblockAlign:         "       << format.fmt().blockAlign << "B\n"
        << "\tbitsPerSample:      "       << format.fmt().bitsPerSample << "bits/sample\n";
if (c.payload > 16) stream
        << "extension:\n";
if (c.payload >= 20) stream
        << "\tvalid bits/sample:  "       << format.exfmt().validBitsPerSample << '\n';
if (c.payload >= 24) stream
        << "\tchannel mask:       "       << format.exfmt().channelMask << '\n';
if (c.payload >= 40) stream
        << "\tsub format GUID:    "       << std::string(format.exfmt().subFormatGUID.begin(), format.exfmt().subFormatGUID.end()) << '\n';
        }
    }
    return stream.str();
}

