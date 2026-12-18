---
name: visionport
description: Guides end-to-end porting of Windows PC VR (x86-64 Direct3D 11 + OpenVR/OpenXR) games to native Apple Vision Pro (visionOS arm64) apps using the VisionPort Template (VXRuntime AOT translator, DXMT Metal renderer, xrizer OpenVR-to-OpenXR bridge, and klepton_openxr CompositorServices runtime). Use when triaging a PC VR game for Apple Vision Pro, scaffolding a new VisionPort project, generating AOT configs or bundle/game.json manifests, compiling and deploying visionOS AOT bundles, debugging live vxrt.log crashes/DLL misses/Steam or audio issues, capturing and baking Metal shaders, tuning Apple Silicon M2 frame pacing, building 3-layer visionOS app icons, or exporting a clean GitHub-safe port repository.
---

# VisionPort — Windows PC VR to Apple Vision Pro Porting Skill

Use this skill to port Windows x64 PC VR games (Direct3D 11 + OpenVR or OpenXR) to native `visionOS` apps on Apple Vision Pro using **VXRuntime**, **DXMT**, **xrizer**, and **klepton_openxr**.

When a user starts from a fresh repo or wants to follow every step by hand, always consult `docs/MANUAL_PORTING_GUIDE.md` in the VisionPort Template repository alongside this skill.

## Hard Safety & Correctness Rules

1. **NEVER wipe the Vision Pro app container.** Never pass `--remove-existing-content true` to `xcrun devicectl device copy to`. It deletes the entire `Documents/` container (staged game files under `Documents/root/`, writable overlays, and persistent saves in `Documents/root/steam_cloud/`). Reinstalling `.app` builds via `xcrun devicectl device install app` preserves `Documents/` automatically.
2. **Never copy ReactOS code** or commit copyrighted commercial game assets, DLLs, saves, or trademarked artwork to a public repository.
3. **Never commit personal secrets or machine details** (`XROS_TEAM_ID`, `VXRT_DEVICE_ID`, Apple IDs, personal `XROS_BUNDLE_PREFIX`, or local home paths). Keep those strictly inside gitignored `local/env.sh`.
4. **Always use `xcrun objdump`** on macOS (not GNU `objdump`), and always pass `< /dev/null` when running `./tests/portability_check.sh < /dev/null` so `nexus_test.py` does not stall waiting on stdin.
5. **Preserve existing game launchers** in `VXRuntime/xros/app/Sources/main.m` (`payday2_start`, `vrchat_start`, `phasmo_start`, `ets2_start`, `skyrimvr_start`). Prefer the data-driven `bundle/game.json` launcher (`XROS_GAME_CONFIG=...`) for new ports unless custom pre-boot C setup is genuinely required.
6. **Respect Windows ABI rules in VXRuntime shims:**
   - Register shims with `VX_REGISTER_SHIM`, write `static` implementations, and use `VX_RETURN_ADDRESS()` instead of `vx_x86_return_address()`.
   - Never use a single `static` buffer for per-thread COM/WinRT structs (like `HSTRING_HEADER`).
   - Run `python3 tools/vxrt_agents.py sync` and `python3 tools/vxrt_agents.py check` after any `AGENTS.md` edit.

---

## End-to-End Porting Workflow

### Phase 1 — Inspect & Triage the Target Windows PC VR Game

Run the pure-Python PE triage tool against the user's legally owned Windows game install:

```bash
python3 tools/pe_triage.py "/path/to/Windows/GameFolder"
```

Review the report for:
- **Architecture:** `PE32+` (`x86-64`) is required by the VXRuntime AOT translator. (32-bit `PE32` games cannot run directly without a separate 32-bit translation path.)
- **Graphics & VR APIs:** Direct3D 11 (`d3d11.dll` + `dxgi.dll`) with OpenVR (`openvr_api.dll`) or OpenXR (`openxr_loader.dll`) is the primary sweet spot.
- **Anti-Cheat / DRM blockers:** Kernel anti-cheat (EAC, BattlEye, Vanguard, Denuvo Anti-Cheat) cannot run on visionOS. Standard SteamStub (`.bind` section) is handled via `"steam_stub": true` in `bundle/game.json`.
- **1024 MB AOT Arena Budget:** All AOT-compiled Windows binaries must fit within VXRuntime's 1024 MB arena ceiling (`0x00100000` alignment with headroom between modules). Exclude crash handlers (`crash_handler`, `crashpad`, `bugsplat`) and already-shimmed system/runtime DLLs (`dxgi`, `d3d11`, `openvr_api`, `steam_api64`, `xinput*`, `dinput*`, `ws2_32`, `winmm`, etc.).

