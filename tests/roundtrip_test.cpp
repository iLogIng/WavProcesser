#include "wav/audio/AudioData.hpp"
#include "wav/io/MemoryStream.hpp"
#include "wav/core/WavLayout.hpp"
#include "wav/container/WavModel.hpp"
#include "wav/container/WavParser.hpp"
#include "wav/container/WavWriter.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

using namespace wav;

static int g_failures = 0;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("FAIL: %s\n", msg);
        ++g_failures;
    }
}

int main() {
    constexpr uint32_t kRate = 8000;

    // 构造一段双声道 S16 音频
    AudioDataBuffer original(SampleType::S16, 2, kRate);
    for (int i = 0; i < 1600; ++i) {
        const int16_t left = static_cast<int16_t>(i * 10);
        const int16_t right = static_cast<int16_t>(-i * 8);
        original.append(reinterpret_cast<const uint8_t*>(&left), sizeof(left));
        original.append(reinterpret_cast<const uint8_t*>(&right), sizeof(right));
    }

    // 构造 WAV 模型并写入内存
    FmtInfoBlock fmtinfo = {
        .compressionCode = 1,
        .channels        = 2,
        .sampleRate      = kRate,
        .bitsPerSample   = 16,
    };
    fmtinfo.blockAlign  = fmtinfo.channels * fmtinfo.bitsPerSample / 8;
    fmtinfo.bytesPerSec = fmtinfo.sampleRate * fmtinfo.blockAlign;
    RiffHeader riff = {
        .riff_id   = ChunkID::kRiff,
        .riff_size = 0,
        .wave_id   = ChunkID::kWave,
    };
    WavFormat wavFormat(fmtinfo);
    WavFile wavFile(riff, std::move(wavFormat));

    MemoryStream writerStream;
    WavWriter writer(writerStream);
    writer.write(wavFile, original);

    // 从内存解析回来
    MemoryStream readerStream(writerStream.bytes());
    WavParser parser(readerStream);
    parser.parse();

    check(parser.wavFile().fmt().channels == 2, "roundtrip channels");
    check(parser.wavFile().fmt().sampleRate == kRate, "roundtrip sampleRate");
    check(parser.wavFile().fmt().bitsPerSample == 16, "roundtrip bits");
    check(parser.wavFile().audioDataSize() == original.byteSize(), "roundtrip data size");

    AudioDataBuffer loaded = parser.loadAudio();
    check(loaded.byteSize() == original.byteSize(), "roundtrip loaded size");
    check(loaded.channels() == 2, "roundtrip loaded channels");
    check(std::memcmp(loaded.data(), original.data(), original.byteSize()) == 0,
          "roundtrip audio bytes identical");

    if (g_failures == 0) {
        std::printf("roundtrip_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
