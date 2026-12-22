#pragma once
#include <cstdint>

// One table-of-contents entry of data.pak.
// Entries are written and read as raw bytes, so the layout must be the same on
// every platform: the Web build reads a pak produced on the host machine.
struct PakEntry {
    uint64_t uuid;
    uint64_t offset;
    uint64_t size;
    char path[256];
};

static_assert(sizeof(PakEntry) == 280, "PakEntry layout changed: existing data.pak files are no longer readable");
