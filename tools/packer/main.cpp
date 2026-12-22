// FoxvoidPacker: builds a data.pak from a project folder, without the editor.
// Usage: FoxvoidPacker <project folder> <output data.pak>

#include "core/assets/PakWriter.hpp"

#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: FoxvoidPacker <project folder> <output data.pak>" << std::endl;
        return 2;
    }

    std::filesystem::path projectRoot = argv[1];
    std::filesystem::path pakPath = argv[2];

    if (pakPath.has_parent_path()) {
        std::filesystem::create_directories(pakPath.parent_path());
    }

    // Unlike the editor, the packer never creates .meta files: a missing one is an error,
    // so packing does not modify the project and UUIDs stay the ones under version control
    PakWriter::Result result = PakWriter::Write(projectRoot, pakPath, PakWriter::ReadMetaUUID);

    if (!result.success) {
        std::cerr << "[Packer] " << result.error << std::endl;
        return 1;
    }

    std::cout << "[Packer] Packed " << result.fileCount << " files into " << pakPath.string() << std::endl;
    return 0;
}
