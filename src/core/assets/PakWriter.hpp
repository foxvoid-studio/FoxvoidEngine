#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

// Writes a project's project.json and assets into a single data.pak file.
// Shared by the editor exporter and the FoxvoidPacker command line tool.
//
// Format: uint32 file count, then one PakEntry per file, then the file contents.
class PakWriter {
    public:
        struct Result {
            bool success = false;
            size_t fileCount = 0;
            std::string error;
        };

        // Returns the UUID of an asset, or 0 if it has none
        using UUIDResolver = std::function<uint64_t(const std::filesystem::path&)>;

        // Packs projectRoot/project.json (reserved UUID 1) and every file of projectRoot/assets,
        // except .meta, .pyc and hidden files. Fails if an asset has no UUID or if its
        // relative path does not fit in a PakEntry.
        static Result Write(const std::filesystem::path& projectRoot,
                            const std::filesystem::path& pakPath,
                            const UUIDResolver& resolveUUID);

        // Reads the UUID stored in "<asset>.meta" without creating it. Returns 0 if missing or invalid.
        static uint64_t ReadMetaUUID(const std::filesystem::path& assetPath);
};
