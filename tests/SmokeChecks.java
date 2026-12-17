package org.purrcrypt.smoke;

import org.purrcrypt.PurrCrypt;
import java.util.Arrays;
import java.util.Base64;
import java.nio.charset.StandardCharsets;

public final class SmokeChecks {
    private SmokeChecks() {}
    private static final String PUBLIC = "Anm+Zn753LusVaBilc6HCwcCm/zbLc4o2VnygVsW+BeY";
    private static final String PRIVATE = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAE=";
    private static final String PLAINTEXT_BASE64 = "UHVyckNyeXB0IFJ1c3Qg4oaSIFBIUDog0J/RgNC40LLQtdGCIPCfkLHwn5C2AP8=";
    private static final String CAT =
        "mmew ppurrr nnnyyyyaa meeeooww mmeeewwww ppppuur nnyaa mmmmeeow meeeewww puur nnnyyaa mmeow " +
        "mmew ppuurrrr nnyyaa mmmeoww mmeeeww ppuurrrr nnyyaa mmmmeeeow mmeeewww ppppuurrrr nyyyyaa " +
        "mmmeeooww mmew ppppuurrrr nnnyaa mmmeeeeow mmewwww puurrrr nnnyyyaa meeeow mmeeeeww puurrr " +
        "nnyyaa mmmmeeeow mmeeewww pppuurrr nnnnyyyyaa meeeoww mmeww ppurrrr nyaa meeeooww mmewwww " +
        "pppuurrr nnnyyya mmmmeoww mmeeewww ppuurr nyyyyaa meoow mmeewww ppuur nnnnyyaa mmeooww " +
        "mmeeeew puurr nnnyyyaa mmmeoow mmeeww pppurrrr nnnyyaa mmmeeoow mmeeew ppppuur nnyyyyaa " +
        "mmmmeoow mmeeeeww ppppuurrr nnnyyyya mmmmeeeow mmewww puurrrr nnyyyaa mmmmeeooww mmeeewww " +
        "puurr nya mmmmeow mmeeeew ppppuur nnyyyaa mmeeooww mmeeeewww puur nnyyaa mmmeeeeooww mmeeeww" +
        " puurrr nnnnyya mmmmeooww mmeew pppuur nnyyyyaa mmeeeoow mmeewww pppuurr nnyyyya mmmmeoww " +
        "meeeewww puurr nnnyaa mmmeoow meeeew purrrr nnyyaa mmeooww mmeeeew pppuur nnnyyaa meeeoow " +
        "mmeewww ppuur nnnyyaa meeow mmeeeew pppuurrrr nnyyyaa meeeeoww mmeeeeww ppppuurr nnyaa " +
        "mmeeooww mmewww ppuur nnnnyyyyaa mmmeeeeoww mmew ppurrr nnnyyyyaa mmmeoww mmew ppuurrr " +
        "nnnyyyaa meeeooww meeeew ppuur nnyyyyaa mmmeeeeoow mmewww ppuur nnnnyyyyaa meeoow mmeeeew " +
        "pppurrrr nnyyaa mmmeeeow mmeeeeww ppuurrrr nnnyya mmmmeeoow mmew ppuurrrr nnyyyyaa meeoow " +
        "meeeew pppuur nnyyaa mmmeeeeow mmeeewwww pppuur nnyyaa meoow mmeww ppppuurrr nnnyaa meoww " +
        "mmeew ppppuurrr nnnnyaa mmmeeow mmeeeww purrrr nyyyyaa mmmeooww mmeeeew ppuurrrr nnnyaa " +
        "meoww meeeeww puur nyyyyaa meeoww mmew ppppuurrrr nyyyyaa meeeoww mmeeewwww puurr nnyya " +
        "mmmmeeeeoww ";
    private static final String DOG =
        "wwof bbaarrkk arrrrff yyyiiiipp wwoooffff bbaarrk arrrrff yyyyiiip wwoofff baarrk aarrf " +
        "yyyyiiipp wwoooffff bbbarrkk aarrrff yyyiiip wwoffff baark aaarrf yyyyiipp wwoooff barrkk " +
        "arrrff yipppp wwoooofff bbbaark aaaarrrff yyiipp woooof bbarrkk arrrff yiippp wwofff barrk " +
        "aaarrrrff yyippp wwofff bbbbaark aaaarff yyyiipppp wwoooff bbaarkk aarrrrff yyyippp wwoooof " +
        "baarrkk arrff yyippp wwooof bbaark aaaarrrrff yyyiiiipppp wwof bbbarrk aaarrrrff yyiiipp " +
        "wwooooff baark arrrrff yyiipppp wooooff bbbaarrk aaarrrff yyyiippp wwooofff baarkk arrrff " +
        "yiiip wwoof bbarrkk aaarrff yipp wwooooff bbbbaark aaaarrrff yyyiiipppp wwoofff bbbaark " +
        "aaaarrrrff yiipp wwoffff bbbaark aaaarrf yyyyip wooooff bbbaarrk aaarrrrff yyiiippp wwoooff " +
        "bbaarkk aaarrrff yyyyiiippp wwooofff baark arrrf yyyiiiipppp wwoofff bbbaarrkk aaarrff " +
        "yyyiip wwoooof bbbarrk aaaarrrrff yiipp wwoff bbbbaarkk aaarrrff yyyiiiippp wwofff " +
        "bbbbaarrkk aaarrrff yyyyiipppp wwoooof barrkk aarff yyyyipp wwoooof baark aaarrrff " +
        "yyyyiipppp woooofff baark arrrrff yyyyippp woooof bbbaarrk aarrff yiip wwof bbaark aaaarrff " +
        "yyyyiiippp wwooooff baarrkk aarrff yipp wwoof bbaarkk aaarrf yyyiiiipppp wwoooof bbarrkk " +
        "aarff yiiippp wwoff bbaark aarrrrff yyyyiipp wwoff bbbaarrk arrrff yyyiiiipp wwooff bbarrk " +
        "aaarrrrff yiiiippp wwoffff bbbaarrk aaaarrff yiiiippp wwooofff baarkk aaarff yyiiippp woooof" +
        " barrkk aarff yyip wwoooof bbbaarrk aaaarf yyyyiippp wwooooff bbbaarrk arrrrf yyyyip wwof " +
        "bbbbaarrk aaaarrrrff yiiiip wwoooffff baark aaarrrff yyyiiipppp wwoooofff baarrk aarff yiipp" +
        " wwofff bbbbarrkk aarf yyyyiiiipp ";

