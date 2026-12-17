import base64
import ctypes as ct
import json
from pathlib import Path
import sys


class pc_buffer(ct.Structure):
    _fields_ = [('data', ct.c_void_p), ('size', ct.c_size_t)]


library = ct.CDLL(str(Path(sys.argv[1]).resolve()))
library.pc_generate_keypair.argtypes = [ct.POINTER(pc_buffer), ct.POINTER(pc_buffer)]
library.pc_generate_keypair.restype = ct.c_int
library.pc_run.argtypes = [ct.c_int, ct.c_void_p, ct.c_size_t, ct.c_void_p,
                           ct.c_size_t, ct.c_int, ct.POINTER(pc_buffer)]
library.pc_run.restype = ct.c_int
library.pc_free.argtypes = [ct.POINTER(pc_buffer)]
library.pc_free.restype = None
library.pc_last_error.argtypes = []
library.pc_last_error.restype = ct.c_char_p


# Буферы всегда освобождаются средствами библиотеки.
def generate_key_pair():
    public_key, private_key = pc_buffer(), pc_buffer()
    try:
        if library.pc_generate_keypair(ct.byref(public_key), ct.byref(private_key)):
            raise ValueError(library.pc_last_error())
        return (ct.string_at(public_key.data, public_key.size),
                ct.string_at(private_key.data, private_key.size))
    finally:
        library.pc_free(ct.byref(public_key))
        library.pc_free(ct.byref(private_key))


def run(operation, data, key=b'', dialect=0):
    output = pc_buffer()
    try:
        status = library.pc_run(operation, data, len(data), key, len(key),
                                dialect, ct.byref(output))
        if status:
            if output.data or output.size:
                raise AssertionError('Output not empty on failure')
            raise ValueError(library.pc_last_error())
        return ct.string_at(output.data, output.size)
    finally:
        library.pc_free(ct.byref(output))


def reject(operation, data, key, dialect):
    try:
        run(operation, data, key, dialect)
    except ValueError:
        return
    raise AssertionError('Invalid input accepted')


vectors = json.loads(Path(sys.argv[2]).read_text(encoding='utf-8'))
public_key, private_key = generate_key_pair()
_, wrong_key = generate_key_pair()
plain = base64.b64decode(vectors['plaintext_base64'])
assert run(1, private_key) == public_key
assert run(1, vectors['private'].encode()) == vectors['public'].encode()
count = 0
for dialect, name in enumerate(('cat', 'dog')):
    original = vectors[name].encode()
    original_key = vectors['private'].encode()
    assert run(3, original, original_key, dialect) == plain
    for data in (b'', b'Hello, world!', bytes(range(256)), plain, b'\0', b'\0\xff'):
        cipher = run(2, data, public_key, dialect)
        assert run(3, cipher, private_key, dialect) == data
        assert run(5, run(4, data, dialect=dialect)) == data
        reject(3, cipher, wrong_key, dialect)
        count += 1
    raw = bytearray(base64.b64decode(run(5, original), validate=True))
    raw[-1] ^= 1
    reject(3, run(4, base64.b64encode(raw), dialect=dialect), original_key, dialect)
print(f'C_ABI_SMOKE=PASS ({count} roundtrips + Rust vectors + negative tests)')
