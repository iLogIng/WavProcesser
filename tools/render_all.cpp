#include "melodies/melodies.hpp"
#include "synth/NoteSynth.hpp"
#include "wav/MemoryStream.hpp"
#include "wav/WavLayout.hpp"
#include "wav/WavModel.hpp"
#include "wav/WavWriter.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <utility>

namespace fs = std::filesystem;

namespace {

constexpr uint32_t kRate = 44100;
constexpr uint16_t kChannels = 2;

void renderToFile(const Song& song, const fs::path& path) {
    FmtInfoBlock fmtinfo = {
        .compressionCode = 1,
        .channels        = kChannels,
        .sampleRate      = kRate,
        .bitsPerSample   = 16,
    };
    fmtinfo.blockAlign  = fmtinfo.channels * fmtinfo.bitsPerSample / 8;
    fmtinfo.bytesPerSec = fmtinfo.sampleRate * fmtinfo.blockAlign;

    RiffHeader riff = {
        .riff_id   = ChunkID::kRiff,
        .riff_size = 0,
        .wave_id   = ChunkID::kWave,
    };
    WavFormat wavFormat(fmtinfo);
    WavFile wavFile(riff, std::move(wavFormat));

    AudioDataBuffer audioData(SampleType::S16, kChannels, kRate);
    SynthConfig synth;
    synth.sampleRate   = kRate;
    synth.amplitude    = 0.6;
    synth.humanize     = 0.006;   // 轻抖动，避免机械齐射
    synth.autoGain     = true;    // 按并发声部数留 headroom
    synth.stereoSpread = 0.30;    // Haas 纵深
    synth.clipMode     = ClipMode::Lookahead;   // 用前瞻限幅替代硬削
    synth.toneLow      = 180.0;   // 低频搁架，收一点轰鸣
    synth.toneLowGain  = 0.6;
    renderSong(song, audioData, synth);

    MemoryStream mem;
    WavWriter writer(mem);
    writer.write(wavFile, audioData);

    std::ofstream ofs(path, std::ios::out | std::ios::binary);
    const auto& bytes = mem.bytes();
    ofs.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));

    std::cout << path.string() << "  " << audioData.duration() << "s\n";
}

} // namespace

int main(int argc, char** argv) {
    const fs::path outDir = (argc > 1) ? fs::path(argv[1]) : fs::path("output");
    fs::create_directories(outDir);

    const struct {
        const char* name;
        const Song* song;
    } entries[] = {
        {"still_water.wav",       &kStillWaterSong},
        {"still_water_piano.wav", &kStillWaterPianoSong},
        {"still_water_violin.wav",&kStillWaterViolinSong},
        {"still_water_ensemble.wav",&kStillWaterEnsembleSong},
        {"borrowed_time.wav",     &kBorrowedTimeSong},
        {"ebb_and_flow.wav",      &kEbbAndFlowSong},
        {"subject_and_answer.wav",&kSubjectAndAnswerSong},
        {"kaleidoscope.wav",      &kKaleidoscopeSong},
        {"neon_dusk.wav",         &kNeonDuskSong},
    };

    for (const auto& e : entries) {
        renderToFile(*e.song, outDir / e.name);
    }
    return 0;
}
