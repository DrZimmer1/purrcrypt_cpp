#ifndef PURRCRYPT_C_H
#define PURRCRYPT_C_H

#include <stddef.h>

#if defined(_WIN32)
#  if defined(PURRCRYPT_EXPORTS)
#    define PC_API __declspec(dllexport)
#  else
#    define PC_API __declspec(dllimport)
#  endif
#else
#  define PC_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct pc_buffer {
    unsigned char* data;
    size_t size;
} pc_buffer;

enum pc_operation {
    PC_PUBLIC_FROM_PRIVATE = 1,
    PC_ENCRYPT = 2,
    PC_DECRYPT = 3,
    PC_ENCODE_ANIMAL = 4,
    PC_DECODE_ANIMAL = 5
};

enum pc_dialect { PC_CAT = 0, PC_DOG = 1 };

/* Выходные буферы должны быть нулевыми. Освобождение только через pc_free. */
PC_API int pc_generate_keypair(pc_buffer* public_key, pc_buffer* private_key);
PC_API int pc_run(int operation, const void* data, size_t size,
                  const void* key, size_t key_size, int dialect, pc_buffer* output);
PC_API void pc_free(pc_buffer* buffer);
/* Ошибка текущего потока; действительна до следующего вызова pc_run/pc_generate_keypair. */
PC_API const char* pc_last_error(void);

#ifdef __cplusplus
}
#endif
#endif
