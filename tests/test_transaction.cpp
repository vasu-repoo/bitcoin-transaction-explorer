#include "transaction.h"

#include <catch2/catch.hpp>

#include <stdexcept>

TEST_CASE("genesis serialization is byte-for-byte stable") {
    const auto transaction = bitcoin::parse_transaction_hex(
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
        "00000000");

    REQUIRE(bitcoin::serialize_transaction(transaction) ==
            bitcoin::serialize_transaction(transaction, false));
    REQUIRE(bitcoin::transaction_weight(transaction) == 816);
    REQUIRE(bitcoin::transaction_virtual_size(transaction) == 204);
}

TEST_CASE("BTC conversion uses exact satoshi precision and enforces monetary bounds") {
    REQUIRE(bitcoin::satoshis_from_btc("1.00000001") == 100000001);
    REQUIRE(bitcoin::satoshis_from_btc("0.00000001") == 1);
    REQUIRE(bitcoin::satoshis_from_btc("21000000") == bitcoin::kMaxMoneySatoshis);
    REQUIRE(bitcoin::btc_from_satoshis(100000001) == 1.00000001);
    REQUIRE(bitcoin::btc_from_satoshis(bitcoin::kMaxMoneySatoshis) == 21000000.0);
    REQUIRE_THROWS_AS(bitcoin::satoshis_from_btc("21000000.00000001"), std::out_of_range);
    REQUIRE_THROWS_AS(bitcoin::btc_from_satoshis(-1), std::out_of_range);
    REQUIRE_THROWS_AS(bitcoin::btc_from_satoshis(bitcoin::kMaxMoneySatoshis + 1),
                      std::out_of_range);
    REQUIRE_THROWS_AS(bitcoin::satoshis_from_btc("-1"), std::invalid_argument);
    REQUIRE_THROWS_AS(bitcoin::satoshis_from_btc("0.000000001"), std::invalid_argument);
    REQUIRE_THROWS_AS(bitcoin::satoshis_from_btc("1e2"), std::invalid_argument);
    REQUIRE_THROWS_AS(bitcoin::satoshis_from_btc("999999999999999999999999"),
                      std::out_of_range);
}

TEST_CASE("transaction serialization rejects invalid output values and input IDs") {
    bitcoin::Transaction transaction;
    transaction.inputs.emplace_back();
    transaction.outputs.push_back({-1, {}});
    REQUIRE_THROWS_AS(bitcoin::serialize_transaction(transaction), std::invalid_argument);

    transaction.outputs[0].value_satoshis = 1;
    REQUIRE_THROWS_AS(bitcoin::serialize_transaction(transaction), std::invalid_argument);
} // namespace