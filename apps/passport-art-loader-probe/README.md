# Passport ART loader probe

A separate diagnostic BAR for the Android 7.1.2 ARM ART shared library. The
probe is deliberately limited: it calls `dlopen()` on the bundled library,
checks that `JNI_CreateJavaVM` is visible, writes the full diagnostic log to
`/accounts/1000/shared/documents/Passport ART Loader Probe.log` (the Documents
folder in the BlackBerry File Manager). Green means ART load/symbol check passed
and the shared log opened; amber means ART loaded but the log could not be
written; red means ART load/symbol check failed. It requests BB10's
`access_shared` permission for the shared-storage write. It does **not** call
`JNI_CreateJavaVM`, create an ART runtime, load DEX, or execute an APK. Green is
only evidence that BB10's loader accepted the shared library and exposed that
symbol.

## Build

From this directory, in Ubuntu WSL:

```sh
sh build.sh
```

Defaults point to the AOSP checkout at
`/home/z240/src/passport-android7/aosp/.art7-build/targeted-qnx/libart7-runtime-probe.so`
and the PlayBook GCC 9.3 toolchain at
`/home/z240/toolchain-downloads/toolchain/playbook-gcc9`. Override with
`AOSP_ART_SO` and `TOOLCHAIN_ROOT` when appropriate. The script strips debug
sections from a staged copy (about 21 MB in the current build), builds the
native QNX BAR via Docker, and checks package structure and asset digests. It
does not sign, deploy, or install the BAR.

Output: `build/out/PassportArtLoaderProbe.bar` (unsigned development BAR).

## Device result

The earlier BAR version wrote its log to the app's private `$HOME`, which is
not readily visible in the File Manager. Version 0.1.2 writes to
`/accounts/1000/shared/documents/Passport ART Loader Probe.log` and requests
`access_shared`. After installing and launching this update, open File Manager
→ Documents → **Passport ART Loader Probe.log**. Confirm that the file exists
and contains the complete run, then share its text. If the file is still absent,
report that and the screen colour; the BAR prints an open/write failure to its
console, and device-side permission/path troubleshooting will be needed. The
supplied logs show BB10 sets `argv[0]` to an app identifier, and `dlopen()` by
name still could not locate the library despite the BAR's `LD_LIBRARY_PATH`.
The owner-provided v0.1.6.1 log confirms that the ART shared object exists in
`/accounts/1000/appdata/<app-id>/app/native/lib/` and that `dlopen()` succeeds;
`JNI_CreateJavaVM` is visible. Thus the earlier library-not-found issue is
resolved for loading the ART ELF. The log lines saying the bundled C++ runtimes
are missing are inconclusive: the probe checked `lib/...` relative to the
appdata working directory, while packaged libraries are under
`app/native/lib`. Do not infer from those lines that the bundled runtimes were
loaded, nor that system runtimes were used. Most importantly, this BAR did not
call `JNI_CreateJavaVM`; it proves neither ART initialization nor DEX/APK
execution.

The Android 7 host checkout currently has no built boot image (`boot.art` /
`boot.oat`) or staged boot-classpath JAR/DEX set for the Passport. These are
required inputs to a meaningful JNI VM-startup test. The next implementation
step is to build/package a coherent Android 7 boot class path and boot image
for the Passport, verify its ISA/profile and dependencies, then add a BAR that
calls `JNI_CreateJavaVM` with those explicit paths and logs the full result. Even if it passes, the
next milestone is supplying a consistent ART boot class path and boot image,
then safely attempting VM initialization and a DEX smoke test. Android apps
such as Facebook, Messages, LINE, or Instagram are not part of this BAR.
