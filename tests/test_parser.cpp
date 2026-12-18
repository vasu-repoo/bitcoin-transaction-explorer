#include "hex_utils.h"
#include "transaction.h"

#include <catch2/catch.hpp>

#include <stdexcept>

namespace {

const std::string kGenesisTransaction =
    "01000000"
    "01"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "ffffffff"
    "4d"
    "04ffff001d010445"
    "5468652054696d65732030332f4a616e2f32303039204368616e63656c6c6f72206f6e206272696e6b206f6620"
    "7365636f6e64206261696c6f757420666f722062616e6b73"
    "ffffffff"
    "01"
    "00f2052a01000000"
    "43"
    "4104678afdb0fe5548271967f1a67130b7105cd6a828e03909a67962e0ea1f61deb649f6bc3f4cef38c4f35504e51ec112de5c384df7ba0b8d578a4c702b6bf11d5fac"
    "00000000";

TEST_CASE("genesis coinbase transaction parses and matches its published transaction ID") {
    const auto transaction = bitcoin::parse_transaction_hex(kGenesisTransaction);

    REQUIRE(transaction.version == 1);
    REQUIRE_FALSE(transaction.has_witness);
    REQUIRE(transaction.inputs.size() == 1);
    REQUIRE(transaction.inputs[0].previous_txid.size() == 32);
    REQUIRE(transaction.inputs[0].previous_output_index == 0xffffffffU);
    REQUIRE(transaction.outputs.size() == 1);
    REQUIRE(transaction.outputs[0].value_satoshis == 5000000000LL);
    REQUIRE(bitcoin::total_output_value_satoshis(transaction) == 5000000000LL);
    REQUIRE(transaction.lock_time == 0);
    REQUIRE(bitcoin::transaction_id(transaction) ==
            "4a5e1e4baab89f3a32518a88c31bc87f618f76673e2cc77ab2127b7afdeda33b");
    REQUIRE(bitcoin::witness_transaction_id(transaction) == bitcoin::transaction_id(transaction));
}

TEST_CASE("SegWit transaction preserves multiple witness stack elements") {
    const std::string raw =
        "02000000" "0001" "01"
        "0000000000000000000000000000000000000000000000000000000000000000"
        "ffffffff" "00" "ffffffff"
        "01" "0100000000000000" "01" "51"
        "02" "01" "aa" "02" "bbcc"
        "00000000";
    const auto transaction = bitcoin::parse_transaction_hex(raw);

    REQUIRE(transaction.has_witness);
    REQUIRE(transaction.inputs.size() == 1);
    REQUIRE(transaction.inputs[0].witness.size() == 2);
    REQUIRE(bitcoin::encode_hex(transaction.inputs[0].witness[0]) == "aa");
    REQUIRE(bitcoin::encode_hex(transaction.inputs[0].witness[1]) == "bbcc");
    REQUIRE(bitcoin::encode_hex(bitcoin::serialize_transaction(transaction)) == raw);
    REQUIRE(bitcoin::serialize_transaction(transaction, false).size() == 61);
    REQUIRE(bitcoin::transaction_weight(transaction) == 252);
    REQUIRE(bitcoin::transaction_virtual_size(transaction) == 63);
    REQUIRE(bitcoin::transaction_id(transaction) ==
            "642e0e763397e6e6c9233f4c34c4da5e1e134ad780670ad252fecbabf94bc2da");
    REQUIRE(bitcoin::witness_transaction_id(transaction) ==
            "31d0b990fe5f78386d2cc13f1a3ee15958ae1d6f9b8b7783a6914c0743b67ad6");
}

TEST_CASE("multiple inputs and outputs are parsed in order") {
    const std::string raw =
        "01000000" "02"
        "0000000000000000000000000000000000000000000000000000000000000000"
        "00000000" "00" "ffffffff"
        "1111111111111111111111111111111111111111111111111111111111111111"
        "01000000" "01" "aa" "feffffff"
        "02"
        "0100000000000000" "01" "51"
        "0200000000000000" "02" "5151"
        "00000000";
    const auto transaction = bitcoin::parse_transaction_hex(raw);
    REQUIRE(transaction.inputs.size() == 2);
    REQUIRE(transaction.outputs.size() == 2);
    REQUIRE(transaction.inputs[1].previous_output_index == 1);
    REQUIRE(transaction.inputs[1].script_sig == bitcoin::decode_hex("aa"));
    REQUIRE(transaction.outputs[0].value_satoshis == 1);
    REQUIRE(transaction.outputs[1].value_satoshis == 2);
    REQUIRE(bitcoin::total_output_value_satoshis(transaction) == 3);
}

TEST_CASE("invalid hexadecimal input is rejected") {
    REQUIRE_THROWS_AS(bitcoin::decode_hex("0"), std::invalid_argument);
    REQUIRE_THROWS_AS(bitcoin::decode_hex("0g"), std::invalid_argument);
    REQUIRE_THROWS_AS(bitcoin::parse_transaction_hex(""), std::invalid_argument);
}

TEST_CASE("truncated transaction and non-canonical CompactSize encodings are rejected") {
    REQUIRE_THROWS_AS(bitcoin::parse_transaction_hex("01000000"), std::invalid_argument);
    REQUIRE_THROWS_AS(bitcoin::parse_transaction_hex("01000000fdfc00"),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(bitcoin::parse_transaction_hex("01000000feffff0000"),
                      std::invalid_argument);
}

TEST_CASE("oversized script lengths and trailing bytes are rejected") {
    const std::string oversized =
        "01000000" "01"
        "0000000000000000000000000000000000000000000000000000000000000000"
        "00000000" "feffffffff";
    REQUIRE_THROWS_AS(bitcoin::parse_transaction_hex(oversized), std::invalid_argument);

    const std::string genesis = kGenesisTransaction + "00";
    REQUIRE_THROWS_AS(bitcoin::parse_transaction_hex(genesis), std::invalid_argument);
}

TEST_CASE("output values outside the monetary range are rejected") {
    const std::string too_large =
        "01000000" "01"
        "0000000000000000000000000000000000000000000000000000000000000000"
        "00000000" "00" "ffffffff"
        "01" "ffffffffffffffff" "00" "00000000";
    REQUIRE_THROWS_AS(bitcoin::parse_transaction_hex(too_large), std::invalid_argument);
}

TEST_CASE("aggregate output value is bounded even when each output is valid") {
    const std::string too_large_total =
        "01000000" "01"
        "0000000000000000000000000000000000000000000000000000000000000000"
        "00000000" "00" "ffffffff"
        "02"
        "0040075af0750700" "00"
        "0040075af0750700" "00"
        "00000000";
    REQUIRE_THROWS_AS(bitcoin::parse_transaction_hex(too_large_total), std::invalid_argument);
}

}  // for namespace