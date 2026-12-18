#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace bitcoin {

constexpr std::int64_t kMaxMoneySatoshis = 21000000LL * 100000000LL;

struct TransactionInput {
    std::vector<std::uint8_t> previous_txid;
    std::uint32_t previous_output_index = 0;
    std::vector<std::uint8_t> script_sig;
    std::uint32_t sequence = 0;
    std::vector<std::vector<std::uint8_t>> witness;
};

struct TransactionOutput {
    std::int64_t value_satoshis = 0;
    std::vector<std::uint8_t> script_pubkey;
};

struct Transaction {
    std::int32_t version = 0;
    std::vector<TransactionInput> inputs;
    std::vector<TransactionOutput> outputs;
    std::uint32_t lock_time = 0;
    bool has_witness = false;
};

Transaction parse_transaction(const std::vector<std::uint8_t>& bytes);
Transaction parse_transaction_hex(const std::string& hex);
std::vector<std::uint8_t> serialize_transaction(const Transaction& transaction,
                                                bool include_witness = true);
std::string transaction_id(const Transaction& transaction);
std::string witness_transaction_id(const Transaction& transaction);
std::int64_t total_output_value_satoshis(const Transaction& transaction);
std::uint64_t transaction_weight(const Transaction& transaction);
std::uint64_t transaction_virtual_size(const Transaction& transaction);
double btc_from_satoshis(std::int64_t satoshis);
std::int64_t satoshis_from_btc(const std::string& btc);

}  // namespace bitcoin