If doing triage manually without the script, inspect headers with `file`, `xcrun objdump -p`, and `shasum -a 256` as detailed in `docs/MANUAL_PORTING_GUIDE.md` Phases 1–2.

### Phase 2 — Scaffold the Port Configuration

Generate the AOT manifest, runtime `bundle/game.json`, and ready-to-run build commands:

```bash
python3 tools/new_game_port.py \
  --slug "<slug>" \
  --name "<Display Name>" \
  --dir "<ContainerDir>" \
  --exe "<RelativePath/To/Game.exe>" \
  --appid <STEAM_APPID> \
  --vr-api openvr \
  --game-dir "/path/to/Windows/GameFolder" \
  --icon "/path/to/logo.png" \
  --apply-docs
```

This creates:
- `tools/<slug>_aot.json` — pinned PE list, non-overlapping base addresses, and SHA-256 verification.
- `ports/<slug>/game.json` — embedded into `bundle/game.json` via `XROS_GAME_CONFIG="$PWD/ports/<slug>/game.json"` so `VXRuntime/xros/app/Sources/main.m` launches the game with zero Objective-C edits.
- `ports/<slug>/BUILD_COMMANDS.sh` — copy-inputs, AOT pipeline, `make xros-app`, `codesign`, `devicectl install`, and asset staging commands.
- `VXRuntime/xros/app/Icon/Assets.xcassets/AppIcon.solidimagestack` — 3-layer `1024x1024` visionOS app icon (opaque RGB `Back.png`, transparent RGBA `Middle.png` & `Front.png`) when `--icon` is passed.

Verify `ports/<slug>/game.json` fields:
- `slug`, `dir` (folder name under `Documents/root/` on Vision Pro), `exe`, `workdir`, `args`, `steam_appid`, `steam_stub`, `openxr_direct`, `dll_dirs`, and `env` overrides.

### Phase 3 — Local Host Setup & Signing (`local/env.sh`)

Never put personal Apple signing details in tracked files. Create gitignored `local/env.sh` from `local.example.sh`:

```bash
mkdir -p local && cp local.example.sh local/env.sh
```

Populate in `local/env.sh`:
- `XROS_TEAM_ID` (10-char paid Apple Developer Team ID — required for Increased Memory Limit and Extended Virtual Addressing)
- `XROS_BUNDLE_PREFIX` (unique reverse-DNS prefix, e.g. `com.<handle>.<slug>vr`)
- `VXRT_DEVICE_ID` (Vision Pro Identifier from `xcrun devicectl list devices`)
- `GAME_ASSET_ROOT` (path to the local Windows game install; `SKYRIM_ASSET_ROOT="$GAME_ASSET_ROOT"` is read by `tools/<slug>_aot.json`)

Install host prerequisites (`brew install xcodegen python mingw-w64`) and the local pinned Rust toolchain (`./tools/setup_rust.sh`) — see `docs/MANUAL_PORTING_GUIDE.md` Phase 0.

### Phase 4 — AOT Compile, Build, Sign, Stage Assets, and First Boot

1. **Stage Windows PE inputs and AOT-compile into `game_fw`:**
   ```bash
   set -a && source local/env.sh && set +a
   mkdir -p build/private/<slug>/inputs
   # Copy game .exe and candidate x64 .dlls into build/private/<slug>/inputs/

   python3 tools/skyrim_aot_pipeline.py \
     --config tools/<slug>_aot.json \
     --out build/private/<slug>/aot-xros \
     --target xros --build

   mkdir -p VXRuntime/build/xros-xrizer-fixture
   ln -sfn "$PWD/build/private/<slug>/aot-xros/game_fw" \
     VXRuntime/build/xros-xrizer-fixture/game_fw
   ```

