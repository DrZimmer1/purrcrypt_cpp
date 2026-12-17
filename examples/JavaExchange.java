import org.purrcrypt.PurrCrypt;
import java.nio.charset.StandardCharsets;

public final class JavaExchange {
    /*--------------------------------------------------*/
    // Обмен через JNI, без Android API; подходит для обычной JVM на Linux.
    public static void main(String[] args) {
        PurrCrypt.KeyPair keys = PurrCrypt.generate_key_pair();
        byte[] message = "Hello, world!".getBytes(StandardCharsets.UTF_8);
        String packet = PurrCrypt.encrypt(message, keys.public_key, PurrCrypt.Dialect.CAT);
        byte[] plaintext = PurrCrypt.decrypt(packet, keys.private_key);
        System.out.println(new String(plaintext, StandardCharsets.UTF_8));
    }
}
