#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace bitcoin {

class TransactionReader {
public:
    explicit TransactionReader(const std::vector<std::uint8_t>& bytes);

    std::size_t remaining() const;
    std::uint8_t read_byte();
    std::uint32_t read_u32();
    std::int32_t read_i32();
    std::uint64_t read_u64();
    std::uint64_t read_compact_size();
    std::vector<std::uint8_t> read_bytes(std::uint64_t length);

private:
    const std::vector<std::uint8_t>& bytes_;
    std::size_t position_ = 0;
};

}  // namespace bitcoin
