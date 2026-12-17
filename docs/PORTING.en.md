# From Rust to C++

Reference files: upstream `src/keys.rs`, `src/crypto.rs`, `src/cipher/mod.rs` and `src/cipher/patterns.rs`. Compare decrypted bytes and field layout rather than randomized ciphertext.

## Keys and OpenSSL

Rust uses `k256`; the C++ implementation delegates elliptic-curve operations to OpenSSL. `EVP_PKEY_Q_keygen` generates secp256k1 keys and `BN_bn2binpad` preserves all 32 scalar bytes. A normal BIGNUM export would turn scalar 1 into a single byte. This is why the tests include that known key.

A public key is a compressed SEC1 point, not PEM. Wrap it in SPKI for `d2i_PUBKEY`. Private import uses RFC 5915 (ECPrivateKey) containing version, scalar and curve OID. OpenSSL recovers the public point. EVP checks validate the imported keys, including consistency of private and public components.

```text
  .key (Base64)                  .pub (Base64)
        |                              |
   scalar [32]                   SEC1 [33 or 65]
        |                              |
   ECPrivateKey DER               SPKI DER
        |                              |
   d2i_AutoPrivateKey             d2i_PUBKEY
        +--------------+---------------+
                       |
                    EVP_PKEY
```

Explicitly select compressed output. If 65 bytes are written instead, Rust still consumes just the first 33 as the point; the remaining bytes become part of ciphertext. A GCM failure does not identify that mistake on its own.

## HKDF and GCM

Rust performs one Extract and two Expands. This port calls HKDF in Extract+Expand mode twice with identical IKM/salt. The PRK is identical, and different `info` values separate the outputs. Concatenating info or splitting one long HKDF output would change the protocol.

EVP exposes the GCM tag separately. When decrypting, set the tag before `EVP_DecryptFinal_ex`. Successful Update does not establish integrity. Only pass data to zlib after Final succeeds.

## AnimalCipher

This is not Base64 with a replacement alphabet. Word positions matter, and the final bytes have unusual widths:

```text
3 bytes : | 6 | 6 | 6 | 6 |
2 bytes : | 5 |   6   | 5 |
1 byte  : |   4   |   4   |
```

Tables of 64 values per position and dialect replace regular expressions. Invalid positions and noncanonical tails are rejected. This is an intentional restriction compared with the more permissive Rust decoder. The final space is preserved.

## C++ memory boundaries

`char` may be signed. Bit operations use unsigned bytes. Lengths are checked before narrowing to EVP's `int`. Decompression uses a 16 KB buffer and checks the limit before appending. RAII releases contexts and temporary keys; key buffers are cleansed. This does not guarantee that every secret copy in the process is erased.

## Next platform builds

OpenSSL must provide secp256k1, HKDF and AES-GCM. Do not rely on Android's internal system libcrypto. On Windows check DLL dependencies, architecture and CPython ABI, as well as binary stdout for the test adapter. Each platform needs its own test run. The initial port was tested on Linux x86_64; see [NATIVE.en.md](NATIVE.en.md) for 0.2.0 target status.
