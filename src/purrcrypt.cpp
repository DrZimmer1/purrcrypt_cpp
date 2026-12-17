#include "purrcrypt.hpp"

#include <openssl/bn.h>
#include <openssl/core_names.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/kdf.h>
#include <openssl/x509.h>
#include <zlib.h>

#include <algorithm>
#include <array>
#include <climits>
#include <memory>
#include <unordered_map>

namespace purrcrypt {
namespace {

constexpr std::size_t scalar_bytes = 32;
constexpr std::size_t point_bytes = 33;
constexpr std::size_t tag_bytes = 16;
constexpr std::size_t nonce_bytes = 12;
constexpr char salt[] = "purrcrypt-salt";

using key_handle = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
using key_context = std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)>;
using cipher_context = std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>;
using big_number = std::unique_ptr<BIGNUM, decltype(&BN_clear_free)>;

// Секреты промежуточных вычислений очищаются и при выходе по исключению.
template<std::size_t size>
struct secret_bytes {
    std::array<unsigned char, size> bytes{};
    ~secret_bytes() { OPENSSL_cleanse(bytes.data(), bytes.size()); }
    secret_bytes() = default;
    secret_bytes(const secret_bytes&) = delete;
    secret_bytes& operator=(const secret_bytes&) = delete;
};

/*--------------------------------------------------*/
// Проверяет результат OpenSSL, не выводя содержимое ключей или пакета.
void require(bool condition, const char* message)
{
    if (!condition) {
        throw error(message);
    }
}

/*--------------------------------------------------*/
// EVP и zlib принимают длины ограниченной разрядности.
int checked_size(std::size_t size)
{
    require(size <= static_cast<std::size_t>(INT_MAX - 64), "Input too large");
    return static_cast<int>(size);
}

/*--------------------------------------------------*/
// Беззнаковое представление байтов, в том числе значений 128–255.
const unsigned char* bytes(std::string_view value)
{
    return reinterpret_cast<const unsigned char*>(value.data());
}

/*--------------------------------------------------*/
// Удаляет пробельные символы вокруг ключа, прочитанного из файла.
std::string_view trim(std::string_view value)
{
    constexpr std::string_view spaces = " \t\r\n\v\f";
    const auto first = value.find_first_not_of(spaces);
    if (first == std::string_view::npos) {
        return {};
    }
    return value.substr(first, value.find_last_not_of(spaces) - first + 1);
}

/*--------------------------------------------------*/
// Стандартный Base64 с padding, без переводов строк.
std::string base64_encode(std::string_view data)
{
    if (data.empty()) {
        return {};
    }
    require(data.size() <= static_cast<std::size_t>(INT_MAX / 4 * 3 - 3), "Base64 input too large");
    std::string output(4 * ((data.size() + 2) / 3) + 1, '\0');
    const int length = EVP_EncodeBlock(reinterpret_cast<unsigned char*>(output.data()), bytes(data), checked_size(data.size()));
    require(length >= 0, "Base64 encoding failed");
    output.resize(static_cast<std::size_t>(length));
    return output;
}

/*--------------------------------------------------*/
// Повторное кодирование отсекает неканонический padding и лишние символы.
std::string base64_decode(std::string_view data)
{
    if (data.empty()) {
        return {};
    }
    require(data.size() % 4 == 0, "Invalid Base64 length");
    checked_size(data.size());
    std::string output(data.size() / 4 * 3, '\0');
    int length = EVP_DecodeBlock(reinterpret_cast<unsigned char*>(output.data()), bytes(data), checked_size(data.size()));
    require(length >= 0, "Invalid Base64");
    length -= data.back() == '=' ? 1 : 0;
    length -= data[data.size() - 2] == '=' ? 1 : 0;
    require(length >= 0, "Invalid Base64 padding");
    output.resize(static_cast<std::size_t>(length));
    require(base64_encode(output) == data, "Invalid canonical Base64");
    return output;
}

/*--------------------------------------------------*/
// Генерирует ключ через провайдер OpenSSL 3, без собственной арифметики EC.
key_handle generate_ec_key()
{
    key_handle key(EVP_PKEY_Q_keygen(nullptr, nullptr, "EC", "secp256k1"), EVP_PKEY_free);
    require(static_cast<bool>(key), "EC key generation failed");
    return key;
}

/*--------------------------------------------------*/
// Получает сжатую точку SEC1. Формат по умолчанию у OpenSSL может отличаться.
std::string public_point(EVP_PKEY* key)
{
    require(EVP_PKEY_set_utf8_string_param(key, OSSL_PKEY_PARAM_EC_POINT_CONVERSION_FORMAT, "compressed") == 1,
            "Cannot set point format");
    std::array<unsigned char, point_bytes> point{};
    std::size_t length = 0;
    require(EVP_PKEY_get_octet_string_param(key, OSSL_PKEY_PARAM_PUB_KEY, point.data(), point.size(), &length) == 1
            && length == point.size(), "Public point export failed");
    return {reinterpret_cast<const char*>(point.data()), point.size()};
}

/*--------------------------------------------------*/
// Оборачивает SEC1 в SubjectPublicKeyInfo: id-ecPublicKey + OID secp256k1.
key_handle import_point(std::string_view point)
{
    require((point.size() == 33 && (point[0] == 2 || point[0] == 3)) ||
            (point.size() == 65 && point[0] == 4), "Invalid SEC1 point");
    constexpr unsigned char algorithm[] = {0x30,0x10,0x06,0x07,0x2a,0x86,0x48,0xce,0x3d,0x02,0x01,0x06,0x05,0x2b,0x81,0x04,0x00,0x0a};
    std::string der;
    der += '\x30';
    der += static_cast<char>(sizeof(algorithm) + 3 + point.size());
    der.append(reinterpret_cast<const char*>(algorithm), sizeof(algorithm));
    der += '\x03';
    der += static_cast<char>(point.size() + 1);
    der += '\0';
    der += point;
    const auto* cursor = bytes(der);
    key_handle key(d2i_PUBKEY(nullptr, &cursor, static_cast<long>(der.size())), EVP_PKEY_free);
    require(static_cast<bool>(key), "Invalid public point");
    key_context context(EVP_PKEY_CTX_new_from_pkey(nullptr, key.get(), nullptr), EVP_PKEY_CTX_free);
    require(context && EVP_PKEY_public_check(context.get()) == 1, "Invalid public point");
    return key;
}

/*--------------------------------------------------*/
// RFC 5915: DER-структура без публичной точки. OpenSSL вычисляет Q = dG.
key_handle import_private(std::string_view encoded)
{
    auto scalar = base64_decode(trim(encoded));
    struct scalar_wiper { std::string& data; ~scalar_wiper() { OPENSSL_cleanse(data.data(), data.size()); } } wipe{scalar};
    require(scalar.size() == scalar_bytes, "Invalid private scalar length");
    secret_bytes<48> der;
    constexpr unsigned char header[] = {0x30,0x2e,0x02,0x01,0x01,0x04,0x20};
    constexpr unsigned char curve[] = {0xa0,0x07,0x06,0x05,0x2b,0x81,0x04,0x00,0x0a};
    std::copy(std::begin(header), std::end(header), der.bytes.begin());
    std::copy(bytes(scalar), bytes(scalar) + scalar.size(), der.bytes.begin() + sizeof(header));
    std::copy(std::begin(curve), std::end(curve), der.bytes.begin() + sizeof(header) + scalar_bytes);
    const unsigned char* cursor = der.bytes.data();
    static_assert(std::tuple_size<decltype(der.bytes)>::value <= LONG_MAX, "DER length does not fit in long");
    key_handle key(d2i_AutoPrivateKey(nullptr, &cursor, static_cast<long>(der.bytes.size())), EVP_PKEY_free);
    require(static_cast<bool>(key), "Private key import failed");
    key_context context(EVP_PKEY_CTX_new_from_pkey(nullptr, key.get(), nullptr), EVP_PKEY_CTX_free);
    require(context && EVP_PKEY_private_check(context.get()) == 1 && EVP_PKEY_pairwise_check(context.get()) == 1,
            "Invalid private scalar");
    return key;
}

/*--------------------------------------------------*/
// HKDF Extract+Expand. Один общий секрет, два разных info из keys.rs.
void hkdf(secret_bytes<scalar_bytes>& shared, const char* info, unsigned char* output, std::size_t length)
{
    using kdf_handle = std::unique_ptr<EVP_KDF, decltype(&EVP_KDF_free)>;
    using kdf_context = std::unique_ptr<EVP_KDF_CTX, decltype(&EVP_KDF_CTX_free)>;
    kdf_handle kdf(EVP_KDF_fetch(nullptr, "HKDF", nullptr), EVP_KDF_free);
    require(static_cast<bool>(kdf), "HKDF unavailable");
    kdf_context context(EVP_KDF_CTX_new(kdf.get()), EVP_KDF_CTX_free);
    char digest[] = "SHA256";
    char mode[] = "EXTRACT_AND_EXPAND";
    OSSL_PARAM params[] = {
        OSSL_PARAM_construct_utf8_string(OSSL_KDF_PARAM_DIGEST, digest, 0),
        OSSL_PARAM_construct_utf8_string(OSSL_KDF_PARAM_MODE, mode, 0),
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_KEY, shared.bytes.data(), shared.bytes.size()),
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_SALT, const_cast<char*>(salt), sizeof(salt) - 1),
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_INFO, const_cast<char*>(info), std::char_traits<char>::length(info)),
        OSSL_PARAM_construct_end()
    };
    require(context && EVP_KDF_derive(context.get(), output, length, params) == 1, "HKDF failed");
}

