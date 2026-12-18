#include "transaction.h"

#include "hex_utils.h"
#include "transaction_reader.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincrypt.h>
#ifndef CALG_SHA_256
// Older MinGW headers omit the SHA-256 algorithm identifier from wincrypt.h.
#define CALG_SHA_256 (ALG_CLASS_HASH | ALG_TYPE_ANY | 12)
#endif
#else
#include <openssl/err.h>
#include <openssl/evp.h>
#endif

#include <algorithm>
#include <array>
#include <cctype>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace bitcoin {
namespace {

void append_byte(std::vector<std::uint8_t>& bytes, std::uint8_t value) {
    bytes.push_back(value);
}

void append_u32(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (unsigned int shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>(value >> shift));
    }
}

void append_u64(std::vector<std::uint8_t>& bytes, std::uint64_t value) {
    for (unsigned int shift = 0; shift < 64; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>(value >> shift));
    }
}

void append_compact_size(std::vector<std::uint8_t>& bytes, std::uint64_t value) {
    if (value < 0xfd) {
        append_byte(bytes, static_cast<std::uint8_t>(value));
    } else if (value <= 0xffff) {
        append_byte(bytes, 0xfd);
        bytes.push_back(static_cast<std::uint8_t>(value));
        bytes.push_back(static_cast<std::uint8_t>(value >> 8));
    } else if (value <= 0xffffffffULL) {
        append_byte(bytes, 0xfe);
        append_u32(bytes, static_cast<std::uint32_t>(value));
    } else {
        append_byte(bytes, 0xff);
        append_u64(bytes, value);
    }
}

void append_variable_bytes(std::vector<std::uint8_t>& bytes,
                           const std::vector<std::uint8_t>& value) {
    append_compact_size(bytes, value.size());
    bytes.insert(bytes.end(), value.begin(), value.end());
}

void validate_transaction(const Transaction& transaction) {
    if (transaction.inputs.empty() || transaction.outputs.empty()) {
        throw std::invalid_argument("transaction must contain at least one input and output");
    }
    std::int64_t total = 0;
    for (const auto& output : transaction.outputs) {
        if (output.value_satoshis < 0 || output.value_satoshis > kMaxMoneySatoshis) {
            throw std::invalid_argument("transaction output value is outside the monetary range");
        }
        if (total > kMaxMoneySatoshis - output.value_satoshis) {
            throw std::invalid_argument("total output value exceeds the monetary range");
        }
        total += output.value_satoshis;
    }
    for (const auto& input : transaction.inputs) {
        if (input.previous_txid.size() != 32) {
            throw std::invalid_argument("previous transaction ID must contain 32 bytes");
        }
    }
}

std::array<std::uint8_t, 32> double_sha256(const std::vector<std::uint8_t>& bytes) {
#ifdef _WIN32
    HCRYPTPROV provider = 0;
    if (!CryptAcquireContext(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) {
        throw std::runtime_error("Windows CryptoAPI could not acquire a SHA-256 provider");
    }
    struct ProviderGuard {
        HCRYPTPROV value;
        ~ProviderGuard() { CryptReleaseContext(value, 0); }
    } provider_guard{provider};

    auto sha256 = [&](const std::uint8_t* data, std::size_t size) {
        HCRYPTHASH hash = 0;
        if (!CryptCreateHash(provider_guard.value, CALG_SHA_256, 0, 0, &hash)) {
            throw std::runtime_error("Windows CryptoAPI could not create a SHA-256 hash");
        }
        struct HashGuard {
            HCRYPTHASH value;
            ~HashGuard() { CryptDestroyHash(value); }
        } hash_guard{hash};

        std::size_t position = 0;
        while (position < size) {
            const DWORD chunk_size = static_cast<DWORD>(std::min<std::size_t>(
                size - position, std::numeric_limits<DWORD>::max()));
            if (!CryptHashData(hash_guard.value,
                               const_cast<BYTE*>(data + position),
                               chunk_size,
                               0)) {
                throw std::runtime_error("Windows CryptoAPI failed while hashing transaction data");
            }
            position += chunk_size;
        }

        std::array<std::uint8_t, 32> digest{};
        DWORD digest_size = static_cast<DWORD>(digest.size());
        if (!CryptGetHashParam(hash_guard.value, HP_HASHVAL, digest.data(), &digest_size, 0) ||
            digest_size != digest.size()) {
            throw std::runtime_error("Windows CryptoAPI failed to retrieve the SHA-256 digest");
        }
        return digest;
    };

    const auto first_hash = sha256(bytes.data(), bytes.size());
    return sha256(first_hash.data(), first_hash.size());
#else
    using Context = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>;
    Context context(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    if (!context) {
        throw std::runtime_error("OpenSSL could not allocate a SHA-256 context");
    }

    std::array<std::uint8_t, EVP_MAX_MD_SIZE> digest{};
    unsigned int digest_length = 0;
    if (EVP_DigestInit_ex(context.get(), EVP_sha256(), nullptr) != 1 ||
        EVP_DigestUpdate(context.get(), bytes.data(), bytes.size()) != 1 ||
        EVP_DigestFinal_ex(context.get(), digest.data(), &digest_length) != 1 ||
        EVP_DigestInit_ex(context.get(), EVP_sha256(), nullptr) != 1 ||
        EVP_DigestUpdate(context.get(), digest.data(), digest_length) != 1 ||
        EVP_DigestFinal_ex(context.get(), digest.data(), &digest_length) != 1 ||
        digest_length != 32) {
        const unsigned long error = ERR_get_error();
        char message[256] = {};
        if (error != 0) {
            ERR_error_string_n(error, message, sizeof(message));
            throw std::runtime_error(std::string("OpenSSL SHA-256 failed: ") + message);
        }
        throw std::runtime_error("OpenSSL SHA-256 failed");
    }
    std::array<std::uint8_t, 32> result{};
    std::copy_n(digest.begin(), result.size(), result.begin());
    return result;
#endif
}

std::uint64_t checked_size(const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() > std::numeric_limits<std::uint64_t>::max()) {
        throw std::overflow_error("serialized transaction size exceeds 64-bit range");
    }
    return static_cast<std::uint64_t>(bytes.size());
}

}  // namespace

