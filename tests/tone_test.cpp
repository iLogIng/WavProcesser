#include "wav/audio/SampleCodec.hpp"
#include "wav/audio/Tone.hpp"

#include <cmath>
#include <cstdio>
#include <exception>
#include <limits>
#include <numbers>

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

static bool near(double a, double b, double eps = 1e-6) {
    return std::fabs(a - b) <= eps;
}

int main() {
    // 采样值：sampleRate=4、frequency=1 时，四帧应覆盖半个周期的关键点
    {
        const AudioFormat format{SampleType::S16, 1, 4};
        const signal::Tone tone{1.0, 0.5, 0.0};

        check(near(signal::toneSample(tone, format, 0), 0.0), "tone sample frame 0");
        check(near(signal::toneSample(tone, format, 1), 0.5), "tone sample frame 1");
        check(near(signal::toneSample(tone, format, 2), 0.0), "tone sample frame 2");
        check(near(signal::toneSample(tone, format, 3), -0.5), "tone sample frame 3");

        const signal::Tone phaseTone{1.0, 0.5, std::numbers::pi_v<double> / 2.0};
        check(near(signal::toneSample(phaseTone, format, 0), 0.5),
              "tone phase offset");
    }

    // 生成完整 PCM 序列，所有声道使用同一个信号
    {
        const AudioFormat format{SampleType::F32, 2, 8000};
        const signal::Tone tone{2000.0, 0.5, 0.0};
        const AudioDataBuffer audio = signal::makeToneSequence(tone, format, 0.001);

        check(audio.sampleType() == SampleType::F32, "tone sequence sample type");
        check(audio.channels() == 2, "tone sequence channels");
        check(audio.sampleRate() == 8000, "tone sequence sample rate");
        check(audio.frames() == 8, "tone sequence frames");
        check(audio.byteSize() == 8 * 2 * 4, "tone sequence byte size");
        check(audio.format().sampleType == SampleType::F32, "tone sequence format");

        for (std::size_t frame = 0; frame < audio.frames(); ++frame) {
            const double expected =
                tone.amplitude
                * std::sin(2.0 * std::numbers::pi_v<double>
                           * tone.frequencyHz
                           * static_cast<double>(frame)
                           / static_cast<double>(format.sampleRate));
            const std::uint8_t* frameData =
                audio.data() + frame * audio.frameSize();
            const double left = sample_codec::decode(
                SampleType::F32, frameData);
            const double right = sample_codec::decode(
                SampleType::F32, frameData + audio.bytesPerSample());
            check(near(left, expected), "tone sequence left sample");
            check(near(right, expected), "tone sequence right sample");
        }
    }

    // 生成器对每种 PCM 采样类型都能生成相同帧数
    {
        const signal::Tone tone{1000.0, 0.5, 0.0};
        for (SampleType type : {SampleType::U8, SampleType::S16, SampleType::S24,
                                SampleType::S32, SampleType::F32, SampleType::F64}) {
            const AudioFormat format{type, 2, 8000};
            const AudioDataBuffer audio = signal::makeToneSequence(tone, format, 0.001);
            check(audio.frames() == 8, "tone sequence frames per type");
            check(audio.byteSize() == 8 * 2 * sample_codec::sampleBytes(type),
                  "tone sequence bytes per type");
        }
    }

    // 频率与参数校验
    {
        const AudioFormat format{SampleType::S16, 1, 8000};
        check(throws([&] { signal::toneSample({-1.0, 0.5, 0.0}, format, 0); }),
              "tone rejects negative frequency");
        check(throws([&] { signal::toneSample({4000.0, 0.5, 0.0}, format, 0); }),
              "tone rejects Nyquist frequency");
        check(throws([&] { signal::toneSample({4001.0, 0.5, 0.0}, format, 0); }),
              "tone rejects frequency above Nyquist");
        check(throws([&] { signal::toneSample({1.0, 1.5, 0.0}, format, 0); }),
              "tone rejects amplitude above 1");
        check(throws([&] { signal::toneSample({1.0, -0.1, 0.0}, format, 0); }),
              "tone rejects negative amplitude");
        check(throws([&] {
            signal::toneSample(
                {1.0, 0.5, std::numeric_limits<double>::quiet_NaN()}, format, 0);
        }), "tone rejects NaN phase");

        check(throws([&] {
            signal::makeToneSequence({440.0, 0.5, 0.0},
                                     {SampleType::S16, 0, 8000}, 1.0);
        }), "tone rejects zero channels");
        check(throws([&] {
            signal::makeToneSequence({440.0, 0.5, 0.0},
                                     {SampleType::Unknown, 1, 8000}, 1.0);
        }), "tone rejects unknown sample type");
        check(throws([&] {
            signal::makeToneSequence({440.0, 0.5, 0.0},
                                     {SampleType::S16, 1, 0}, 1.0);
        }), "tone rejects zero sample rate");
        check(throws([&] {
            signal::makeToneSequence({440.0, 0.5, 0.0}, format, 0.0);
        }), "tone rejects zero duration");
        check(throws([&] {
            signal::makeToneSequence({440.0, 0.5, 0.0}, format,
                                     std::numeric_limits<double>::infinity());
        }), "tone rejects infinite duration");
        check(throws([&] {
            signal::makeToneSequence({440.0, 0.5, 0.0},
                                     {SampleType::S16, 1, 1000}, 0.0001);
        }), "tone rejects duration shorter than one frame");
    }

    // 0 Hz 与零幅度作为边界输入仍可生成
    {
        const AudioFormat format{SampleType::F32, 1, 8000};
        const AudioDataBuffer dc = signal::makeToneSequence(
            {0.0, 0.5, 0.0}, format, 0.001);
        check(dc.frames() == 8, "tone allows DC frequency");
        check(near(sample_codec::decode(SampleType::F32, dc.data()), 0.0),
              "tone DC value");

        const AudioDataBuffer silent = signal::makeToneSequence(
            {440.0, 0.0, 0.0}, format, 0.001);
        check(silent.frames() == 8, "tone allows zero amplitude");
        check(near(sample_codec::decode(SampleType::F32, silent.data()), 0.0),
              "tone silent value");
    }

    if (g_failures == 0) {
        std::printf("tone_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
