# Swoop: PS4 homebrew downloader shell with self-update

## Intent

A PS4 homebrew app (fPKG) that will grow into a downloader tool. For now it is only the shell: a "Coming soon" main screen, and a Settings screen (Options button) whose single feature is self-update from GitHub Releases, so dev builds reach the console without FTP-ing PKGs every time.

## Goals

1. OpenOrbis toolchain build -> fPKG installable on PS4 firmware 12.00 + GoldHEN.
2. Main screen shows "Coming soon".
3. Options opens Settings; Circle returns to main.
4. Settings shows the current version and an Update row: check the latest GitHub release, and if newer, register a BGFT download+install task for the PKG.
5. A one-command release script: build PKG -> `gh release create` with `app.pkg` and `version.txt` assets.

## Non-goals

- Actual downloader functionality (comes later, explained by the owner)
- FTP or local network transfer of packages
- Update channels, rollback, delta updates
- Settings beyond Update
- PS5 or other firmware

## Anti-goals

- Update still requires manual transfer
- Update installs but Swoop crashes on launch afterwards
- The version check can never reach GitHub (mitigated by fallbacks, not fatal)

## Constraints

- PS4 firmware 12.00, GoldHEN (>= 2.4b18.4) with Remote Package Install enabled; console available for testing; logs readable via GoldHEN klog/FTP.
- OpenOrbis PS4 Toolchain (free SDK), clang/lld, LibOrbisPkg for fPKG generation.
- UI: SDL2 + freetype (both shipped with the OpenOrbis samples), SDL controller events for pad input.
- Public GitHub repo; stable releases only (`releases/latest/download/...` URLs).
- Identity frozen: `Swoop`, TITLE_ID `BREW00101`, CONTENT_ID `IV0000-BREW00101_00-SWOOP00000000000`; version `0.1.0` in `src/config.h`.
- Runtime data directory: `/data/swoop/`.

## Approaches considered (decided)

Update install:
- A. **BGFT system downloader (chosen)**: hands the PKG URL to the PS4's background file transfer service, which downloads and installs it properly, with system notifications. Mirrors flatz's ps4_remote_pkg_installer; GoldHEN's Remote Package Install provides the needed ShellCore patches.
- B. Download to `/data/pkg` and use GoldHEN's internal installer: simplest, but unclear how much can be triggered from inside the app.
- C. Call `sceAppInstUtilAppInstallPkg` directly: known to install packages that then crash on launch without ShellCore patches.

Version check:
- A. GitHub API JSON parsing.
- B. **Fixed "latest" download URLs plus a plain-text `version.txt` release asset (chosen)**: no JSON parser needed.
- C. No check; always hand the latest `app.pkg` URL to BGFT (fallback if in-app HTTPS proves unreliable).

UI:
- A. **SDL2 + freetype (chosen)**: shipped samples.
- B. Raw videoOut + freetype graphics sample.

## Design

### Screens

- MAIN: "Swoop" + "Coming soon".
- SETTINGS: Update row with state: idle / checking / up to date / update available vX (Cross installs) / registering / registered / error. Shows the current version.

Input: Options opens Settings, Circle goes back, Cross selects, Up/Down navigates.

### Update flow

1. GET `https://github.com/<owner>/<repo>/releases/latest/download/version.txt`, compare with `APP_VERSION`.
2. If newer: GET (Range 0-0) `.../latest/download/app.pkg`, follow the redirect to the signed `objects.githubusercontent.com` URL, read Content-Length.
3. `sceBgftInitialize` -> foreground user -> `SceBgftDownloadParam` (id = CONTENT_ID, contentUrl = resolved URL, packageSize, packageType/subType per flatz's installer, CDN query disabled) -> `sceBgftDownloadRegisterTask`.
4. Show "update registered, app will close", quit so the install can proceed.
5. Write `/data/swoop/update.state` (target version). Next launch: if the version is unchanged, Settings shows "last update didn't apply, reinstall from USB".

### Package type ladder (spike decides)

Base fPKG reinstalled over the same CONTENT_ID -> patch PKG (LibOrbisPkg supports patch projects) -> approach B (`/data/pkg` + GoldHEN installer). Verified on the console in the spike task.

### Networking

Thin `libSceHttp`/`libSceSsl` wrapper following the OpenOrbis `net_http` sample (SSL callback accepting certs; PS4 CA trust toward GitHub is uncertain). Fallback if in-app HTTPS proves unreliable: hand the PKG URL to BGFT without a version check (BGFT does its own TLS).

### Release pipeline

Fully automatic (at the owner's request, no local scripts): every push to `main` runs `.github/workflows/release.yml`, which installs the toolchain, builds the PKG with an auto-bumped version (`0.1.<run_number>`, written into `src/config.h`), and publishes a GitHub release with `app.pkg` and `version.txt`.

### Layout

```
swoop/
  Makefile
  src/ (main.c, ui.c/.h, update.c/.h, net.c/.h, bgft.c/.h, version.c/.h, config.h)
  assets/ (font)
  sce_module/ (libc.prx, libSceFios2.prx)
  sce_sys/ (icon0.png, param.sfo)
  scripts/ (release.sh, gen_sfo.py)
  tests/
```

### Milestones

- M0: toolchain installed; hello-world PKG runs on the console.
- M1 spike: HTTPS fetch of version.txt from the console; BGFT task with the GitHub PKG URL installs successfully (package-type ladder).
- M2: UI shell (Coming soon, Options -> Settings).
- M3: update flow + status states.
- M4: release automation.
- M5: polish (icon, param.sfo, README).

### Risks

TLS to GitHub from the app; BGFT redirect/TLS; exact BGFT params for an app PKG; install-over-running-app requires quitting; certificate validation skipped in v1.
