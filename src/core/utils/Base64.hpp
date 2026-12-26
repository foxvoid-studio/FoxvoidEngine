#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Standard Base64 (RFC 4648, with padding), to store binary data in JSON files.
namespace Base64 {
    std::string Encode(const std::vector<uint8_t>& bytes);

    // Returns std::nullopt if the text is not valid Base64
    std::optional<std::vector<uint8_t>> Decode(const std::string& text);
}
