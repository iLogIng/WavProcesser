#pragma once

#include "wav/io/ByteIO.hpp"
#include "wav/core/Fourcc.hpp"
#include "wav/core/WavLayout.hpp"
#include "wav/container/WavModel.hpp"
#include "wav/audio/AudioData.hpp"
#include "wav/audio/SampleFormat.hpp"
#include "wav/codec/AdpcmBlock.hpp"

#include <array>
#include <cstring>
#include <iosfwd>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace wav
{

// NOTE: 当前解析路径直接读取 packed 头结构体，仍依赖小端宿主；
// WAV 头字段的字节序迁移到 core/Endian.hpp 暂时延后。

class WavParser
{
private:
    size_t mayPadding(size_t v) { return v & 0x01 ? v + 1 : v; }

    void parseRIFF()
    {
        RiffHeader& riff = file.RIFF();
        if (stream.read(reinterpret_cast<char*>(&riff), sizeof(riff)) != sizeof(riff)
            || riff.riff_id != ChunkID::kRiff
            || riff.wave_id != ChunkID::kWave) {
            throw std::runtime_error("not a RIFF/WAVE file");
        }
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

        // 一次读入整块 fmt 载荷，再按需解释（兼容 PCM / Extensible / ADPCM）
        std::vector<uint8_t> raw(sz);
        if (sz) {
            if (stream.read(raw.data(), sz) != sz)
                throw std::runtime_error("unexpected end of file while reading fmt chunk");
        }
        if (sz >= 16) std::memcpy(&exfmt.baseFmt, raw.data(), 16);
        if (sz >= 18) std::memcpy(&exfmt.cbsize, raw.data() + 16, 2);
        if (sz >= 20) std::memcpy(&exfmt.validBitsPerSample, raw.data() + 18, 2);
        if (sz >= 24) std::memcpy(&exfmt.channelMask, raw.data() + 20, 4);
        if (sz >= 40) std::memcpy(exfmt.subFormatGUID.data(), raw.data() + 24, 16);

        // 保存原始扩展字节（ADPCM 等由编解码器自行解释）
        if (sz > 16)
            file.extraFmt(std::vector<uint8_t>(raw.begin() + 16, raw.end()));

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

        // fact 块记录每声道样本数（非 PCM 需要）
        if (chead.id == ChunkID::kFact && chead.data_size >= 4) {
            uint32_t samples = 0;
            stream.read(reinterpret_cast<char*>(&samples), 4);
            file.sampleLength(samples);
        }

        stream.seekg(static_cast<std::streamoff>(offset) + sizeof(ChunkHeader) + mayPadding(chead.data_size),
                     std::ios::beg);
    }
public:
    WavParser(const WavParser&) = delete;
    WavParser& operator =(const WavParser&) = delete;

    // WavParser(WavParser&&) = default;
    // WavParser& operator =(WavParser&&) = default;

    WavParser(ByteReader& reader)
        : stream(reader)
    { }

    void parse() {

        // RIFF
        parseRIFF();
        ChunkHeader chead;
        size_t offset = stream.tellg();
        while (stream.read(reinterpret_cast<char*>(&chead), sizeof(chead)) == sizeof(chead)) {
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

    AudioDataBuffer loadAudio();

private:
    ByteReader& stream;
    WavFile file;
};

inline AudioDataBuffer
WavParser::loadAudio() {
    if (file.chunkEntities().empty())
        throw std::runtime_error("WavParser::loadAudio: parse() has not been called");

    const FmtInfoBlock& fmt = file.fmt();
    if (fmt.channels == 0)
        throw std::runtime_error("invalid WAV: channels is 0");
    if (fmt.blockAlign == 0)
        throw std::runtime_error("invalid WAV: blockAlign is 0");

    // IMA ADPCM：解码为 S16
    if (fmt.compressionCode == 0x0011) {
        const std::vector<uint8_t>& extra = file.extraFmt();
        if (extra.size() < 4)
            throw std::runtime_error("invalid ADPCM fmt chunk");
        const uint16_t samplesPerBlock =
            static_cast<uint16_t>(extra[2] | (extra[3] << 8));

        std::vector<uint8_t> adpcm;
        for (const auto& c : file.chunkEntities()) {
            if (c.id != ChunkID::kData) continue;
            stream.seekg(static_cast<std::streamoff>(c.data()), std::ios::beg);
            const std::size_t old = adpcm.size();
            adpcm.resize(old + c.payload);
            if (stream.read(adpcm.data() + old, c.payload) != c.payload)
                throw std::runtime_error("unexpected end of file while reading data chunk");
        }

        std::size_t frames = file.sampleLength();
        if (frames == 0 && fmt.blockAlign > 0) {
            frames = (adpcm.size() / fmt.blockAlign) * samplesPerBlock;   // 粗略（含尾块补样）
        }
        const std::vector<int16_t> pcm =
            ima::decode(adpcm.data(), adpcm.size(), fmt.channels, frames);
        AudioDataBuffer out(SampleType::S16, fmt.channels, fmt.sampleRate);
        out.append(reinterpret_cast<const uint8_t*>(pcm.data()), pcm.size() * sizeof(int16_t));
        return out;
    }

    if (!format::isSupportedCompression(fmt.compressionCode))
        throw std::runtime_error("unsupported WAV compression code");

    const SampleType st =
        format::sampleTypeOf(fmt.compressionCode, fmt.bitsPerSample,
                                 file.exfmt().subFormatGUID);
    if (st == SampleType::Unknown)
        throw std::runtime_error("unsupported WAV bit depth");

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

inline std::string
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
if (format.fmt().compressionCode == 0x0011) stream
        << "\tcodec:              IMA ADPCM\n";
if (format.fmt().compressionCode == 0x0011 && file.extraFmt().size() >= 4) stream
        << "\tsamplesPerBlock:    "       << (file.extraFmt()[2] | (file.extraFmt()[3] << 8)) << '\n';
else {
if (c.payload >= 18) stream
        << "extension:\n"
        << "\tcbsize:             "       << format.exfmt().cbsize << '\n';
if (c.payload >= 20) stream
        << "\tvalid bits/sample:  "       << format.exfmt().validBitsPerSample << '\n';
if (c.payload >= 24) stream
        << "\tchannel mask:       "       << format.exfmt().channelMask << '\n';
if (c.payload >= 40) stream
        << "\tsub format GUID:    "       << std::string(format.exfmt().subFormatGUID.begin(), format.exfmt().subFormatGUID.end()) << '\n';
}
        }
        if (c.id == ChunkID::kFact && c.payload >= 4) stream
        << "\tsamples:            "       << file.sampleLength() << " (per channel)\n";
    }
    return stream.str();
}

} // namespace wav
