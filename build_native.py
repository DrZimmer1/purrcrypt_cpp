"""Сборка библиотек и тестового APK. Рабочие файлы остаются в каталоге проекта."""
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parent
SDK = Path(os.environ['ANDROID_HOME'])
CMAKE = SDK / 'cmake/3.22.1/bin/cmake.exe'
NINJA = SDK / 'cmake/3.22.1/bin/ninja.exe'
NDK = SDK / 'ndk/27.0.12077973'
READELF = NDK / 'toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-readelf.exe'
PYTHON = Path(sys.executable)
JDK = Path(os.environ['JAVA_HOME'])
DEPS = ROOT / 'purrcrypt_deps'
BUILD = ROOT / 'build'
RESULT = ROOT / 'result'
ARCHIVE = ROOT / 'purrcrypt_native_snake_result.zip'
SMOKE_APK = ROOT / 'purrcrypt_android_snake_smoke.apk'
STRIP = READELF.with_name('llvm-strip.exe')
BT = SDK / 'build-tools/35.0.0'
ANDROID_JAR = SDK / 'platforms/android-35/android.jar'
ABIS = {
    'arm64-v8a': ('arm64-android', 'arm64', 'aarch64-linux-android', 'android-arm64', 'ELF64', 'AArch64'),
    'armeabi-v7a': ('arm-neon-android', 'arm', 'armv7a-linux-androideabi', 'android-arm', 'ELF32', 'ARM'),
    'x86_64': ('x64-android', 'x64', 'x86_64-linux-android', 'android-x64', 'ELF64', 'Advanced Micro Devices X86-64'),
    'x86': ('x86-android', 'x86', 'i686-linux-android', 'android-x86', 'ELF32', 'Intel 80386'),
}
VCPKG_COMMIT = '9eec002df1cd109f8f104cd966a763daf9751489'


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def run(*args, capture=False):
    args = [str(arg) for arg in args]
    print('> ' + subprocess.list2cmdline(args), flush=True)
    completed = subprocess.run(args, cwd=ROOT, check=True, stdout=subprocess.PIPE if capture else None,
                               stderr=subprocess.STDOUT if capture else None, text=True, errors='replace')
    if capture:
        print(completed.stdout, flush=True)
        return completed.stdout


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def verify_deps():
    count = 0
    for line in (DEPS / 'manifest.txt').read_text(encoding='utf-8-sig').splitlines():
        match = re.fullmatch(r'([0-9A-Fa-f]{64})\s+(.+)', line)
        if match:
            path = (DEPS / match[2]).resolve()
            require(path.is_relative_to(DEPS.resolve()), 'Invalid dependency path')
            require(sha(path) == match[1].lower(), 'Dependency hash mismatch: ' + str(path))
            count += 1
    require(count == 294, 'Unexpected dependency file count')
    print('DEPENDENCIES=PASS', count)


def configure(directory, *flags):
    run(CMAKE, '-S', ROOT, '-B', directory, '-G', 'Ninja',
        '-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_MAKE_PROGRAM=' + str(NINJA), *flags)
    run(CMAKE, '--build', directory, '--parallel', '4')


