# Swoop

A PS4 homebrew app, packaged as an fPKG. Right now it is a shell: a
"Coming soon" main screen, and a Settings screen with self-update.

## Install

1. Get `app.pkg` (built locally or from the latest GitHub release).
2. Install it with the PS4 package installer (USB drive, or GoldHEN's
   Remote Package Install).
3. Launch Swoop.

Requires PS4 firmware 12.00 with GoldHEN (Remote Package Install enabled
for updates).

## Update

Press **Options** → **Update** → check → **Cross** to install. The console
downloads and installs the latest GitHub release in the background; Swoop
closes itself so the install can finish.

## Build

```sh
source scripts/env.sh
make pkg
```

Requires the [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain)
at `~/ps4/openorbis`, clang/lld, and OpenSSL 1.1 (the bundled PKG tool
needs it; `scripts/env.sh` points at `~/ps4/openssl11`).

## Releases

Every push to `main` runs `.github/workflows/release.yml`: it builds the
PKG and publishes `app.pkg` + `version.txt` as a GitHub release, so the
console can always update to the newest build.

## Recovery

If an update leaves the app unable to launch, reinstall `app.pkg` from a
USB drive with the package installer.