/*--------------------------------------------------*/
// ECDH возвращает 32 байта X, а не закодированную точку SEC1.
void derive(EVP_PKEY* local, EVP_PKEY* peer, secret_bytes<scalar_bytes>& aes, secret_bytes<nonce_bytes>& nonce)
{
    key_context context(EVP_PKEY_CTX_new_from_pkey(nullptr, local, nullptr), EVP_PKEY_CTX_free);
    secret_bytes<scalar_bytes> shared;
    std::size_t length = shared.bytes.size();
    require(context && EVP_PKEY_derive_init(context.get()) == 1 && EVP_PKEY_derive_set_peer(context.get(), peer) == 1
            && EVP_PKEY_derive(context.get(), shared.bytes.data(), &length) == 1 && length == shared.bytes.size(),
            "ECDH failed");
    hkdf(shared, "encryption key", aes.bytes.data(), aes.bytes.size());
    hkdf(shared, "nonce", nonce.bytes.data(), nonce.bytes.size());
}

/*--------------------------------------------------*/
// Формирует ciphertext || tag, как aes_gcm в Rust.
std::string seal(std::string_view data, secret_bytes<scalar_bytes>& aes, secret_bytes<nonce_bytes>& nonce)
{
    checked_size(data.size());
    cipher_context context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    require(context && EVP_EncryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, aes.bytes.data(), nonce.bytes.data()) == 1,
            "AES initialization failed");
    std::string result(data.size() + tag_bytes + 16, '\0');
    auto* output = reinterpret_cast<unsigned char*>(result.data());
    int count = 0, tail = 0;
    require(EVP_EncryptUpdate(context.get(), output, &count, bytes(data), checked_size(data.size())) == 1 &&
            EVP_EncryptFinal_ex(context.get(), output + count, &tail) == 1 &&
            EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_GET_TAG, tag_bytes, output + count + tail) == 1,
            "Encryption failed");
    result.resize(static_cast<std::size_t>(count + tail) + tag_bytes);
    return result;
}

