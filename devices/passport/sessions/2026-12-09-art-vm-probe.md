# Passport ART VM probe — live capture, 2026-12-09

## Result

BAR `PassportArtVmProbe` is installed and running on the owner's Passport. The
live process is PID `97333481`, executable `/native/ArtVmProbe`, application id
`dev.passport.artvmprobe.testDev__artvmprobe4cd399__`. Its main thread remains
`RUNNING`. Do not infer JNI success: `JNI_CreateJavaVM` has not returned in the
captured session, and the Documents log has no `JNI_CreateJavaVM returned` or
`ART RESULT` line.

## Inputs confirmed on device

- Screen UI posted successfully.
- Writable `ANDROID_DATA` directory was created in shared Documents.
- ART shared object, `libjavacore.so`, and `libopenjdk.so` were found.
- All five ordered boot-class-path DEX files were found.
- `pidin -p 97333481 map` showed ART, `libjavacore`, `libnativehelper`,
  `libopenjdk`, `libopenjdkjvm`, ICU, GCC C++ runtimes, and the five DEX files
  mapped in the process.
- ART emitted the expected log for the intentionally missing image and fell
  back to imageless operation (`-Xnoimage-dex2oat`). This is not itself a
  failure; the probe deliberately selects no-image mode.

## Last ART log progress

The sandbox log at
`/accounts/1000/appdata/dev.passport.artvmprobe.testDev__artvmprobe4cd399__/logs/log`
ends after JNI registration of `java/lang/UNIXProcess` native methods. Earlier
lines show registrations for zip/JAR, file I/O, NIO, Character, Float/Double,
StrictMath/Math, ProcessEnvironment, Runtime, System, and Shutdown.

The shared Documents log remains 2,480 bytes and ends at the flushed
`CALL: JNI_CreateJavaVM(...)` line. It is therefore stale while the call is in
progress; the sandbox log is the useful live ART diagnostic.

## Native process capture

Read-only `pidin` captures:

- PID `97333481`, one thread (`tid 1`, `main`), state `RUNNING`.
- `pidin -p 97333481 map` showed about 419 MiB data and roughly 8 MiB mapped
  physical memory; no system partition changes were made.
- Repeated `pidin -p 97333481 times` samples showed user CPU time slowly rising
  (about 2h14m to 2h18m in the device's accumulated display) and system time
  around 1.45 s. This indicates it is not simply asleep, but does not prove an
  infinite loop.
- `pidin -p 97333481 backtrace` returned shallow, changing raw addresses. Some
  PCs were in the mapped `libscreen.so.1` range, later samples also returned
  raw addresses without symbols. The installed SDK `libscreen.so.1` symbol
  table identifies `screen_get_event` near the corresponding relative code
  range, but the available capture is not a reliable full unwind and must not
  be treated as a definitive ART stack trace.
- `pidin -p 97333481 regs` and `threads` were queried read-only. No debugger
  attach, process stop, signal, or kill command was issued.

## Next diagnostic step

Keep the existing probe process alive and sample the sandbox log, PID state,
CPU time, registers, and backtrace again. For a decisive trace, obtain a QNX
8.0 ARM debugger / symbol-aware stack unwinder compatible with the Passport
and attach non-destructively to the running PID, if the device permits it.
The current PlayBook GCC toolchain in this workspace has `addr2line` and
`objdump` but no compatible GDB. Do not stop the probe merely to retrieve its
log; its files can be read over devuser SSH while it runs.
