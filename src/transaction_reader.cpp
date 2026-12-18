#include "transaction_reader.h"

#include <limits>
#include <stdexcept>

namespace bitcoin {

TransactionReader::TransactionReader(const std::vector<std::uint8_t>& bytes)
    : bytes_(bytes) {}

std::size_t TransactionReader::remaining() const {
    return bytes_.size() - position_;
}

std::uint8_t TransactionReader::read_byte() {
    if (remaining() < 1) {
        throw std::invalid_argument("transaction is truncated");
    }
    return bytes_[position_++];
}

std::uint32_t TransactionReader::read_u32() {
    if (remaining() < 4) {
        throw std::invalid_argument("transaction is truncated while reading a 32-bit integer");
    }
    std::uint32_t value = 0;
    for (unsigned int shift = 0; shift < 32; shift += 8) {
        value |= static_cast<std::uint32_t>(bytes_[position_++]) << shift;
    }
    return value;
}

std::int32_t TransactionReader::read_i32() {
    const std::uint32_t value = read_u32();
    if (value <= static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())) {
        return static_cast<std::int32_t>(value);
    }
    return static_cast<std::int32_t>(static_cast<std::int64_t>(value) - 0x100000000LL);
}

std::uint64_t TransactionReader::read_u64() {
    if (remaining() < 8) {
        throw std::invalid_argument("transaction is truncated while reading a 64-bit integer");
    }
    std::uint64_t value = 0;
    for (unsigned int shift = 0; shift < 64; shift += 8) {
        value |= static_cast<std::uint64_t>(bytes_[position_++]) << shift;
    }
    return value;
}

std::uint64_t TransactionReader::read_compact_size() {
    const std::uint8_t prefix = read_byte();
    if (prefix < 0xfd) {
        return prefix;
    }

    if (prefix == 0xfd) {
        const std::uint64_t low_byte = read_byte();
        const std::uint64_t high_byte = read_byte();
        const std::uint64_t value = low_byte | (high_byte << 8);
        if (value < 0xfd) {
            throw std::invalid_argument("non-canonical CompactSize encoding");
        }
        return value;
    }
    if (prefix == 0xfe) {
        const std::uint64_t value = read_u32();
        if (value <= 0xffff) {
            throw std::invalid_argument("non-canonical CompactSize encoding");
        }
        return value;
    }

    const std::uint64_t value = read_u64();
    if (value <= 0xffffffffULL) {
        throw std::invalid_argument("non-canonical CompactSize encoding");
    }
    return value;
}

std::vector<std::uint8_t> TransactionReader::read_bytes(std::uint64_t length) {
    if (length > remaining() || length > std::numeric_limits<std::size_t>::max()) {
        throw std::invalid_argument("transaction is truncated while reading a variable-length field");
    }
    const std::size_t size = static_cast<std::size_t>(length);
    const auto begin = bytes_.begin() + static_cast<std::ptrdiff_t>(position_);
    position_ += size;
    return std::vector<std::uint8_t>(begin, begin + static_cast<std::ptrdiff_t>(size));
}

}  // namespace bitcoin
