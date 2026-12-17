#include "purrcrypt_c.h"
#include "purrcrypt.hpp"

#include <openssl/crypto.h>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace {
thread_local char last_error[256] = {};

/*--------------------------------------------------*/
// Не выпускает C++-исключения за границу C ABI.
template<class function_type>
int guarded(function_type function) noexcept
{
    last_error[0] = '\0';
    try {
        function();
        return 0;
    } catch (const std::exception& error) {
        std::snprintf(last_error, sizeof(last_error), "%s", error.what());
    } catch (...) {
        std::snprintf(last_error, sizeof(last_error), "Unknown native error");
    }
    return 1;
}

/*--------------------------------------------------*/
// Проверяет указатель и длину, сохраняя нулевые байты внутри данных.
std::string_view view(const void* data, std::size_t size)
{
    if (!data && size) throw std::invalid_argument("Null input");
    return {data ? static_cast<const char*>(data) : "", size};
}

/*--------------------------------------------------*/
// Буфер выделяет и освобождает одна и та же библиотека, в том числе на Windows.
void assign(pc_buffer* output, const std::string& value)
{
    if (!output || output->data || output->size) throw std::invalid_argument("Output must be empty");
    auto* memory = static_cast<unsigned char*>(OPENSSL_malloc(value.size() + 1));
    if (!memory) throw std::bad_alloc();
    std::memcpy(memory, value.data(), value.size());
    memory[value.size()] = 0;
    output->data = memory;
    output->size = value.size();
}
}

/*--------------------------------------------------*/
// Создаёт независимую ключевую пару; при ошибке не оставляет частичного результата.
int pc_generate_keypair(pc_buffer* public_key, pc_buffer* private_key)
{
    return guarded([&] {
        if (!public_key || !private_key || public_key == private_key ||
            public_key->data || public_key->size || private_key->data || private_key->size)
            throw std::invalid_argument("Outputs must be distinct and empty");
        auto keys = purrcrypt::generate_key_pair();
        assign(public_key, keys.public_key);
        try { assign(private_key, keys.private_key); }
        catch (...) { pc_free(public_key); throw; }
    });
}

/*--------------------------------------------------*/
// Выполняет одну операцию ядра с исходными лимитами шифрования.
int pc_run(int operation, const void* data, size_t size,
           const void* key, size_t key_size, int dialect, pc_buffer* output)
{
    return guarded([&] {
        if (!output || output->data || output->size) throw std::invalid_argument("Output must be empty");
        const auto input = view(data, size);
        const auto key_view = view(key, key_size);
        if (dialect != PC_CAT && dialect != PC_DOG) throw std::invalid_argument("Invalid dialect");
        const auto mode = dialect == PC_CAT ? purrcrypt::dialect::cat : purrcrypt::dialect::dog;
        std::string result;
        switch (operation) {
        case PC_PUBLIC_FROM_PRIVATE: result = purrcrypt::public_from_private(input); break;
        case PC_ENCRYPT: result = purrcrypt::encrypt(input, key_view, mode); break;
        case PC_DECRYPT: result = purrcrypt::decrypt(input, key_view); break;
        case PC_ENCODE_ANIMAL: result = purrcrypt::encode_animal(input, mode); break;
        case PC_DECODE_ANIMAL: result = purrcrypt::decode_animal(input); break;
        default: throw std::invalid_argument("Invalid operation");
        }
        assign(output, result);
    });
}

/*--------------------------------------------------*/
// Очищает возвращённый буфер и сбрасывает его поля.
void pc_free(pc_buffer* buffer)
{
    if (!buffer) return;
    if (buffer->data) OPENSSL_clear_free(buffer->data, buffer->size + 1);
    *buffer = {};
}

/*--------------------------------------------------*/
// Возвращает сообщение последней ошибки в текущем потоке.
const char* pc_last_error(void)
{
    return last_error;
}
