#include "hex_utils.h"

#include <stdexcept>

namespace bitcoin {
namespace {

std::uint8_t decode_nibble(char character) {
    if (character >= '0' && character <= '9') {
        return static_cast<std::uint8_t>(character - '0');
    }
    if (character >= 'a' && character <= 'f') {
        return static_cast<std::uint8_t>(character - 'a' + 10);
    }
    if (character >= 'A' && character <= 'F') {
        return static_cast<std::uint8_t>(character - 'A' + 10);
    }
    throw std::invalid_argument("hex input contains a non-hexadecimal character");
}

}  // namespace

std::vector<std::uint8_t> decode_hex(const std::string& hex) {
    if (hex.size() % 2 != 0) {
        throw std::invalid_argument("hex input must contain an even number of characters");
    }

    std::vector<std::uint8_t> bytes;
    bytes.reserve(hex.size() / 2);
    for (std::size_t i = 0; i < hex.size(); i += 2) {
        bytes.push_back(static_cast<std::uint8_t>(
            (decode_nibble(hex[i]) << 4) | decode_nibble(hex[i + 1])));
    }
    return bytes;
}

std::string encode_hex(const std::vector<std::uint8_t>& bytes) {
    static const char digits[] = "0123456789abcdef";
    std::string hex;
    hex.reserve(bytes.size() * 2);
    for (const std::uint8_t byte : bytes) {
        hex.push_back(digits[byte >> 4]);
        hex.push_back(digits[byte & 0x0f]);
    }
    return hex;
}

std::string reverse_hex(const std::vector<std::uint8_t>& bytes) {
    static const char digits[] = "0123456789abcdef";
    std::string hex;
    hex.reserve(bytes.size() * 2);
    for (auto byte = bytes.rbegin(); byte != bytes.rend(); ++byte) {
        hex.push_back(digits[*byte >> 4]);
        hex.push_back(digits[*byte & 0x0f]);
    }
    return hex;
}

}  // namespace bitcoin
