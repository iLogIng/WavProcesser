#include "wav/io/FileStream.hpp"
#include "wav/io/MemoryStream.hpp"
#include "wav/audio/SampleCodec.hpp"
#include "wav/audio/SampleFormat.hpp"
#include "wav/container/WavParser.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#ifndef WAV_TEST_DATA_DIR
#define WAV_TEST_DATA_DIR ""
#endif

using namespace wav;

static int g_failures = 0;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("FAIL: %s\n", msg);
        ++g_failures;
    }
}

// ---------- helpers ----------

static void put_u16(std::vector<uint8_t>& v, uint16_t x) {
    v.push_back(static_cast<uint8_t>(x & 0xFF));
    v.push_back(static_cast<uint8_t>((x >> 8) & 0xFF));
}
static void put_u32(std::vector<uint8_t>& v, uint32_t x) {
    put_u16(v, static_cast<uint16_t>(x & 0xFFFF));
    put_u16(v, static_cast<uint16_t>((x >> 16) & 0xFFFF));
}
static void put_fourcc(std::vector<uint8_t>& v, const char* s) {
    for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(s[i]));
}

static std::vector<uint8_t> readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(f),
                                std::istreambuf_iterator<char>());
}

// 构造一个 WAV 字节流：fmt(16 或 16+fmtExtra) + mid(原始字节) + data
static std::vector<uint8_t> makeWav(uint16_t comp, uint16_t ch, uint32_t rate, uint16_t bits,
                                    const std::vector<uint8_t>& data,
                                    const std::vector<uint8_t>& mid = {},
                                    const std::vector<uint8_t>& fmtExtra = {}) {
    std::vector<uint8_t> body;

    put_fourcc(body, "fmt ");
    put_u32(body, static_cast<uint32_t>(16 + fmtExtra.size()));
    const uint16_t blockAlign = static_cast<uint16_t>(ch * bits / 8);
    put_u16(body, comp);
    put_u16(body, ch);
    put_u32(body, rate);
    put_u32(body, rate * blockAlign);
    put_u16(body, blockAlign);
    put_u16(body, bits);
    body.insert(body.end(), fmtExtra.begin(), fmtExtra.end());

    body.insert(body.end(), mid.begin(), mid.end());

    put_fourcc(body, "data");
    put_u32(body, static_cast<uint32_t>(data.size()));
    body.insert(body.end(), data.begin(), data.end());

    std::vector<uint8_t> out;
    put_fourcc(out, "RIFF");
    put_u32(out, static_cast<uint32_t>(4 + body.size()));
    put_fourcc(out, "WAVE");
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

static const ChunkEntity* findChunk(const WavFile& file, FourCC id) {
    for (const auto& c : file.chunkEntities()) {
        if (c.id == id) return &c;
    }
    return nullptr;
}

// ---------- tests ----------

static void testFormatHelpers() {
    using namespace wav::format;
    const std::array<uint8_t, 16> guidFloat{0x03,0,0,0, 0,0,0x10,0, 0x80,0,0,0xAA,0,0x38,0x9B,0x71};
    const std::array<uint8_t, 16> guidPcm  {0x01,0,0,0, 0,0,0x10,0, 0x80,0,0,0xAA,0,0x38,0x9B,0x71};

    check(isSupportedCompression(1) && isSupportedCompression(3) && isSupportedCompression(0xFFFE),
          "supported compression");
    check(!isSupportedCompression(2), "unsupported compression");

    check(!isFloatFormat(1), "pcm not float");
    check(isFloatFormat(3), "float code 3");
    check(isFloatFormat(0xFFFE, guidFloat), "extensible float guid");
    check(!isFloatFormat(0xFFFE, guidPcm), "extensible pcm guid");

    check(sampleTypeOf(1, 8)  == SampleType::U8,  "type u8");
    check(sampleTypeOf(1, 16) == SampleType::S16, "type s16");
    check(sampleTypeOf(1, 24) == SampleType::S24, "type s24");
    check(sampleTypeOf(1, 32) == SampleType::S32, "type s32");
    check(sampleTypeOf(3, 32) == SampleType::F32, "type f32");
    check(sampleTypeOf(0xFFFE, 32, guidFloat) == SampleType::F32, "type ext f32");
    check(sampleTypeOf(0xFFFE, 32, guidPcm)   == SampleType::S32, "type ext s32");
    check(sampleTypeOf(2, 16) == SampleType::Unknown, "type unsupported compression");
    check(sampleTypeOf(1, 12) == SampleType::Unknown, "type unsupported depth");
}

static void testRealSamples() {
    struct Case {
        const char* name;
        uint16_t channels;
        uint32_t rate;
        uint16_t bits;
        uint32_t dataSize;
        double duration;
    };
    const Case cases[] = {
        {"sample-100KB.wav", 1, 8000,  16, 96000,   6.0},
        {"sample-1MB.wav",   2, 22050, 16, 1058400, 12.0},
        {"sample-500KB.wav", 1, 16000, 16, 512000,  16.0},
    };

    for (const auto& c : cases) {
        const std::string path = std::string(WAV_TEST_DATA_DIR) + "/" + c.name;
        const std::vector<uint8_t> raw = readFile(path);
        check(!raw.empty(), "sample file readable");

        FileStream fs(path, OpenMode::Read);
        WavParser parser(fs);
        parser.parse();
        const WavFile& file = parser.wavFile();

        const FmtInfoBlock& fmt = file.fmt();
        check(fmt.compressionCode == 1, "sample pcm");
        check(fmt.channels == c.channels, "sample channels");
        check(fmt.sampleRate == c.rate, "sample rate");
        check(fmt.bitsPerSample == c.bits, "sample bits");
        check(fmt.blockAlign == fmt.channels * fmt.bitsPerSample / 8, "sample blockAlign");

        const ChunkEntity* fmtC = findChunk(file, ChunkID::kFmt);
        const ChunkEntity* listC = findChunk(file, ChunkID::kLIST);
        const ChunkEntity* dataC = findChunk(file, ChunkID::kData);
        check(fmtC && fmtC->offset == 12 && fmtC->payload == 16, "sample fmt chunk");
        check(listC && listC->offset == 36 && listC->payload == 40, "sample LIST chunk skipped");
        check(listC && listC->kind == ChunkEntity::Kind::Other, "LIST kind other");
        check(dataC && dataC->offset == 84 && dataC->payload == c.dataSize, "sample data chunk");
        check(dataC && dataC->kind == ChunkEntity::Kind::Data, "data kind");

        check(file.audioDataSize() == c.dataSize, "sample audioDataSize");
        check(parser.duration() > c.duration - 1e-6 && parser.duration() < c.duration + 1e-6,
              "sample duration");

        AudioDataBuffer loaded = parser.loadAudio();
        check(loaded.byteSize() == c.dataSize, "sample loadAudio size");
        check(loaded.sampleType() == SampleType::S16, "sample loadAudio type");
        if (dataC && dataC->data() + c.dataSize <= raw.size()) {
            check(std::memcmp(loaded.data(), raw.data() + dataC->data(), c.dataSize) == 0,
                  "sample loadAudio bytes match file");
        } else {
            check(false, "sample data within file");
        }
    }
}

static void testOddChunkPadding() {
    // fmt(16) + JUNK payload=5 (+1 pad) + data -> data 头应位于 50
    std::vector<uint8_t> mid;
    put_fourcc(mid, "JUNK");
    put_u32(mid, 5);
    for (int i = 0; i < 5; ++i) mid.push_back(0xAB);
    mid.push_back(0x00);   // padding

    const std::vector<uint8_t> data = {0x01, 0x02, 0x03, 0x04};
    const std::vector<uint8_t> bytes = makeWav(1, 1, 8000, 16, data, mid);

    MemoryStream ms(bytes);
    WavParser parser(ms);
    parser.parse();
    const WavFile& file = parser.wavFile();

    const ChunkEntity* junk = findChunk(file, ChunkID::kJUNK);
    const ChunkEntity* dataC = findChunk(file, ChunkID::kData);
    check(junk && junk->offset == 36 && junk->payload == 5, "odd JUNK chunk");
    check(dataC && dataC->offset == 50, "odd padding advances to data");
    check(parser.loadAudio().byteSize() == 4, "odd padding loadAudio size");
}

static void testUnsupportedAndErrors() {
    // 不支持的压缩
    {
        MemoryStream ms(makeWav(2, 1, 8000, 16, {}));
        WavParser p(ms);
        p.parse();
        bool threw = false;
        try { p.loadAudio(); } catch (const std::runtime_error&) { threw = true; }
        check(threw, "unsupported compression throws");
    }
    // 不支持的位深
    {
        MemoryStream ms(makeWav(1, 1, 8000, 12, {}));
        WavParser p(ms);
        p.parse();
        bool threw = false;
        try { p.loadAudio(); } catch (const std::runtime_error&) { threw = true; }
        check(threw, "unsupported bit depth throws");
    }
    // blockAlign == 0（bits=0）
    {
        MemoryStream ms(makeWav(1, 1, 8000, 0, {}));
        WavParser p(ms);
        p.parse();
        bool threw = false;
        try { p.loadAudio(); } catch (const std::runtime_error&) { threw = true; }
        check(threw, "zero blockAlign throws");
    }
    // 未 parse 直接 loadAudio
    {
        MemoryStream ms;
        WavParser p(ms);
        bool threw = false;
        try { p.loadAudio(); } catch (const std::runtime_error&) { threw = true; }
        check(threw, "loadAudio before parse throws");
    }
    // 声明的 data 长度超过文件
    {
        std::vector<uint8_t> bytes = makeWav(1, 1, 8000, 16, {0x00, 0x00});
        const char tag[4] = {'d', 'a', 't', 'a'};
        for (std::size_t i = 0; i + 8 <= bytes.size(); ++i) {
            if (std::memcmp(&bytes[i], tag, 4) == 0) {
                bytes[i + 4] = 0xFF; bytes[i + 5] = 0xFF;
                bytes[i + 6] = 0xFF; bytes[i + 7] = 0x7F;
                break;
            }
        }
        MemoryStream ms(bytes);
        WavParser p(ms);
        p.parse();
        bool threw = false;
        try { p.loadAudio(); } catch (const std::runtime_error&) { threw = true; }
        check(threw, "truncated data throws");
    }
}

static void testMultipleDataChunks() {
    std::vector<uint8_t> body;
    put_fourcc(body, "fmt ");
    put_u32(body, 16);
    put_u16(body, 1); put_u16(body, 1); put_u32(body, 8000);
    put_u32(body, 16000); put_u16(body, 2); put_u16(body, 16);
    put_fourcc(body, "data"); put_u32(body, 4);
    body.insert(body.end(), {0x01, 0x02, 0x03, 0x04});
    put_fourcc(body, "data"); put_u32(body, 2);
    body.insert(body.end(), {0x05, 0x06});

    std::vector<uint8_t> bytes;
    put_fourcc(bytes, "RIFF");
    put_u32(bytes, static_cast<uint32_t>(4 + body.size()));
    put_fourcc(bytes, "WAVE");
    bytes.insert(bytes.end(), body.begin(), body.end());

    MemoryStream ms(bytes);
    WavParser parser(ms);
    parser.parse();

    check(parser.wavFile().audioDataSize() == 6, "multi data size");
    AudioDataBuffer loaded = parser.loadAudio();
    check(loaded.byteSize() == 6, "multi data loadAudio size");
    const uint8_t expect[6] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06};
    check(std::memcmp(loaded.data(), expect, 6) == 0, "multi data append order");
}

