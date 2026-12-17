# Native libraries 0.2.0

[Русский](NATIVE.ru.md) | [README](../README.en.md)

## Release assets

| Asset | Contents |
|---|---|
| `purrcrypt-windows-x64.zip` | DLL, import LIB, static core, CPython 3.11 PYD, headers, licenses |
| `purrcrypt-linux-x64.zip` | Debian 13 x64: C ABI/JNI SO, CPython 3.13 SO, C++ static core, headers |
| `purrcrypt-android.zip` | Four ABIs, JAR, Java source, R8 rules, licenses |
| `purrcrypt-build-deps.zip` | OpenSSL 3.6.5 for Windows x64 and Android ARM64, zlib 1.3.2 for Windows |
| `purrcrypt-android-chat-demo.zip` | Android chat sources, four SO files and Windows build script |
| `purrcrypt-android-smoke.zip` | Offline test APK in a ZIP with licenses; test signing key |
| `SHA256SUMS.txt` | Asset checksums |

The ready-to-use Android libraries do not require rebuilding OpenSSL. The dependency archive contains Windows and ARM64 only; the build script can fetch missing static dependencies for the other three ABIs via vcpkg. Windows and Android use static OpenSSL; Linux uses system `libcrypto.so.3` and `libz.so.1`. Generic build paths retained by OpenSSL may remain in existing binaries and static archives.

## Windows / Python 3.11 x64

Place `purrcrypt.pyd` next to your script. The standard x64 MSVC runtime is required; additional Python packages and OpenSSL/zlib DLLs are not. This is not an ABI3 extension: other CPython versions require rebuilding.

```python
import purrcrypt

keys = purrcrypt.generate_keypair()
packet = purrcrypt.encrypt(b"Hello, world!", keys["public"], "cat")
assert purrcrypt.decrypt(packet, keys["private"]) == b"Hello, world!"
```

`encrypt` and `encode_animal` accept bytes and return str; `decrypt` and `decode_animal` return bytes. `public_from_private` accepts and returns str. Dialects: `cat`, `dog`.

Run the source repository test with `py -3.11 tests/smoke.py C:/path/to/windows-x64`.

## Android

Minimum API 26. Copy `jniLibs/` into `app/src/main/jniLibs/` and `purrcrypt.jar` into `app/libs/`. Add the JAR as a local Gradle dependency and apply `consumer-rules.pro` to your R8 configuration. Use either the JAR or the Java source, not both.

The release JAR uses the current snake_case API. Do not include the JAR and its Java source together.

```java
import org.purrcrypt.PurrCrypt;
import java.nio.charset.StandardCharsets;

PurrCrypt.KeyPair keys = PurrCrypt.generate_key_pair();
byte[] message = "Hello, world!".getBytes(StandardCharsets.UTF_8);
String packet = PurrCrypt.encrypt(message, keys.public_key, PurrCrypt.Dialect.CAT);
byte[] decoded = PurrCrypt.decrypt(packet, keys.private_key);
```

```text
app/
  libs/purrcrypt.jar
  src/main/jniLibs/
    arm64-v8a/libpurrcrypt.so
    armeabi-v7a/libpurrcrypt.so
    x86/libpurrcrypt.so
    x86_64/libpurrcrypt.so
```

OpenSSL and C++ runtime are linked statically; Android uses NDK zlib. All four ELF files have 16 KB load alignment and no debug sections. Ensure your APK/AAB packaging also meets page alignment requirements. The diagnostic APK is not intended for store publication.

## C ABI

Include `include/purrcrypt_c.h` and link the appropriate shared library. `pc_generate_keypair` and `pc_run` use length-bearing `pc_buffer` outputs; use the length rather than relying on NUL termination. Zero-initialize outputs, free only with `pc_free`, and treat zero return codes as success. `pc_last_error()` returns the calling thread's last error. Do not log secrets.

## Rebuilding on Windows

