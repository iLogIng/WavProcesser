#include "wav/audio/AudioData.hpp"
#include "wav/io/ByteIO.hpp"
#include "wav/io/MemoryStream.hpp"
#include "wav/audio/SampleCodec.hpp"
#include "wav/container/WavModel.hpp"
#include "wav/container/WavParser.hpp"
#include "wav/container/WavWriter.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

using namespace wav;

static int g_failures = 0;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("FAIL: %s\n", msg);
        ++g_failures;
    }
}

template<typename Fn>
static bool throws(Fn&& fn) {
    try {
        fn();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

// 只实现顺序写，没有 seekp/tellp：验证 WavWriter 不再要求底层流可定位。
class SequentialSink : public ByteWriter {
public:
    void flush() override {}
    size_t write(const void* src, size_t n) override {
        if (n == 0) return 0;
        const auto* bytes = static_cast<const uint8_t*>(src);
        data.insert(data.end(), bytes, bytes + n);
        return n;
    }

    std::vector<uint8_t> data;
};

static WavFile makePcmFile(uint16_t channels, uint32_t rate, uint16_t bits) {
    FmtInfoBlock fmt = {};
    fmt.compressionCode = 1;
    fmt.channels = channels;
    fmt.sampleRate = rate;
    fmt.bitsPerSample = bits;
    fmt.blockAlign = static_cast<uint16_t>(channels * bits / 8);
    fmt.bytesPerSec = static_cast<uint32_t>(rate) * fmt.blockAlign;

    WavFile file;
    file.fmt(fmt);
    return file;
}

int main() {
    // 1) 顺序 sink 上的 PCM 往返，格式完全由 AudioDataBuffer 派生
    {
        AudioDataBuffer audio(SampleType::S16, 1, 8000);
        const int16_t samples[4] = {0, 1000, -1000, 2000};
        audio.append(reinterpret_cast<const uint8_t*>(samples), sizeof(samples));

        SequentialSink sink;
        WavWriter writer(sink);
        writer.write(audio);

        check(sink.data.size() == 44 + sizeof(samples), "pcm total size");
        MemoryStream reader(sink.data);
        WavParser parser(reader);
        parser.parse();
        check(parser.wavFile().fmt().compressionCode == 1, "pcm compression");
        check(parser.wavFile().audioDataSize() == sizeof(samples), "pcm data size");
        check(parser.wavFile().riff_size() == sink.data.size() - 8, "pcm riff size");

        const AudioDataBuffer loaded = parser.loadAudio();
        check(loaded.byteSize() == sizeof(samples), "pcm loaded size");
        check(loaded.data()[0] == audio.data()[0], "pcm loaded bytes");
    }

    // 2) 奇数 data 长度必须写 padding，且 riff_size 包含该字节
    {
        AudioDataBuffer audio(SampleType::U8, 1, 8000);
        audio.push_byte(0x80);

        SequentialSink sink;
        WavWriter writer(sink);
        writer.write(audio);

        check(sink.data.size() == 46, "odd data total size");
        check(sink.data.back() == 0, "odd data pad byte");

        MemoryStream reader(sink.data);
        WavParser parser(reader);
        parser.parse();
        check(parser.wavFile().riff_size() == sink.data.size() - 8, "odd data riff size");
        check(parser.wavFile().audioDataSize() == 1, "odd data payload size");
        check(parser.loadAudio().byteSize() == 1, "odd data round-trip");
    }

    // 3) 浮点缓冲区自动生成 IEEE float fmt 与 fact
    {
        AudioDataBuffer audio(SampleType::F32, 1, 48000);
        for (int i = 0; i < 4; ++i) {
            std::array<uint8_t, 4> sample{};
            sample_codec::encode(SampleType::F32, 0.25, sample.data());
            audio.append(sample.data(), sample.size());
        }

        SequentialSink sink;
        WavWriter writer(sink);
        writer.write(audio);

        MemoryStream reader(sink.data);
        WavParser parser(reader);
        parser.parse();
        check(parser.wavFile().fmt().compressionCode == 3, "float compression");
        check(parser.wavFile().fmt().bitsPerSample == 32, "float bits");
        check(parser.wavFile().sampleLength() == 4, "float fact sample count");
        check(parser.wavFile().audioDataSize() == 16, "float data size");
        check(parser.loadAudio().sampleType() == SampleType::F32, "float loaded type");
    }

    // 4) 显式 WavFile 与缓冲区不一致时拒绝写出
    {
        AudioDataBuffer mono(SampleType::S16, 1, 8000);
        const int16_t sample = 1;
        mono.append(reinterpret_cast<const uint8_t*>(&sample), sizeof(sample));

        const WavFile stereo = makePcmFile(2, 8000, 16);
        SequentialSink sink;
        WavWriter writer(sink);
        check(throws([&] { writer.write(stereo, mono); }), "mismatched metadata throws");
        check(sink.data.empty(), "mismatched metadata writes nothing");
    }

    // 5) 不完整帧与超限载荷在写入前被拒绝
    {
        AudioDataBuffer partial(SampleType::S16, 2, 8000);
        partial.push_byte(0x01);
        SequentialSink sink;
        WavWriter writer(sink);
        check(throws([&] { writer.write(partial); }), "partial frame throws");

        const WavFile file = makePcmFile(1, 8000, 16);
        const size_t tooBig = static_cast<size_t>(std::numeric_limits<uint32_t>::max()) + 1;
        check(throws([&] { writer.writeEncoded(file, nullptr, tooBig); }),
              "oversized payload throws");
        check(sink.data.empty(), "rejected writes produce no bytes");
    }

    // 6) ADPCM 的重载参数必须与缓冲区一致
    {
        AudioDataBuffer audio(SampleType::S16, 1, 8000);
        const int16_t sample = 1;
        audio.append(reinterpret_cast<const uint8_t*>(&sample), sizeof(sample));
        SequentialSink sink;
        WavWriter writer(sink);
        check(throws([&] { writer.writeAdpcm(audio, 44100, 1); }),
              "adpcm metadata mismatch throws");
    }

    if (g_failures == 0) {
        std::printf("writer_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
