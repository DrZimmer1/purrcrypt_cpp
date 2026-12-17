#include "purrcrypt.hpp"
#include <fstream>
#include <iostream>
#include <iterator>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <cstdio>
#endif

// Адаптер для перекрёстных тестов: бинарный ввод из файла, вывод в stdout.
std::string read_file(const char* path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) throw purrcrypt::error("Cannot read file");
    return {std::istreambuf_iterator<char>(input), {}};
}

/*--------------------------------------------------*/
// Доступны те же операции, что и в PHP bridge.php.
int main(int argc, char** argv)
{
    using namespace purrcrypt;
#ifdef _WIN32
    // Иначе CRT преобразует LF в CRLF даже для бинарного вывода.
    if (_setmode(_fileno(stdout), _O_BINARY) == -1) {
        return 1;
    }
#endif
    try {
        const std::string command = argc > 1 ? argv[1] : "";
        const auto dialect = [](std::string_view name) {
            if (name == "cat") return dialect::cat;
            if (name == "dog") return dialect::dog;
            throw error("Invalid dialect");
        };
        if (command == "gen" && argc == 2) {
            const auto keys = generate_key_pair();
            std::cout << "{\"public\":\"" << keys.public_key << "\",\"private\":\"" << keys.private_key << "\"}";
        } else if (command == "public" && argc == 3) {
            std::cout << public_from_private(read_file(argv[2]));
        } else if (command == "encrypt" && argc == 5) {
            std::cout << encrypt(read_file(argv[3]), read_file(argv[2]), dialect(argv[4]));
        } else if (command == "decrypt" && (argc == 4 || argc == 5)) {
            std::cout << decrypt(read_file(argv[3]), read_file(argv[2]), argc == 5 ? std::stoull(argv[4]) : default_max_plaintext);
        } else if (command == "encode" && argc == 4) {
            std::cout << encode_animal(read_file(argv[2]), dialect(argv[3]));
        } else if (command == "decode" && argc == 3) {
            std::cout << decode_animal(read_file(argv[2]));
        } else {
            throw error("Invalid command or arguments");
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