    /*--------------------------------------------------*/
    // Не используем assert: он может быть отключён в JVM.
    private static void check(boolean ok, String message) {
        if (!ok) throw new AssertionError(message);
    }

    /*--------------------------------------------------*/
    // Проверка ожидаемого отказа, а не только успешного шифрования.
    private static void rejected(Runnable action, String message) {
        try {
            action.run();
        } catch (IllegalArgumentException expected) {
            return;
        }
        throw new AssertionError(message);
    }

    /*--------------------------------------------------*/
    // Используются исходные Rust-векторы и новые ключи, сгенерированные JNI.
    public static String run() {
        StringBuilder report = new StringBuilder();
        report.append("os.arch=").append(System.getProperty("os.arch")).append('\n');
        byte[] plain = Base64.getDecoder().decode(PLAINTEXT_BASE64);
        check(PurrCrypt.public_from_private(PRIVATE).equals(PUBLIC), "Known Rust key");
        PurrCrypt.KeyPair keys = PurrCrypt.generate_key_pair();
        PurrCrypt.KeyPair other = PurrCrypt.generate_key_pair();
        check(PurrCrypt.public_from_private(keys.private_key).equals(keys.public_key), "Generated key");
        byte[] all_bytes = new byte[256];
        for (int i = 0; i < all_bytes.length; i++) all_bytes[i] = (byte) i;
        byte[][] inputs = {new byte[0], "Hello, world!".getBytes(StandardCharsets.UTF_8),
            all_bytes, plain, new byte[] {0}, new byte[] {0, (byte) 255}};
        int count = 0;
        for (PurrCrypt.Dialect mode : PurrCrypt.Dialect.values()) {
            String rust_packet = mode == PurrCrypt.Dialect.CAT ? CAT : DOG;
            check(Arrays.equals(PurrCrypt.decrypt(rust_packet, PRIVATE), plain), "Rust vector " + mode);
            for (byte[] input : inputs) {
                String encrypted = PurrCrypt.encrypt(input, keys.public_key, mode);
                check(Arrays.equals(PurrCrypt.decrypt(encrypted, keys.private_key), input), "Roundtrip " + mode);
                check(Arrays.equals(PurrCrypt.decode_animal(PurrCrypt.encode_animal(input, mode)), input), "Animal " + mode);
                rejected(() -> PurrCrypt.decrypt(encrypted, other.private_key), "Wrong key accepted " + mode);
                count++;
            }
            byte[] raw = Base64.getDecoder().decode(PurrCrypt.decode_animal(rust_packet));
            raw[raw.length - 1] ^= 1;
            String tampered = PurrCrypt.encode_animal(Base64.getEncoder().encode(raw), mode);
            rejected(() -> PurrCrypt.decrypt(tampered, PRIVATE), "Tampered tag accepted " + mode);
            report.append(mode).append(": Rust vector, roundtrip, animal, wrong key, tampered tag PASS\n");
        }
        report.append("ANDROID_JNI_SMOKE=PASS (").append(count).append(" roundtrips + Rust vectors + negative tests)");
        return report.toString();
    }

    /*--------------------------------------------------*/
    // Тот же набор можно выполнить в обычной JVM с Linux-библиотекой.
    public static void main(String[] args) {
        System.out.println(run());
    }
}