Transaction parse_transaction(const std::vector<std::uint8_t>& bytes) {
    if (bytes.empty()) {
        throw std::invalid_argument("raw transaction is empty");
    }
    TransactionReader reader(bytes);
    Transaction transaction;
    transaction.version = reader.read_i32();

    std::uint64_t input_count = reader.read_compact_size();
    if (input_count == 0) {
        const std::uint8_t flag = reader.read_byte();
        if (flag != 1) {
            throw std::invalid_argument("unsupported or invalid SegWit flag");
        }
        transaction.has_witness = true;
        input_count = reader.read_compact_size();
        if (input_count == 0) {
            throw std::invalid_argument("transaction must contain at least one input");
        }
    }
    if (input_count > reader.remaining() / 41) {
        throw std::invalid_argument("input count is impossible for the remaining transaction data");
    }

    transaction.inputs.reserve(static_cast<std::size_t>(input_count));
    for (std::uint64_t i = 0; i < input_count; ++i) {
        TransactionInput input;
        input.previous_txid = reader.read_bytes(32);
        input.previous_output_index = reader.read_u32();
        input.script_sig = reader.read_bytes(reader.read_compact_size());
        input.sequence = reader.read_u32();
        transaction.inputs.push_back(std::move(input));
    }

    const std::uint64_t output_count = reader.read_compact_size();
    if (output_count == 0 || output_count > reader.remaining() / 9) {
        throw std::invalid_argument("output count is impossible for the remaining transaction data");
    }
    transaction.outputs.reserve(static_cast<std::size_t>(output_count));
    std::int64_t total_output_value = 0;
    for (std::uint64_t i = 0; i < output_count; ++i) {
        const std::uint64_t encoded_value = reader.read_u64();
        if (encoded_value > static_cast<std::uint64_t>(kMaxMoneySatoshis)) {
            throw std::invalid_argument("transaction output value is outside the monetary range");
        }
        const std::int64_t value = static_cast<std::int64_t>(encoded_value);
        if (total_output_value > kMaxMoneySatoshis - value) {
            throw std::invalid_argument("total output value exceeds the monetary range");
        }
        total_output_value += value;
        TransactionOutput output;
        output.value_satoshis = value;
        output.script_pubkey = reader.read_bytes(reader.read_compact_size());
        transaction.outputs.push_back(std::move(output));
    }

    if (transaction.has_witness) {
        for (auto& input : transaction.inputs) {
            const std::uint64_t item_count = reader.read_compact_size();
            if (item_count > reader.remaining()) {
                throw std::invalid_argument("witness item count is impossible for the remaining data");
            }
            input.witness.reserve(static_cast<std::size_t>(item_count));
            for (std::uint64_t i = 0; i < item_count; ++i) {
                input.witness.push_back(reader.read_bytes(reader.read_compact_size()));
            }
        }
    }

    transaction.lock_time = reader.read_u32();
    if (reader.remaining() != 0) {
        throw std::invalid_argument("transaction contains trailing data");
    }
    return transaction;
}

Transaction parse_transaction_hex(const std::string& hex) {
    return parse_transaction(decode_hex(hex));
}

