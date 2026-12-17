package org.purrcrypt;

import java.nio.charset.StandardCharsets;
import java.util.Objects;

public final class PurrCrypt {
    static { System.loadLibrary("purrcrypt"); }
    private PurrCrypt() {}

    public enum Dialect { CAT, DOG }
    public static final class KeyPair {
        public final String public_key;
        public final String private_key;
        private KeyPair(byte[][] keys) {
            public_key = text(keys[0]);
            private_key = text(keys[1]);
        }
    }

    // Имена этих двух методов закреплены в JNI ABI готовых библиотек.
    private static native byte[][] nativeGenerate();
    private static native byte[] nativeRun(int op, byte[] data, byte[] key, int dialect);

    /*--------------------------------------------------*/
    // Ключи и звуковой пакет передаются в ASCII без молчаливой замены символов.
    private static byte[] ascii(String value) {
        if (!StandardCharsets.US_ASCII.newEncoder().canEncode(value)) {
            throw new IllegalArgumentException("Expected ASCII");
        }
        return value.getBytes(StandardCharsets.US_ASCII);
    }
    private static String text(byte[] value) { return new String(value, StandardCharsets.US_ASCII); }
    private static int mode(Dialect dialect) { return Objects.requireNonNull(dialect).ordinal(); }

    /*--------------------------------------------------*/
    // Создаёт ключевую пару получателя.
    public static KeyPair generate_key_pair() { return new KeyPair(nativeGenerate()); }

    /*--------------------------------------------------*/
    // Восстанавливает публичный ключ.
    public static String public_from_private(String key) { return text(nativeRun(1, ascii(key), null, 0)); }

    /*--------------------------------------------------*/
    // Шифрует произвольные байты.
    public static String encrypt(byte[] data, String key, Dialect dialect) {
        return text(nativeRun(2, data, ascii(key), mode(dialect)));
    }

    /*--------------------------------------------------*/
    // Расшифровывает пакет в исходные байты.
    public static byte[] decrypt(String data, String key) { return nativeRun(3, ascii(data), ascii(key), 0); }

    /*--------------------------------------------------*/
    // Кодирует без шифрования.
    public static String encode_animal(byte[] data, Dialect dialect) {
        return text(nativeRun(4, data, null, mode(dialect)));
    }

    /*--------------------------------------------------*/
    // Декодирует звуковой пакет.
    public static byte[] decode_animal(String data) { return nativeRun(5, ascii(data), null, 0); }
}
