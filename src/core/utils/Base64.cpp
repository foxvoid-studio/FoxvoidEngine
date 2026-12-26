#include "Base64.hpp"

namespace {
    constexpr char ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    // Returns the 6-bit value of a character, or -1 if it is not in the alphabet
    int DecodeChar(char c) {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+') return 62;
        if (c == '/') return 63;
        return -1;
    }
}

std::string Base64::Encode(const std::vector<uint8_t>& bytes) {
    std::string text;
    text.reserve((bytes.size() + 2) / 3 * 4);

    uint32_t buffer = 0;
    int bitCount = 0;

    for (uint8_t byte : bytes) {
        buffer = (buffer << 8) | byte;
        bitCount += 8;

        while (bitCount >= 6) {
            bitCount -= 6;
            text.push_back(ALPHABET[(buffer >> bitCount) & 0x3F]);
        }
    }

    // Complete the last character with zero bits, then the last group with padding
    if (bitCount > 0) text.push_back(ALPHABET[(buffer << (6 - bitCount)) & 0x3F]);
    while (text.size() % 4 != 0) text.push_back('=');

    return text;
}

std::optional<std::vector<uint8_t>> Base64::Decode(const std::string& text) {
    if (text.size() % 4 != 0) return std::nullopt;

    // The last group can end with one or two padding characters
    size_t length = text.size();
    for (int i = 0; i < 2 && length > 0 && text[length - 1] == '='; ++i) --length;

    std::vector<uint8_t> bytes;
    bytes.reserve(length * 3 / 4);

    uint32_t buffer = 0;
    int bitCount = 0;

    for (size_t i = 0; i < length; ++i) {
        int value = DecodeChar(text[i]);
        if (value < 0) return std::nullopt;

        buffer = (buffer << 6) | static_cast<uint32_t>(value);
        bitCount += 6;

        if (bitCount >= 8) {
            bitCount -= 8;
            bytes.push_back(static_cast<uint8_t>((buffer >> bitCount) & 0xFF));
        }
    }

    // The unused bits of the last character must be zero
    if ((buffer & ((1u << bitCount) - 1)) != 0) return std::nullopt;

    return bytes;
}
