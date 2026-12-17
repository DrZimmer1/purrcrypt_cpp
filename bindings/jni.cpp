#include <jni.h>
#include "purrcrypt.hpp"
#include <limits>

namespace {
/*--------------------------------------------------*/
// Преобразует исключение в Java, сохраняя уже возникшее JNI-исключение.
template<class result_type, class function_type>
result_type guarded(JNIEnv* env, function_type function) noexcept
{
    try { return function(); }
    catch (const std::exception& error) {
        if (!env->ExceptionCheck()) {
            auto type = env->FindClass("java/lang/IllegalArgumentException");
            if (type) env->ThrowNew(type, error.what());
        }
    } catch (...) {
        if (!env->ExceptionCheck()) {
            auto type = env->FindClass("java/lang/RuntimeException");
            if (type) env->ThrowNew(type, "Unknown native error");
        }
    }
    return nullptr;
}

/*--------------------------------------------------*/
// Используем byte[], чтобы не зависеть от modified UTF-8 в JNI.
std::string input(JNIEnv* env, jbyteArray array)
{
    if (!array) throw purrcrypt::error("Null input");
    const auto size = env->GetArrayLength(array);
    std::string value(static_cast<size_t>(size), '\0');
    if (size) env->GetByteArrayRegion(array, 0, size, reinterpret_cast<jbyte*>(value.data()));
    if (env->ExceptionCheck()) throw purrcrypt::error("JNI input failed");
    return value;
}

/*--------------------------------------------------*/
// Возвращает бинарные данные без преобразования кодировки.
jbyteArray output(JNIEnv* env, const std::string& value)
{
    if (value.size() > static_cast<size_t>(std::numeric_limits<jsize>::max())) throw purrcrypt::error("Output too large");
    const auto size = static_cast<jsize>(value.size());
    auto array = env->NewByteArray(size);
    if (!array) return nullptr;
    if (size) env->SetByteArrayRegion(array, 0, size, reinterpret_cast<const jbyte*>(value.data()));
    return env->ExceptionCheck() ? nullptr : array;
}
}

/*--------------------------------------------------*/
// Возвращает пару ключей в порядке public/private.
extern "C" JNIEXPORT jobjectArray JNICALL Java_org_purrcrypt_PurrCrypt_nativeGenerate(JNIEnv* env, jclass)
{
    return guarded<jobjectArray>(env, [&]() -> jobjectArray {
        const auto keys = purrcrypt::generate_key_pair();
        auto type = env->FindClass("[B");
        if (!type) return nullptr;
        auto pair = env->NewObjectArray(2, type, nullptr);
        if (!pair) return nullptr;
        auto pub = output(env, keys.public_key);
        if (!pub) return nullptr;
        env->SetObjectArrayElement(pair, 0, pub);
        if (env->ExceptionCheck()) return nullptr;
        auto priv = output(env, keys.private_key);
        if (!priv) return nullptr;
        env->SetObjectArrayElement(pair, 1, priv);
        return env->ExceptionCheck() ? nullptr : pair;
    });
}

/*--------------------------------------------------*/
// Единая точка входа для операций Java-обёртки.
extern "C" JNIEXPORT jbyteArray JNICALL Java_org_purrcrypt_PurrCrypt_nativeRun(
    JNIEnv* env, jclass, jint operation, jbyteArray data, jbyteArray key, jint dialect)
{
    return guarded<jbyteArray>(env, [&]() -> jbyteArray {
        if (dialect != 0 && dialect != 1) throw purrcrypt::error("Invalid dialect");
        const auto mode = dialect == 0 ? purrcrypt::dialect::cat : purrcrypt::dialect::dog;
        const auto value = input(env, data);
        switch (operation) {
        case 1: return output(env, purrcrypt::public_from_private(value));
        case 2: return output(env, purrcrypt::encrypt(value, input(env, key), mode));
        case 3: return output(env, purrcrypt::decrypt(value, input(env, key)));
        case 4: return output(env, purrcrypt::encode_animal(value, mode));
        case 5: return output(env, purrcrypt::decode_animal(value));
        default: throw purrcrypt::error("Invalid operation");
        }
    });
}
