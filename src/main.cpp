#include <iostream>
#include <filesystem>

#include "wav/io/FileStream.hpp"
#include "wav/container/WavParser.hpp"

namespace fs = std::filesystem;

int main(int argc, char* argv[])
{
    if (argc != 2) {
        std::cout << "Usage: " << argv[0] << " <file.wav>\n";
        return 0;
    }

    fs::path path(argv[1]);
    wav::FileStream stream(path, wav::OpenMode::Read);
    wav::WavParser parser(stream);
    parser.parse();
    std::cout << path.filename() << std::endl;
    std::cout << parser.fmtString() << std::endl;
    return 0;
}
