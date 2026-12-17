# PurrCrypt C++

[English](README.en.md) | [Заметки о переносе](docs/PORTING.ru.md)

Независимый порт [PurrCrypt](https://github.com/vxfemboy/purrcrypt) на C++17. Можно подключать к проекту как статическую библиотеку. Ключи и шифротексты совместимы с исходным Rust и PHP-портом, в пределах описанных ниже ограничений.

Версия 0.2.0, MIT. Собственные имена C++ и Java приведены к `snake_case`; формат пакетов и C ABI, Python API, приватные JNI-экспорты сохранены.

## Языки и готовые библиотеки

| Язык | Интерфейс | Готовые файлы |
|---|---|---|
| C++17 | C++ API | Windows `pc_core.lib`, Linux `libpc_core.a`, исходники и `purrcrypt.hpp` |
| C | C ABI | Windows x64 `purrcrypt.dll` + `purrcrypt.lib`, Linux x64 `libpurrcrypt.so`, Android `.so` |
| Python | CPython | Windows x64 3.11 `.pyd`, Linux x64 3.13 `purrcrypt.so` |
| Java / Kotlin | JNI | Android API 26+, ARM64/ARM32/x86/x86_64 `.so` + JAR; Linux x64 JNI |
| C#, Delphi, другие FFI | C ABI | Те же DLL/SO; отдельных языковых обёрток и тестов нет |

[Готовые сборки и зависимости](https://github.com/DrZimmer1/purrcrypt_cpp/releases) · [Инструкции](docs/NATIVE.ru.md) · [PHP-порт](https://github.com/DrZimmer1/purrcrypt_php)

## Проблематика

Rust — отличный инструмент, но отдельный Rust-бинарник не всегда удобно встраивать в реальный клиент-серверный проект. Хотелось использовать криптографический формат PurrCrypt с забавным Cat/Dog-представлением шифротекста и на PHP-сервере, и на Android, и из Python или нативного приложения. Поэтому появилось независимое C++17-ядро с C ABI и тонкими обёртками. Оно проверено совместно с оригиналом Rust, PHP и на физическом Android-устройстве. Криптографические примитивы предоставляет OpenSSL. Порт не является готовым защищённым протоколом связи: аутентификация, хранение ключей и защита сетевого обмена остаются задачами приложения.

## Сборка

Нужны компилятор C++17, CMake 3.18+, OpenSSL 3.x (libcrypto, с поддержкой secp256k1) и zlib. Rust и PHP нужны только для перекрёстных тестов.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

На Linux получатся `libpc_core.a`, `libpurrcrypt.so`, `purrcrypt_exchange` и `purrcrypt_bridge`. Последний — тестовый адаптер, не часть публичного API. Чтобы собрать только библиотеку, передайте `-DPURRCRYPT_BUILD_TESTS=OFF`.

Для подключения из другого CMake-проекта:

```cmake
add_subdirectory(purrcrypt_cpp)
target_link_libraries(my_app PRIVATE pc_core)
```

## Пример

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

Для собачьего диалекта передайте третьим аргументом `purrcrypt::dialect::dog`. При расшифровке выбор диалекта не нужен. Ключи — обычные строки Base64, в том же формате, что `.pub` и `.key` исходного PurrCrypt. `public_from_private` восстанавливает публичный ключ по приватному.

`std::string` здесь используется как контейнер байтов, а не только текста. Нулевые байты и Unicode не требуют отдельного режима. Не передавайте бинарные данные через указатель без длины: используйте `std::string_view(ptr, size)`.


Пример двустороннего обмена находится в `examples/exchange.cpp`; сборка примера отключается через `-DPURRCRYPT_BUILD_EXAMPLES=OFF`.

## API

| Функция | Назначение |
|---|---|
| `generate_key_pair()` | Создать пару ключей (`public_key`, `private_key`) |
| `public_from_private(private_key)` | Получить публичный ключ |
| `encrypt(plaintext, public_key, dialect, max_plaintext)` | Зашифровать байты |
| `decrypt(ciphertext, private_key, max_plaintext, max_ciphertext)` | Проверить тег, расшифровать и распаковать |
| `encode_animal(data, dialect)` | Кодировать байты без шифрования |
| `decode_animal(content)` | Декодировать байты без шифрования |

Ошибки формата и криптографических операций передаются через `purrcrypt::error`. Ошибки выделения памяти и другие системные исключения C++ также возможны. По умолчанию лимит сообщения — 1 МБ (1 048 576 байт), шифротекста при расшифровке — 32 МБ (33 554 432 байта). Не выставляйте большие лимиты на непроверенных входящих запросах. Отдельные функции AnimalCipher работают без этих лимитов.

## Формат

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

Для каждого пакета генерируется новый временный ключ. Salt: `purrcrypt-salt`. AAD пустой. Nonce не передаётся. При декодировании принимаются канонические слова Cat/Dog; некоторые нестандартные варианты, которые Rust пропускает, отклоняются.

## Проверка совместимости

Соберите оригинальный PurrCrypt на коммите `88c7e96eb9e5262952db71aa027ad4393794b2eb` и возьмите PHP-порт v0.3.0. Затем:

```sh
python3 tests/cross_test.py /path/to/purr /path/to/php/tests/bridge.php build/purrcrypt_bridge
```

Тест создаёт ключи всех трёх реализаций и ключ со скаляром 1, проверяет оба диалекта, пустые и бинарные сообщения, неправильные ключи, повреждение GCM-тега, лимит распаковки. Сравнение данных побайтовое. `tests/cross-results.json` содержит результат повторного локального прогона после переименования; `tests/upstream-Cargo.lock` фиксирует зависимости эталона.

## Android и Python

Готовые бинарники и сборочные зависимости публикуются отдельными вложениями. Windows: CPython 3.11 x64, MSVC Runtime; Linux: CPython 3.13 x64, системные OpenSSL и zlib; Android: API 26+, четыре ABI. См. [NATIVE.ru.md](docs/NATIVE.ru.md).

## Безопасность

PurrCrypt не удостоверяет личность отправителя, не защищает от повторных запросов и не заменяет HTTPS. Используйте проверенные публичные ключи. Приватные ключи нельзя записывать в логи. Сжатие до шифрования может раскрывать сведения через длину сообщения, если смешивать секреты с контролируемым атакующим вводом. Не используйте такую комбинацию в сетевом протоколе. Временные ключевые материалы очищаются в ядре, но строки ключей и открытых сообщений, переданные вызывающему коду, остаются его ответственностью.

MIT, см. [LICENSE](LICENSE). Сохранено уведомление оригинального PurrCrypt, Copyright (c) 2025 sad. Порт не является официальным релизом оригинала; сведения об авторах — в [AUTHORS.md](AUTHORS.md).

## Примеры запуска и ответов

- `examples/exchange.cpp` — C++ API, `./build/purrcrypt_exchange`.
- `examples/exchange.c` — C ABI для DLL/SO, команды в [NATIVE.ru.md](docs/NATIVE.ru.md).
- `examples/python_exchange.py` — CPython; положите модуль рядом или задайте `PYTHONPATH`. Печатает настоящий случайный шифротекст и `Hello, world!` для каждого диалекта.
- `examples/JavaExchange.java` — JNI на обычной JVM/Linux; Android подключает ту же обёртку.
- `examples/android-chat/` — тестовый Android-клиент с Windows-сборщиком, веб-часть в PHP-порте.

Ожидаемая строка открытого текста: [examples/output.txt](examples/output.txt). Эталонные пакеты: [tests/rust-vectors.json](tests/rust-vectors.json). Ключ из этого файла только для тестов.

## Лицензия, поддержка

Порт: Copyright (c) 2026 DrZimmer. MIT разрешает закрытые и коммерческие проекты без раскрытия их исходников при сохранении уведомлений и текста лицензии. По вопросам интеграции и доработки: DrZimmer@yandex.ru, [Telegram](https://t.me/DrZimmer). Лицензии OpenSSL, zlib и LLVM/NDK действуют отдельно; они приложены к бинарным архивам.

## Структура проекта

`include/` — интерфейсы; `src/` — ядро и C ABI; `bindings/` — CPython/JNI; `examples/` — готовые примеры и Android-чат; `tests/` — адаптеры и проверки; `docs/` — перенос и сборка. Бинарные вложения находятся в Releases.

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

**Корень**

- `.gitignore` — Исключения Git для локальных файлов и результатов сборки.
- `AUTHORS.md` — Сведения об авторах оригинала и порта.
- `CHANGELOG.md` — История изменений.
- `CMakeLists.txt` — Цели C++ static, C ABI, Python, JNI и тесты.
- `LICENSE` — MIT и уведомления об авторских правах.
- `README.en.md` — Документация на английском.
- `README.md` — Основная документация на русском.
- `SECURITY.md` — Ограничения безопасности и канал для сообщений об уязвимостях.
- `build_native.cmd` — Windows-точка запуска сборщика.
- `build_native.py` — Сборка Windows/Android и тестового APK.

**bindings/java/**

- `consumer-rules.pro` — Правила сохранения JNI-имён для R8.

**bindings/java/org/purrcrypt/**

- `PurrCrypt.java` — Java API, загрузка SO и передача байтов в JNI.

**bindings/**

- `jni.cpp` — Тонкая JNI-обёртка над C++-ядром.
- `python.cpp` — Расширение CPython без сторонних Python-пакетов.

**docs/**

- `NATIVE.en.md` — Сборки, ABI и подключение на английском.
- `NATIVE.ru.md` — Сборки, ABI и подключение на русском.
- `PORTING.en.md` — Технические детали переноса на английский.
- `PORTING.ru.md` — Технические детали переноса на русский.

**examples/**

- `JavaExchange.java` — Минимальный пример JNI на JVM.
- `exchange.c` — Пример вызова C ABI с освобождением буферов.
- `exchange.cpp` — Двусторонний обмен через C++ API.
- `output.txt` — Ожидаемый открытый текст примеров.
- `python_exchange.py` — Пример CPython для Cat и Dog.

**examples/android-chat/**

- `AUTHORS.md` — Сведения об авторах оригинала и порта.
- `AndroidManifest.xml` — Манифест соответствующего тестового Android-приложения.
- `README.en.md` — Документация на английском.
- `README.md` — Основная документация на русском.
- `build_chat.cmd` — Запуск Windows-сборщика чата.
- `build_chat.py` — Компиляция Java, DEX, упаковка и тестовая подпись.
- `native.sha256` — Хеши финальных SO и Java-обёртки.

**examples/android-chat/licenses/**

- `LLVM-toolchain.txt` — Уведомления лицензий Android NDK toolchain.
- `LLVM.txt` — Уведомления лицензий LLVM/NDK.
- `OpenSSL-android.txt` — Лицензия OpenSSL в Android-поставке.
- `PurrCrypt.txt` — Копия лицензии порта для демонстрации.

**examples/android-chat/src/org/purrcrypt/**

- `PurrCrypt.java` — Java API, загрузка SO и передача байтов в JNI.

**examples/android-chat/src/org/purrcrypt/chat/**

- `ChatActivity.java` — Экран сопряжения, чат и HTTP-клиент.

**include/**

- `purrcrypt.hpp` — Публичный C++17 API.
- `purrcrypt_c.h` — Стабильный C ABI для DLL/SO и FFI.

**src/**

- `purrcrypt.cpp` — Криптографическое ядро и AnimalCipher.
- `purrcrypt_c.cpp` — Реализация C ABI и управление памятью.

**tests/**

- `AndroidManifest.xml` — Манифест соответствующего тестового Android-приложения.
- `SmokeActivity.java` — Экран автономных тестов Android.
- `SmokeChecks.java` — Тесты JNI, включая Rust-векторы.
- `SmokeInstrumentation.java` — Запуск тех же тестов через ADB instrumentation.
- `bridge.cpp` — Консольный адаптер C++ для перекрёстных тестов.
- `cross-results.json` — Фактический локальный результат перекрёстных тестов.
- `cross_test.py` — Сравнение результатов с оригинальным Rust.
- `dll_smoke.py` — Проверки C ABI через ctypes (DLL или SO).
- `rust-vectors.json` — Эталонные Rust-пакеты, открытый тестовый ключ и исходные байты.
- `smoke.py` — Тесты CPython с эталонными пакетами.
- `upstream-Cargo.lock` — Версии зависимостей оригинала для воспроизводимых тестов.
