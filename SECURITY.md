# Security / Безопасность

## Русский

PurrCrypt C++ — независимый порт. Совместимость форматов не равна доказательству безопасности. Используйте HTTPS, доверенное распределение ключей, аутентификацию отправителя, контроль доступа и защиту от повторных запросов в приложении. AES-GCM не подтверждает личность отправителя. Компрометация приватного ключа получателя раскрывает ранее сохранённые пакеты. Сжатие до шифрования может раскрывать длину данных; не смешивайте управляемый атакующим ввод с секретами без оценки рисков.

Храните приватные ключи вне document root, не записывайте их и расшифрованные данные в логи. Не используйте демонстрационный чат и тестовые ключи для настоящих данных. Демонстрация обрабатывает данные на сервере и не предназначена для настоящих секретов. Устанавливайте лимиты POST, памяти и частоты запросов на уровне веб-сервера.

Если обнаружена уязвимость, используйте приватный канал связи с владельцем репозитория (GitHub Private Vulnerability Reporting, если включён). Не публикуйте секретные данные или эксплуатируемую уязвимость в открытом issue до согласования исправления. Укажите версию, окружение и минимальный воспроизводимый пример с тестовыми данными.

## English

PurrCrypt C++ is an independent port. Wire compatibility is not proof of security. Use HTTPS, trusted key distribution, sender authentication, authorization and application-level replay protection. AES-GCM does not identify the sender. A compromised recipient private key exposes previously saved packets. Compression before encryption may leak data lengths; assess risks before combining attacker-controlled input with secrets.

Store private keys outside the document root; do not log keys or decrypted data. Do not use the demonstration chat or test keys with real data. The demo processes data server-side and is not intended for actual secrets. Enforce POST, memory and rate limits at the web server.

Report vulnerabilities privately to the repository owner (GitHub Private Vulnerability Reporting, if enabled). Avoid posting secrets or exploitable vulnerabilities in a public issue before coordinating a fix. Include the version, environment and a minimal reproducer using test data.
