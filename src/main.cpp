#include "hex_utils.h"
#include "transaction.h"

#include <exception>
#include <iomanip>
#include <iostream>

namespace {

void print_usage(const char* executable) {
    std::cerr << "Usage: " << executable << " --raw <RAW_TRANSACTION_HEX>\n";
}

void print_transaction(const bitcoin::Transaction& transaction) {
    std::cout << "Version: " << transaction.version << '\n'
              << "TXID: " << bitcoin::transaction_id(transaction) << '\n'
              << "WTXID: " << bitcoin::witness_transaction_id(transaction) << '\n'
              << "SegWit: " << (transaction.has_witness ? "yes" : "no") << '\n'
              << "Inputs: " << transaction.inputs.size() << '\n';

    for (std::size_t i = 0; i < transaction.inputs.size(); ++i) {
        const auto& input = transaction.inputs[i];
        std::cout << "  Input " << i << ":\n"
                  << "    Previous TXID: " << bitcoin::reverse_hex(input.previous_txid) << '\n'
                  << "    Previous output index: " << input.previous_output_index << '\n'
                  << "    ScriptSig: " << bitcoin::encode_hex(input.script_sig) << '\n'
                  << "    Sequence: " << input.sequence << '\n'
                  << "    Witness elements: " << input.witness.size() << '\n';
        for (std::size_t item = 0; item < input.witness.size(); ++item) {
            std::cout << "      Witness " << item << ": "
                      << bitcoin::encode_hex(input.witness[item]) << '\n';
        }
    }

    std::cout << "Outputs: " << transaction.outputs.size() << '\n';
    for (std::size_t i = 0; i < transaction.outputs.size(); ++i) {
        const auto& output = transaction.outputs[i];
        std::cout << "  Output " << i << ":\n"
                  << std::fixed << std::setprecision(8)
                  << "    Value: " << bitcoin::btc_from_satoshis(output.value_satoshis)
                  << " BTC (" << output.value_satoshis << " satoshis)\n"
                  << "    ScriptPubKey: " << bitcoin::encode_hex(output.script_pubkey) << '\n';
    }

    const auto total_satoshis = bitcoin::total_output_value_satoshis(transaction);
    std::cout << std::fixed << std::setprecision(8)
              << "Total output value: " << bitcoin::btc_from_satoshis(total_satoshis)
              << " BTC (" << total_satoshis << " satoshis)\n"
              << "Locktime: " << transaction.lock_time << '\n'
              << "Weight: " << bitcoin::transaction_weight(transaction) << " WU\n"
              << "Virtual size: " << bitcoin::transaction_virtual_size(transaction) << " vB\n"
              << "Note: This tool parses transaction serialization; it does not validate "
                 "consensus rules or script signatures.\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc != 3 || std::string(argv[1]) != "--raw") {
        print_usage(argv[0]);
        return 2;
    }

    try {
        print_transaction(bitcoin::parse_transaction_hex(argv[2]));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}

