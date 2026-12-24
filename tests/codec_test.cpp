#include "wav/audio/SampleCodec.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <exception>
#include <initializer_list>
#include <vector>

using namespace wav;

static int g_failures = 0;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("FAIL: %s\n", msg);
        ++g_failures;
    }
}

static bool hasBytes(const AudioDataBuffer& buffer,
                     std::initializer_list<uint8_t> expected) {
    if (buffer.byteSize() != expected.size()) return false;
    std::size_t i = 0;
    for (uint8_t value : expected) {
        if (buffer.data()[i++] != value) return false;
    }
    return true;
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

    // AudioDataBuffer 类型相关写入：所有多字节类型统一小端序
    {
        AudioDataBuffer u8(SampleType::U8, 1, 8000);
        u8.push_u8(0xAB);
        check(hasBytes(u8, {0xAB}), "push_u8");

        AudioDataBuffer s16(SampleType::S16, 1, 8000);
        s16.push_s16(static_cast<int16_t>(-2));
        check(hasBytes(s16, {0xFE, 0xFF}), "push_s16 little-endian");

        AudioDataBuffer s24(SampleType::S24, 1, 8000);
        s24.push_s24(0x123456);
        s24.push_s24(-2);
        check(hasBytes(s24, {0x56, 0x34, 0x12, 0xFE, 0xFF, 0xFF}),
              "push_s24 little-endian");

        AudioDataBuffer s32(SampleType::S32, 1, 8000);
        s32.push_s32(-2);
        check(hasBytes(s32, {0xFE, 0xFF, 0xFF, 0xFF}), "push_s32 little-endian");

        AudioDataBuffer f32(SampleType::F32, 1, 8000);
        f32.push_f32(1.0f);
        check(hasBytes(f32, {0x00, 0x00, 0x80, 0x3F}), "push_f32 little-endian");

        AudioDataBuffer f64(SampleType::F64, 1, 8000);
        f64.push_f64(1.0);
        check(hasBytes(f64, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF0, 0x3F}),
              "push_f64 little-endian");
    }

    // 类型不匹配与 S24 取值范围检查
    {
        AudioDataBuffer mismatch(SampleType::S16, 1, 8000);
        check(throws([&] { mismatch.push_u8(0); }), "push_u8 type check");
        check(throws([&] { mismatch.push_s24(0); }), "push_s24 type check");
        check(throws([&] { mismatch.push_f32(0.0f); }), "push_f32 type check");
        check(mismatch.byteSize() == 0, "type mismatch appends nothing");

        AudioDataBuffer s24(SampleType::S24, 1, 8000);
        check(throws([&] { s24.push_s24(0x00800000); }), "push_s24 rejects high overflow");
        check(throws([&] { s24.push_s24(-0x00800001); }), "push_s24 rejects low overflow");
        check(s24.byteSize() == 0, "push_s24 overflow appends nothing");
    }

    // 多声道缓冲区按采样交错追加
    {
        AudioDataBuffer stereo(SampleType::S16, 2, 48000);
        stereo.push_s16(1);
        stereo.push_s16(-1);
        check(stereo.frames() == 1 && stereo.byteSize() == 4, "typed interleaved frame");
    }

    if (g_failures == 0) {
        std::printf("codec_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
