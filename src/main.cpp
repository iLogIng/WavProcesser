#include <iostream>
#include <fstream>
#include <filesystem>
#include <utility>

#include "wav/FileStream.hpp"
#include "wav/MemoryStream.hpp"
#include "wav/WavLayout.hpp"
#include "wav/WavModel.hpp"
#include "wav/AudioData.hpp"
#include "wav/WavParser.hpp"
#include "wav/WavWriter.hpp"
#include "synth/NoteSynth.hpp"

#include "melodies/melodies.hpp"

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
    synth.sampleRate   = fmtinfo.sampleRate;
    synth.amplitude    = 0.6;
    synth.humanize     = 0.006;
    synth.autoGain     = true;
    synth.stereoSpread = 0.30;
    synth.clipMode     = ClipMode::Lookahead;
    synth.toneLow      = 180.0;
    synth.toneLowGain  = 0.6;
    renderSong(kNeonDuskSong, audioData, synth);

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
    // {
    //     std::ofstream ofs("parser.pcm");
    //     ofs.write((char*)parser.loadAudio().data(), parser.loadAudio().byteSize());
    //     ofs.flush();
    // }
    std::cout << outPath.filename() << std::endl;
    std::cout << parser.fmtString() << std::endl;
    std::cout << parser.loadAudio().byteSize() << std::endl;
}