/*--------------------------------------------------*/
// Не возвращает незаверенные данные: GCM проверяет тег в Final.
std::string open(std::string_view packet, secret_bytes<scalar_bytes>& aes, secret_bytes<nonce_bytes>& nonce)
{
    require(packet.size() >= tag_bytes, "Missing GCM tag");
    const auto data = packet.substr(0, packet.size() - tag_bytes);
    const auto tag = packet.substr(data.size());
    checked_size(data.size());
    cipher_context context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    require(context && EVP_DecryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, aes.bytes.data(), nonce.bytes.data()) == 1,
            "AES initialization failed");
    std::string result(data.size() + 16, '\0');
    auto* output = reinterpret_cast<unsigned char*>(result.data());
    int count = 0, tail = 0;
    require(EVP_DecryptUpdate(context.get(), output, &count, bytes(data), checked_size(data.size())) == 1 &&
            EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_TAG, tag_bytes, const_cast<char*>(tag.data())) == 1,
            "Decryption failed");
    if (EVP_DecryptFinal_ex(context.get(), output + count, &tail) != 1) {
        OPENSSL_cleanse(result.data(), result.size());
        throw error("Authentication failed");
    }
    result.resize(static_cast<std::size_t>(count + tail));
    return result;
}

/*--------------------------------------------------*/
// compress2 выдаёт именно zlib-контейнер, не gzip и не raw DEFLATE.
std::string compress_data(std::string_view data)
{
    const auto size = static_cast<uLong>(checked_size(data.size()));
    uLongf length = compressBound(size);
    std::string result(length, '\0');
    require(compress2(reinterpret_cast<Bytef*>(result.data()), &length, bytes(data), size, 6) == Z_OK,
            "Compression failed");
    result.resize(length);
    return result;
}

