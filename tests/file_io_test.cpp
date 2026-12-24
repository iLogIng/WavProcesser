#include "wav/io/FileStream.hpp"
#include "wav/core/WavLayout.hpp"
#include "wav/container/WavModel.hpp"
#include "wav/container/WavParser.hpp"
#include "wav/container/WavWriter.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <utility>
#include <vector>

using namespace wav;

namespace fs = std::filesystem;

static int g_failures = 0;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("FAIL: %s\n", msg);
        ++g_failures;
    }
}

int main() {
    const fs::path path = fs::temp_directory_path() / "wavprocesser_file_io_test.wav";

    // FileStream 写模式 -> 读模式往返
    {
        const std::vector<uint8_t> payload = {1, 2, 3, 4, 5, 6, 7, 8, 9};
        {
            FileStream out(path, OpenMode::Write);
            check(out.write(payload.data(), payload.size()) == payload.size(), "filestream write");
            out.close();
        }
        FileStream in(path, OpenMode::Read);
        check(in.size() == payload.size(), "filestream size");
        std::vector<uint8_t> got(payload.size(), 0);
        check(in.read(got.data(), got.size()) == got.size(), "filestream read count");
        check(std::memcmp(got.data(), payload.data(), payload.size()) == 0, "filestream round-trip");
    }

    // WavWriter 写到真实文件，再由 WavParser 读回
    {
        constexpr uint32_t kRate = 8000;

        AudioDataBuffer buffer(SampleType::S16, 2, kRate);
        for (int i = 0; i < 800; ++i) {
            const int16_t left = static_cast<int16_t>(i * 16);
            const int16_t right = static_cast<int16_t>(-i * 12);
            buffer.append(reinterpret_cast<const uint8_t*>(&left), sizeof(left));
            buffer.append(reinterpret_cast<const uint8_t*>(&right), sizeof(right));
        }

        FmtInfoBlock fmtinfo = {
            .compressionCode = 1,
            .channels        = 2,
            .sampleRate      = kRate,
            .bitsPerSample   = 16,
        };
        RiffHeader riff = {
            .riff_id   = ChunkID::kRiff,
            .riff_size = 0,
            .wave_id   = ChunkID::kWave,
        };
        WavFormat format(fmtinfo);
        WavFile wavFile(riff, std::move(format));

        {
            FileStream out(path, OpenMode::Write);
            WavWriter writer(out);
            writer.write(wavFile, buffer);
            out.close();
        }

        FileStream in(path, OpenMode::Read);
        const uint64_t fileSize = in.size();
        WavParser parser(in);
        parser.parse();

        check(parser.wavFile().fmt().channels == 2, "wavwriter file channels");
        check(parser.wavFile().fmt().sampleRate == kRate, "wavwriter file sampleRate");
        check(parser.wavFile().riff_size() == fileSize - 8, "wavwriter file riff_size");

        AudioDataBuffer loaded = parser.loadAudio();
        check(loaded.byteSize() == buffer.byteSize(), "wavwriter file data size");
        check(std::memcmp(loaded.data(), buffer.data(), buffer.byteSize()) == 0,
              "wavwriter file round-trip");
    }

    std::error_code ec;
    fs::remove(path, ec);

    if (g_failures == 0) {
        std::printf("file_io_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
