#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include "purrcrypt.hpp"

namespace {
/*--------------------------------------------------*/
// Переводит исключения ядра в исключения Python.
template<class function_type>
PyObject* guarded(function_type function) noexcept
{
    try { return function(); }
    catch (const std::bad_alloc&) { return PyErr_NoMemory(); }
    catch (const std::exception& error) { PyErr_SetString(PyExc_ValueError, error.what()); }
    catch (...) { PyErr_SetString(PyExc_RuntimeError, "Unknown native error"); }
    return nullptr;
}

/*--------------------------------------------------*/
// Принимает только два диалекта, без неявного выбора при опечатке.
purrcrypt::dialect parse_dialect(const char* dialect)
{
    const std::string_view value(dialect);
    if (value == "cat") return purrcrypt::dialect::cat;
    if (value == "dog") return purrcrypt::dialect::dog;
    throw purrcrypt::error("Invalid dialect");
}

/*--------------------------------------------------*/
// Ключи и звуковые пакеты содержат ASCII; возвращаем их как str.
PyObject* text(const std::string& value)
{
    return PyUnicode_DecodeASCII(value.data(), static_cast<Py_ssize_t>(value.size()), nullptr);
}

/*--------------------------------------------------*/
// Открытые данные возвращаются как bytes, а не как UTF-8 строка.
PyObject* binary(const std::string& value)
{
    return PyBytes_FromStringAndSize(value.data(), static_cast<Py_ssize_t>(value.size()));
}

/*--------------------------------------------------*/
// Создаёт словарь с публичным и приватным ключами.
PyObject* generate(PyObject*, PyObject*)
{
    return guarded([] {
        const auto keys = purrcrypt::generate_key_pair();
        return Py_BuildValue("{s:s,s:s}", "public", keys.public_key.c_str(), "private", keys.private_key.c_str());
    });
}

/*--------------------------------------------------*/
// Восстанавливает публичный ключ из приватного.
PyObject* public_key(PyObject*, PyObject* args)
{
    const char* key; Py_ssize_t size;
    if (!PyArg_ParseTuple(args, "s#", &key, &size)) return nullptr;
    return guarded([&] { return text(purrcrypt::public_from_private({key, static_cast<size_t>(size)})); });
}

/*--------------------------------------------------*/
// Шифрует bytes на публичный ключ получателя.
PyObject* encrypt(PyObject*, PyObject* args)
{
    const char *data, *key, *dialect = "cat"; Py_ssize_t size, key_size;
    if (!PyArg_ParseTuple(args, "y#s#|s", &data, &size, &key, &key_size, &dialect)) return nullptr;
    return guarded([&] { return text(purrcrypt::encrypt({data, static_cast<size_t>(size)}, {key, static_cast<size_t>(key_size)}, parse_dialect(dialect))); });
}

/*--------------------------------------------------*/
// Расшифровывает пакет с проверкой тега AES-GCM.
PyObject* decrypt(PyObject*, PyObject* args)
{
    const char *data, *key; Py_ssize_t size, key_size;
    if (!PyArg_ParseTuple(args, "s#s#", &data, &size, &key, &key_size)) return nullptr;
    return guarded([&] { return binary(purrcrypt::decrypt({data, static_cast<size_t>(size)}, {key, static_cast<size_t>(key_size)})); });
}

/*--------------------------------------------------*/
// Кодирует данные без криптографического шифрования.
PyObject* encode(PyObject*, PyObject* args)
{
    const char *data, *dialect = "cat"; Py_ssize_t size;
    if (!PyArg_ParseTuple(args, "y#|s", &data, &size, &dialect)) return nullptr;
    return guarded([&] { return text(purrcrypt::encode_animal({data, static_cast<size_t>(size)}, parse_dialect(dialect))); });
}

/*--------------------------------------------------*/
// Декодирует AnimalCipher в исходные bytes.
PyObject* decode(PyObject*, PyObject* args)
{
    const char* data; Py_ssize_t size;
    if (!PyArg_ParseTuple(args, "s#", &data, &size)) return nullptr;
    return guarded([&] { return binary(purrcrypt::decode_animal({data, static_cast<size_t>(size)})); });
}

PyMethodDef methods[] = {
    {"generate_keypair", generate, METH_NOARGS, "Generate a key pair."},
    {"public_from_private", public_key, METH_VARARGS, "Derive the public key."},
    {"encrypt", encrypt, METH_VARARGS, "Encrypt bytes for a recipient."},
    {"decrypt", decrypt, METH_VARARGS, "Decrypt to bytes."},
    {"encode_animal", encode, METH_VARARGS, "Encode bytes without encryption."},
    {"decode_animal", decode, METH_VARARGS, "Decode animal words."},
    {nullptr, nullptr, 0, nullptr}
};
PyModuleDef module = {PyModuleDef_HEAD_INIT, "purrcrypt", "PurrCrypt native module", -1, methods, nullptr, nullptr, nullptr, nullptr};
}

/*--------------------------------------------------*/
// Точка входа модуля CPython.
PyMODINIT_FUNC PyInit_purrcrypt()
{
    return PyModule_Create(&module);
}
