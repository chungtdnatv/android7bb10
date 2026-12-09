# Passport ART VM initialization probe

This is the next-stage BAR harness. Unlike the loader probe, it is intended to
call `JNI_CreateJavaVM` and report whether Android 7 ART initializes on the
Passport. It does **not** execute DEX or install/run an Android application.

## Building and staging the required runtime

The default probe mode is `no-image`: Android 7 ART supports initializing the
class linker from boot-class-path DEX files without a precompiled image. The
probe passes an intentionally missing `-Ximage` plus `-Xnoimage-dex2oat` and
`-Xnodex2oat`, matching the strategy in AOSP's Android 7 no-image ART test.
This isolates ART initialization on QNX without writing a boot image, but it
still requires the complete Android 7 core boot class path and does not prove
framework/APK compatibility. Set `ART7_STAGE` to a directory with this layout:

```text
<stage>/
  lib/libart7-runtime-probe.so
  lib/libstdc++.so.6
  lib/libgcc_s.so.1
  boot/bootclasspath.txt
  boot/<each boot-class-path DEX file listed in bootclasspath.txt>
  system/                 # Android 7 runtime files/properties as required
```

`bootclasspath.txt` is a newline-separated list of DEX filenames in `boot/`.
The AOSP Android 7 no-image test uses `core-libart`, `core-oj`, `conscrypt`,
`okhttp`, and `bouncycastle`; for this probe list their DEX files in that
order, built from Android 7.1.2_r39 source with a consistent ART/libcore
revision. The BAR build requires exactly five staged Android 7 DEX 037 files, validates each file's size, SHA-1 signature and Adler-32 checksum, then validates the BAR asset digests.
`ART7_BOOT_MODE=no-image` is the default and passes ART's
`-Xnoimage-dex2oat`/`-Xnodex2oat` options.

To test a full precompiled boot image later, stage matching `boot/boot.art`
and `boot/boot.oat` beside the same class-path files and set
`ART7_BOOT_MODE=image`. The builder then checks the image/OAT magic headers.
Never mix revisions or substitute Android 6 artifacts.

Build from Ubuntu WSL after producing the required DEX staging tree:

```sh
ART7_STAGE=/path/to/passport-art7-stage sh build.sh
```

## Current build-host result

The external Android 7.1.2_r39 AOSP checkout now builds all five matching
classpath JARs using the source-pinned Java libraries and Jack compiler:
`core-libart`, `core-oj`, `conscrypt`, `okhttp`, and `bouncycastle`. Their
`classes.dex` payloads have Android DEX 037 headers and are staged as the
ordered files in `boot/bootclasspath.txt`. The staged ART shared library is the
previously linked QNX ARM ELF; the staging tree also contains the matching
QNX GCC 9 `libstdc++.so.6`/`libgcc_s.so.1` and the Android 7 ICU data file.

Rebuild the libraries and refresh the staging tree with the external build
checkout at `/home/z240/src/passport-android7/aosp`. Jack must use direct mode
because the background Jack server TLS endpoint does not work in this WSL
setup:

```sh
export JACK_SERVER=false
export JACK_REPOSITORY=/home/z240/src/passport-android7/aosp/prebuilts/sdk/tools/jacks
export JACK_VERSION=3.36.CANDIDATE
source build/envsetup.sh
lunch passport_art_runtime-eng
make -j4 core-oj core-libart conscrypt okhttp bouncycastle
```

The latest VM-probe BAR in this workspace includes the five classpath DEX
files, QNX ART/GCC runtime libraries, Android 7 ICU data, and Android 7 JNI
support libraries `libjavacore.so`, `libopenjdk.so`, `libnativehelper.so`, and
`libopenjdkjvm.so`. Static checks confirmed ARM EABI5 ELFs, DEX 037 headers and
checksums, ZIP integrity, and all asset SHA-512 manifest digests. These checks
establish that inputs were packaged, not that the libraries link or initialize
successfully on a Passport.

The unsigned BAR opens a native Screen dashboard showing the Android 7.1.2
Passport PoC scope and runtime inputs. It displays `VM STARTING` while the ART
initialization call is in progress, `VM READY` only after `JNI_CreateJavaVM`
returns success with non-null pointers, or `CHECK FAILED` if initialization
returns without success. The dashboard is a native QNX UI, not proof that an
Android APK ran. A live successful `JNI_CreateJavaVM` result has not yet been
confirmed from the Passport in this workspace. Image mode also requires a
matching Android 7.1.2 ARM boot image/OAT pair.
## What the BAR tests

It checks the ART library, Android 7 JNI support libraries, and boot-classpath
DEX files before calling the VM; sets `ANDROID_ROOT` and `ANDROID_DATA` inside
the app sandbox; passes explicit `-Xbootclasspath`, `-Ximage`, heap limits and
`-Xcheck:jni` options to `JNI_CreateJavaVM`; then records the return code and
resulting VM/JNI pointers. The shared log is
`/accounts/1000/shared/documents/Passport ART VM Probe.log`. The UI turns green before ART checks begin, confirming the probe UI is running.
Check the shared log for `ART RESULT`: it records success only if
`JNI_CreateJavaVM` returned `JNI_OK` with non-null pointers. Missing JNI
libraries or boot inputs produce `BLOCKED` and do not call ART. The initial
dashboard alone does not indicate ART success; only `VM READY` does. VM startup
may take time and consume memory; the test uses a 128 MiB max heap and performs
no device writes beyond its Documents log and sandbox runtime data directory.
