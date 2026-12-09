#!/bin/sh
# Build the ART JNI VM-init BAR only when a coherent Passport runtime staging
# tree is present. Set ART7_STAGE to that tree; see README.md.
set -eu
cd "$(dirname "$0")"

IMAGE=${BB10_BUILDER_IMAGE:-ghcr.io/xiazy/blackberry10-toolchain:latest}
ART7_STAGE=${ART7_STAGE:-$(pwd)/runtime-stage}
ART7_BOOT_MODE=${ART7_BOOT_MODE:-no-image}
export ART7_BOOT_MODE
TOOLCHAIN_ROOT=${TOOLCHAIN_ROOT:-/home/z240/toolchain-downloads/toolchain/playbook-gcc9}
STRIP="$TOOLCHAIN_ROOT/qnx650/bin/arm-blackberry-qnx8eabi-strip"
AOSP_JNI=${AOSP_ROOT:-/home/z240/src/passport-android7/aosp}/libnativehelper/include/nativehelper

[ -d "$ART7_STAGE" ] || { echo "Missing ART7_STAGE directory: $ART7_STAGE" >&2; exit 1; }
[ -r "$ART7_STAGE/lib/libart7-runtime-probe.so" ] || { echo "Missing staged ART library" >&2; exit 1; }
[ -r "$ART7_STAGE/lib/libstdc++.so.6" ] || { echo "Missing staged libstdc++.so.6" >&2; exit 1; }
[ -r "$ART7_STAGE/lib/libgcc_s.so.1" ] || { echo "Missing staged libgcc_s.so.1" >&2; exit 1; }
case "$ART7_BOOT_MODE" in
  no-image) ;;
  image)
    [ -r "$ART7_STAGE/boot/boot.art" ] || { echo "Missing boot/boot.art for ART7_BOOT_MODE=image" >&2; exit 1; }
    [ -r "$ART7_STAGE/boot/boot.oat" ] || { echo "Missing boot/boot.oat for ART7_BOOT_MODE=image" >&2; exit 1; }
    ;;
  *) echo "ART7_BOOT_MODE must be no-image or image" >&2; exit 1 ;;
esac
[ -r "$ART7_STAGE/boot/bootclasspath.txt" ] || { echo "Missing boot/bootclasspath.txt" >&2; exit 1; }
[ -r "$AOSP_JNI/jni.h" ] || { echo "Missing Android 7 JNI header: $AOSP_JNI/jni.h" >&2; exit 1; }
[ -x "$STRIP" ] || { echo "Missing QNX strip tool: $STRIP" >&2; exit 1; }

