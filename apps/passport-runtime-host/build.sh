#!/bin/sh
# Build an unsigned development BAR containing the native QNX ARM host probe.
# This is a packaging smoke test only; it does not contain ART or install to a device.
set -eu
cd "$(dirname "$0")"

IMAGE=${BB10_BUILDER_IMAGE:-ghcr.io/xiazy/blackberry10-toolchain:latest}
SOURCE_DIR=$(pwd)

mkdir -p build/native/armv7 build/out

docker run --rm \
  -v "$SOURCE_DIR:/src" \
  -w /src \
  "$IMAGE" \
  bb10-cc -O2 -Wall -Wextra -o build/native/armv7/AndroidRuntimeHost src/main.c -lscreen

docker run --rm \
  -v "$SOURCE_DIR:/src" \
  -w /src \
  "$IMAGE" \
  blackberry-nativepackager \
    -devMode \
    -package build/out/AndroidRuntimeHost.bar \
    bar-descriptor.xml \
    -configuration Device-Release

python3 - <<'PY'
import base64
import hashlib
import os
import tempfile
import zipfile
from pathlib import Path

bar = Path('build/out/AndroidRuntimeHost.bar')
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
    lines.insert(index + 1, 'Entry-Point-Key: AndroidRuntimeHost')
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
    text = archive.read('META-INF/MANIFEST.MF').decode('utf-8')
    assert 'Application-Requires-System: BlackBerry 10/10.3.1.0' in text
    assert 'Application-Development-Mode: true' in text
    assert 'Entry-Point-Key: AndroidRuntimeHost' in text
    assert 'Entry-Point: app/native/AndroidRuntimeHost' in text
    assert 'native/AndroidRuntimeHost' in archive.namelist()
    icon_line = next(line for line in lines if line.startswith('Entry-Point-Icon: '))
    icon_path = icon_line.split(': ', 1)[1]
    assert icon_path in archive.namelist(), f'missing entry-point icon: {icon_path}'
    lines = text.splitlines()
    assets = {}
    for index, line in enumerate(lines):
        if line.startswith('Archive-Asset-Name: '):
            name = line.split(': ', 1)[1]
            expected = lines[index + 1].split(': ', 1)[1]
            actual = base64.urlsafe_b64encode(hashlib.sha512(archive.read(name)).digest()).decode().rstrip('=')
            assert actual == expected, f'SHA-512 mismatch: {name}'
            assets[name] = expected
    assert set(assets) == set(archive.namelist()) - {'META-INF/MANIFEST.MF'}
    print(f'BAR verified: {len(assets)} assets, SHA-512 digests, dev-mode metadata, ARM entry point')
PY

printf '\nCreated unsigned development BAR: %s/build/out/AndroidRuntimeHost.bar\n' "$SOURCE_DIR"
printf 'This command did not sign, deploy, or install the BAR.\n'
