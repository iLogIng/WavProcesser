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
#include "include/NoteSynth.hpp"

#include "melody/data/after_the_loop_song.hpp"

namespace fs = std::filesystem;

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

    SynthConfig synth;
    synth.sampleRate = fmtinfo.sampleRate;
    synth.amplitude  = 0.3;
    renderSong(kAfterTheLoopSong, audioData, synth);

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
