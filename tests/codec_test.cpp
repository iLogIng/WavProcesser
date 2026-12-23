#include "wav/SampleCodec.hpp"

#include <array>
#include <cmath>
#include <cstdio>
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
    {
        std::array<uint8_t, 8> buf{};
        sample_codec::encode(SampleType::S16, 5.0, buf.data());
        check(sample_codec::decode(SampleType::S16, buf.data()) > 0.999, "clip high");
        sample_codec::encode(SampleType::S16, -5.0, buf.data());
        check(sample_codec::decode(SampleType::S16, buf.data()) < -0.999, "clip low");
    }

    // S24 符号扩展（原始字节 -> 归一化）
    {
        const uint8_t neg[3] = {0x00, 0x00, 0xC0};   // -0.5
        const uint8_t pos[3] = {0x00, 0x00, 0x40};   // +0.5
        const uint8_t lsw[3] = {0xFF, 0xFF, 0xFF};   // 最小负值 -1 LSB
        check(std::fabs(sample_codec::decode(SampleType::S24, neg) + 0.5) < 1e-5,
              "s24 sign-extend negative");
        check(std::fabs(sample_codec::decode(SampleType::S24, pos) - 0.5) < 1e-5,
              "s24 positive");
        check(sample_codec::decode(SampleType::S24, lsw) < 0.0, "s24 minus one lsb");
    }

    // U8 无符号映射
    {
        const uint8_t lo = 0x00, mid = 0x80, hi = 0xFF;
        check(sample_codec::decode(SampleType::U8, &lo) == -1.0, "u8 min");
        check(std::fabs(sample_codec::decode(SampleType::U8, &mid)) < 0.01, "u8 midpoint");
        check(sample_codec::decode(SampleType::U8, &hi) == 1.0, "u8 max");
    }

    // 浮点精确性
    {
        std::array<uint8_t, 8> buf{};
        sample_codec::encode(SampleType::F64, 0.1, buf.data());
        check(sample_codec::decode(SampleType::F64, buf.data()) == 0.1, "f64 exact");
        sample_codec::encode(SampleType::F32, 0.5, buf.data());
        check(sample_codec::decode(SampleType::F32, buf.data()) == 0.5, "f32 exact");
        sample_codec::encode(SampleType::F32, 5.0, buf.data());
        check(sample_codec::decode(SampleType::F32, buf.data()) == 1.0, "f32 clamp");
    }

    // AudioDataBuffer 基础接口
    {
        AudioDataBuffer buf(SampleType::S16, 2, 8000);
        check(buf.channels() == 2 && buf.sampleRate() == 8000, "buffer meta");
        check(buf.sampleType() == SampleType::S16, "buffer type");
        check(buf.bytesPerSample() == 2 && buf.frameSize() == 4, "buffer sizes");

        buf.push_byte(0x01);
        buf.push_byte(0x02);
        check(buf.byteSize() == 2, "push_byte");
        buf.clear();
        check(buf.byteSize() == 0, "clear");

        const uint8_t frame[4] = {1, 2, 3, 4};
        buf.append_frame(frame);
        check(buf.frames() == 1 && buf.byteSize() == 4, "append_frame");
        buf.append(frame, 4);
        check(buf.frames() == 2, "append");
        check(buf.byteSize() == 8, "append byte size");
        check(std::fabs(buf.duration() - 2.0 / 8000.0) < 1e-12, "buffer duration");
    }

    if (g_failures == 0) {
        std::printf("codec_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