2. **Build, verify signing, and install the visionOS `.app`:**
   ```bash
   set -a && source local/env.sh && set +a
   R="$PWD"
   make -C VXRuntime -j8 xros-app \
     XROS_SDK=xros \
     XROS_XRIZER_GAME=1 \
     XROS_FIXTURE_BUNDLE_ID="${XROS_BUNDLE_PREFIX}.<BundleSuffix>" \
     XROS_DISPLAY_NAME="<DisplayName>" \
     XROS_DEFAULT_LAUNCH="-game <slug> -xrizer -immersive" \
     XROS_GAME_CONFIG="$R/ports/<slug>/game.json" \
     XROS_GAME_FW="$R/build/private/<slug>/aot-xros/game_fw" \
     XROS_EXTRA_APP_FLAGS="VXRT_FOVEATION_DEFAULT=1 VXRT_RENDER_QUALITY_DEFAULT=0.50 VXRT_BASE_RESOLUTION_DEFAULT=2048"

   APP="$R/VXRuntime/build/xros-xrizer-fixture/derived/Build/Products/Debug-xros/VXRuntimeHost.app"
   codesign --verify --deep --strict "$APP"
   xcrun devicectl --timeout 180 device install app --device "$VXRT_DEVICE_ID" "$APP"
   ```
   *(Once shaders are baked in Phase 5, also pass `XROS_SHADER_SET="$R/build/private/<slug>/shadercache_xros"`.)*

3. **Stage Windows game data into the Vision Pro container (NEVER pass `--remove-existing-content true`):**
   ```bash
   source local/env.sh
   xcrun devicectl --timeout 3600 device copy to \
     --device "$VXRT_DEVICE_ID" \
     --domain-type appDataContainer \
     --domain-identifier "${XROS_BUNDLE_PREFIX}.<BundleSuffix>" \
     --source "$GAME_ASSET_ROOT" \
     --destination Documents/root/<ContainerDir>
   ```

4. **Launch and pull live logs:**
   ```bash
   source local/env.sh
   xcrun devicectl device copy from \
     --device "$VXRT_DEVICE_ID" \
     --domain-type appDataContainer \
     --domain-identifier "${XROS_BUNDLE_PREFIX}.<BundleSuffix>" \
     --source Documents/vxrt.log \
     --destination /tmp/vxrt.log
   ```

### Phase 5 — Iterative Debugging (Crashes, Shims, Audio, Saves, Shaders, Performance)

Pull `Documents/vxrt.log` and `Documents/aot.misses` after each test run and resolve issues in priority order:
1. **Loader / DLL / export misses** (`MISSING IMPORT`, `wsock32` ordinals, wrong `dll_dirs`).
2. **AOT translation misses** (`Documents/aot.misses`, missing DLL in `tools/<slug>_aot.json`, SteamStub `.bind`).
3. **Steam / Save / Inventory stubs** (disk-backed `ISteamRemoteStorage` under `Documents/root/steam_cloud/`, `ISteamInventory::GetAllItems`, save-time freezes).
4. **Audio / Threading glitches** (WASAPI `VXRT_AUDIO_MIN_MS`, Wwise/FMOD/XAudio2 thread QoS, heavy I/O audio dropouts).
5. **VR Input & Tracking** (`xrizer` PSVR2 Sense controller bindings and pose mapping).
6. **Shader Capture & Pre-warming** (pull `Documents/shadercache/pending`, run `./tools/shadercache_fill.sh build/private/<slug>/shadercache_xros xros`, rebuild with `XROS_SHADER_SET=...` for 0 runtime shader misses).
7. **Apple Silicon M2 Display & Frame Pacing** (`VXRT_FOVEATION_DEFAULT`, `VXRT_RENDER_QUALITY_DEFAULT`, `VXRT_BASE_RESOLUTION_DEFAULT`).

For concrete root-cause patterns, exact log signatures, and proven fixes from real ports, read [references/debugging-cookbook.md](./references/debugging-cookbook.md).

### Phase 6 — Validation & GitHub-Safe Release

Before finishing any port or committing changes, run the full verification suite:

```bash
python3 tools/vxrt_agents.py check
./third_party/klepton_openxr/build-test.sh
make -C VXRuntime -j8 \
  build/vxrt build/vxrt-aot \
  aot-jump-bound-check xros-settings-check xros-prune-check native-vr-unit-check
./tests/portability_check.sh < /dev/null
```

If `VXRuntime/xros/app/Sources/main.m` was edited, also syntax-check it against the `xros` SDK:

```bash
xcrun --sdk xros clang -target arm64-apple-xros26.0 -fobjc-arc -fsyntax-only \
  -IVXRuntime/src -IVXRuntime/translator -IVXRuntime/xros \
  -DVXRT_XRIZER_XROS_FIXTURE VXRuntime/xros/app/Sources/main.m
```

To export a clean, GitHub-safe repository (stripping `local/`, `build/`, secrets, and prohibited binaries, and running automated audits):

```bash
./tools/export_github.sh "/path/to/output-github-repo"
```