The reference environment used MSVC 14.44.35207 (`/MD`), CPython 3.11.9 x64, SDK CMake 3.22.1/Ninja, NDK 27.0.12077973, JDK 17, Android platform 35 and build-tools 35.0.0. Set `ANDROID_HOME` and `JAVA_HOME`. Open an x64 MSVC 14.44 developer command prompt with `py -3.11`, `git` and `dumpbin` available.

Extract the dependency archive into the source root, creating `purrcrypt_deps/`. Windows-only build:

```cmd
cmake -S . -B build/windows -G Ninja -DCMAKE_BUILD_TYPE=Release -DPC_PYTHON=ON -DPC_SHARED=OFF -DPC_JNI=OFF -DPURRCRYPT_BUILD_TESTS=OFF -DPURRCRYPT_BUILD_EXAMPLES=OFF -DPython3_EXECUTABLE="C:/path/to/Python311/python.exe"
cmake --build build/windows
py -3.11 tests/smoke.py build/windows
```

Full Windows/Android build: run `build_native.cmd`; see `logs/build.log`. It verifies dependencies and builds all four ABIs, the Python extension and diagnostic APK. Missing ABIs require internet access: vcpkg commit `9eec002df1cd109f8f104cd966a763daf9751489`, OpenSSL 3.6.5#2. Temporary vcpkg files may consume several GB. Start in a fresh extraction. If you have cached extra ABI archives and headers, put them in `purrcrypt_deps/android-arm`, `android-x64`, `android-x86`, alongside `purrcrypt_deps/android-deps.txt` from a previous complete build. The builder checks the manifest and skips downloading.

Linux: use system OpenSSL 3 and zlib, `cmake -S . -B build -DPC_PYTHON=ON`, then `cmake --build build`.

## Verification

- Windows x64: DLL and CPython 3.11.9 passed runtime tests; four Android ABI builds passed ELF checks, ARM64 passed on a physical phone. The other Android ABIs have not been runtime-tested.
- Linux x64: fresh Debian 13 build, C++/C ABI/CPython 3.13/JNI tested. Other distributions may require a local rebuild.
- Original Rust: 22 tests; PHP/Rust: 307 checks; C++/PHP/Rust: 714 checks. Records are in `tests/`.
- The diagnostic chat worked on a PHP host and phone; current Java/DEX compiled on Windows, but another network session after renaming is not confirmed. Mobile log export may fail.

These are functional checks of the library and examples.

## DLL / C / Linux JNI

```cmd
cmake -S . -B build-dll -G Ninja -DCMAKE_BUILD_TYPE=Release -DPC_SHARED=ON -DPC_PYTHON=OFF -DPC_JNI=OFF
cmake --build build-dll --target purrcrypt
py -3.11 tests/dll_smoke.py build-dll/purrcrypt.dll tests/rust-vectors.json
cl /nologo /Iinclude examples\exchange.c build-dll\purrcrypt.lib
```

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DPC_SHARED=ON -DPC_PYTHON=ON -DPC_JNI=ON
cmake --build build
cc -Iinclude examples/exchange.c -Lbuild -lpurrcrypt -Wl,-rpath,"$PWD/build" -o build/exchange_c
./build/exchange_c
python3 tests/dll_smoke.py build/libpurrcrypt.so tests/rust-vectors.json
javac -encoding UTF-8 -d build/classes bindings/java/org/purrcrypt/PurrCrypt.java examples/JavaExchange.java
java -Djava.library.path="$PWD/build" -cp build/classes JavaExchange
```

Place `purrcrypt.dll` next to `exchange.exe` or on the DLL search path. Static `pc_core.lib` requires `libcrypto.lib`, `zs.lib` and system libraries `ws2_32 crypt32 advapi32 user32 bcrypt`; Linux static requires `-lcrypto -lz`. The C and C++ APIs are distinct. `libpurrcrypt.so` exports C ABI/JNI, not public C++ symbols.