def additional_dependencies():
    print('STAGE=DEPENDENCIES_ANDROID_EXTRA', flush=True)
    vcpkg = ROOT / 'vcpkg'
    triplets = ROOT / 'triplets'
    triplets.mkdir()
    cache = ROOT / 'cache'
    cache.mkdir()
    downloads = ROOT / 'downloads'
    downloads.mkdir()
    os.environ.update({
        'VCPKG_ROOT': str(vcpkg), 'VCPKG_DOWNLOADS': str(downloads),
        'VCPKG_DEFAULT_BINARY_CACHE': str(cache),
        'VCPKG_BINARY_SOURCES': 'clear;files,' + str(cache) + ',readwrite',
        'VCPKG_DISABLE_METRICS': '1',
        'VCPKG_VISUAL_STUDIO_PATH': os.environ['VSINSTALLDIR'],
        'ANDROID_HOME': str(SDK), 'ANDROID_SDK_ROOT': str(SDK),
        'ANDROID_NDK_HOME': str(NDK), 'ANDROID_NDK_ROOT': str(NDK), 'ANDROID_NDK': str(NDK),
    })
    run('git.exe', '-c', 'core.longpaths=true', 'clone', '--depth', '1', '--branch', '2026.10.16',
        'https://github.com/microsoft/vcpkg.git', vcpkg)
    commit = run('git.exe', '-C', vcpkg, 'rev-parse', 'HEAD', capture=True).strip()
    require(commit == VCPKG_COMMIT, 'Unexpected vcpkg commit')
    run('cmd.exe', '/d', '/c', 'call', vcpkg / 'bootstrap-vcpkg.bat', '-disableMetrics')
    extra = [(abi, values) for abi, values in ABIS.items() if abi != 'arm64-v8a']
    for abi, (triplet, arch, host, dest, elf_class, machine) in extra:
        options = '-DANDROID_ABI=' + abi
        if abi == 'armeabi-v7a':
            options += ' -DANDROID_ARM_NEON=ON'
        (triplets / (triplet + '.cmake')).write_text(
            f'set(VCPKG_TARGET_ARCHITECTURE {arch})\n'
            'set(VCPKG_CRT_LINKAGE dynamic)\nset(VCPKG_LIBRARY_LINKAGE static)\n'
            'set(VCPKG_CMAKE_SYSTEM_NAME Android)\nset(VCPKG_CMAKE_SYSTEM_VERSION 26)\n'
            f'set(VCPKG_MAKE_BUILD_TRIPLET "--host={host}")\n'
            f'set(VCPKG_CMAKE_CONFIGURE_OPTIONS {options})\nset(VCPKG_BUILD_TYPE release)\n', encoding='ascii')
    exe = vcpkg / 'vcpkg.exe'
    # Для каждого ABI нужны свои заголовки OpenSSL; общий include здесь не подходит.
    run(exe, 'install', *('openssl:' + values[0] for _, values in extra), '--classic',
        '--host-triplet=x64-windows', '--overlay-triplets=' + str(triplets))
    packages = run(exe, 'list', capture=True)
    provenance = ['vcpkg=' + commit, 'NDK=27.0.12077973; API=26']
    for abi, (triplet, arch, host, dest, elf_class, machine) in extra:
        require(re.search(r'(?m)^openssl:' + re.escape(triplet) + r'\s+3\.6\.5#2\s', packages),
                'Unexpected OpenSSL version: ' + triplet)
        source = vcpkg / 'installed' / triplet
        target = DEPS / dest
        shutil.copytree(source / 'include/openssl', target / 'include/openssl')
        for relative in ('lib/libcrypto.a', 'share/openssl/copyright'):
            output = target / relative
            output.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source / relative, output)
        for header in ('evp.h', 'configuration.h', 'opensslv.h'):
            require((target / 'include/openssl' / header).is_file(), 'Missing header: ' + header)
        # Проверяем архитектуру каждого объектного файла архива.
        result = subprocess.run([str(READELF), '-h', str(target / 'lib/libcrypto.a')], cwd=ROOT,
                                check=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace').stdout
        machines = re.findall(r'^\s*Machine:\s*(.+?)\s*$', result, re.M)
        classes = re.findall(r'^\s*Class:\s*(.+?)\s*$', result, re.M)
        require(machines and all(x == machine for x in machines) and len(classes) == len(machines)
                and all(x == elf_class for x in classes), 'Wrong archive architecture: ' + abi)
        print('OPENSSL=' + abi + ' PASS objects=' + str(len(machines)))
        provenance.append('openssl:' + triplet + '=3.6.5#2')
        for path in sorted(target.rglob('*')):
            if path.is_file():
                provenance.append(sha(path) + '  ' + path.relative_to(DEPS).as_posix())
    (BUILD / 'android-deps.txt').write_text('\n'.join(provenance) + '\n', encoding='utf-8')


def check_elf(so, abi):
    _, _, _, _, elf_class, machine = ABIS[abi]
    header = run(READELF, '-h', so, capture=True)
    require(re.search(r'Class:\s+' + elf_class + r'\b', header) and
            re.search(r'Machine:\s+' + re.escape(machine) + r'\s*$', header, re.M), 'Wrong ELF architecture: ' + abi)
    require(re.search(r'Type:\s+DYN', header), 'Not a shared object')
    dynamic = run(READELF, '-d', so, capture=True)
    needed = set(re.findall(r'NEEDED.*?\[([^]]+)\]', dynamic))
    require(needed <= {'libdl.so', 'liblog.so', 'libz.so', 'libm.so', 'libc.so', 'libandroid.so'},
            'Unexpected shared dependency: ' + str(needed))
    symbols = run(READELF, '--dyn-syms', '--wide', so, capture=True)
    for symbol in ('pc_generate_keypair', 'pc_run', 'pc_free', 'pc_last_error',
                   'Java_org_purrcrypt_PurrCrypt_nativeGenerate', 'Java_org_purrcrypt_PurrCrypt_nativeRun'):
        require(re.search(r'\bGLOBAL\s+DEFAULT\s+\d+\s+' + re.escape(symbol) + r'\b', symbols), 'Missing export: ' + symbol)
    headers = run(READELF, '-l', '--wide', so, capture=True)
    alignments = [int(line.split()[-1], 16) for line in headers.splitlines() if line.strip().startswith('LOAD ')]
    require(alignments and min(alignments) >= 16384, 'ELF LOAD alignment below 16 KB: ' + abi)
    sections = run(READELF, '-S', '--wide', so, capture=True)
    require(not re.search(r'\s(?:\.debug[_.][^\s]+|\.zdebug[^\s]*|\.symtab)\s', sections), 'Unstripped ELF: ' + abi)
    print('ANDROID_ELF=' + abi + ' PASS; bytes=' + str(so.stat().st_size))


def build_apk(classes, libraries):
    print('STAGE=ANDROID_TEST_APK')
    smoke = BUILD / 'smoke'
    smoke.mkdir()
    test_classes = smoke / 'classes'
    test_classes.mkdir()
    # В JAR оставляем только публичную обёртку. Тестовые классы нужны лишь в APK.
    run(JDK / 'bin/javac.exe', '-encoding', 'UTF-8', '--release', '8', '-classpath',
        os.pathsep.join((str(classes), str(ANDROID_JAR))), '-d', test_classes,
        ROOT / 'tests/SmokeChecks.java', ROOT / 'tests/SmokeActivity.java', ROOT / 'tests/SmokeInstrumentation.java')
    test_jar = smoke / 'classes.jar'
    run(JDK / 'bin/jar.exe', 'cf', test_jar, '-C', classes, '.', '-C', test_classes, '.')
    dex = smoke / 'dex'
    dex.mkdir()
    run(JDK / 'bin/java.exe', '-cp', BT / 'lib/d8.jar', 'com.android.tools.r8.D8',
        '--lib', ANDROID_JAR, '--min-api', '26', '--output', dex, test_jar)
    base = smoke / 'base.apk'
    run(BT / 'aapt2.exe', 'link', '-I', ANDROID_JAR, '--manifest', ROOT / 'tests/AndroidManifest.xml', '-o', base)
    unsigned = smoke / 'unsigned.apk'
    shutil.copyfile(base, unsigned)
    with zipfile.ZipFile(unsigned, 'a', compression=zipfile.ZIP_STORED) as apk:
        for path in sorted(dex.glob('classes*.dex')):
            apk.write(path, path.name)
        require('classes.dex' in apk.namelist(), 'Missing classes.dex')
        for abi, so in libraries.items():
            apk.write(so, 'lib/' + abi + '/libpurrcrypt.so')
    aligned = smoke / 'aligned.apk'
    run(BT / 'zipalign.exe', '-P', '16', '-f', '4', unsigned, aligned)
    # Одноразовый ключ для тестового APK, не для публикации в магазине.
    key = smoke / 'test.p12'
    run(JDK / 'bin/keytool.exe', '-genkeypair', '-storetype', 'PKCS12', '-keystore', key,
        '-storepass', 'purrcrypt-test', '-keypass', 'purrcrypt-test', '-alias', 'smoke',
        '-keyalg', 'RSA', '-keysize', '2048', '-validity', '3650', '-dname', 'CN=PurrCrypt local smoke test')
    signer = BT / 'lib/apksigner.jar'
    run(JDK / 'bin/java.exe', '-jar', signer, 'sign', '--ks', key, '--ks-key-alias', 'smoke',
        '--ks-pass', 'pass:purrcrypt-test', '--key-pass', 'pass:purrcrypt-test', '--out', SMOKE_APK, aligned)
    run(JDK / 'bin/java.exe', '-jar', signer, 'verify', '--verbose', SMOKE_APK)
    run(BT / 'zipalign.exe', '-c', '-P', '16', '4', SMOKE_APK)
    with zipfile.ZipFile(SMOKE_APK) as apk:
        require(apk.testzip() is None, 'APK CRC failure')
        for abi, so in libraries.items():
            require(hashlib.sha256(apk.read('lib/' + abi + '/libpurrcrypt.so')).hexdigest() == sha(so), 'APK library differs: ' + abi)
    print('SMOKE_APK=' + str(SMOKE_APK))
    print('SMOKE_APK_SHA256=' + sha(SMOKE_APK))

def main():
    require(os.name == 'nt', 'Windows required')
    require(sys.version_info[:2] == (3, 11) and sys.maxsize > 2**32, 'Python 3.11 x64 required')
    require(os.environ.get('VCToolsVersion', '').startswith('14.44.'), 'MSVC 14.44 developer prompt required')
    for path in (CMAKE, NINJA, READELF, STRIP, PYTHON, JDK / 'bin/javac.exe', JDK / 'bin/jar.exe',
                 JDK / 'bin/java.exe', JDK / 'bin/keytool.exe', BT / 'aapt2.exe', BT / 'zipalign.exe',
                 BT / 'lib/d8.jar', BT / 'lib/apksigner.jar', ANDROID_JAR):
        require(path.is_file(), 'Missing: ' + str(path))
    require(not RESULT.exists() and not ARCHIVE.exists() and not SMOKE_APK.exists() and not (BUILD / 'windows').exists() and not (ROOT / 'vcpkg').exists(), 'Use a fresh extraction')
    BUILD.mkdir(exist_ok=True)
    require((NDK / 'NOTICE').is_file(), 'Missing NDK NOTICE')
    for tool in ('git.exe', 'dumpbin.exe'):
        require(shutil.which(tool), 'Missing tool: ' + tool)
    verify_deps()
    run(CMAKE, '--version')
    run(NINJA, '--version')
    windows = BUILD / 'windows'
    extra_manifest = DEPS / 'android-deps.txt'
    if extra_manifest.is_file():
        count = 0
        for line in extra_manifest.read_text(encoding='utf-8-sig').splitlines():
            match = re.fullmatch(r'([0-9A-Fa-f]{64})\s+(.+)', line)
            if match:
                path = (DEPS / match[2]).resolve()
                require(path.is_relative_to(DEPS.resolve()), 'Invalid extra dependency path')
                require(sha(path) == match[1].lower(), 'Extra dependency mismatch: ' + str(path))
                count += 1
        require(count > 0, 'Empty extra dependency manifest')
        for abi, values in ABIS.items():
            require((DEPS / values[3] / 'lib/libcrypto.a').is_file(), 'Missing archive: ' + abi)
        shutil.copyfile(extra_manifest, BUILD / 'android-deps.txt')
    else:
        additional_dependencies()
    print('STAGE=WINDOWS')
    configure(windows, '-DPC_PYTHON=ON', '-DPC_SHARED=OFF', '-DPC_JNI=OFF',
              '-DPURRCRYPT_BUILD_TESTS=OFF', '-DPURRCRYPT_BUILD_EXAMPLES=OFF',
              '-DPython3_EXECUTABLE=' + str(PYTHON), '-DPython3_ROOT_DIR=' + str(PYTHON.parent),
              '-DPython3_LIBRARY=' + str(PYTHON.parent / 'libs/python311.lib'),
              '-DPython3_INCLUDE_DIR=' + str(PYTHON.parent / 'Include'))
    pyd = windows / 'purrcrypt.pyd'
    require(pyd.is_file(), 'Missing purrcrypt.pyd')
    run(PYTHON, ROOT / 'tests/smoke.py', windows)
    dependencies = run('dumpbin.exe', '/dependents', pyd, capture=True)
    require(not re.search(r'(?im)^\s*(?:libcrypto|libssl|zlib|zs)[^\r\n]*\.dll\s*$', dependencies), 'Unexpected crypto/zlib DLL dependency')
    require(re.search(r'(?im)^\s*python311\.dll\s*$', dependencies), 'Missing CPython 3.11 dependency')
    libraries = {}
    for abi in ABIS:
        print('STAGE=ANDROID_' + abi)
        android = BUILD / 'android' / abi
        configure(android, '-DPC_PYTHON=OFF', '-DPC_SHARED=ON', '-DPC_JNI=ON',
                  '-DCMAKE_TOOLCHAIN_FILE=' + str(NDK / 'build/cmake/android.toolchain.cmake'),
                  '-DANDROID_ABI=' + abi, '-DANDROID_PLATFORM=android-26', '-DANDROID_STL=c++_static',
                  '-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON')
        original = android / 'libpurrcrypt.so'
        require(original.is_file(), 'Missing Android library: ' + abi)
        clean = android / 'clean'
        clean.mkdir()
        so = clean / original.name
        shutil.copyfile(original, so)
        run(STRIP, '--strip-unneeded', so)
        require(so.stat().st_size <= original.stat().st_size, 'Unexpected stripped size')
        check_elf(so, abi)
        libraries[abi] = so
    classes = BUILD / 'java'
    classes.mkdir(parents=True, exist_ok=True)
    run(JDK / 'bin/javac.exe', '-encoding', 'UTF-8', '--release', '8', '-d', classes, ROOT / 'bindings/java/org/purrcrypt/PurrCrypt.java')
    jar = BUILD / 'purrcrypt.jar'
    run(JDK / 'bin/jar.exe', 'cf', jar, '-C', classes, '.')
    build_apk(classes, libraries)
    print('ANDROID_ELF=PASS (4 ABI); ANDROID_RUNTIME=NOT_RUN')
    print('STAGE=PACK')
    files = {
        'windows-x64/purrcrypt.pyd': pyd,
        'android/purrcrypt.jar': jar,
        'android/consumer-rules.pro': ROOT / 'bindings/java/consumer-rules.pro',
        'android/java/org/purrcrypt/PurrCrypt.java': ROOT / 'bindings/java/org/purrcrypt/PurrCrypt.java',
        'include/purrcrypt_c.h': ROOT / 'include/purrcrypt_c.h',
        'licenses/PurrCrypt.txt': ROOT / 'LICENSE',
        'licenses/OpenSSL.txt': DEPS / 'windows-x64/share/openssl/copyright',
        'licenses/OpenSSL-android.txt': DEPS / 'android-arm64/share/openssl/copyright',
        'licenses/Zlib.txt': DEPS / 'windows-x64/share/zlib/copyright',
        'licenses/LLVM.txt': NDK / 'NOTICE',
    }
    if (NDK / 'NOTICE.toolchain').is_file():
        files['licenses/LLVM-toolchain.txt'] = NDK / 'NOTICE.toolchain'
    for abi, so in libraries.items():
        files['android/jniLibs/' + abi + '/libpurrcrypt.so'] = so
    files['android-deps.txt'] = BUILD / 'android-deps.txt'
    for name, source in files.items():
        target = RESULT / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)
    (RESULT / 'manifest.txt').write_text('PYTHON_SMOKE=PASS\nANDROID_ELF=PASS (4 ABI; stripped)\nANDROID_RUNTIME=NOT_RUN\nSMOKE_APK_SHA256=' + sha(SMOKE_APK) + '\n' +
        '\n'.join(sha(RESULT / name) + '  ' + name for name in sorted(files)) + '\n', encoding='utf-8')
    with zipfile.ZipFile(ARCHIVE, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for path in sorted(RESULT.rglob('*')):
            if path.is_file():
                archive.write(path, path.relative_to(RESULT))
    print('ARCHIVE=' + str(ARCHIVE))
    print('SHA256=' + sha(ARCHIVE))


if __name__ == '__main__':
    try:
        main()
    except Exception as error:
        print('FAIL: ' + str(error), file=sys.stderr)
        # Подробности ошибки vcpkg могут находиться в отдельных журналах.
        log_root = ROOT / 'vcpkg/buildtrees/openssl'
        for path in sorted(log_root.glob('*err.log')):
            try:
                tail = path.read_bytes()[-8192:].decode('utf-8', errors='replace').strip()
                if tail:
                    print('--- ' + str(path.relative_to(ROOT)) + ' ---', flush=True)
                    print(tail.encode('ascii', errors='backslashreplace').decode('ascii'), flush=True)
            except OSError:
                pass
        sys.exit(1)
