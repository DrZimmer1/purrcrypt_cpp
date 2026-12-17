# Нативные библиотеки 0.2.0

[English](NATIVE.en.md) | [README](../README.md)

## Что скачать

| Файл | Содержимое |
|---|---|
| `purrcrypt-windows-x64.zip` | DLL, импортная LIB, статическое ядро, CPython 3.11 PYD, заголовки, лицензии |
| `purrcrypt-linux-x64.zip` | Debian 13 x64: C ABI/JNI SO, CPython 3.13 SO, C++ static, заголовки |
| `purrcrypt-android.zip` | Четыре ABI, JAR, Java-исходник, R8, лицензии |
| `purrcrypt-build-deps.zip` | OpenSSL 3.6.5 для Windows x64 и Android ARM64, zlib 1.3.2 для Windows |
| `purrcrypt-android-chat-demo.zip` | Исходники Android-чата и все четыре `.so`, сборщик Windows |
| `purrcrypt-android-smoke.zip` | Автономный тестовый APK внутри ZIP, с лицензиями; тестовая подпись |
| `SHA256SUMS.txt` | Хеши вложений |

Готовые Android-библиотеки не требуют пересборки OpenSSL. Архив сборочных зависимостей содержит только Windows и ARM64; для остальных трёх ABI скрипт может получить недостающие зависимости через vcpkg. Windows и Android используют статический OpenSSL; Linux — системные `libcrypto.so.3` и `libz.so.1`. Старые обезличенные пути сборки OpenSSL могут присутствовать в готовых бинарниках и статических архивах.

## Python 3.11 x64 (Windows)

Скопируйте `purrcrypt.pyd` рядом со скриптом. Нужен стандартный MSVC Runtime x64. Дополнительные Python-пакеты, OpenSSL и zlib DLL не требуются. Модуль не является ABI3: другая версия CPython требует пересборки.

```python
import purrcrypt

keys = purrcrypt.generate_keypair()
packet = purrcrypt.encrypt(b"Hello, world!", keys["public"], "cat")
assert purrcrypt.decrypt(packet, keys["private"]) == b"Hello, world!"
```

`encrypt` и `encode_animal` принимают bytes и возвращают str; `decrypt` и `decode_animal` возвращают bytes. `public_from_private` принимает и возвращает str. Диалект — `cat` или `dog`.

Для теста из исходников:

```cmd
py -3.11 tests\smoke.py C:\path\to\windows-x64
```

## Android

Минимальная версия API 26. Распакуйте `jniLibs/` в `app/src/main/jniLibs/`, а `purrcrypt.jar` в `app/libs/`. Подключите JAR как локальную зависимость Gradle; добавьте правила из `consumer-rules.pro` в конфигурацию R8 своего приложения. JAR в этом релизе соответствует новому API. Не подключайте JAR и тот же Java-исходник одновременно.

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

OpenSSL и C++ runtime статически слинкованы; zlib используется из Android NDK. ELF всех четырёх ABI выровнены на 16 КБ, отладочные секции удалены. Убедитесь, что ваш APK/AAB тоже упакован с требуемым выравниванием. Тестовый APK не предназначен для публикации в магазине.

## C API

Подключите `include/purrcrypt_c.h` и линковку с соответствующей `.so`. Операции `pc_generate_keypair` и `pc_run` возвращают буферы `pc_buffer` с длиной; используйте длину, а не strlen. Перед вызовом обнуляйте выходные структуры, освобождайте только `pc_free`. Нулевой код — успех; `pc_last_error()` содержит сообщение последней ошибки текущего потока. Не передавайте секреты в лог.

## Сборка с нуля на Windows

Тестировалось с MSVC 14.44.35207 (`/MD`), CPython 3.11.9 x64, CMake 3.22.1 + Ninja из SDK, NDK 27.0.12077973, JDK 17, Android SDK platform 35 и build-tools 35.0.0. `ANDROID_HOME` и `JAVA_HOME` должны указывать на установленные SDK и JDK. Откройте x64 Developer Command Prompt MSVC 14.44, убедитесь, что `py -3.11`, `git` и `dumpbin` доступны.

Распакуйте архив зависимостей в корень исходников (получится `purrcrypt_deps/`). Для Windows-only достаточно выполнить:

```cmd
cmake -S . -B build/windows -G Ninja -DCMAKE_BUILD_TYPE=Release -DPC_PYTHON=ON -DPC_SHARED=OFF -DPC_JNI=OFF -DPURRCRYPT_BUILD_TESTS=OFF -DPURRCRYPT_BUILD_EXAMPLES=OFF -DPython3_EXECUTABLE="C:/path/to/Python311/python.exe"
cmake --build build/windows
py -3.11 tests/smoke.py build/windows
```

Полная сборка Windows/Android: `build_native.cmd` (лог `logs/build.log`). Скрипт использует уже установленные инструменты, сверяет архивы и собирает четыре ABI, `.pyd` и диагностический APK. Для недостающих ABI нужен доступ к интернету: vcpkg закреплён на коммите `9eec002df1cd109f8f104cd966a763daf9751489`, версия OpenSSL — 3.6.5#2. Временные каталоги vcpkg могут занимать несколько ГБ. Запускайте из свежей распаковки. Если есть сохранённые архивы и заголовки для трёх дополнительных ABI, положите их в `purrcrypt_deps/android-arm`, `android-x64`, `android-x86` вместе с соответствующим `purrcrypt_deps/android-deps.txt` (манифест из сохранённой сборки); скрипт проверит контрольные суммы и пропустит скачивание.

Linux: стандартные OpenSSL 3 и zlib из системы, `cmake -S . -B build -DPC_PYTHON=ON`, затем `cmake --build build`.

## Проверка

- Windows x64: DLL и CPython 3.11.9 прошли практические тесты; четыре Android ABI собраны и проверены по ELF, ARM64 прошёл smoke-test на физическом устройстве. Остальные Android ABI не проверены исполнением.
- Linux x64: свежая сборка на Debian 13, C++/C ABI/CPython 3.13/JNI проверены. Другие дистрибутивы требуют проверки или локальной пересборки.
- Оригинал Rust — 22 теста, матрица PHP/Rust — 307, C++/PHP/Rust — 714. Протоколы находятся в `tests/`.
- Диагностический чат работал на PHP-хостинге и телефоне; актуальный Java/DEX был скомпилирован на Windows, повторный сетевой запуск после переименования не подтверждён. Мобильный экспорт лога может не сработать.

Это функциональные проверки библиотеки и примеров.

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

При запуске Windows-примера положите `purrcrypt.dll` рядом с `exchange.exe` или в каталог поиска DLL. Для статического `pc_core.lib` нужны `libcrypto.lib`, `zs.lib` и системные библиотеки `ws2_32 crypt32 advapi32 user32 bcrypt`; для Linux static — `-lcrypto -lz`. C API и C++ API — разные интерфейсы. `libpurrcrypt.so` экспортирует C ABI/JNI, а не публичные C++-символы.
