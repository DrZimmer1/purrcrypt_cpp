#include <purrcrypt.hpp>
#include <iostream>

/*--------------------------------------------------*/
// Две стороны обмениваются только публичными ключами и зашифрованными сообщениями.
int main()
{
    const auto client = purrcrypt::generate_key_pair();
    const auto server = purrcrypt::generate_key_pair();

    const auto request = purrcrypt::encrypt("Hello, world!", server.public_key);
    const auto received = purrcrypt::decrypt(request, server.private_key);

    const auto response = purrcrypt::encrypt(received, client.public_key, purrcrypt::dialect::dog);
    std::cout << purrcrypt::decrypt(response, client.private_key) << '\n';
}