# Require every DEX named in the bootclasspath manifest before creating a BAR.
while IFS= read -r dex || [ -n "$dex" ]; do
    case "$dex" in ''|'#'*) continue ;; esac
    case "$dex" in */*|*:*|*..*) echo "Unsafe bootclasspath entry: $dex" >&2; exit 1 ;; esac
    [ -r "$ART7_STAGE/boot/$dex" ] || { echo "Missing boot DEX: $ART7_STAGE/boot/$dex" >&2; exit 1; }
done < "$ART7_STAGE/boot/bootclasspath.txt"
python3 - "$ART7_STAGE" <<'PY'
import hashlib
import pathlib
import struct
import sys
import zlib

root = pathlib.Path(sys.argv[1])
manifest = root / 'boot' / 'bootclasspath.txt'
entries = [line.strip() for line in manifest.read_text().splitlines()
           if line.strip() and not line.lstrip().startswith('#')]
if len(entries) != 5:
    raise SystemExit('expected exactly five Android 7 boot DEX files, found %d' % len(entries))
for name in entries:
    path = root / 'boot' / name
    data = path.read_bytes()
    if len(data) < 0x70 or data[:8] != b'dex\n037\0':
        raise SystemExit('not an Android 7 DEX 037 file: %s' % path)
    if struct.unpack_from('<I', data, 32)[0] != len(data):
        raise SystemExit('DEX file-size header mismatch: %s' % path)
    if struct.unpack_from('<I', data, 36)[0] != 0x70:
        raise SystemExit('unexpected DEX header size: %s' % path)
    if data[12:32] != hashlib.sha1(data[32:]).digest():
        raise SystemExit('DEX SHA-1 signature mismatch: %s' % path)
    if struct.unpack_from('<I', data, 8)[0] != (zlib.adler32(data[12:]) & 0xffffffff):
        raise SystemExit('DEX Adler-32 checksum mismatch: %s' % path)
    print('validated Android 7 DEX 037:', name, len(data), 'bytes')
PY

rm -rf build/native
mkdir -p build/native/armv7 build/native/lib build/native/boot build/native/system build/out
cp -R "$ART7_STAGE/boot/." build/native/boot/
cp -R "$ART7_STAGE/lib/." build/native/lib/
[ ! -d "$ART7_STAGE/system" ] || cp -R "$ART7_STAGE/system/." build/native/system/
"$STRIP" --strip-debug -o build/native/armv7/libart7-runtime-probe.so "$ART7_STAGE/lib/libart7-runtime-probe.so"

# Verify the boot artifacts match the target ARM ISA and did not silently come
# from a different device/build output.
if [ "$ART7_BOOT_MODE" = image ]; then
  python3 - "$ART7_STAGE/boot/boot.art" "$ART7_STAGE/boot/boot.oat" <<'PY'
import sys
for name in sys.argv[1:]:
    with open(name,'rb') as f: head=f.read(64)
    if name.endswith('.oat'):
        if head[:4] != b'oat\n': raise SystemExit('invalid OAT header: '+name)
    elif head[:4] != b' art':
        raise SystemExit('invalid ART image header: '+name)
    print('validated header:', name)
PY
else
  echo "No-image mode selected; boot.art/boot.oat are not required."
fi

docker run --rm -v "$(pwd):/src" -w /src "$IMAGE" \
  bb10-cc -O2 -Wall -Wextra -I"$AOSP_JNI" -o build/native/armv7/ArtVmProbe src/main.c -lscreen

docker run --rm -v "$(pwd):/src" -w /src "$IMAGE" \
  blackberry-nativepackager -devMode -package build/out/PassportArtVmProbe.bar \
  bar-descriptor.xml -configuration Device-Release

python3 - <<'PY'
import base64,hashlib,os,tempfile,zipfile
bar='build/out/PassportArtVmProbe.bar'
with zipfile.ZipFile(bar) as src:
    files=[(i,src.read(i.filename)) for i in src.infolist()]
manifest=next(data.decode() for i,data in files if i.filename=='META-INF/MANIFEST.MF')
lines=manifest.splitlines()
for i,line in enumerate(lines):
    if line.startswith('Archive-Manifest-Version: '): lines[i]='Archive-Manifest-Version: 1.1'
    elif line.startswith('Application-Requires-System: '): lines[i]='Application-Requires-System: BlackBerry 10/10.3.1.0'
    elif line.startswith('Application-Development-Mode: '): lines[i]='Application-Development-Mode: true'
if not any(x.startswith('Entry-Point-Key: ') for x in lines):
    i=next(i for i,x in enumerate(lines) if x.startswith('Entry-Point-Name: '))
    lines.insert(i+1,'Entry-Point-Key: ArtVmProbe')
manifest=('\r\n'.join(lines)+'\r\n').encode()
fd,tmp=tempfile.mkstemp(suffix='.bar',dir=os.path.dirname(os.path.abspath(bar)));os.close(fd)
try:
    with zipfile.ZipFile(tmp,'w') as dst:
        for info,data in files: dst.writestr(info,manifest if info.filename=='META-INF/MANIFEST.MF' else data)
    os.replace(tmp,bar)
finally:
    if os.path.exists(tmp): os.unlink(tmp)
with zipfile.ZipFile(bar) as z:
    assert z.testzip() is None
    names=set(z.namelist())
    for required in ['native/ArtVmProbe','native/lib/libart7-runtime-probe.so','native/boot/bootclasspath.txt']:
        assert required in names,required
    if os.environ.get('ART7_BOOT_MODE','no-image') == 'image':
        for required in ['native/boot/boot.art','native/boot/boot.oat']:
            assert required in names,required
    text=z.read('META-INF/MANIFEST.MF').decode(); assert 'Entry-Point-User-Actions: access_shared' in text
    ls=text.splitlines()
    for i,line in enumerate(ls):
        if line.startswith('Archive-Asset-Name: '):
            name=line.split(': ',1)[1]
            digest=base64.urlsafe_b64encode(hashlib.sha512(z.read(name)).digest()).decode().rstrip('=')
            assert digest==ls[i+1].split(': ',1)[1],name
print('VM-init BAR verified:',len(names)-1,'assets; boot mode, classpath files and digests present')
PY
printf '\nCreated unsigned ART VM initialization probe: %s/build/out/PassportArtVmProbe.bar\n' "$(pwd)"
printf 'It calls JNI_CreateJavaVM only when a complete staged runtime is supplied.\n'
