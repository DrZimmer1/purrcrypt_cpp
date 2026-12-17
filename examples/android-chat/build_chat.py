"""Пакует проверенные .so в диагностический APK. Только локальные инструменты."""
from pathlib import Path
import hashlib
import os
import shutil
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parent
BUILD = ROOT / 'build'
APK = ROOT / 'purrcrypt_chat_demo.apk'
SDK = Path(os.environ['ANDROID_HOME'])
JDK = Path(os.environ['JAVA_HOME'])
BT = SDK / 'build-tools' / '35.0.0'
ANDROID_JAR = SDK / 'platforms' / 'android-35' / 'android.jar'
ABIS = ('arm64-v8a', 'armeabi-v7a', 'x86_64', 'x86')


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def run(*args):
    command = [str(arg) for arg in args]
    print('> ' + subprocess.list2cmdline(command), flush=True)
    subprocess.run(command, cwd=ROOT, check=True)


def main():
    require(os.name == 'nt', 'Windows build server required')
    require(sys.version_info[:2] == (3, 11), 'Python 3.11 required')
    require(not BUILD.exists() and not APK.exists(), 'Use a clean extracted directory')
    for file in (ANDROID_JAR, BT/'aapt2.exe', BT/'zipalign.exe', BT/'lib/d8.jar', BT/'lib/apksigner.jar',
                 JDK/'bin/javac.exe', JDK/'bin/java.exe', JDK/'bin/jar.exe', JDK/'bin/keytool.exe'):
        require(file.is_file(), 'Missing: ' + str(file))
    print('STAGE=VERIFY_NATIVE')
    entries = {}
    for line in (ROOT/'native.sha256').read_text(encoding='ascii').splitlines():
        digest, name = line.split('  ', 1)
        entries[name] = digest
    require(set(entries) == {'jniLibs/'+abi+'/libpurrcrypt.so' for abi in ABIS} | {'src/org/purrcrypt/PurrCrypt.java'}, 'Unexpected native manifest')
    for name, digest in entries.items():
        require(sha(ROOT/name) == digest, 'Checksum mismatch: ' + name)
    require('https://example.invalid/' not in (ROOT/'src/org/purrcrypt/chat/ChatActivity.java').read_text(encoding='utf-8'), 'Set ENDPOINT in ChatActivity.java first')
    BUILD.mkdir()
    classes = BUILD/'classes'; classes.mkdir()
    dex = BUILD/'dex'; dex.mkdir()
    print('STAGE=JAVA')
    run(JDK/'bin/javac.exe', '-encoding', 'UTF-8', '--release', '8', '-classpath', ANDROID_JAR,
        '-d', classes, ROOT/'src/org/purrcrypt/PurrCrypt.java', ROOT/'src/org/purrcrypt/chat/ChatActivity.java')
    jar = BUILD/'classes.jar'
    run(JDK/'bin/jar.exe', 'cf', jar, '-C', classes, '.')
    run(JDK/'bin/java.exe', '-cp', BT/'lib/d8.jar', 'com.android.tools.r8.D8', '--lib', ANDROID_JAR,
        '--min-api', '26', '--output', dex, jar)
    print('STAGE=APK')
    base = BUILD/'base.apk'; unsigned = BUILD/'unsigned.apk'; aligned = BUILD/'aligned.apk'
    run(BT/'aapt2.exe', 'link', '-I', ANDROID_JAR, '--manifest', ROOT/'AndroidManifest.xml', '-o', base)
    shutil.copyfile(base, unsigned)
    with zipfile.ZipFile(unsigned, 'a', compression=zipfile.ZIP_STORED) as apk:
        for path in sorted(dex.glob('classes*.dex')):
            apk.write(path, path.name)
        require('classes.dex' in apk.namelist(), 'Missing classes.dex')
        for abi in ABIS:
            apk.write(ROOT/'jniLibs'/abi/'libpurrcrypt.so', 'lib/'+abi+'/libpurrcrypt.so')
        for path in sorted((ROOT/'licenses').glob('*.txt')):
            apk.write(path, 'assets/licenses/'+path.name)
    run(BT/'zipalign.exe', '-P', '16', '-f', '4', unsigned, aligned)
    print('STAGE=SIGN_TEST_APK')
    key = BUILD/'test.p12'
    run(JDK/'bin/keytool.exe', '-genkeypair', '-storetype', 'PKCS12', '-keystore', key,
        '-storepass', 'purrcrypt-test', '-keypass', 'purrcrypt-test', '-alias', 'chat',
        '-keyalg', 'RSA', '-keysize', '2048', '-validity', '3650', '-dname', 'CN=PurrCrypt chat lab test')
    signer = BT/'lib/apksigner.jar'
    run(JDK/'bin/java.exe', '-jar', signer, 'sign', '--ks', key, '--ks-key-alias', 'chat',
        '--ks-pass', 'pass:purrcrypt-test', '--key-pass', 'pass:purrcrypt-test', '--out', APK, aligned)
    run(JDK/'bin/java.exe', '-jar', signer, 'verify', '--verbose', APK)
    run(BT/'zipalign.exe', '-c', '-P', '16', '4', APK)
    with zipfile.ZipFile(APK) as apk:
        require(apk.testzip() is None, 'APK CRC failure')
        for abi in ABIS:
            require(hashlib.sha256(apk.read('lib/'+abi+'/libpurrcrypt.so')).hexdigest() == entries['jniLibs/'+abi+'/libpurrcrypt.so'], 'APK .so differs: '+abi)
    print('ANDROID_RUNTIME=NOT_RUN')
    print('APK='+str(APK))
    print('SHA256='+sha(APK))
    print('BUILD_RESULT=PASS')


if __name__ == '__main__':
    try:
        main()
    except Exception as exc:
        print('FAIL: '+str(exc), flush=True)
        print('BUILD_RESULT=FAIL', flush=True)
        sys.exit(1)