static void testFmtString() {
    const std::string path = std::string(WAV_TEST_DATA_DIR) + "/sample-100KB.wav";
    FileStream fs(path, OpenMode::Read);
    WavParser parser(fs);
    parser.parse();
    const std::string s = parser.fmtString();

    check(s.find("RIFF") != std::string::npos, "fmtString RIFF");
    check(s.find("fmt ") != std::string::npos, "fmtString fmt");
    check(s.find("LIST") != std::string::npos, "fmtString LIST");
    check(s.find("data") != std::string::npos, "fmtString data");
    check(s.find("8000") != std::string::npos, "fmtString sampleRate");
}

static void testRiffValidation() {
    auto expectParseThrow = [](std::vector<uint8_t> bytes, const char* msg) {
        MemoryStream ms(std::move(bytes));
        WavParser p(ms);
        bool threw = false;
        try { p.parse(); } catch (const std::runtime_error&) { threw = true; }
        check(threw, msg);
    };

    {
        std::vector<uint8_t> bytes = makeWav(1, 1, 8000, 16, {0x00, 0x00});
        bytes[0] = 'X';
        expectParseThrow(std::move(bytes), "bad RIFF id throws");
    }
    {
        std::vector<uint8_t> bytes = makeWav(1, 1, 8000, 16, {0x00, 0x00});
        bytes[8] = 'X';
        expectParseThrow(std::move(bytes), "bad WAVE id throws");
    }
    {
        std::vector<uint8_t> bytes = {'R', 'I', 'F', 'F'};
        expectParseThrow(std::move(bytes), "short RIFF throws");
    }
    // 末尾残留不足一个 chunk 头时，不应解析出伪造 chunk
    {
        std::vector<uint8_t> bytes = makeWav(1, 1, 8000, 16, {0x00, 0x00, 0x00, 0x00});
        bytes.push_back(0x01);
        bytes.push_back(0x02);
        bytes.push_back(0x03);
        MemoryStream ms(bytes);
        WavParser p(ms);
        p.parse();
        check(p.wavFile().chunkEntities().size() == 2, "trailing short bytes add no chunk");
    }
}

