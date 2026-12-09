# Passport Android Runtime Host — packaging probe

This BAR is a native QNX ABI smoke test for the Android 7.1.2 runtime port.
It contains no ART, Android framework libraries, or Android APK. On launch it
checks monotonic clock access, pthread mutex/condition and timed rwlock APIs,
`mmap`/`mprotect`, and `dlopen`/`dlsym`, then shows `A7 ABI` on success or `A7 ERR`
on failure for about 30 seconds. Its log records each check under
`$HOME/android-runtime-host.log`.

## Build

From this directory:

```sh
sh build.sh
```

The script uses `ghcr.io/xiazy/blackberry10-toolchain:latest` by default. Set
`BB10_BUILDER_IMAGE` to use a different compatible image. It produces:

- `build/native/armv7/AndroidRuntimeHost` — QNX ARM executable
- `build/out/AndroidRuntimeHost.bar` — unsigned development BAR

The script asks the packager to list the BAR contents after packaging. It does
not sign, deploy, install, or contact a device.

## Device-install gate

The owner confirms the Passport is on BB10 10.3.3.3126, rooted, in
Development Mode, and reachable on Wi-Fi at `192.168.0.235`. Rooted BB10s can
use the phone's own package installer (`sud_install_package_2`) over root SSH;
this avoids relying on a debug token. The QNX 6.2 SSH server requires legacy
SSH algorithms scoped to this connection.

The owner reports the console-only build installed but showed nothing because
it printed to stdout and exited immediately. The Screen build 0.1.0.2 is now
reported installed and showing `A7 OK` on the Passport. The WSL build host has
no root SSH key configured, so device testing is being done by the owner. Host
checks do not prove ART or APK execution.

## Device result and next milestone

The owner reports that BAR 0.1.0.2 installed and displayed the blue `A7 OK`
screen on the Passport. This confirms the basic native app launch and Screen
presentation path only. BAR 0.1.0.3 adds QNX ABI probes and has been rebuilt
with the corrected `mprotect` check; its on-device result is not yet known. The
unsigned BAR is `build/out/AndroidRuntimeHost.bar` (SHA-256
`1dbbc2df240412e1b3ed76af0916afc83692e7b2259823ed35b93c575f2c4dfb`). Install
it on the Passport and launch it: a blue `A7 ABI` screen means all probes
passed; a red `A7 ERR` screen means at least one failed. The app writes details
to `$HOME/android-runtime-host.log`; report the screen result and, if it shows
`A7 ERR`, the log contents. ART, DEX, and APK execution remain unverified.

From a host that has authorized root SSH access, later BAR updates can use the
scoped compatibility helper (no global SSH settings are changed):

```sh
./install-rooted.sh root@192.168.0.235 build/out/AndroidRuntimeHost.bar
```

Set `IDENTITY_FILE=/path/to/key` if the root key is not in the SSH agent/default
locations.
