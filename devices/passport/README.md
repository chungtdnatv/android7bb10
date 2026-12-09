# BlackBerry Passport (SQW100) — Android/QNX runtime port track

Target reported by the owner: **BB10 10.3.3.3126**. This is a device-specific
bring-up track for the shared ART-on-QNX code. It is **not a flashable Android
ROM** and is not yet validated on Passport hardware. Do not use Q20 boot, root,
or flash instructions on Passport.

## Known hardware/platform differences

- Passport family: SQW100 variants; verify the exact variant before any
  device-specific work. Public hardware references identify the platform as
  Qualcomm MSM8974 (32-bit ARM/Krait), versus MSM8960 on the Q20 Classic.
- The Passport display is square and commonly specified as 1440x1440. This
  track's build.prop values are provisional: read actual Screen dimensions,
  stride, pixel format and effective DPI from the target device first.
- Keyboard, touch/display services, system image, QNX build and device
  identity are not assumed identical to the Classic.

## Shared implementation and device profile

The ART ARM/Quick runtime remains shared. The build runner currently selects
`--instruction-set-variant=krait`, a plausible starting point for MSM8974,
but it must be checked against the exact QNX runtime/CPU on the Passport.

The Passport property profile is `runtime/art-qnx/device/passport/build.prop`.
The classic profile remains the default. A host staging build can select the
Passport profile without modifying the default:

```sh
make -f art-qnx.mk stage \
  DEVICE_PROFILE="$PWD/device/passport/build.prop" \
  STAGE_DIR=build/stage-passport
```

The generated stage is only a host artifact. It does not install or flash
anything. The existing deployment inputs (AOSP sources, Android 6 boot dexes,
QNX toolchain and framework artifacts) are separate, mostly local/gitignored
prerequisites; this checkout does not include a ready Passport package.

## Bring-up gates (in order)

1. Confirm the exact model/SQW variant and BB10 build on the device; record
   QNX uname, CPU ABI and Screen version. The owner reports 10.3.3.3126, but
   the local ROM archive is named 3216 and is not evidence of the installed OS.
2. Use an authorized BAR install/launch route. The owner confirms native BAR
   0.1.0.2 installed and opened on the Passport; it displayed `A7 OK`. This
   proves the basic native-app launch and Screen presentation path only. Do not
   bypass token or device security policy.
3. With a read-only Screen diagnostic, record display count, dimensions,
   stride, supported formats, density and whether a non-privileged process can
   create/map/post a window. Do not kill services or change system partitions.
4. Confirm the runtime libraries and QNX ABI expected by `libart.so`,
   `libjavacore.so`, libscreen and ICU. Keep the existing Q20 baseline intact.
5. Build and stage using the Passport profile; first run headless ART/DEX
   checks. Then attempt a non-persistent user-space window test only after
   confirming the device and recovery path.
6. Validate touch-coordinate mapping, keyboard/trackpad events, density,
   orientation and app layout separately from the Q20. Save logs and a frame
   capture before claiming display support.

## Current status

Latest live ART VM probe capture: [2026-12-09 session](sessions/2026-12-09-art-vm-probe.md).
The probe reaches ART's imageless startup and registers JNI natives through
`java/lang/UNIXProcess`, but `JNI_CreateJavaVM` has not returned in the captured
run; PID 97333481 remains running. This is an initialization hang/progress
issue to diagnose, not proof of successful VM startup or APK execution.

- [x] Isolated Passport profile and device notes created.
- [x] Built and offline-verified unsigned native QNX ARM BAR 0.1.0.2,
      including its icon and Screen-linked entry point. The owner reports it
      installed and displayed `A7 OK` on the Passport; it contains no ART.
- [x] Facade accepts configurable screen width and height; Q20 defaults stay
      720x720.
- [ ] Confirm profile values on a real Passport; current 1440x1440 / 453 dpi
      values are estimates, not test results.
- [ ] Verify the ART runtime/ELF ABI and framework dependencies on Passport.
- [ ] ART VM startup completion and headless APK checks on target.
- [ ] Screen/window, input, keyboard and app layout validation on target.
- [ ] Package a reproducible user-space demo after hardware validation.
