import purrcrypt

# Два диалекта передают одни и те же данные; временные ключи каждый раз новые.
keys = purrcrypt.generate_keypair()
for dialect in ("cat", "dog"):
    packet = purrcrypt.encrypt(b"Hello, world!", keys["public"], dialect)
    message = purrcrypt.decrypt(packet, keys["private"])
    print(packet)
    print(message.decode("utf-8"))
