#pragma once

#include <iostream>

#include "wav/Fourcc.hpp"
#include "wav/WavLayout.hpp"
#include "wav/WavModel.hpp"
#include "wav/AudioData.hpp"
#include "wav/ByteIO.hpp"

class WavWriter {
public:
    explicit WavWriter(ByteWriter& writer) : stream(writer) {}

    void write(const WavFile& file, const AudioDataBuffer& buffer) {
        const uint32_t fmt_size = file.fmt_size();
        const uint32_t data_size = static_cast<uint32_t>(buffer.byteSize());

        // 1. RIFF 头（riff_size 占位）
        const uint64_t riffSizePos = stream.tellp() + 4;
        stream.write(&file.RIFF(), sizeof(RiffHeader));

        // 2. fmt chunk
        ChunkHeader fmtHdr{ChunkID::kFmt, fmt_size};
        stream.write(&fmtHdr, sizeof(fmtHdr));
        stream.write(&file.exfmt(), fmt_size);

        // 3. data chunk
        ChunkHeader dataHdr{ChunkID::kData, data_size};
        stream.write(&dataHdr, sizeof(dataHdr));
        stream.write(buffer.data(), data_size);

        // 4. 回填 riff_size
        const uint64_t end = stream.tellp();
        const uint32_t riff_size = static_cast<uint32_t>(end - 8);
        stream.seekp(static_cast<std::streamoff>(riffSizePos), std::ios::beg);
        stream.write(&riff_size, sizeof(riff_size));
        stream.seekp(static_cast<std::streamoff>(end), std::ios::beg);
    }

private:
    ByteWriter& stream;
};


