# Bitcoin Transaction Explorer

A C++17 command-line tool and library for inspecting the serialized form of raw Bitcoin transactions. It parses legacy and SegWit transactions, preserves their wire data, reserializes them, and calculates their TXID, WTXID, weight, virtual size, and output value.

> **Scope:** This project parses transaction encoding. It does not validate transaction consensus rules, verify scripts or signatures, look up previous outputs, or determine whether a transaction is confirmed.

## Why transactions matter

Transactions are Bitcoin's instructions for spending previous outputs and creating new ones. Their serialization determines the bytes propagated through the network and, through double SHA-256, their identifiers. Understanding the byte layout is useful when studying wallets, nodes, block explorers, and Bitcoin protocol changes.

## Transaction structure

A serialized transaction contains a 4-byte version, a CompactSize input count, inputs, a CompactSize output count, outputs, and a 4-byte locktime. Each input names a previous transaction hash and output index, includes a `scriptSig`, and carries a sequence number. Each output contains a value in satoshis and a `scriptPubKey`.

Multi-byte integers are little-endian. CompactSize integers use a one-byte encoding for values below `0xfd` and tagged 2-, 4-, or 8-byte encodings for larger values. The parser rejects non-canonical encodings, truncated fields, trailing bytes, and output amounts beyond the 21-million-BTC monetary range.

## Legacy and SegWit

SegWit serialization adds a marker and flag after the version and includes a witness stack for every input after the outputs and before locktime. The model preserves each input's ordered witness stack. Legacy transactions have no witness section.

The **TXID** is the reversed display-order double-SHA-256 of the legacy serialization (without witness). The **WTXID** is the same hash of the full serialization; for a legacy transaction they are equal. Weight is `base size * 3 + total size`; virtual size is the weight rounded up to the next multiple of four weight units.

## Build

### Dependencies

- C++17 compiler (MSVC 2019+, GCC, or Clang)
- CMake 3.16+
- Windows: the built-in Windows CryptoAPI (no external crypto package)
- Linux: OpenSSL 1.1.1+ development libraries (Crypto component)
- Internet access for the first test-enabled CMake configure, which fetches Catch2 v2.13.10

### Windows (Visual Studio)

Install Visual Studio with the **Desktop development with C++** workload and CMake. From a Visual Studio Developer PowerShell:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

### Linux (Ubuntu/Debian)

```sh
sudo apt-get update
sudo apt-get install -y build-essential cmake libssl-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## CLI

```text
bitcoin-explorer --raw <RAW_TRANSACTION_HEX>
```

For example, the genesis coinbase transaction:

```sh
bitcoin-explorer --raw 01000000010000000000000000000000000000000000000000000000000000000000000000ffffffff4d04ffff001d0104455468652054696d65732030332f4a616e2f32303039204368616e63656c6c6f72206f6e206272696e6b206f66207365636f6e64206261696c6f757420666f722062616e6b73ffffffff0100f2052a01000000434104678afdb0fe5548271967f1a67130b7105cd6a828e03909a67962e0ea1f61deb649f6bc3f4cef38c4f35504e51ec112de5c384df7ba0b8d578a4c702b6bf11d5fac00000000
```

The output includes the transaction version, IDs, SegWit status, inputs, outputs, values in BTC and satoshis, locktime, weight, and virtual size. Invalid hex, malformed or truncated data, and unsupported witness flags produce an error and a nonzero exit code.

## Architecture

- `src/hex_utils.*` — strict hexadecimal decoding and display encoding.
- `src/transaction_reader.*` — bounded little-endian and CompactSize reader.
- `src/transaction.*` — transaction model, parser, serializer, hashes, and metrics.
- `src/main.cpp` — command-line presentation and error reporting.
- `tests/` — Catch2 parser, serialization, hash, and amount tests.
- `docs/architecture.md` — data flow and implementation boundaries.

## Tests

CTest runs the Catch2 suite. It covers the genesis coinbase fixture and its independently known TXID, a SegWit fixture with multiple witness elements and independently computed hashes, malformed/truncated inputs, CompactSize canonicality, scripts, monetary bounds, conversions, serialization, and weight/vsize.

```sh
ctest --test-dir build --output-on-failure
```

## Limitations and roadmap

The parser checks structure, bounds, CompactSize canonicality, output money ranges, and exact consumption of the input bytes. Those checks are not a substitute for Bitcoin Core's consensus validation: there is no script interpreter, UTXO lookup, input-value or fee calculation, block/header handling, network access, or mempool/chain query.

Possible next steps include richer script classification, transaction-file input, and optional integration tests against Bitcoin Core's reference RPC. Consensus validation should remain an explicitly separate feature and be tested against Bitcoin Core rather than inferred from parsing.
