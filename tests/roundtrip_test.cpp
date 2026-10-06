#include "wav/AudioData.hpp"
#include "wav/MemoryStream.hpp"
#include "synth/NoteSynth.hpp"
#include "wav/WavLayout.hpp"
#include "wav/WavModel.hpp"
#include "wav/WavParser.hpp"
#include "wav/WavWriter.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

static int g_failures = 0;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("FAIL: %s\n", msg);
        ++g_failures;
    }
}

int main() {
    constexpr uint32_t kRate = 8000;

    // 合成一段多轨音频
    SynthConfig cfg;
    cfg.sampleRate = kRate;
    cfg.amplitude  = 0.5;

    Song song;
    song.channels = 2;
    Track a; a.notes = {{Note::A4, 0.2}, {Note::C5, 0.2}, {Note::Rest, 0.1}}; a.channels = {0, 1};
    Track b; b.notes = {{Note::A3, 0.4}}; b.channels = {1};
    song.tracks = {a, b};

    AudioDataBuffer original(SampleType::S16, 2, kRate);
    renderSong(song, original, cfg);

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
