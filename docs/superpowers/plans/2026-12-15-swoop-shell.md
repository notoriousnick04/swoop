# Swoop Shell Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build the Swoop PS4 homebrew shell (fPKG) with a "Coming soon" screen, a Settings screen, and self-update from GitHub Releases via the console's BGFT downloader.

**Architecture:** A small SDL2 + freetype app: a main loop with a two-screen state machine, a thin libSceHttp/libSceSsl wrapper for the GitHub version check, and a BGFT module that registers the PKG install task. The repo also carries its own PKG build (OpenOrbis Makefile + LibOrbisPkg) and a release script that publishes `app.pkg` and `version.txt` to GitHub Releases.

**Tech Stack:** C (C99), OpenOrbis PS4 Toolchain (clang/lld, libSceHttp, libSceSsl, libSceBgft, libSceAppInstUtil), SDL2 + freetype, LibOrbisPkg, GitHub Releases + `gh` CLI.

**Spec:** `docs/superpowers/specs/2026-12-15-swoop-design.md`

## Global Constraints

- Target: PS4 firmware 12.00, GoldHEN >= 2.4b18.4 with "Remote Package Install" enabled.
- Identity (frozen): title `Swoop`, TITLE_ID `BREW00101`, CONTENT_ID `IV0000-BREW00101_00-SWOOP00000000000`.
- Version lives in `src/config.h` as `APP_VERSION`; semantic versioning `MAJOR.MINOR.PATCH`.
- UI stack: SDL2 + freetype only; no other UI dependencies.
- Update source: public GitHub repo, stable releases only; fixed asset names `app.pkg` and `version.txt` under `releases/latest/download/`.
- No FTP or local-network package transfer in the product; USB/package-installer reinstall is recovery-only.
- Runtime data directory: `/data/swoop/`.
- Toolchain: OpenOrbis PS4 Toolchain with `OO_PS4_TOOLCHAIN` exported.
- Console installs/launches are manual steps performed by the human partner; mark them `[manual]`.

## Review Focus

- Malformed or empty `version.txt`: must surface an error and never offer an update.
- Signed GitHub asset URL: resolve it immediately before BGFT registration; the URL expires.
- Quit timing: the app must quit only after BGFT registration succeeds.
- Missing font asset: MAIN must still run (background only, logged error), not crash.
- Corrupt or missing `/data/swoop/update.state`: ignore it, clear it, continue.

---

### Task 1: Toolchain and hello-world PKG on the console

**Files:**
- Create: `scripts/env.sh` (export `OO_PS4_TOOLCHAIN`)

**Interfaces:**
- Produces: a working `$OO_PS4_TOOLCHAIN` for every later task.

- [ ] **Step 1: Download the latest OpenOrbis release**

```bash
mkdir -p "$HOME/ps4/openorbis"
gh release download --repo OpenOrbis/OpenOrbis-PS4-Toolchain --pattern '*.zip' --dir /tmp/openorbis
unzip -o /tmp/openorbis/*.zip -d /tmp/openorbis/extracted
# If gh is not authenticated yet, download the zip from
# https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases instead.
```

- [ ] **Step 2: Install it and export the toolchain variable**

```bash
cp -r /tmp/openorbis/extracted/*/. "$HOME/ps4/openorbis/"
cat > scripts/env.sh <<'EOF'
export OO_PS4_TOOLCHAIN="$HOME/ps4/openorbis"
export PATH="$OO_PS4_TOOLCHAIN/bin/linux:$PATH"
EOF
source scripts/env.sh
```

Expected: the extracted tree contains `include/`, `lib/`, `samples/`, and `bin/linux/`.

- [ ] **Step 3: Verify clang and lld**

Run: `clang --version && ld.lld --version`
Expected: version output from both (they ship inside the toolchain release).

- [ ] **Step 4: Build the hello_world sample**

```bash
cd "$OO_PS4_TOOLCHAIN/samples/hello_world" && make
```

Expected: `eboot.bin` in the sample directory.

- [ ] **Step 5: Package the sample**

