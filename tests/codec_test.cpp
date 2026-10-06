#include "wav/SampleCodec.hpp"

#include <array>
#include <cmath>
#include <cstdio>

static int g_failures = 0;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("FAIL: %s\n", msg);
        ++g_failures;
    }
}

int main() {
    const std::array<SampleType, 6> types = {
        SampleType::U8, SampleType::S16, SampleType::S24,
        SampleType::S32, SampleType::F32, SampleType::F64,
    };

    // 各格式 encode -> decode 往返（容差按量化步长）
    const double values[] = {-1.0, -0.5, 0.0, 0.25, 0.75, 1.0};
    for (SampleType t : types) {
        const double tol = (t == SampleType::U8) ? 1.0 / 128.0
                         : (t == SampleType::F32) ? 1e-6
                         : 1.0 / 32768.0;
        for (double v : values) {
            std::array<uint8_t, 8> buf{};
            sample_codec::encode(t, v, buf.data());
            const double d = sample_codec::decode(t, buf.data());
            check(std::fabs(d - v) <= tol, "codec round-trip");
        }
    }

    // 字节宽度
    check(sample_codec::sampleBytes(SampleType::U8)  == 1, "u8 size");
    check(sample_codec::sampleBytes(SampleType::S16) == 2, "s16 size");
    check(sample_codec::sampleBytes(SampleType::S24) == 3, "s24 size");
    check(sample_codec::sampleBytes(SampleType::S32) == 4, "s32 size");
    check(sample_codec::sampleBytes(SampleType::F32) == 4, "f32 size");
    check(sample_codec::sampleBytes(SampleType::F64) == 8, "f64 size");

    // 满幅裁剪
    std::array<uint8_t, 8> buf{};
    sample_codec::encode(SampleType::S16, 5.0, buf.data());
    check(sample_codec::decode(SampleType::S16, buf.data()) > 0.999, "clip high");
    sample_codec::encode(SampleType::S16, -5.0, buf.data());
    check(sample_codec::decode(SampleType::S16, buf.data()) < -0.999, "clip low");

    if (g_failures == 0) {
        std::printf("codec_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
