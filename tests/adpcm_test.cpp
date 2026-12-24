#include "wav/codec/AdpcmBlock.hpp"
#include "wav/audio/AudioData.hpp"
#include "wav/io/MemoryStream.hpp"
#include "wav/container/WavParser.hpp"
#include "wav/container/WavWriter.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace wav;

static int g_failures = 0;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("FAIL: %s\n", msg);
        ++g_failures;
    }
}

static std::vector<int16_t> tone(std::size_t frames, uint16_t channels, uint32_t rate) {
    std::vector<int16_t> pcm(frames * channels);
    for (std::size_t t = 0; t < frames; ++t) {
        for (uint16_t c = 0; c < channels; ++c) {
            const double v = 0.6 * std::sin(2.0 * 3.14159265358979323846 * 440.0 * t / rate)
                           + 0.3 * std::sin(2.0 * 3.14159265358979323846 * 660.0 * (c + 1) * t / rate);
            pcm[t * channels + c] = static_cast<int16_t>(std::lround(std::max(-1.0, std::min(1.0, v)) * 32767.0));
        }
    }
    return pcm;
}

static double snr(const std::vector<int16_t>& a, const std::vector<int16_t>& b) {
    double sig = 0.0, err = 0.0;
    for (std::size_t i = 0; i < a.size() && i < b.size(); ++i) {
        const double s = a[i], e = double(a[i]) - double(b[i]);
        sig += s * s; err += e * e;
    }
    return 10.0 * std::log10(sig / (err + 1e-12));
}

int main() {
    // 1) 步长表性质
    check(ima::kStepTable[0] == 7 && ima::kStepTable[88] == 32767, "step table endpoints");
    bool monotonic = true;
    for (std::size_t i = 1; i < ima::kStepTable.size(); ++i)
        if (ima::kStepTable[i] <= ima::kStepTable[i - 1]) monotonic = false;
    check(monotonic, "step table strictly increasing");

    // 2) 逐样值：编码器重建 == 解码输出（同步），且 index 一致
    {
        const std::vector<int16_t> src = tone(512, 1, 8000);
        int16_t idx = 0;
        int32_t pred = 0;
        bool sync = true;
        for (int16_t s : src) {
            uint16_t oi = 0;
            int32_t op = 0;
            const uint8_t code = ima::ADPCM_Encode(idx, pred, s, oi, op);
            int16_t di = 0;
            const int16_t ds = ima::ADPCM_Decode(code, idx, pred, di);
            if (op != ds || oi != di) { sync = false; break; }
            idx = static_cast<int16_t>(oi);
            pred = op;
        }
        check(sync, "encode/decode stay in sync");
    }

    // 3) 分块 + 整段编解码（任意 N），帧数与块长正确，误差有界
    for (uint16_t n : {1, 2, 4}) {
        const std::size_t frames = 2003;   // 非整块，覆盖尾块补 0
        const std::vector<int16_t> pcm = tone(frames, n, 8000);
        const std::vector<uint8_t> enc = ima::encode(pcm, n);
        const std::size_t expectedBlocks = (frames + ima::kSamplesPerBlock - 1) / ima::kSamplesPerBlock;

        check(enc.size() == expectedBlocks * ima::blockAlignFor(n), "adpcm block bytes");
        const std::vector<int16_t> dec = ima::decode(enc, n, frames);
        check(dec.size() == pcm.size(), "decoded size matches");
        check(snr(pcm, dec) > 15.0, "adpcm round-trip SNR");

        // 块头首样自反
        const int16_t s0 = static_cast<int16_t>(enc[0] | (enc[1] << 8));
        check(s0 == pcm[0], "block header sample0");
    }

    // 4) WAV 往返：writeAdpcm -> WavParser -> loadAudio
    for (uint16_t n : {1, 2}) {
        const std::size_t frames = 5000;
        const uint32_t rate = 44100;
        const std::vector<int16_t> pcm = tone(frames, n, rate);

        AudioDataBuffer pcmBuf(SampleType::S16, n, rate);
        pcmBuf.append(reinterpret_cast<const uint8_t*>(pcm.data()), pcm.size() * sizeof(int16_t));

        MemoryStream ms;
        WavWriter writer(ms);
        writer.writeAdpcm(pcmBuf, rate, n);

        // 压缩比：应明显小于 16-bit PCM 原始字节
        check(ms.bytes().size() < pcm.size() * sizeof(int16_t), "adpcm compresses below s16");

        MemoryStream rd(ms.bytes());
        WavParser parser(rd);
        parser.parse();
        check(parser.wavFile().fmt().compressionCode == 0x0011, "wav fmt code is IMA ADPCM");
        check(parser.wavFile().fmt().blockAlign == ima::blockAlignFor(n), "wav blockAlign = 256*N");

        AudioDataBuffer got = parser.loadAudio();
        check(got.frames() == frames, "wav round-trip frame count");

        std::vector<int16_t> dec(got.byteSize() / sizeof(int16_t));
        std::memcpy(dec.data(), got.data(), got.byteSize());
        check(snr(pcm, dec) > 15.0, "wav round-trip SNR");

        const std::string s = parser.fmtString();
        check(s.find("IMA ADPCM") != std::string::npos, "fmtString shows ADPCM codec");
        check(s.find("samplesPerBlock") != std::string::npos, "fmtString shows samplesPerBlock");
    }

    if (g_failures == 0) {
        std::printf("adpcm_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