Use LibOrbisPkg (from https://github.com/OpenOrbis/LibOrbisPkg, per its README) with the sample's `pkg.gp4` to produce a `.pkg` (requires `dotnet` if the toolchain release does not ship a prebuilt binary).

- [ ] **Step 6: [manual] Install and run on the console**

Install the PKG through the system package installer (USB or the current FTP workflow) and launch it.

Expected: hello world runs on the PS4. Do not continue until this passes.

---

### Task 2: Repo scaffold; a minimal SDL2 app builds and runs

**Files:**
- Create: `.gitignore`, `Makefile`, `pkg.gp4`, `src/main.c`, `src/config.h`, `scripts/gen_sfo.py`, `sce_sys/param.sfo`, `sce_sys/icon0.png`
- Copy: `sce_module/libc.prx`, `sce_module/libSceFios2.prx` (from the SDL2 sample)

**Interfaces:**
- Produces: `src/config.h` with `APP_TITLE "Swoop"`, `TITLE_ID "BREW00101"`, `CONTENT_ID "IV0000-BREW00101_00-SWOOP00000000000"`, `APP_VERSION "0.1.0"`, `GITHUB_OWNER`, `GITHUB_REPO`, `UPDATE_ASSET_PKG "app.pkg"`, `UPDATE_ASSET_VERSION "version.txt"`, `DATA_DIR "/data/swoop"`.

- [ ] **Step 1: Initialize the repo**

```bash
cd /home/anatolio/Projects/swoop
git init
printf 'x64/\n*.o\n*.elf\neboot.bin\n*.pkg\nversion.txt\n' > .gitignore
```

- [ ] **Step 2: Create `src/config.h`** with the constants listed in Interfaces (owner/repo left as `""` until Task 10).

- [ ] **Step 3: Write `scripts/gen_sfo.py`**

Reads a template `param.sfo` (copied from the SDL2 sample), parses the SFO format (magic `\0PSF`, key table, data table), overrides `TITLE`, `TITLE_ID`, `CONTENT_ID`, `VERSION`, and writes `sce_sys/param.sfo`.

- [ ] **Step 4: Generate `sce_sys/param.sfo`**

Run: `python3 scripts/gen_sfo.py --template /tmp/template.sfo --title Swoop --title-id BREW00101 --content-id IV0000-BREW00101_00-SWOOP00000000000 --version 01.00`
Expected: file exists; re-parsing it prints the four overridden values.

- [ ] **Step 5: Adapt the SDL2 sample Makefile**

Set `TITLE := Swoop`, `VERSION := 0.1.0`, `TITLE_ID := BREW00101`, `CONTENT_ID := IV0000-BREW00101_00-SWOOP00000000000`; link `-lc -lkernel -lSDL2 -lSceUserService -lSceVideoOut -lSceAudioOut -lScePad -lSceSysmodule -lSceFreeType`.

- [ ] **Step 6: Write `src/main.c`**

SDL init (`SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER`), 1920x1080 window, clear to dark blue each frame, event loop until `SDL_QUIT`, then clean shutdown.

- [ ] **Step 7: Build the PKG**

Run: `source scripts/env.sh && make && make pkg`
Expected: `app.pkg` and `eboot.bin` produced without errors.

- [ ] **Step 8: [manual] Install and run on the console**

Expected: a dark blue screen. 

- [ ] **Step 9: Commit**

```bash
git add .gitignore Makefile pkg.gp4 src sce_sys sce_module scripts
git commit -m "scaffold Swoop app: identity config, sfo generator, SDL2 loop, pkg build"
```

---

### Task 3: Freetype text and the MAIN screen

**Files:**
- Create: `src/ui.c`, `src/ui.h`, `assets/font.ttf`
- Modify: `src/main.c`, `Makefile` (link `-lSceFreeType`)

**Interfaces:**
- Produces: `int ui_init(SDL_Renderer *r);` `void ui_quit(void);` `void ui_draw_text(int x, int y, int size, SDL_Color c, const char *text);` `void ui_draw_main(void);`

- [ ] **Step 1: Copy a font** from the SDL2 sample assets (e.g. `VeraMono.ttf`) to `assets/font.ttf`.

- [ ] **Step 2: Implement `ui.c`**

freetype init from `assets/font.ttf`; `ui_draw_text` renders UTF-8 text through a cached glyph blit; if the font is missing, log and make `ui_draw_text` a no-op.

- [ ] **Step 3: Draw MAIN**

`ui_draw_main` renders `Swoop` at 48px and `Coming soon` at 24px, centered.

- [ ] **Step 4: Wire it into `main.c`** and show MAIN every frame.

- [ ] **Step 5: [manual] Console test**

Expected: both strings visible on the PS4.

- [ ] **Step 6: Font-missing check (Review Focus)**

Rename `assets/font.ttf` temporarily, build, run.

Expected: app still launches with background only; the log shows the freetype error; restore the font afterwards.

- [ ] **Step 7: Commit**

```bash
git add src assets Makefile
git commit -m "render MAIN screen text with freetype"
```

---

### Task 4: Screen state machine and SETTINGS screen

**Files:**
- Modify: `src/ui.c`, `src/ui.h`, `src/main.c`

**Interfaces:**
- Produces: `typedef enum { SCREEN_MAIN, SCREEN_SETTINGS } Screen;` `Screen ui_screen(void);` `void ui_set_screen(Screen s);` `void ui_draw_settings(void);` `int ui_settings_selected_row(void);`

- [ ] **Step 1: Add the screen state and dispatch** in `main.c`.

- [ ] **Step 2: Map pad input**

On `SDL_CONTROLLERBUTTONDOWN`: `SDL_CONTROLLER_BUTTON_START` (Options) -> SETTINGS; `SDL_CONTROLLER_BUTTON_B` (Circle) -> MAIN; `SDL_CONTROLLER_BUTTON_A` (Cross) -> activate the selected row; D-pad up/down moves the selection.

- [ ] **Step 3: Draw SETTINGS**

Title `Settings`, line `Swoop 0.1.0` (from `APP_VERSION`), and one row `Update` (highlighted when selected).

- [ ] **Step 4: [manual] Console test**

Expected: Options opens Settings, Circle returns to MAIN, the Update row highlights.

- [ ] **Step 5: Commit**

```bash
git add src
git commit -m "add screen state machine and settings screen"
```

---

### Task 5: Version comparison (host-tested, TDD)

**Files:**
- Create: `src/version.c`, `src/version.h`, `tests/test_version.c`
- Modify: `Makefile` (add `test-host` target using the host `cc`)

**Interfaces:**
- Produces: `int version_compare(const char *a, const char *b);` returns `1` if a > b, `-1` if a < b, `0` if equal, `-2` on parse error.

- [ ] **Step 1: Write the failing tests** in `tests/test_version.c`:

```c
assert(version_compare("0.1.0", "0.2.0") == -1);
assert(version_compare("0.2.0", "0.1.0") == 1);
assert(version_compare("0.1.0", "0.1.0") == 0);
assert(version_compare("1.0", "1.0.0") == 0);
assert(version_compare("0.10.0", "0.9.9") == 1);
assert(version_compare("0.2.0\n", "0.1.0") == 1);
assert(version_compare("garbage", "0.1.0") == -2);
assert(version_compare("", "0.1.0") == -2);
```

- [ ] **Step 2: Run to verify failure**

Run: `cc tests/test_version.c src/version.c -o /tmp/test_version && /tmp/test_version`
Expected: compile error (function undefined).

- [ ] **Step 3: Implement `version.c`**

Split on `.`, parse numeric components (trailing whitespace/newline trimmed, missing components count as 0), compare in order; any non-numeric component returns `-2`.

- [ ] **Step 4: Run to verify pass**

Run: `make test-host`
Expected: all assertions pass.

- [ ] **Step 5: Commit**

```bash
git add src/version.c src/version.h tests/test_version.c Makefile
git commit -m "add semver comparison with host tests"
```

---

### Task 6: HTTP wrapper (libSceHttp/libSceSsl)

**Files:**
- Create: `src/net.c`, `src/net.h`
- Modify: `src/main.c` (temporary debug text), `Makefile` (link `-lSceNet -lSceSsl -lSceHttp -lSceSysmodule`)

**Interfaces:**
- Produces: `int net_init(void);` `void net_shutdown(void);` `int http_get_text(const char *url, char *buf, size_t cap, size_t *len);` `int http_probe(const char *url, char *final_url, size_t cap, uint64_t *content_len);` (returns 0 on success, negative error code otherwise)

- [ ] **Step 1: Implement init/shutdown** following the OpenOrbis `net_http` sample: load NET/HTTP/SSL internal modules, `sceNetInit` + pool, `sceSslInit`, `sceHttpInit`, template with an SSL callback that accepts certificates, set timeouts if available.

- [ ] **Step 2: Implement `http_get_text`**

GET the URL, require status 200, read the body up to `cap - 1`, NUL-terminate.

- [ ] **Step 3: Implement `http_probe`**

GET with header `Range: bytes=0-0`; read the final URL from the response (Location/all headers; consult `$OO_PS4_TOOLCHAIN/include/orbis/Http.h`) and the total size (Content-Range total or Content-Length). Do not read the body.

- [ ] **Step 4: Temporary debug display**

MAIN draws the fetched version.txt body and the probed PKG size.

- [ ] **Step 5: [manual] Console test**

Expected: version.txt content (e.g. `0.1.0`) and the PKG size of the latest release are shown.

- [ ] **Step 6: Network-down check**

Disconnect the PS4 from the network and run again.

Expected: an error message on screen within the timeout; no hang, no crash.

- [ ] **Step 7: Remove the debug display and commit**

```bash
git add src Makefile
git commit -m "add http wrapper for version check and asset probe"
```

---

### Task 7: Update check and state persistence

**Files:**
- Create: `src/update.c`, `src/update.h`
- Modify: `src/ui.c`, `src/main.c`

**Interfaces:**
- Produces:

```c
typedef enum { UPDATE_IDLE, UPDATE_CHECKING, UPDATE_UP_TO_DATE, UPDATE_AVAILABLE,
               UPDATE_REGISTERING, UPDATE_REGISTERED, UPDATE_ERROR } UpdateStatus;
typedef struct { UpdateStatus status; char latest_version[32]; char pkg_url[1024];
                 uint64_t pkg_size; int error_code; } UpdateState;
int update_check(UpdateState *st);
int update_state_save(const char *target_version);
int update_state_load(char *target_version, size_t cap); /* 1 = pending update */
void update_state_clear(void);
```

- [ ] **Step 1: Implement `update_check`**

Fetch `version.txt`, trim, `version_compare(latest, APP_VERSION)`: `> 0` -> AVAILABLE (then `http_probe` the PKG and fill url/size); `<= 0` -> UP_TO_DATE; `-2`, empty, or fetch failure -> ERROR (never AVAILABLE).

- [ ] **Step 2: Implement the state file** at `/data/swoop/update.state` (`mkdir -p` the directory; write `pending <version>`; a missing or unparsable file returns 0 and is deleted).

- [ ] **Step 3: Wire SETTINGS**

Cross on the Update row triggers `update_check`; the row shows the status text (`Checking...`, `Up to date`, `Update available 0.x.y`, `Error 0x...`).

- [ ] **Step 4: [manual] Console tests**

- With a published release newer than the installed app: shows `Update available`.
- Temporarily publish `version.txt` containing `garbage`: shows an error, never an update.

- [ ] **Step 5: State-file check (Review Focus)**

Write `echo garbage > /data/swoop/update.state` over FTP, launch.

Expected: app continues, the file is cleared.

- [ ] **Step 6: Commit**

```bash
git add src
git commit -m "add update check and pending-update state"
```

---

### Task 8: BGFT registration and the package-type ladder (spike)

**Files:**
- Create: `src/bgft.c`, `src/bgft.h`
- Modify: `src/update.c`, `Makefile`, `README.md`, `docs/superpowers/specs/2026-12-15-swoop-design.md` (record the working path)

**Interfaces:**
- Produces: `int bgft_init(void);` `void bgft_shutdown(void);` `int bgft_register(const char *content_url, uint64_t pkg_size);`

- [ ] **Step 1: Implement registration** following flatz's `ps4_remote_pkg_installer`: `sceBgftInitialize`, `sceUserServiceGetForegroundUser`, fill `SceBgftDownloadParam` (`entitlementType = 5`, `id = CONTENT_ID`, `contentUrl`, `contentName = "Swoop"`, `packageType = "gp"`, `packageSize`, `option = SCE_BGFT_TASK_OPT_DISABLE_CDN_QUERY_PARAM`), then `sceBgftDownloadRegisterTask`.

  Probe and register in the same call chain: never persist the resolved signed URL (the state file stores only the target version). This is the signed-URL-expiry guard from Review Focus.

- [ ] **Step 2: [manual] Spike, attempt 1: base PKG reinstall**

Cut a test release with a bumped version, press Update, observe notifications and relaunch.

Expected: the console installs the new PKG and Swoop relaunches at the new version.

- [ ] **Step 3: [manual] If attempt 1 fails: patch PKG variant**

Build a patch PKG (LibOrbisPkg patch project) and register it with `sceBgftDebugDownloadRegisterPkg` (per flatz). Retest.

- [ ] **Step 4: [manual] If that fails too: fallback B**

Download `app.pkg` to `/data/pkg/` with `http_get_text`-style streaming and let GoldHEN's internal installer take it. Retest.

- [ ] **Step 5: If in-app HTTPS proves unreliable**

Fall back to registering BGFT with the `latest/download/app.pkg` URL directly (no version check; BGFT does its own TLS) and record the decision in the design doc.

- [ ] **Step 6: Record the working path** in `README.md` and the design doc, then commit.

```bash
git add src Makefile README.md docs
git commit -m "add bgft update registration"
```

---

### Task 9: Full settings update flow

**Files:**
- Modify: `src/update.c`, `src/ui.c`, `src/main.c`

- [ ] **Step 1: Wire the flow**

Cross on the Update row: CHECKING -> (AVAILABLE) Cross -> REGISTERING -> on success `update_state_save(latest)` + REGISTERED (`Update registered. Swoop will close.`) -> 3 second delay -> quit and clean up.

- [ ] **Step 2: Failure path (Review Focus)**

On registration failure: ERROR with the code, stay in the app, never quit.

- [ ] **Step 3: Pending-update notice**

On launch, if `update_state_load` returns pending and the pending version differs from `APP_VERSION`, SETTINGS shows `Last update didn't apply. Reinstall from USB.`; the notice clears when the version finally changes.

- [ ] **Step 4: [manual] Console test of the full cycle**

Expected: old version -> Update -> app closes -> system installs -> relaunch shows the new version, no pending notice.

- [ ] **Step 5: Commit**

```bash
git add src
git commit -m "wire the update flow in settings"
```

---

### Task 10: Release script and GitHub repo

**Files:**
- Create: `scripts/release.sh`

**Interfaces:**
- Produces: `scripts/release.sh <version>` publishing `app.pkg` and `version.txt` for tag `v<version>`.

- [ ] **Step 1: Write the script**

Checks `gh auth status` and the git remote (clear error if missing), requires a clean tree, `sed -i` the version into `src/config.h`, `make pkg`, writes `version.txt`, commits, tags, `gh release create v<version> app.pkg version.txt`.

- [ ] **Step 2: [manual] Create the GitHub repo** (owner action) and set `GITHUB_OWNER`/`GITHUB_REPO` in `src/config.h`.

- [ ] **Step 3: Test the script**

Run: `scripts/release.sh 0.1.1`
Expected: `gh release view v0.1.1` lists `app.pkg` and `version.txt`; the console offers the update.

- [ ] **Step 4: Commit**

```bash
git add scripts/release.sh src/config.h
git commit -m "add release script"
```

---

### Task 11: Polish and docs

**Files:**
- Modify: `sce_sys/icon0.png`, `sce_sys/param.sfo`, `README.md`
- Add to repo: `docs/superpowers/specs/2026-12-15-swoop-design.md`, `docs/superpowers/plans/2026-12-15-swoop-shell.md`

- [ ] **Step 1: Create a real `icon0.png`** (512x512) and regenerate `param.sfo`.

- [ ] **Step 2: Write `README.md`**: install via package installer, self-update flow, release process, USB recovery.

- [ ] **Step 3: [manual] Fresh-install test**: uninstall Swoop, install `app.pkg` from USB, verify the version and an update.

- [ ] **Step 4: Commit**

```bash
git add README.md sce_sys docs
git commit -m "polish package metadata and document install/update"
```
