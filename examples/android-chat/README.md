# PurrCrypt Android: демонстрационный чат

[English](README.en.md)

Пример обмена между Android и [PHP](https://github.com/DrZimmer1/purrcrypt_php). Это диагностический стенд, не защищённый мессенджер. Используйте только вымышленные сообщения.

В архиве `purrcrypt-android-chat-demo.zip` из Releases уже есть `jniLibs/` для четырёх ABI. Если вы клонировали только исходники, скопируйте `jniLibs/` из `purrcrypt-android.zip` рядом со сборщиком. `native.sha256` проверяет библиотеки и Java-обёртку.

1. Настройте PHP по `docs/CHAT.ru.md` соседнего проекта. В `src/org/purrcrypt/chat/ChatActivity.java` задайте собственный HTTPS-адрес в `ENDPOINT`. Адрес-пустышка `example.invalid` не работает.
2. Windows: установленные Python 3.11, JDK 17, Android SDK platform 35 и build-tools 35.0.0; `JAVA_HOME`, `ANDROID_HOME`, команда `py -3.11`. NDK и Gradle не требуются.
3. Запустите `build_chat.cmd`. Получите `purrcrypt_chat_demo.apk`; журнал — `logs/build.log`. Подпись тестовая, генерируется заново; старое приложение иногда нужно удалить.
4. Создайте приглашение на веб-странице, импортируйте его, сверьте отпечатки и подтвердите связь. Отправьте сообщение в обе стороны. Лог на веб-странице содержит открытый текст и исходный пакет; мобильная выгрузка может не сработать при опросе.

Текущий Java/DEX проверен сборкой на Windows, но повторный сетевой запуск именно этой редакции ещё не подтверждён. Не включайте старый JAR вместе с Java-исходником. См. [AUTHORS.md](AUTHORS.md).