/*--------------------------------------------------*/
// Распаковывает порциями и проверяет лимит до добавления очередного блока.
std::string decompress_data(std::string_view data, std::size_t limit)
{
    z_stream stream{};
    require(inflateInit(&stream) == Z_OK, "Zlib initialization failed");
    struct inflate_guard { z_stream& stream; ~inflate_guard() { inflateEnd(&stream); } } guard{stream};
    stream.next_in = const_cast<Bytef*>(bytes(data));
    stream.avail_in = static_cast<uInt>(checked_size(data.size()));
    std::array<unsigned char, 16384> buffer{};
    std::string result;
    int status;
    do {
        stream.next_out = buffer.data();
        stream.avail_out = static_cast<uInt>(buffer.size());
        status = inflate(&stream, Z_NO_FLUSH);
        require(status == Z_OK || status == Z_STREAM_END, "Invalid zlib stream");
        const auto count = buffer.size() - stream.avail_out;
        require(count <= limit - result.size(), "Plaintext exceeds configured limit");
        result.append(reinterpret_cast<const char*>(buffer.data()), count);
    } while (status != Z_STREAM_END);
    return result;
}

/*--------------------------------------------------*/
// Таблицы строятся один раз; инициализация local static потокобезопасна в C++17.
struct animal_tables {
    std::array<std::array<std::array<std::string, 64>, 4>, 2> encode;
    std::array<std::unordered_map<std::string, unsigned>, 4> decode;

    animal_tables()
    {
        constexpr std::string_view patterns[2][4] = {{"mew", "pur", "nya", "meow"}, {"wof", "bark", "arf", "yip"}};
        for (std::size_t dialect = 0; dialect < 2; ++dialect) {
            for (std::size_t position = 0; position < 4; ++position) {
                const auto letters = patterns[dialect][position];
                for (unsigned value = 0; value < 64; ++value) {
                    auto& word = encode[dialect][position][value];
                    word.append((value >> 4) + 1, letters[0]);
                    word.append(((value >> 2) & 3) + 1, letters[1]);
                    if (letters.size() == 4) {
                        word.append(((value >> 1) & 1) + 1, letters[2]);
                        word.append((value & 1) + 1, letters[3]);
                    } else {
                        word.append((value & 3) + 1, letters[2]);
                    }
                    decode[position].emplace(word, value);
                }
            }
        }
    }
};

/*--------------------------------------------------*/
// Общие таблицы используются и для Cat, и для Dog.
const animal_tables& tables()
{
    static const animal_tables value;
    return value;
}

} // Пространство имён

/*--------------------------------------------------*/
// Возвращает ключи в Base64, приватный скаляр всегда занимает 32 байта.
key_pair generate_key_pair()
{
    auto key = generate_ec_key();
    BIGNUM* raw = nullptr;
    const int status = EVP_PKEY_get_bn_param(key.get(), OSSL_PKEY_PARAM_PRIV_KEY, &raw);
    big_number scalar(raw, BN_clear_free);
    require(status == 1 && scalar, "Private scalar export failed");
    secret_bytes<scalar_bytes> data;
    static_assert(scalar_bytes <= INT_MAX, "Scalar length does not fit in int");
    require(BN_bn2binpad(scalar.get(), data.bytes.data(), static_cast<int>(data.bytes.size())) == scalar_bytes, "Invalid private scalar");
    return {base64_encode(public_point(key.get())), base64_encode({reinterpret_cast<const char*>(data.bytes.data()), data.bytes.size()})};
}

/*--------------------------------------------------*/
// Восстанавливает публичный ключ из исходного .key.
std::string public_from_private(std::string_view private_key)
{
    auto key = import_private(private_key);
    return base64_encode(public_point(key.get()));
}

