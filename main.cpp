#include <iostream>
#include <fstream>
#include <filesystem>
#include <utility>

#include "include/FileStream.hpp"
#include "include/MemoryStream.hpp"
#include "include/WavLayout.hpp"
#include "include/WavModel.hpp"
#include "include/AudioData.hpp"
#include "include/WavParser.hpp"
#include "include/WavWriter.hpp"

#include "melody/Melodies.hpp"
#include "mymelody/after_the_loop.hpp"

namespace fs = std::filesystem;

constexpr double kPi = 3.14159265358979323846;
constexpr uint32_t kSampleRate = 44100;


// 线性 ADSR 简化包络，避免音符切换爆音
double envelope(double t, double duration) {
    constexpr double kAttack  = 0.005;
    constexpr double kRelease = 0.05;
    if (duration <= kAttack + kRelease) {
        // 短音符：线性三角形
        const double peak = duration * 0.5;
        return t < peak ? t / peak : std::max(0.0, (duration - t) / peak);
    }
    if (t < kAttack) return t / kAttack;
    if (t > duration - kRelease) return (duration - t) / kRelease;
    return 1.0;
}

int main(int argc, char* argv[])
{
    if (argc == 2) {
        fs::path path(argv[1]);
        FileStream stream(path, OpenMode::Read);
        WavParser parser(stream);
        parser.parse();
        std::cout << path.filename() << std::endl;
        std::cout << parser.fmtString() << std::endl;
        return 0;
    }

    fs::path outPath{"output.wav"};
    FmtInfoBlock fmtinfo = {
        .compressionCode = 1,
        .channels = 2,
        .sampleRate = 44100,
        .bitsPerSample = 16,
    };
    fmtinfo.blockAlign  = fmtinfo.channels * fmtinfo.bitsPerSample / 8;
    fmtinfo.bytesPerSec = fmtinfo.sampleRate * fmtinfo.blockAlign;
    RiffHeader riff = {
        .riff_id = ChunkID::kRiff,
        .riff_size = 0,
        .wave_id = ChunkID::kWave,
    };
    WavFormat wavFormat(fmtinfo);
    WavFile wavFile(riff, std::move(wavFormat));

    AudioDataBuffer audioData(SampleType::S16, fmtinfo.channels, fmtinfo.sampleRate);
    constexpr double kAmplitude = 0.3;
    for (const auto & note : kAfterTheLoop) {
        const uint64_t frames = static_cast<uint64_t>(note.seconds * kSampleRate);
        for (uint64_t i = 0; i < frames; ++i) {
            const double t = static_cast<double>(i) / kSampleRate;
            const double value =
                std::sin(2.0 * kPi * note_frequency_fast(note.note) * t) * envelope(t, note.seconds) * kAmplitude;
            const int16_t sample =
                static_cast<int16_t>(std::lround(value * 32767.0));
            audioData.push_back(sample, uint64_t(1));
        }
    }

    std::cout << "seconds = " << audioData.duration() << "\n";

    MemoryStream memStream;
    WavWriter writer(memStream);
    writer.write(wavFile, audioData);
    std::cout << "tellp " << memStream.tellp() << "\n";

    {
        std::ofstream ofs{outPath, std::ios::out | std::ios::binary};
        const auto& bytes = memStream.bytes();
        ofs.write(reinterpret_cast<const char*>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
    }

    FileStream stream(outPath, OpenMode::Read);
    WavParser parser(stream);
    parser.parse();
    std::cout << outPath.filename() << std::endl;
    std::cout << parser.fmtString() << std::endl;
    std::cout << parser.loadAudio().byteSize() << std::endl;
}

