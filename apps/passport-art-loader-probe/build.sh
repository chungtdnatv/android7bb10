#!/bin/sh
# Build a diagnostic BAR for the host-built Android 7 ART shared library.
# It only dlopens libart and checks JNI_CreateJavaVM; it does not initialize ART.
set -eu
cd "$(dirname "$0")"

IMAGE=${BB10_BUILDER_IMAGE:-ghcr.io/xiazy/blackberry10-toolchain:latest}
AOSP_ART_SO=${AOSP_ART_SO:-/home/z240/src/passport-android7/aosp/.art7-build/targeted-qnx/libart7-runtime-probe.so}
TOOLCHAIN_ROOT=${TOOLCHAIN_ROOT:-/home/z240/toolchain-downloads/toolchain/playbook-gcc9}
STRIP="$TOOLCHAIN_ROOT/qnx650/bin/arm-blackberry-qnx8eabi-strip"
GCC_RUNTIME="$TOOLCHAIN_ROOT/qnx650/x86_64-linux/arm-blackberry-qnx8eabi/lib/gcc/arm-blackberry-qnx8eabi/9.3.0"

if [ ! -r "$AOSP_ART_SO" ]; then
    echo "Missing ART shared library: $AOSP_ART_SO" >&2
    exit 1
fi
if [ ! -x "$STRIP" ]; then
    echo "Missing QNX strip tool: $STRIP" >&2
    exit 1
fi
for runtime in libstdc++.so.6 libgcc_s.so.1; do
    if [ ! -r "$GCC_RUNTIME/$runtime" ]; then
        echo "Missing GCC 9 runtime: $GCC_RUNTIME/$runtime" >&2
        exit 1
    fi
done
mkdir -p build/native/armv7 build/native/lib build/out

"$STRIP" --strip-debug -o build/native/armv7/libart7-runtime-probe.so "$AOSP_ART_SO"
for runtime in libstdc++.so.6 libgcc_s.so.1; do
    "$STRIP" --strip-debug -o "build/native/lib/$runtime" "$GCC_RUNTIME/$runtime"
done

docker run --rm \
  -v "$(pwd):/src" \
  -w /src \
  "$IMAGE" \
  bb10-cc -O2 -Wall -Wextra -o build/native/armv7/ArtLoaderProbe src/main.c -lscreen

docker run --rm \
  -v "$(pwd):/src" \
  -w /src \
  "$IMAGE" \
  blackberry-nativepackager \
    -devMode \
    -package build/out/PassportArtLoaderProbe.bar \
    bar-descriptor.xml \
    -configuration Device-Release

python3 - <<'PY'
import base64
import hashlib
import os
import tempfile
import zipfile
from pathlib import Path

bar = Path('build/out/PassportArtLoaderProbe.bar')
with zipfile.ZipFile(bar, 'r') as source:
    files = [(info, source.read(info.filename)) for info in source.infolist()]
manifest = next(data.decode('utf-8') for info, data in files if info.filename == 'META-INF/MANIFEST.MF')
lines = manifest.splitlines()
for i, line in enumerate(lines):
    if line.startswith('Archive-Manifest-Version: '):
        lines[i] = 'Archive-Manifest-Version: 1.1'
    elif line.startswith('Application-Requires-System: '):
        lines[i] = 'Application-Requires-System: BlackBerry 10/10.3.1.0'
    elif line.startswith('Application-Development-Mode: '):
        lines[i] = 'Application-Development-Mode: true'
if not any(line.startswith('Entry-Point-Key: ') for line in lines):
    index = next(i for i, line in enumerate(lines) if line.startswith('Entry-Point-Name: '))
    lines.insert(index + 1, 'Entry-Point-Key: ArtLoaderProbe')
manifest = ('\r\n'.join(lines) + '\r\n').encode('utf-8')
fd, temp_name = tempfile.mkstemp(suffix='.bar', dir=bar.parent)
os.close(fd)
try:
    with zipfile.ZipFile(temp_name, 'w') as target:
        for info, data in files:
            target.writestr(info, manifest if info.filename == 'META-INF/MANIFEST.MF' else data)
    os.replace(temp_name, bar)
finally:
    if os.path.exists(temp_name):
        os.unlink(temp_name)

with zipfile.ZipFile(bar) as archive:
    assert archive.testzip() is None
    names = set(archive.namelist())
    assert 'native/ArtLoaderProbe' in names
    assert 'native/lib/libart7-runtime-probe.so' in names
    assert 'native/lib/libstdc++.so.6' in names
    assert 'native/lib/libgcc_s.so.1' in names
    text = archive.read('META-INF/MANIFEST.MF').decode('utf-8')
    assert 'Application-Requires-System: BlackBerry 10/10.3.1.0' in text
    assert 'Application-Development-Mode: true' in text
    assert 'Entry-Point-Key: ArtLoaderProbe' in text
    for index, line in enumerate(text.splitlines()):
        if line.startswith('Archive-Asset-Name: '):
            name = line.split(': ', 1)[1]
            expected = text.splitlines()[index + 1].split(': ', 1)[1]
            actual = base64.urlsafe_b64encode(hashlib.sha512(archive.read(name)).digest()).decode().rstrip('=')
            assert actual == expected, f'SHA-512 mismatch: {name}'
    art_size = len(archive.read('native/lib/libart7-runtime-probe.so'))
    runtime_sizes = {name: len(archive.read(name)) for name in (
        'native/lib/libstdc++.so.6', 'native/lib/libgcc_s.so.1')}
print(f'BAR verified: {len(names)-1} payloads, manifest metadata, and ZIP integrity')
print(f'ART payload bytes: {art_size}')
print(f'Bundled GCC runtime bytes: {runtime_sizes}')
PY

printf '\nCreated unsigned diagnostic BAR: %s/build/out/PassportArtLoaderProbe.bar\n' "$(pwd)"
printf 'This checks dlopen and JNI_CreateJavaVM symbol visibility only; it does not initialize ART or run an APK.\n'
