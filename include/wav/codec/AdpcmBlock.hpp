#pragma once

#include "wav/codec/Adpcm.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

// IMA ADPCM 分块封装（WAVE_FORMAT_IMA_ADPCM = 0x0011）
//
// 每块结构：
//   [ch0 头 4B][ch1 头 4B]...[ch(N-1) 头 4B][nibble 数据...]
//   头 = int16 sample0(小端) + uint8 index + uint8 reserved(0)
//   数据 = frame 1..S-1，逐帧、逐声道交错；一字节装两个 nibble（低半字节先）
//
// 取 S = wSamplesPerBlock = 505 时，blockAlign = 256 * N（任意 N 都成立）：
//   blockAlign - 4N = 252N 字节 = 504N 个 nibble，摊到 N 声道 -> 每声道 504 个，
//   加块头首样 = 505。
// 状态延续：predictor 每块由块头 sample0 重置；index 随块头延续。
namespace wav::ima {

inline constexpr uint16_t kSamplesPerBlock = 505;

inline uint16_t blockAlignFor(uint16_t channels) {
    return static_cast<uint16_t>(256 * channels);
}

// ---- nibble 打包（低半字节先） ----
struct NibbleWriter {
    uint8_t* p;
    bool high = false;
    explicit NibbleWriter(uint8_t* dst) : p(dst) {}
    void put(uint8_t nib) {
        nib &= 0x0F;
        if (!high) {
            *p = nib; high = true;
        }
        else {
            *p = static_cast<uint8_t>(*p | (nib << 4));
            ++p;
            high = false;
        }
    }
};

struct NibbleReader {
    const uint8_t* p;
    bool high = false;
    explicit NibbleReader(const uint8_t* src) : p(src) {}
    uint8_t get() {
        const uint8_t nib = high ? static_cast<uint8_t>(*p >> 4) : static_cast<uint8_t>(*p & 0x0F);
        if (high) ++p;
        high = !high;
        return nib;
    }
};

// ---- 单块编码 ----
// pcm: 本块交错 int16，长度须为 S*N（不足由调用方补 0）
// idx: 每声道继承的步长下标（进入时写头；包内更新，跨块延续）
// out: blockAlign 字节
inline void encodeBlock(const int16_t* pcm, uint16_t channels, int16_t idx[], uint8_t* out) {
    const uint16_t N = channels;

    for (uint16_t c = 0; c < N; ++c) {
        const uint16_t s0 = static_cast<uint16_t>(pcm[c]);
        out[4 * c + 0] = static_cast<uint8_t>(s0 & 0xFF);
        out[4 * c + 1] = static_cast<uint8_t>((s0 >> 8) & 0xFF);
        out[4 * c + 2] = static_cast<uint8_t>(idx[c] & 0xFF);
        out[4 * c + 3] = 0;
    }

    std::vector<int32_t> pred(N);
    for (uint16_t c = 0; c < N; ++c) pred[c] = pcm[c];   // predictor 复位为块头 raw 首样

    NibbleWriter w(out + 4 * N);
    for (uint16_t t = 1; t < kSamplesPerBlock; ++t) {
        for (uint16_t c = 0; c < N; ++c) {
            uint16_t oi = 0;
            int32_t  op = 0;
            const uint8_t code = ADPCM_Encode(idx[c], pred[c], pcm[static_cast<std::size_t>(t) * N + c], oi, op);
            pred[c] = op;
            idx[c]  = static_cast<int16_t>(oi);
            w.put(code);
        }
    }
}

// ---- 单块解码 ----
// out: 长度须为 S*N 的交错 int16
inline void decodeBlock(const uint8_t* in, uint16_t channels, int16_t* out) {
    const uint16_t N = channels;

    std::vector<int32_t> pred(N);
    std::vector<int16_t> idx(N);
    for (uint16_t c = 0; c < N; ++c) {
        const uint16_t s0 = static_cast<uint16_t>(in[4 * c] | (in[4 * c + 1] << 8));
        pred[c] = static_cast<int16_t>(s0);
        idx[c]  = static_cast<int16_t>(in[4 * c + 2]);
        out[c]  = static_cast<int16_t>(s0);
    }

    NibbleReader r(in + 4 * N);
    for (uint16_t t = 1; t < kSamplesPerBlock; ++t) {
        for (uint16_t c = 0; c < N; ++c) {
            int16_t oi = 0;
            const int16_t s = ADPCM_Decode(r.get(), idx[c], pred[c], oi);
            idx[c] = oi;
            pred[c] = s;
            out[static_cast<std::size_t>(t) * N + c] = s;
        }
    }
}

// ---- 整段编码（S16 交错 PCM；frames = 每声道帧数） ----
inline std::vector<uint8_t> encode(const int16_t* pcm, std::size_t frames, uint16_t channels) {
    const uint16_t N  = channels;
    const uint16_t ba = blockAlignFor(N);
    if (N == 0) return {};

    const std::size_t blocks = (frames + kSamplesPerBlock - 1) / kSamplesPerBlock;
    std::vector<uint8_t> out(blocks * ba, 0);

    std::vector<int16_t> idx(N, 0);
    std::vector<int16_t> block(static_cast<std::size_t>(kSamplesPerBlock) * N, 0);

    for (std::size_t b = 0; b < blocks; ++b) {
        std::fill(block.begin(), block.end(), 0);           // 尾块补 0
        const std::size_t start = b * kSamplesPerBlock;
        const std::size_t cnt   = std::min<std::size_t>(kSamplesPerBlock, frames - start);
        std::memcpy(block.data(), pcm + start * N, cnt * N * sizeof(int16_t));
        encodeBlock(block.data(), N, idx.data(), out.data() + b * ba);
    }
    return out;
}

// ---- 整段解码 ----
inline std::vector<int16_t> decode(const uint8_t* data, std::size_t bytes,
                                   uint16_t channels, std::size_t frames) {
    const uint16_t N  = channels;
    const uint16_t ba = blockAlignFor(N);
    std::vector<int16_t> out(frames * N, 0);
    if (N == 0 || ba == 0) return out;

    std::vector<int16_t> block(static_cast<std::size_t>(kSamplesPerBlock) * N, 0);
    const std::size_t blocks = bytes / ba;

    std::size_t written = 0;
    for (std::size_t b = 0; b < blocks && written < frames; ++b) {
        decodeBlock(data + b * ba, N, block.data());
        const std::size_t cnt = std::min<std::size_t>(kSamplesPerBlock, frames - written);
        std::memcpy(out.data() + written * N, block.data(), cnt * N * sizeof(int16_t));
        written += cnt;
    }
    return out;
}

inline std::vector<uint8_t> encode(const std::vector<int16_t>& pcmInterleaved, uint16_t channels) {
    const std::size_t frames = channels ? pcmInterleaved.size() / channels : 0;
    return encode(pcmInterleaved.data(), frames, channels);
}

inline std::vector<int16_t> decode(const std::vector<uint8_t>& data, uint16_t channels, std::size_t frames) {
    return decode(data.data(), data.size(), channels, frames);
}

} // namespace wav::ima
