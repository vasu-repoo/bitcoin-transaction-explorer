# Architecture

The program keeps byte decoding, transaction structure, protocol parsing, and command-line presentation in separate layers.

```mermaid
flowchart TD
    A[Raw Transaction Hex] --> B[Hex Decoder]
    B --> C[Transaction Reader]
    C --> D[Transaction Parser]
    D --> E[Transaction Model]
    E --> F[TXID / WTXID / Metrics]
    F --> G[CLI Output]
```

## Responsibilities

- **Hex decoder (`hex_utils`)**: converts pairs of hexadecimal digits into bytes and formats bytes for display. It rejects odd-length and non-hexadecimal input.
- **Transaction reader (`transaction_reader`)**: reads bounded byte ranges, little-endian integers, and canonical CompactSize values. All reads fail explicitly when the input ends early.
- **Parser and model (`transaction`)**: recognizes the legacy or marker/flag SegWit layout, stores each input, output, and witness stack, and rejects trailing data and output values outside Bitcoin's monetary range.
- **Serializer**: writes the model back to canonical wire encoding, with an option to omit witness data for the TXID preimage.
- **Metrics and identifiers**: use OpenSSL on non-Windows platforms and Windows CryptoAPI on Windows for double SHA-256, reverse the digest only for conventional displayed hash order, and calculate weight from base and total serialized sizes.
- **CLI (`main`)**: accepts one raw hex transaction, reports decoded details, and turns parser exceptions into a concise error message.

## Trust boundary

The raw hex is untrusted. Parsing validates lengths before copying or allocating variable-length data, enforces canonical CompactSize encodings, bounds output amounts, and requires complete input consumption. It does not establish that inputs exist, that scripts or signatures are valid, or that a transaction is acceptable under Bitcoin consensus or policy rules.