/*--------------------------------------------------*/
// На каждые данные создаётся новая временная пара ключей.
std::string encrypt(std::string_view plaintext, std::string_view public_key, dialect mode, std::size_t max_plaintext)
{
    require(max_plaintext > 0 && plaintext.size() <= max_plaintext, "Plaintext exceeds configured limit");
    auto recipient = import_point(base64_decode(trim(public_key)));
    auto ephemeral = generate_ec_key();
    secret_bytes<scalar_bytes> aes;
    secret_bytes<nonce_bytes> nonce;
    derive(ephemeral.get(), recipient.get(), aes, nonce);
    auto packet = public_point(ephemeral.get()) + seal(compress_data(plaintext), aes, nonce);
    return encode_animal(base64_encode(packet), mode);
}

/*--------------------------------------------------*/
// Сначала проверяет целостность пакета по тегу GCM, затем распаковывает данные.
std::string decrypt(std::string_view ciphertext, std::string_view private_key, std::size_t max_plaintext, std::size_t max_ciphertext)
{
    require(max_plaintext > 0 && max_ciphertext > 0 && ciphertext.size() <= max_ciphertext, "Invalid size limit or ciphertext too large");
    const auto packet = base64_decode(decode_animal(ciphertext));
    require(packet.size() >= point_bytes + tag_bytes, "Invalid encrypted packet");
    auto ephemeral = import_point(std::string_view(packet).substr(0, point_bytes));
    auto recipient = import_private(private_key);
    secret_bytes<scalar_bytes> aes;
    secret_bytes<nonce_bytes> nonce;
    derive(recipient.get(), ephemeral.get(), aes, nonce);
    return decompress_data(open(std::string_view(packet).substr(point_bytes), aes, nonce), max_plaintext);
}

/*--------------------------------------------------*/
// Кодирование совпадает с оригиналом, включая пробел в конце и хвосты 5/6/5, 4/4.
std::string encode_animal(std::string_view data, dialect mode)
{
    require(mode == dialect::cat || mode == dialect::dog, "Invalid dialect");
    const auto& words = tables().encode[mode == dialect::cat ? 0 : 1];
    std::string result;
    auto append = [&](std::size_t position, unsigned value) {
        result += words[position][value];
        result += ' ';
    };
    auto input = bytes(data);
    std::size_t offset = 0;
    for (; data.size() - offset >= 3; offset += 3) {
        const unsigned packed = (unsigned(input[offset]) << 16) | (unsigned(input[offset + 1]) << 8) | input[offset + 2];
        append(0, packed >> 18);
        append(1, (packed >> 12) & 63);
        append(2, (packed >> 6) & 63);
        append(3, packed & 63);
    }
    if (data.size() - offset == 2) {
        const unsigned packed = (unsigned(input[offset]) << 8) | input[offset + 1];
        append(0, packed >> 11);
        append(1, (packed >> 5) & 63);
        append(2, packed & 31);
    } else if (data.size() - offset == 1) {
        append(0, input[offset] >> 4);
        append(1, input[offset] & 15);
    }
    return result;
}

/*--------------------------------------------------*/
// Декодирует канонические слова обоих диалектов; произвольные вариации Rust не принимаются.
std::string decode_animal(std::string_view content)
{
    const auto last = content.find_last_not_of(" \t\r\n\v\f");
    if (last == std::string_view::npos) {
        return {};
    }
    content = content.substr(0, last + 1);
    const auto& words = tables().decode;
    std::array<unsigned, 4> values{};
    std::size_t position = 0, offset = 0;
    std::string result;
    auto append = [&](unsigned value) { result += static_cast<char>(value & 255); };
    while (offset < content.size()) {
        auto end = content.find(' ', offset);
        if (end == std::string_view::npos) {
            end = content.size();
        }
        require(end - offset >= 3 && end - offset <= 12, "Invalid animal word");
        const auto found = words[position].find(std::string(content.substr(offset, end - offset)));
        require(found != words[position].end(), "Invalid animal word or position");
        values[position++] = found->second;
        if (position == 4) {
            const unsigned packed = (values[0] << 18) | (values[1] << 12) | (values[2] << 6) | values[3];
            append(packed >> 16);
            append(packed >> 8);
            append(packed);
            position = 0;
        }
        offset = end + 1;
    }
    if (position == 3 && values[0] <= 31 && values[2] <= 31) {
        const unsigned packed = (values[0] << 11) | (values[1] << 5) | values[2];
        append(packed >> 8);
        append(packed);
    } else if (position == 2 && values[0] <= 15 && values[1] <= 15) {
        append((values[0] << 4) | values[1]);
    } else {
        require(position == 0, "Invalid animal word tail");
    }
    return result;
}

} // Пространство имён purrcrypt
