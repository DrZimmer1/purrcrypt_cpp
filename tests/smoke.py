import base64
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(sys.argv[1]).resolve()))
import purrcrypt as pc
assert Path(pc.__file__).resolve().parent == Path(sys.argv[1]).resolve()

vectors = json.loads(Path(__file__).with_name('rust-vectors.json').read_text(encoding='utf-8'))
plain = base64.b64decode(vectors['plaintext_base64'])
assert pc.public_from_private(vectors['private']) == vectors['public']
for mode in ('cat', 'dog'):
    assert pc.decrypt(vectors[mode], vectors['private']) == plain
keys = pc.generate_keypair()
other = pc.generate_keypair()
assert pc.public_from_private(keys['private']) == keys['public']
count = 0
for mode in ('cat', 'dog'):
    for data in (b'', b'Hello, world!', bytes(range(256)), plain, b'\x00', b'\x00\xff'):
        packet = pc.encrypt(data, keys['public'], mode)
        assert pc.decrypt(packet, keys['private']) == data
        assert pc.decode_animal(pc.encode_animal(data, mode)) == data
        try:
            pc.decrypt(packet, other['private'])
        except ValueError:
            pass
        else:
            raise AssertionError('Wrong key accepted')
        count += 1
    # Берём исходный пакет Rust и меняем байт тега.
    packed = bytearray(pc.decode_animal(vectors[mode]))
    # После изменения тега снова кодируем Base64 через AnimalCipher.
    raw = bytearray(base64.b64decode(packed, validate=True))
    raw[-1] ^= 1
    tampered = pc.encode_animal(base64.b64encode(raw), mode)
    try:
        pc.decrypt(tampered, vectors['private'])
    except ValueError:
        pass
    else:
        raise AssertionError('Tampered tag accepted')
print(f'PYTHON_SMOKE=PASS ({count} cases + Rust vectors + tampered tags)')
print('MODULE=' + pc.__file__)
