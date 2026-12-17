#!/usr/bin/env python3
"""Сравнение оригинальной утилиты Rust с PHP- и C++-адаптерами."""
import argparse
import base64
import json
import os
from pathlib import Path
import random
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('rust', type=Path)
parser.add_argument('php_bridge', type=Path)
parser.add_argument('cpp_bridge', type=Path)
args = parser.parse_args()
rust = [str(args.rust.resolve())]
php = ['php', str(args.php_bridge.resolve())]
cpp = [str(args.cpp_bridge.resolve())]
counts = {}


def check(name, condition):
    if not condition:
        raise AssertionError(name)
    counts[name] = counts.get(name, 0) + 1


def run(command, *arguments, ok=True):
    proc = subprocess.run(command + list(map(str, arguments)), input=b'cat\n',
                          capture_output=True, env=env, timeout=45)
    if ok and proc.returncode:
        raise RuntimeError(f'{command}: {proc.stderr.decode(errors="replace")}')
    if not ok and proc.returncode == 0:
        raise AssertionError('Unexpected successful operation')
    return proc.stdout


with tempfile.TemporaryDirectory(prefix='purrcpp-') as temporary:
    root = Path(temporary)
    env = dict(os.environ, HOME=str(root), XDG_CONFIG_HOME=str(root))
    run(rust, 'genkey', 'rust')
    run(rust, 'genkey', 'wrong')
    pubs = root / '.purr/keys/public'
    privs = root / '.purr/keys/private'
    for name, command in [('php', php), ('cpp', cpp)]:
        pair = json.loads(run(command, 'gen'))
        (pubs / (name + '.pub')).write_text(pair['public'])
        (privs / (name + '.key')).write_text(pair['private'])
        (privs / (name + '.key')).chmod(0o600)
    (privs / 'one.key').write_bytes(base64.b64encode(bytes(31) + b'\x01'))
    (privs / 'one.key').chmod(0o600)
    (pubs / 'one.pub').write_bytes(base64.b64encode(bytes.fromhex('0279be667ef9dcbbac55a06295ce870b07029bfcdb2dce28d959f2815b16f81798')))
    rng = random.Random(524)
    payloads = [b'', b'x', b'xy', b'xyz', b'Hello, world!', 'UTF-8: русский 日本語 🐱'.encode(),
                bytes(range(256)), b'\0' * 8192, rng.randbytes(4096)]
    source, cipher, output = (root / name for name in ('plain', 'cipher', 'out'))
    implementations = {'Rust': rust, 'PHP': php, 'C++': cpp}
    for key in ('rust', 'php', 'cpp', 'one'):
        pub, priv = pubs / (key + '.pub'), privs / (key + '.key')
        for name, command in [('PHP', php), ('C++', cpp)]:
            check(name + ' public_from_private', run(command, 'public', priv) == pub.read_bytes())
        for dialect in ('cat', 'dog'):
            for payload in payloads:
                source.write_bytes(payload)
                for sender, command in implementations.items():
                    if sender == 'Rust':
                        run(rust, '-e', '-r', key, '-i', source, '-o', cipher, '--dialect', dialect)
                    else:
                        cipher.write_bytes(run(command, 'encrypt', pub, source, dialect))
                    for receiver, decoder in implementations.items():
                        if receiver == 'Rust':
                            run(rust, '-d', '-k', key, '-i', cipher, '-o', output)
                            result = output.read_bytes()
                        else:
                            result = run(decoder, 'decrypt', priv, cipher)
                        check(sender + ' -> ' + receiver, result == payload)
    pub, priv = pubs / 'cpp.pub', privs / 'cpp.key'
    for dialect in ('cat', 'dog'):
        for length in (0, 1, 2, 3, 4, 5, 256, 257, 258, 4096):
            source.write_bytes(rng.randbytes(length))
            encoded = run(cpp, 'encode', source, dialect)
            check('AnimalCipher exact PHP match', encoded == run(php, 'encode', source, dialect))
            cipher.write_bytes(encoded)
            check('AnimalCipher roundtrip', run(cpp, 'decode', cipher) == source.read_bytes())
        source.write_bytes(b'authenticated test')
        first = run(cpp, 'encrypt', pub, source, dialect)
        check('fresh ephemeral key', first != run(cpp, 'encrypt', pub, source, dialect))
        cipher.write_bytes(first)
        run(cpp, 'decrypt', privs / 'wrong.key', cipher, ok=False)
        check('wrong key rejected', True)
        run(cpp, 'decrypt', priv, cipher, 2, ok=False)
        check('decompression limit', True)
        packet = bytearray(base64.b64decode(run(cpp, 'decode', cipher)))
        for offset in (33, len(packet) - 1):
            altered = packet.copy()
            altered[offset] ^= 1
            source.write_bytes(base64.b64encode(altered))
            cipher.write_bytes(run(cpp, 'encode', source, dialect))
            run(cpp, 'decrypt', priv, cipher, ok=False)
            check('tampering rejected', True)
        cipher.write_bytes(first + b'invalid ')
        run(cpp, 'decrypt', priv, cipher, ok=False)
        check('invalid animal word rejected', True)
    for scalar in (bytes(32), bytes.fromhex('fffffffffffffffffffffffffffffffebaaedce6af48a03bbfd25e8cd0364141'), bytes(33)):
        bad = root / 'bad.key'
        bad.write_bytes(base64.b64encode(scalar))
        run(cpp, 'public', bad, ok=False)
        check('invalid scalar rejected', True)
    for point in (b'\x02' + b'\xff' * 32, b'\x04' + bytes(64), b'bad'):
        bad = root / 'bad.pub'
        bad.write_bytes(base64.b64encode(point))
        run(cpp, 'encrypt', bad, source, 'cat', ok=False)
        check('invalid point rejected', True)

print(json.dumps({'checks': counts, 'total': sum(counts.values())}, indent=2))
