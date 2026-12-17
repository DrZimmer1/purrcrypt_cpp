#include "purrcrypt_c.h"
#include <stdio.h>
#include <string.h>

/*--------------------------------------------------*/
// Пример C ABI: выделение и освобождение буферов выполняет библиотека.
int main(void)
{
    const char message[] = "Hello, world!";
    pc_buffer public_key = {0}, private_key = {0};
    pc_buffer packet = {0}, plaintext = {0};
    int status = pc_generate_keypair(&public_key, &private_key);
    if (!status) {
        status = pc_run(PC_ENCRYPT, message, strlen(message), public_key.data,
                        public_key.size, PC_CAT, &packet);
    }
    if (!status) {
        status = pc_run(PC_DECRYPT, packet.data, packet.size, private_key.data,
                        private_key.size, PC_CAT, &plaintext);
    }
    if (status) {
        fprintf(stderr, "%s\n", pc_last_error());
    } else {
        fwrite(plaintext.data, 1, plaintext.size, stdout);
        putchar('\n');
    }
    pc_free(&plaintext);
    pc_free(&packet);
    pc_free(&private_key);
    pc_free(&public_key);
    return status ? 1 : 0;
}
