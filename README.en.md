# PurrCrypt C++

[Русский](README.md) | [Porting notes](docs/PORTING.en.md)

An independent C++17 port of [PurrCrypt](https://github.com/vxfemboy/purrcrypt). It builds as a static library. Keys and ciphertext are compatible with the original Rust implementation and the PHP port, subject to the limits below.

Version 0.2.0, MIT. Project-owned C++ and Java names use `snake_case`; the wire format, C ABI, Python API and private JNI exports are unchanged.

## Languages and ready-to-use libraries

| Language | Interface | Distributed files |
|---|---|---|
| C++17 | C++ API | Windows `pc_core.lib`, Linux `libpc_core.a`, source and `purrcrypt.hpp` |
| C | C ABI | Windows x64 DLL + import LIB, Linux x64 SO, Android SO |
| Python | CPython | Windows x64 3.11 PYD, Linux x64 3.13 `purrcrypt.so` |
| Java / Kotlin | JNI | Android API 26+, ARM64/ARM32/x86/x86_64 SO + JAR; Linux x64 JNI |
| C#, Delphi, other FFI | C ABI | Same DLL/SO; no dedicated wrappers or language-specific tests |

[Release assets and dependencies](https://github.com/DrZimmer1/purrcrypt_cpp/releases) · [Instructions](docs/NATIVE.en.md) · [PHP port](https://github.com/DrZimmer1/purrcrypt_php)

## Motivation

Rust is a great tool, but embedding a separate Rust executable in a real client/server project is not always convenient. We wanted the PurrCrypt cryptographic format and playful Cat/Dog ciphertext representation on a PHP server, on Android, and in Python or native applications. This led to an independent C++17 core with a C ABI and thin bindings. It was tested against the original Rust implementation, PHP and a physical Android device. OpenSSL provides the cryptographic primitives. The port is not a complete secure messaging protocol: authentication, key storage and network protection remain application responsibilities.

## Build

Requirements: C++17 compiler, CMake 3.18+, OpenSSL 3.x (libcrypto with secp256k1), zlib. Rust and PHP are required only for cross-language tests.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

On Linux this produces `libpc_core.a`, `libpurrcrypt.so`, `purrcrypt_exchange` and `purrcrypt_bridge`. The latter is a test adapter, not public API. Pass `-DPURRCRYPT_BUILD_TESTS=OFF` for a library-only build.

To include the library in another CMake project:

```cmake
add_subdirectory(purrcrypt_cpp)
target_link_libraries(my_app PRIVATE pc_core)
```

## Example

```cpp
#include <purrcrypt.hpp>
#include <iostream>

int main()
{
    const auto keys = purrcrypt::generate_key_pair();
    const auto message = purrcrypt::encrypt("Hello, world!", keys.public_key);
    std::cout << purrcrypt::decrypt(message, keys.private_key) << '\n';
}
```

Pass `purrcrypt::dialect::dog` as the third argument to use the dog dialect. Decryption needs no dialect argument. Keys are Base64 strings matching upstream `.pub` and `.key` files. `public_from_private` recovers the public key from a private key.

Strings are byte containers, not necessarily text. Embedded zero bytes and Unicode require no special mode. For binary pointers, construct `std::string_view(ptr, size)` rather than relying on a terminating zero.


A two-way exchange example is in `examples/exchange.cpp`; disable the example target with `-DPURRCRYPT_BUILD_EXAMPLES=OFF`.

## API

| Function | Purpose |
|---|---|
| `generate_key_pair()` | Generate `public_key` and `private_key` |
| `public_from_private(private_key)` | Recover public key |
| `encrypt(plaintext, public_key, dialect, max_plaintext)` | Encrypt bytes |
| `decrypt(ciphertext, private_key, max_plaintext, max_ciphertext)` | Verify GCM tag, decrypt and decompress |
| `encode_animal(data, dialect)` | Encode bytes without encryption |
| `decode_animal(content)` | Decode bytes without encryption |

Format and crypto errors throw `purrcrypt::error`. Allocation failures and other C++ system exceptions may also occur. Default limits are 1 MB (1,048,576 bytes) of plaintext and 32 MB (33,554,432 bytes) of ciphertext on decryption. Do not raise them arbitrarily for untrusted requests. Raw AnimalCipher functions have no such limits.

## Format

```text
plaintext -> zlib -> AES-256-GCM -> packet -> Base64 -> AnimalCipher
                                       |
                 +---------------------+--------------------+
                 | SEC1 point, 33 B | ciphertext | tag,16 B |
                 +------------------------------------------+

ECDH(ephemeral private, recipient public)
                 |
            HKDF-SHA256
                 +-- info: encryption key -> 32 bytes
                 +-- info: nonce          -> 12 bytes
```

Every packet uses a freshly generated ephemeral key. Salt: `purrcrypt-salt`. AAD is empty. The nonce is derived, not transmitted. The decoder accepts canonical Cat/Dog words and rejects some unusual variations accepted by upstream Rust.

## Compatibility tests

Build upstream at commit `88c7e96eb9e5262952db71aa027ad4393794b2eb` and obtain the PHP port v0.3.0. Run:

```sh
python3 tests/cross_test.py /path/to/purr /path/to/php/tests/bridge.php build/purrcrypt_bridge
```

Tests generate keys in all three implementations, include scalar 1, both dialects, empty and binary messages, wrong keys, GCM tampering and decompression limits. Outputs are compared byte for byte. `tests/cross-results.json` records the local test run; `tests/upstream-Cargo.lock` pins the reference dependencies.

## Android and Python

Ready-to-use binaries and build dependencies are separate release assets. Windows: CPython 3.11 x64 and MSVC runtime; Linux: CPython 3.13 x64 and system OpenSSL/zlib; Android: API 26+, four ABIs. See [NATIVE.en.md](docs/NATIVE.en.md).

## Security

PurrCrypt does not authenticate the sender, prevent replay, or replace HTTPS. Verify recipient public keys. Do not log private keys. Compression before encryption can leak information through message length when secrets and attacker-controlled input are combined; avoid that combination in network protocols. The core cleanses intermediate key material, but application-owned key and plaintext strings remain the caller's responsibility.

MIT; see [LICENSE](LICENSE). Original PurrCrypt notice retained, Copyright (c) 2025 sad. This is not an official upstream release; author credits are in [AUTHORS.md](AUTHORS.md).

## Runnable examples and outputs

- `examples/exchange.cpp` — C++ API, `./build/purrcrypt_exchange`.
- `examples/exchange.c` — C ABI for DLL/SO; commands in [NATIVE.en.md](docs/NATIVE.en.md).
- `examples/python_exchange.py` — CPython; place the extension beside the script or set `PYTHONPATH`. Prints the actual randomized ciphertext and `Hello, world!` for each dialect.
- `examples/JavaExchange.java` — JNI on a regular Linux JVM; Android uses the same wrapper.
- `examples/android-chat/` — Android test client and Windows builder; the web part lives in the PHP port.

Expected plaintext: [examples/output.txt](examples/output.txt). Reference packets: [tests/rust-vectors.json](tests/rust-vectors.json). The key in that file is for testing only.

## License and support

Port: Copyright (c) 2026 DrZimmer. MIT allows closed-source and commercial projects without disclosing their source, subject to retaining copyright and permission notices. For integration and custom development: DrZimmer@yandex.ru, [Telegram](https://t.me/DrZimmer). Separate OpenSSL, zlib and LLVM/NDK notices accompany binary archives.

## Project layout

`include/` contains interfaces; `src/` the core and C ABI; `bindings/` CPython/JNI; `examples/` runnable examples and Android chat; `tests/` adapters and checks; `docs/` porting and build instructions. Binary assets are distributed via Releases.

```text
purrcrypt_cpp/
├── bindings/
│   ├── java/
│   │   ├── org/
│   │   │   └── purrcrypt/
│   │   │       └── PurrCrypt.java
│   │   └── consumer-rules.pro
│   ├── jni.cpp
│   └── python.cpp
├── docs/
│   ├── NATIVE.en.md
│   ├── NATIVE.ru.md
│   ├── PORTING.en.md
│   └── PORTING.ru.md
├── examples/
│   ├── android-chat/
│   │   ├── licenses/
│   │   │   ├── LLVM-toolchain.txt
│   │   │   ├── LLVM.txt
│   │   │   ├── OpenSSL-android.txt
│   │   │   └── PurrCrypt.txt
│   │   ├── src/
│   │   │   └── org/
│   │   │       └── purrcrypt/
│   │   │           ├── chat/
│   │   │           │   └── ChatActivity.java
│   │   │           └── PurrCrypt.java
│   │   ├── AndroidManifest.xml
│   │   ├── AUTHORS.md
│   │   ├── build_chat.cmd
│   │   ├── build_chat.py
│   │   ├── native.sha256
│   │   ├── README.en.md
│   │   └── README.md
│   ├── exchange.c
│   ├── exchange.cpp
│   ├── JavaExchange.java
│   ├── output.txt
│   └── python_exchange.py
├── include/
│   ├── purrcrypt.hpp
│   └── purrcrypt_c.h
├── src/
│   ├── purrcrypt.cpp
│   └── purrcrypt_c.cpp
├── tests/
│   ├── AndroidManifest.xml
│   ├── bridge.cpp
│   ├── cross-results.json
│   ├── cross_test.py
│   ├── dll_smoke.py
│   ├── rust-vectors.json
│   ├── smoke.py
│   ├── SmokeActivity.java
│   ├── SmokeChecks.java
│   ├── SmokeInstrumentation.java
│   └── upstream-Cargo.lock
├── .gitignore
├── AUTHORS.md
├── build_native.cmd
├── build_native.py
├── CHANGELOG.md
├── CMakeLists.txt
├── LICENSE
├── README.en.md
├── README.md
└── SECURITY.md
```

**Root**

- `.gitignore` — Git exclusions for local files and build output.
- `AUTHORS.md` — Author credits for upstream and port.
- `CHANGELOG.md` — Change history.
- `CMakeLists.txt` — C++ static, C ABI, Python, JNI and test targets.
- `LICENSE` — MIT and copyright notices.
- `README.en.md` — English documentation.
- `README.md` — Main Russian documentation.
- `SECURITY.md` — Security limitations and vulnerability reporting.
- `build_native.cmd` — Windows native build entry point.
- `build_native.py` — Windows/Android builds and diagnostic APK.

**bindings/java/**

- `consumer-rules.pro` — R8 rules to preserve JNI names.

**bindings/java/org/purrcrypt/**

- `PurrCrypt.java` — Java API, SO loading and JNI byte transport.

**bindings/**

- `jni.cpp` — Thin JNI binding to the C++ core.
- `python.cpp` — CPython extension without third-party Python packages.

**docs/**

- `NATIVE.en.md` — Native builds, ABI and integration in English.
- `NATIVE.ru.md` — Native builds, ABI and integration in Russian.
- `PORTING.en.md` — Porting notes in English.
- `PORTING.ru.md` — Porting notes in Russian.

**examples/**

- `JavaExchange.java` — Minimal JVM JNI example.
- `exchange.c` — C ABI example with buffer cleanup.
- `exchange.cpp` — Two-way exchange using C++ API.
- `output.txt` — Expected example plaintext.
- `python_exchange.py` — CPython example for Cat and Dog.

**examples/android-chat/**

- `AUTHORS.md` — Author credits for upstream and port.
- `AndroidManifest.xml` — Manifest for the corresponding Android test application.
- `README.en.md` — English documentation.
- `README.md` — Main Russian documentation.
- `build_chat.cmd` — Windows chat build entry point.
- `build_chat.py` — Java and DEX compilation, packaging and test signing.
- `native.sha256` — Final SO and Java wrapper hashes.

**examples/android-chat/licenses/**

- `LLVM-toolchain.txt` — Android NDK toolchain license notices.
- `LLVM.txt` — LLVM/NDK license notices.
- `OpenSSL-android.txt` — OpenSSL license for the Android distribution.
- `PurrCrypt.txt` — Port license copy for the example.

**examples/android-chat/src/org/purrcrypt/**

- `PurrCrypt.java` — Java API, SO loading and JNI byte transport.

**examples/android-chat/src/org/purrcrypt/chat/**

- `ChatActivity.java` — Pairing screen, chat and HTTP client.

**include/**

- `purrcrypt.hpp` — Public C++17 API.
- `purrcrypt_c.h` — C ABI for DLL/SO and FFI.

**src/**

- `purrcrypt.cpp` — Cryptographic core and AnimalCipher.
- `purrcrypt_c.cpp` — C ABI implementation and memory ownership.

**tests/**

- `AndroidManifest.xml` — Manifest for the corresponding Android test application.
- `SmokeActivity.java` — Offline Android smoke-test screen.
- `SmokeChecks.java` — JNI checks including Rust vectors.
- `SmokeInstrumentation.java` — Run the same checks via ADB instrumentation.
- `bridge.cpp` — C++ CLI adapter for cross-tests.
- `cross-results.json` — Recorded local cross-test result.
- `cross_test.py` — Cross-implementation checks against Rust.
- `dll_smoke.py` — C ABI checks via ctypes (DLL or SO).
- `rust-vectors.json` — Rust reference packets, public test key and plaintext bytes.
- `smoke.py` — CPython tests using reference packets.
- `upstream-Cargo.lock` — Pinned upstream dependencies for reproducible tests.
