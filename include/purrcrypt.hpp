#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>

namespace purrcrypt {

enum class dialect { cat, dog };

struct key_pair {
    std::string public_key;
    std::string private_key;
};

class error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

inline constexpr std::size_t default_max_plaintext = 1024 * 1024;
inline constexpr std::size_t default_max_ciphertext = 32 * 1024 * 1024;

key_pair generate_key_pair();
std::string public_from_private(std::string_view private_key);
std::string encrypt(std::string_view plaintext, std::string_view public_key,
                    dialect mode = dialect::cat,
                    std::size_t max_plaintext = default_max_plaintext);
std::string decrypt(std::string_view ciphertext, std::string_view private_key,
                    std::size_t max_plaintext = default_max_plaintext,
                    std::size_t max_ciphertext = default_max_ciphertext);
std::string encode_animal(std::string_view data, dialect mode = dialect::cat);
std::string decode_animal(std::string_view content);

} // Пространство имён purrcrypt
