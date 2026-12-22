#include "PakWriter.hpp"
#include "PakEntry.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

namespace fs = std::filesystem;

namespace {
    // Same filter as AssetRegistry: no .meta, no compiled Python, no hidden files
    bool ShouldPack(const fs::path& path) {
        std::string name = path.filename().string();
        std::string ext = path.extension().string();
        return !name.empty() && name[0] != '.' && ext != ".meta" && ext != ".pyc";
    }

    struct PendingFile {
        fs::path source;
        std::string relPath;
        uint64_t uuid;
    };
}

uint64_t PakWriter::ReadMetaUUID(const fs::path& assetPath) {
    std::ifstream file(assetPath.string() + ".meta");
    if (!file.is_open()) return 0;

    try {
        nlohmann::json j = nlohmann::json::parse(file);
        if (j.contains("uuid")) return j["uuid"].get<uint64_t>();
    } catch (const nlohmann::json::exception&) {
        // Invalid meta file: treated as missing
    }
    return 0;
}

PakWriter::Result PakWriter::Write(const fs::path& projectRoot, const fs::path& pakPath, const UUIDResolver& resolveUUID) {
    Result result;

    fs::path projectJson = projectRoot / "project.json";
    if (!fs::exists(projectJson)) {
        result.error = "project.json not found in " + projectRoot.string();
        return result;
    }

    std::vector<PendingFile> files;

    // project.json has no .meta: the engine finds it through the reserved UUID 1
    files.push_back({projectJson, "project.json", 1});

    fs::path assetsDir = projectRoot / "assets";
    if (fs::exists(assetsDir)) {
        std::vector<PendingFile> assets;

        for (const auto& entry : fs::recursive_directory_iterator(assetsDir)) {
            if (!entry.is_regular_file() || !ShouldPack(entry.path())) continue;

            std::string relPath = fs::relative(entry.path(), projectRoot).generic_string();

            if (relPath.size() >= sizeof(PakEntry::path)) {
                result.error = "Path too long for data.pak (max 255 characters): " + relPath;
                return result;
            }

            uint64_t uuid = resolveUUID(entry.path());
            if (uuid == 0) {
                result.error = "No UUID for asset (missing or invalid .meta file): " + relPath;
                return result;
            }

            assets.push_back({entry.path(), relPath, uuid});
        }

        // Directory iteration order is unspecified: sort so that the same project gives the same pak
        std::sort(assets.begin(), assets.end(), [](const PendingFile& a, const PendingFile& b) {
            return a.relPath < b.relPath;
        });
        files.insert(files.end(), assets.begin(), assets.end());
    }

    std::ofstream pak(pakPath, std::ios::binary | std::ios::trunc);
    if (!pak.is_open()) {
        result.error = "Could not create " + pakPath.string();
        return result;
    }

    // Header, then a zeroed table of contents that is filled once the offsets are known
    uint32_t numFiles = static_cast<uint32_t>(files.size());
    std::vector<PakEntry> toc(numFiles);

    pak.write(reinterpret_cast<const char*>(&numFiles), sizeof(uint32_t));
    pak.write(reinterpret_cast<const char*>(toc.data()), toc.size() * sizeof(PakEntry));

    uint64_t offset = sizeof(uint32_t) + toc.size() * sizeof(PakEntry);

    for (size_t i = 0; i < files.size(); ++i) {
        std::ifstream source(files[i].source, std::ios::binary);
        if (!source.is_open()) {
            result.error = "Could not read " + files[i].source.string();
            return result;
        }

        std::vector<char> buffer((std::istreambuf_iterator<char>(source)), std::istreambuf_iterator<char>());
        pak.write(buffer.data(), buffer.size());

        // toc entries are zero-initialized, so the copied path stays null-terminated
        toc[i].uuid = files[i].uuid;
        toc[i].offset = offset;
        toc[i].size = buffer.size();
        std::memcpy(toc[i].path, files[i].relPath.c_str(), files[i].relPath.size());

        offset += buffer.size();
    }

    pak.seekp(sizeof(uint32_t));
    pak.write(reinterpret_cast<const char*>(toc.data()), toc.size() * sizeof(PakEntry));
    pak.flush();

    if (!pak) {
        result.error = "Failed while writing " + pakPath.string();
        return result;
    }

    result.success = true;
    result.fileCount = files.size();
    return result;
}
