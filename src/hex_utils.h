#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace bitcoin {

std::vector<std::uint8_t> decode_hex(const std::string& hex);
std::string encode_hex(const std::vector<std::uint8_t>& bytes);
std::string reverse_hex(const std::vector<std::uint8_t>& bytes);

}  // namespace bitcoin
