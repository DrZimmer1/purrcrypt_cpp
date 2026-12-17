# PurrCrypt Android: chat example

[Русский](README.md)

Interoperability example for Android and [PHP](https://github.com/DrZimmer1/purrcrypt_php). This is a diagnostic lab, not a secure messenger. Use fictional messages only.

The `purrcrypt-android-chat-demo.zip` release asset already contains `jniLibs/` for four ABIs. If using the source repository alone, copy `jniLibs/` from `purrcrypt-android.zip` alongside the build script. `native.sha256` checks the libraries and Java wrapper.

1. Configure PHP according to its `docs/CHAT.en.md`. Set your own HTTPS URL in `ENDPOINT` in `src/org/purrcrypt/chat/ChatActivity.java`. The `example.invalid` placeholder does not work.
2. Windows: installed Python 3.11, JDK 17, Android SDK platform 35 and build-tools 35.0.0; set `JAVA_HOME` and `ANDROID_HOME`, ensure `py -3.11` works. No NDK or Gradle required.
3. Run `build_chat.cmd`. Output: `purrcrypt_chat_demo.apk`; log: `logs/build.log`. A fresh test signing key is generated; you may need to uninstall an older test APK.
4. Create an invitation on the web page, import it, compare fingerprints and approve pairing. Send a message in both directions. The web log shows plaintext and the original packet; mobile export may fail during polling.

The current Java/DEX was compiled on Windows, but a new network session with this exact revision is not confirmed. Do not include the old JAR alongside the Java source. See [AUTHORS.md](AUTHORS.md).
