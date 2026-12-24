#include "wav/audio/SampleCodec.hpp"
#include "wav/core/Endian.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>

using namespace wav;

static int g_failures = 0;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("FAIL: %s\n", msg);
        ++g_failures;
    }
}

int main() {
    std::array<std::uint8_t, 10> bytes{};

    // 固定宽度的写入字节布局
    endian::store_le16(bytes.data(), 0x1234);
    check(bytes[0] == 0x34 && bytes[1] == 0x12, "store_le16");
    check(endian::load_le16(bytes.data()) == 0x1234, "load_le16");

    endian::store_le24(bytes.data(), 0x00ABCDEF);
    check(bytes[0] == 0xEF && bytes[1] == 0xCD && bytes[2] == 0xAB, "store_le24");
    check(endian::load_le24(bytes.data()) == 0xABCDEF, "load_le24");

    endian::store_le32(bytes.data(), 0x89ABCDEF);
    check(bytes[0] == 0xEF && bytes[1] == 0xCD
          && bytes[2] == 0xAB && bytes[3] == 0x89, "store_le32");
    check(endian::load_le32(bytes.data()) == 0x89ABCDEF, "load_le32");

    endian::store_le64(bytes.data(), 0xFEDCBA9876543210ULL);
    check(bytes[0] == 0x10 && bytes[1] == 0x32
          && bytes[2] == 0x54 && bytes[3] == 0x76
          && bytes[4] == 0x98 && bytes[5] == 0xBA
          && bytes[6] == 0xDC && bytes[7] == 0xFE, "store_le64");
    check(endian::load_le64(bytes.data()) == 0xFEDCBA9876543210ULL, "load_le64");

    // 24-bit 只保留输入值的低 24 位
    endian::store_le24(bytes.data(), 0xFF123456);
    check(endian::load_le24(bytes.data()) == 0x123456, "le24 ignores high byte");

    // 不要求指针对齐
    endian::store_le32(bytes.data() + 1, 0x89ABCDEF);
    check(bytes[1] == 0xEF && bytes[2] == 0xCD
          && bytes[3] == 0xAB && bytes[4] == 0x89, "unaligned store_le32");
    check(endian::load_le32(bytes.data() + 1) == 0x89ABCDEF, "unaligned load_le32");

    // 浮点归一化编解码也必须按小端位模式读写
    std::array<std::uint8_t, 8> sample{};
    sample_codec::encode(SampleType::F32, 1.0, sample.data());
    check(sample[0] == 0x00 && sample[1] == 0x00
          && sample[2] == 0x80 && sample[3] == 0x3F, "sample F32 little-endian");

    sample_codec::encode(SampleType::F64, 1.0, sample.data());
    check(sample[0] == 0x00 && sample[1] == 0x00
          && sample[2] == 0x00 && sample[3] == 0x00
          && sample[4] == 0x00 && sample[5] == 0x00
          && sample[6] == 0xF0 && sample[7] == 0x3F, "sample F64 little-endian");

    const std::array<std::uint8_t, 4> one_f32 = {0x00, 0x00, 0x80, 0x3F};
    check(sample_codec::decode(SampleType::F32, one_f32.data()) == 1.0,
          "sample F32 decode little-endian");

    if (g_failures == 0) {
        std::printf("endian_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