static void testSampleTypes() {
    // 24bit 负数符号扩展
    {
        const std::vector<uint8_t> data = {0xFF, 0xFF, 0xFF};   // -1 (24bit)
        MemoryStream ms(makeWav(1, 1, 8000, 24, data));
        WavParser p(ms);
        p.parse();
        AudioDataBuffer b = p.loadAudio();
        check(b.sampleType() == SampleType::S24, "24bit type");
        check(b.byteSize() == 3, "24bit size");
        const double v = sample_codec::decode(SampleType::S24, b.data());
        check(v > -1.0 && v < 0.0, "24bit negative decodes");
    }
    // 8bit U8 中点
    {
        const std::vector<uint8_t> data = {0x80, 0x00, 0xFF};
        MemoryStream ms(makeWav(1, 1, 8000, 8, data));
        WavParser p(ms);
        p.parse();
        AudioDataBuffer b = p.loadAudio();
        check(b.sampleType() == SampleType::U8, "8bit type");
        check(std::fabs(sample_codec::decode(SampleType::U8, b.data() + 0)) < 0.01, "u8 midpoint");
        check(sample_codec::decode(SampleType::U8, b.data() + 1) < -0.99, "u8 min");
        check(sample_codec::decode(SampleType::U8, b.data() + 2) > 0.99, "u8 max");
    }
    // Extensible float -> F32；Extensible PCM -> S32
    {
        const std::array<uint8_t, 16> guidFloat{0x03,0,0,0, 0,0,0x10,0, 0x80,0,0,0xAA,0,0x38,0x9B,0x71};
        const std::array<uint8_t, 16> guidPcm  {0x01,0,0,0, 0,0,0x10,0, 0x80,0,0,0xAA,0,0x38,0x9B,0x71};
        for (int variant = 0; variant < 2; ++variant) {
            std::vector<uint8_t> ext;
            put_u16(ext, 22);
            put_u16(ext, 32);
            put_u32(ext, 3);
            const auto& guid = (variant == 0) ? guidFloat : guidPcm;
            ext.insert(ext.end(), guid.begin(), guid.end());

            const std::vector<uint8_t> data = {0, 0, 0, 0, 0, 0, 0, 0};
            MemoryStream ms(makeWav(0xFFFE, 1, 8000, 32, data, {}, ext));
            WavParser p(ms);
            p.parse();
            AudioDataBuffer b = p.loadAudio();
            check(b.byteSize() == 8, "extensible loadAudio size");
            check(b.sampleType() == (variant == 0 ? SampleType::F32 : SampleType::S32),
                  "extensible sample type");
        }
    }
}

int main() {
    testFormatHelpers();
    testRealSamples();
    testOddChunkPadding();
    testMultipleDataChunks();
    testFmtString();
    testUnsupportedAndErrors();
    testRiffValidation();
    testSampleTypes();

    if (g_failures == 0) {
        std::printf("wav_parser_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