std::vector<std::uint8_t> serialize_transaction(const Transaction& transaction,
                                                bool include_witness) {
    validate_transaction(transaction);
    const bool serialize_witness = include_witness && transaction.has_witness;
    std::vector<std::uint8_t> bytes;
    append_u32(bytes, static_cast<std::uint32_t>(transaction.version));
    if (serialize_witness) {
        append_byte(bytes, 0);
        append_byte(bytes, 1);
    }
    append_compact_size(bytes, transaction.inputs.size());
    for (const auto& input : transaction.inputs) {
        bytes.insert(bytes.end(), input.previous_txid.begin(), input.previous_txid.end());
        append_u32(bytes, input.previous_output_index);
        append_variable_bytes(bytes, input.script_sig);
        append_u32(bytes, input.sequence);
    }
    append_compact_size(bytes, transaction.outputs.size());
    for (const auto& output : transaction.outputs) {
        append_u64(bytes, static_cast<std::uint64_t>(output.value_satoshis));
        append_variable_bytes(bytes, output.script_pubkey);
    }
    if (serialize_witness) {
        for (const auto& input : transaction.inputs) {
            append_compact_size(bytes, input.witness.size());
            for (const auto& item : input.witness) {
                append_variable_bytes(bytes, item);
            }
        }
    }
    append_u32(bytes, transaction.lock_time);
    return bytes;
}

std::string transaction_id(const Transaction& transaction) {
    const auto hash = double_sha256(serialize_transaction(transaction, false));
    return reverse_hex(std::vector<std::uint8_t>(hash.begin(), hash.end()));
}

std::string witness_transaction_id(const Transaction& transaction) {
    const auto hash = double_sha256(serialize_transaction(transaction, true));
    return reverse_hex(std::vector<std::uint8_t>(hash.begin(), hash.end()));
}

std::int64_t total_output_value_satoshis(const Transaction& transaction) {
    std::int64_t total = 0;
    for (const auto& output : transaction.outputs) {
        if (output.value_satoshis < 0 || output.value_satoshis > kMaxMoneySatoshis ||
            total > kMaxMoneySatoshis - output.value_satoshis) {
            throw std::invalid_argument("total output value exceeds the monetary range");
        }
        total += output.value_satoshis;
    }
    return total;
}

std::uint64_t transaction_weight(const Transaction& transaction) {
    const std::uint64_t base_size = checked_size(serialize_transaction(transaction, false));
    const std::uint64_t total_size = checked_size(serialize_transaction(transaction, true));
    if (base_size > (std::numeric_limits<std::uint64_t>::max() - total_size) / 3) {
        throw std::overflow_error("transaction weight exceeds 64-bit range");
    }
    return base_size * 3 + total_size;
}

std::uint64_t transaction_virtual_size(const Transaction& transaction) {
    const std::uint64_t weight = transaction_weight(transaction);
    return weight / 4 + (weight % 4 == 0 ? 0 : 1);
}

double btc_from_satoshis(std::int64_t satoshis) {
    if (satoshis < 0 || satoshis > kMaxMoneySatoshis) {
        throw std::out_of_range("satoshi amount is outside the monetary range");
    }
    return static_cast<double>(satoshis) / 100000000.0;
}

std::int64_t satoshis_from_btc(const std::string& btc) {
    if (btc.empty()) {
        throw std::invalid_argument("BTC amount is empty");
    }
    std::size_t position = 0;
    if (btc[position] == '+') {
        ++position;
    }
    if (position == btc.size() || btc[position] == '-') {
        throw std::invalid_argument("BTC amount must be non-negative");
    }
    std::uint64_t whole = 0;
    bool has_whole_digit = false;
    while (position < btc.size() && std::isdigit(static_cast<unsigned char>(btc[position]))) {
        has_whole_digit = true;
        const unsigned int digit = static_cast<unsigned int>(btc[position++] - '0');
        if (whole > (static_cast<std::uint64_t>(kMaxMoneySatoshis) / 100000000 - digit) / 10) {
            throw std::out_of_range("BTC amount exceeds the monetary range");
        }
        whole = whole * 10 + digit;
    }
    if (!has_whole_digit) {
        throw std::invalid_argument("BTC amount must contain digits");
    }
    std::uint64_t fraction = 0;
    unsigned int fractional_digits = 0;
    if (position < btc.size() && btc[position] == '.') {
        ++position;
        while (position < btc.size() &&
               std::isdigit(static_cast<unsigned char>(btc[position]))) {
            if (fractional_digits == 8) {
                throw std::invalid_argument("BTC amount cannot have more than 8 decimal places");
            }
            fraction = fraction * 10 + static_cast<unsigned int>(btc[position++] - '0');
            ++fractional_digits;
        }
        if (fractional_digits == 0) {
            throw std::invalid_argument("BTC amount must have digits after the decimal point");
        }
    }
    if (position != btc.size()) {
        throw std::invalid_argument("BTC amount contains invalid characters");
    }
    while (fractional_digits < 8) {
        fraction *= 10;
        ++fractional_digits;
    }
    const std::uint64_t satoshis = whole * 100000000 + fraction;
    if (satoshis > static_cast<std::uint64_t>(kMaxMoneySatoshis)) {
        throw std::out_of_range("BTC amount exceeds the monetary range");
    }
    return static_cast<std::int64_t>(satoshis);
}

}  // namespace bitcoin
