# Manual Porting Guide: Windows PC VR Games → Apple Vision Pro (`VisionPort Template`)

This guide explains **every single step** required to port a 64-bit Windows PC VR game to **Apple Vision Pro (`visionOS`)** natively and standalone—with no PC streaming, no SteamVR host, and no runtime JIT.

Every automated helper in `tools/` (`pe_triage.py`, `new_game_port.py`, `make_avp_icon.py`, `export_github.sh`) is optional: this document gives you the exact underlying commands, memory math, C/Objective-C hooks, ABI rules, and debugging workflows so you can **recreate the entire port completely by hand**.

---

## Architecture Overview

A Windows x86-64 VR game runs standalone on Apple Vision Pro through four layers:

```text
Windows x86-64 PE (.exe + companion .dlls)
  │
  ├─ 1. Ahead-of-Time Recompiler (VXRuntime/tools/vxrt_aot.c + tools/skyrim_aot_pipeline.py)
  │     Translates x86-64 machine code on your Mac -> signed ARM64 VXA_*.framework bundles
  │     Mapped into a fixed 1024 MB visionOS arena at 0x7000000000..0x7040000000 (strict AOT, 0 JIT)
  │
  ├─ 2. Windows Compatibility Runtime (VXRuntime/src/*.{c,m})
  │     Win32 threads/QoS (sync.c), filesystem overlay (files.c), Winsock/wsock32 (net.c),
  │     bcrypt crypto (client.c, aes_gcm.c), COM/WinRT (com.c), wait-free WASAPI/Core Audio
  │     (audio.m), XAudio2 (xaudio2.m), d3dcompiler (d3dcompiler.c), steam_api64 + disk-backed
  │     ISteamRemoteStorage saves (loader.c)
  │
  ├─ 3. Graphics Translation (VXRuntime/src/d3d11*.m, dxbc.c, d3d12.m, shader_cache.m)
  │     Direct3D 11 / DXBC -> Metal + MetalFX spatial upscaling + pre-compiled .metallib cache
  │
  └─ 4. VR Runtime Stack (xrizer -> klepton_openxr -> CompositorServices + ARKit)
        OpenVR games: guest -> xrizer_guest_bridge.c -> xrizer -> klepton_openxr -> visionOS
        OpenXR games: guest -> openxr_guest_bridge.m -> klepton_openxr -> visionOS
        Tracking: ARKit head pose + PSVR2 Sense controllers (VXNativeXRTracking.swift)
```

---

## Phase 0 — Prerequisites & Environment Setup

### Hardware & Apple Account
- **Apple-silicon Mac** with **Xcode 26+** and the **visionOS SDK** installed.
- **Paid Apple Developer Program account** (free teams cannot sign `com.apple.developer.kernel.increased-memory-limit` or `com.apple.developer.kernel.extended-virtual-addressing` in `VXRuntime/xros/app/Sources/VXRuntimeHost.entitlements`).
- **Apple Vision Pro** with Developer Mode enabled, paired with Xcode, plus **two PlayStation VR2 Sense controllers**.
- **Your own legal Windows x64 PC copy** of the target game (never commit game assets, PE binaries, saves, or compiled shaders to git).

### Host Tools & Repo-Local Rust Toolchain
```sh
# 1. Install Homebrew prerequisites (mingw-w64 is only needed for unit tests)
brew install xcodegen python mingw-w64
python3 -m pip install pillow   # optional, only needed for tools/make_avp_icon.py

# 2. Find your Vision Pro UDID (Identifier column)
xcrun devicectl list devices

# 3. Create your private git-ignored local/env.sh
mkdir -p local && cp local.example.sh local/env.sh
```

Edit `local/env.sh`:
```sh
export XROS_TEAM_ID="YOUR_10_CHAR_TEAM_ID"
export XROS_BUNDLE_PREFIX="com.yourname.mygamevr"
export VXRT_DEVICE_ID="YOUR_VISION_PRO_UDID"
export XROS_ALLOW_PROVISIONING=1
export GAME_ASSET_ROOT="/path/to/YourWindowsGame"
export SKYRIM_ASSET_ROOT="$GAME_ASSET_ROOT"
```

Install the repo-local Rust toolchain (needed once to compile `third_party/xrizer` for `aarch64-apple-visionos`; touches nothing global):
```sh
set -a && source local/env.sh && set +a
./tools/setup_rust.sh
./tools/setup_rust.sh --check
```

---

## Phase 1 — Game Compatibility Triage & PE Inspection

Before writing any configs, verify the target game is viable for visionOS AOT.

### Fast Path (Automated)
```sh
python3 tools/pe_triage.py "/path/to/YourWindowsGame"
```

### Manual Path (By Hand)
1. **Verify 64-bit x86-64 architecture** (32-bit `PE32` x86 games are not supported by the visionOS AOT translator):
   ```sh
   file "/path/to/YourWindowsGame/Game.exe"
   # Expected: PE32+ executable (GUI) x86-64, for MS Windows
   ```
2. **Inspect PE headers, sections, `ImageBase`, `SizeOfImage`, and DLL imports** using `xcrun objdump` (always use `xcrun objdump`, not `llvm-objdump`, on macOS):
   ```sh
   xcrun objdump -p "/path/to/YourWindowsGame/Game.exe" | less
   ```
   Look for:
   - **`ImageBase`** (typically `0x140000000` for x64 `.exe`).
   - **`SizeOfImage`** (needed to compute non-overlapping arena base addresses).
   - **Section names:** A `.bind` section indicates **SteamStub** DRM packing (check whether it must be unpacked first, as in Skyrim VR).
   - **DLL Imports:**
     - Graphics: `d3d11.dll` (best supported), `d3d12.dll`, `vulkan-1.dll`, `opengl32.dll`.
     - VR API: `openvr_api.dll` / `XRSDKOpenVR.dll` (OpenVR via `xrizer`) or `openxr_loader.dll` (direct OpenXR via `openxr_guest_bridge.m`). Some games (like PAYDAY 2) statically link OpenVR—confirm with `strings Game.exe | grep -m5 IVRSystem_`.
     - Anti-Cheat: `EasyAntiCheat`, `BattlEye`, `Denuvo`. Kernel anti-cheat cannot run on visionOS; offline/solo/local modes may still work if the game allows launching the main `.exe` directly.
3. **List every 64-bit `.dll` shipped with the game** (excluding `_CommonRedist`, crash handlers, and anti-cheat folders):
   ```sh
   find "/path/to/YourWindowsGame" -maxdepth 4 -iname "*.dll" -exec file {} +
   ```
   **Do NOT AOT-compile DLLs that VXRuntime already provides natively:**
   - `steam_api64.dll` (VXRuntime's `loader.c` provides the offline Steamworks + disk-backed `ISteamRemoteStorage` shim)
   - `openvr_api.dll` (`xrizer_openvr_exports.c` + `xrizer`)
   - `openxr_loader.dll` (`openxr_guest_bridge.m` + `klepton_openxr`)
   - System/DirectX/VC++ DLLs: `d3d11.dll`, `d3d12.dll`, `dxgi.dll`, `d3dcompiler_47.dll`, `xinput1_3.dll`, `xinput1_4.dll`, `xaudio2_*.dll`, `vcruntime140.dll`, `msvcp140.dll`, `ucrtbase.dll`, `ws2_32.dll`, `wsock32.dll`, `bcrypt.dll`, `dbghelp.dll`, etc.
   - *(Exception: some Unity games bundle a specific `msvcp140.dll` or `xaudio2_9redist.dll` with custom exports—if the game fails to resolve an export at runtime, you can AOT-compile that specific DLL or add the export to VXRuntime.)*

---

## Phase 2 — Stage Binaries & Write `tools/<slug>_aot.json`

### Step 2.1 — Copy PE Binaries into Private Inputs
Keep your original game install strictly read-only. Copy the main `.exe` and all candidate game DLLs into git-ignored `build/private/<slug>/inputs/`:
```sh
mkdir -p build/private/<slug>/inputs
cp "$GAME_ASSET_ROOT/Game.exe" build/private/<slug>/inputs/
cp "$GAME_ASSET_ROOT/SomeGameDll.dll" build/private/<slug>/inputs/
# Repeat for every game-specific x64 DLL (UnityPlayer.dll, GameAssembly.dll, PhysX3_x64.dll, etc.)
```

### Step 2.2 — Compute SHA-256 & Arena Base Addresses (Manual Math)
visionOS requires every AOT-compiled DLL to load at a deterministic base address inside the **1024 MB fixed arena** (`0x7000000000`–`0x7040000000`), while the main `.exe` stays at `0x140000000`.

For each binary:
1. Compute its SHA-256:
   ```sh
   shasum -a 256 build/private/<slug>/inputs/*.exe build/private/<slug>/inputs/*.dll
   ```
2. Read `SizeOfImage` from `xcrun objdump -p <dll> | grep SizeOfImage`.
3. Lay out DLL bases sequentially starting at **`0x7001030000`**:
   - Round `SizeOfImage` up to a 64 KB (`0x10000`) boundary.
   - Add **`0x100000` (1 MB)** safety padding between modules.
   - Next DLL base = `prev_base + align_64k(prev_SizeOfImage) + 0x100000`.
   - Confirm the final address stays below `0x7040000000`.
4. **Large-binary partitioning (`"part_mb": 80`):**
   ARM64 `BL` branches have a ±128 MB range. Any PE larger than **~8 MB** (e.g., `GameAssembly.dll`, `UnityPlayer.dll`, `PAYDAY2.exe`, `EOSSDK-Win64-Shipping.dll`) should include `"part_mb": 80` so `vxrt-aot` splits it into multiple `*_p0.framework`, `*_p1.framework` bundles linked cleanly via veneers.

### Step 2.3 — Write `tools/<slug>_aot.json`
See [examples/payday2_aot.example.json](../examples/payday2_aot.example.json) for a real-world config. Minimal schema:
```json
{
 "_note": "My Game VR (Windows x64) AOT module set for Apple Vision Pro (xros).",
 "original": {
  "path": "${SKYRIM_ASSET_ROOT}/Game.exe",
  "sha256": "<64-hex-sha256-of-Game.exe>"
 },
 "prepared": {
  "path": "${VXRT_PRIVATE_ROOT}/<slug>/inputs/Game.exe",
  "sha256": "<64-hex-sha256-of-Game.exe>"
 },
 "exe": {
  "base": "0x140000000",
  "part_mb": 80,
  "splits": null,
  "roots": null
 },
 "dlls": [
  {
   "path": "${VXRT_PRIVATE_ROOT}/<slug>/inputs/ExampleGame.dll",
   "sha256": "<64-hex-sha256>",
   "base": "0x7001030000",
   "splits": null,
   "roots": null
  }
 ],
 "asset_root": "${SKYRIM_ASSET_ROOT}",
 "dll_roots": [],
 "jobs": 8
}
```
*(Or generate this automatically via `python3 tools/new_game_port.py --slug <slug> --name "<Name>" --exe Game.exe --game-dir "$GAME_ASSET_ROOT"`.)*

### Step 2.4 — Compile the visionOS AOT Frameworks (`game_fw`)
```sh
set -a && source local/env.sh && set +a
python3 tools/skyrim_aot_pipeline.py \
  --config tools/<slug>_aot.json \
  --out build/private/<slug>/aot-xros \
  --target xros --build

mkdir -p VXRuntime/build/xros-xrizer-fixture
ln -sfn "$PWD/build/private/<slug>/aot-xros/game_fw" \
  VXRuntime/build/xros-xrizer-fixture/game_fw

# Verify all VXA_*.framework bundles and bases.txt were produced
ls -la build/private/<slug>/aot-xros/game_fw
```

---

## Phase 3 — Configure the VisionOS Launcher

You have two options:

### Option A — Data-Driven Manifest (`bundle/game.json`, Zero C Edits)
Create `ports/<slug>/game.json` (see [examples/game.example.json](../examples/game.example.json)):
```json
{
  "slug": "mygame",
  "display_name": "My Game VR",
  "dir": "MyGame",
  "exe": "MyGame.exe",
  "workdir": "",
  "args": ["-vr", "-skip_intro"],
  "steam_appid": "123456",
  "steam_stub": true,
  "openxr_direct": false,
  "dll_dirs": [],
  "env": {
    "VXRT_RENDER_SCALE": "0.75",
    "VXRT_OVERSCAN": "0.08",
    "VXRT_SHARPEN": "0.25",
    "VXRT_REPROJ_FILTER": "bilinear",
    "VXRT_VISMASK": "off",
    "VXRT_MSAA_MAX": "4",
    "VXRT_MAX_ANISOTROPY": "8",
    "VXRT_GPU_BUDGET_MB": "3072",
    "VXRT_STAGE_EYE_HEIGHT": "1.55",
    "VXRT_AUDIO_MIN_MS": "120"
  }
}
```
Pass `XROS_GAME_CONFIG="$PWD/ports/<slug>/game.json"` and `XROS_DEFAULT_LAUNCH="-game <slug> -xrizer -immersive"` to `make xros-app`. `embed_aot_frameworks.sh` copies it to `bundle/game.json` and `manifest_game_start()` in `VXRuntime/xros/app/Sources/main.m` reads it at boot.

### Option B — Custom C/Objective-C Launcher in `VXRuntime/xros/app/Sources/main.m`
Use this only if your game needs custom pre-launch logic (e.g., scanning `Documents/Worlds/` for `.vrcw` files like VRChat, or seeding `.ini` files like Skyrim VR):
1. Add a `static int <slug>_start(const char *root, char **exe_out, char ***argv_out, int *argc_out)` function modeled on `payday2_start()` (`VXRuntime/xros/app/Sources/main.m`).
2. Dispatch it inside `game_start()` **without disturbing** `payday2_start`, `vrchat_start`, `phasmo_start`, `ets2_start`, `skyrimvr_start`, or `manifest_game_start`.

### Key Runtime Environment Variables Reference
| Variable | Purpose | Recommended Default |
| --- | --- | --- |
| `VXRT_STEAM_STUB` / `VXRT_STEAM_BRIDGE` | Use built-in offline `steam_api64` shim | `1` / `0` |
| `VXRT_STEAM_APPID` | Steam AppID returned by `ISteamUtils::GetAppID()` | Game's AppID |
| `VXRT_OPENVR_PERSIST` | Keep OpenVR runtime initialized across scene reloads | `1` (OpenVR games) |
| `VXRT_OPENXR_BRIDGE` | Route `openxr_loader.dll` directly to `klepton_openxr` | `1` (OpenXR games) |
| `VXRT_OVERLAY` | `<read_only_game_dir>:<writable_overlay_dir>` | `<dir>:<root>/overlay_<slug>` |
| `VXRT_DLL_PATH` | Colon-separated search paths for game & redist DLLs | `<dir>[:<plugins>]:<bundle>/redist` |
| `VXRT_D3D12_SHADER_CACHE_RO` | Embedded read-only `.metallib` cache directory | `<bundle>/shadercache` |
| `VXRT_AOT_MISSES` | Log file recording any non-AOT fallback addresses | `Documents/aot.misses` |
| `VXRT_RENDER_SCALE` | Internal eye render scale fed into MetalFX upscaler | `0.75` |
| `VXRT_OVERSCAN` | Per-eye FOV overscan margin for smooth reprojection | `0.08` |
| `VXRT_SHARPEN` | FidelityFX CAS sharpening strength | `0.25` |
| `VXRT_REPROJ_FILTER` | Compositor reprojection filter (`bilinear` vs `bicubic`) | `bilinear` |
| `VXRT_VISMASK` | Hidden-area visibility mask (`off` avoids bottom black bar) | `off` |
| `VXRT_MSAA_MAX` / `VXRT_MAX_ANISOTROPY` | MSAA sample cap & texture anisotropy | `4` / `8` |
| `VXRT_GPU_BUDGET_MB` | Metal texture/buffer memory budget | `3072` |
| `VXRT_STAGE_EYE_HEIGHT` | Seated/standing eye-height fallback (meters) | `1.55` |
| `VXRT_AUDIO_MIN_MS` | Minimum visionOS WASAPI ring buffer floor (ms) | `120` |

---

## Phase 4 — Build, Sign, Install & Stage Game Files

### Step 4.1 — Build & Verify the Signed VisionOS App
```sh
set -a && source local/env.sh && set +a
R="$PWD"
make -C VXRuntime -j8 xros-app \
  XROS_SDK=xros \
  XROS_XRIZER_GAME=1 \
  XROS_FIXTURE_BUNDLE_ID="${XROS_BUNDLE_PREFIX}.MyGameVR" \
  XROS_DISPLAY_NAME="My Game VR" \
  XROS_DEFAULT_LAUNCH="-game <slug> -xrizer -immersive" \
  XROS_GAME_CONFIG="$R/ports/<slug>/game.json" \
  XROS_GAME_FW="$R/build/private/<slug>/aot-xros/game_fw" \
  XROS_SHADER_SET="$R/build/private/<slug>/shadercache_xros" \
  XROS_EXTRA_APP_FLAGS="VXRT_FOVEATION_DEFAULT=1 VXRT_RENDER_QUALITY_DEFAULT=0.50 VXRT_BASE_RESOLUTION_DEFAULT=2048"

APP="$R/VXRuntime/build/xros-xrizer-fixture/derived/Build/Products/Debug-xros/VXRuntimeHost.app"
codesign --verify --deep --strict "$APP"
ls -d "$APP/Frameworks"/VXA_*.framework
```
*(If you have not pre-compiled a shader cache yet, omit `XROS_SHADER_SET` or point it to an empty directory—you will capture shaders in Phase 6.)*

### Step 4.2 — Install onto Apple Vision Pro
```sh
xcrun devicectl --timeout 180 device install app --device "$VXRT_DEVICE_ID" "$APP"
```

### Step 4.3 — Copy Game Data into the App Container
```sh
xcrun devicectl --timeout 3600 device copy to \
  --device "$VXRT_DEVICE_ID" \
  --domain-type appDataContainer \
  --domain-identifier "${XROS_BUNDLE_PREFIX}.MyGameVR" \
  --source "$GAME_ASSET_ROOT" \
  --destination Documents/root/MyGame
```

> **CRITICAL CONTAINER RULE:**
> **NEVER pass `--remove-existing-content true` to `xcrun devicectl device copy to`.** It deletes the entire `Documents/` directory inside the app container—wiping tens of gigabytes of staged game assets, overlays, and `Documents/root/steam_cloud/` save files. Reinstalling updated `.app` builds with `xcrun devicectl device install app` **preserves `Documents/` automatically**.

---

## Phase 5 — Live Device Debugging & Fixing Common Blockers

Turn on both PSVR2 Sense controllers, launch your app on Vision Pro, and pull the runtime logs back to your Mac:

```sh
source local/env.sh
mkdir -p /tmp/avp_logs
xcrun devicectl device copy from --device "$VXRT_DEVICE_ID" \
  --domain-type appDataContainer --domain-identifier "${XROS_BUNDLE_PREFIX}.MyGameVR" \
  --source Documents/vxrt.log --destination /tmp/avp_logs/vxrt.log
xcrun devicectl device copy from --device "$VXRT_DEVICE_ID" \
  --domain-type appDataContainer --domain-identifier "${XROS_BUNDLE_PREFIX}.MyGameVR" \
  --source Documents/aot.misses --destination /tmp/avp_logs/aot.misses || true
```

### Systematic Triage Order (Lessons Learned from 5 Shipped Ports)

1. **Non-zero `Documents/aot.misses` or strict-AOT crash:**
   - **Cause A — Missing DLL in `tools/<slug>_aot.json`:** Check `vxrt.log` for `LoadLibrary` loading a DLL without an AOT framework. Stage it into `build/private/<slug>/inputs/`, add it to `tools/<slug>_aot.json`, and re-run `skyrim_aot_pipeline.py`.
   - **Cause B — Missing indirect jump/code entry inside an AOT module:** Disassemble around the missed RVA with `xcrun objdump -d --start-address=... --stop-address=... Game.exe` and add the entry point to a `roots` file or adjust `"sweep"` in `tools/<slug>_aot.json`.

2. **Missing Win32 / DLL import (`unimplemented:` or `stub:` in `vxrt.log`):**
   - Implement clean-room Win32 behavior in the matching `VXRuntime/src/*.c` file (`kernel32.c`, `net.c`, `com.c`, `extras.c`, `client.c`, `files.c`, `sync.c`).
   - **ABI Rules (Mandatory):**
     - Mark every guest-callable C/ObjC function **`WINAPI`** (expands to `__attribute__((ms_abi))` on x86_64 and empty on ARM64 thunked builds).
     - Use **`VX_RETURN_ADDRESS()`** (never raw `vx_x86_return_address()` directly) so both macOS x86_64 and visionOS ARM64 builds compile cleanly.
     - Register exports in the corresponding export table in `loader.c` (and verify ordinal numbers for ordinal-imported DLLs like `wsock32.dll` `#10/#11/#12` or `shlwapi.dll` `#219`).
     - Match exact Windows struct sizes with `_Static_assert` (e.g., 24-byte `HSTRING_HEADER` in `com.c`).

3. **Freezes on Menu / Loading Screen / Black Screen after Entering Gameplay:**
   - **Steamworks interface mismatches (`loader.c`):** Check `vxrt.log` for `SteamInternal_FindOrCreateUserInterface` or `GetInterface` calls. Verify the exact interface version string (`SteamUser023`, `SteamNetworking006`, `STEAMHTTP_INTERFACE_VERSION003`, `STEAMINVENTORY_INTERFACE_V003`, etc.) and vtable slot offsets against the game's disassembly.
   - **Hanging on async Steam callbacks:** For offline ports, synchronous/immediate failure is far safer than returning a fake handle that leaves the game waiting forever on a `SteamInventoryResultReady_t` or HTTP callback (e.g., `ISteamInventory::GetAllItems` returning `0` with `*out_handle = -1`).
   - **Savefile corruption or save-sequence freezes:** `VXRuntime/src/loader.c` implements disk-backed `ISteamRemoteStorage` (`steam_rs_iface()`) writing files atomically (`*.tmp` + `rename`) into `Documents/root/steam_cloud/`. Look for `steam_rs: FileWrite(...) -> 1` in `vxrt.log`.

4. **In-Game Audio Stuttering Under Heavy CPU Load:**
   - Check `vxrt.log` for `WASAPI client initialized` and `audio gap` lines.
   - `VXRuntime` already includes wait-free Core Audio callbacks (`audio.m`), `QOS_CLASS_USER_INTERACTIVE` scheduling for `THREAD_PRIORITY_ABOVE_NORMAL`+ and MMCSS threads (`sync.c`, `extras.c`), and a `120 ms` visionOS WASAPI buffer floor.
   - If a game has extreme CPU frame spikes (>120 ms), raise `"VXRT_AUDIO_MIN_MS"` (e.g., `"160"`) in `game.json`.

5. **D3D11 / Shader Rendering Glitches:**
   - Inspect `vxrt.log` for `dxbc` / `d3d11` warnings or Metal pipeline compile errors.
   - Remember: any change to `VXRuntime/src/dxbc.c` MSL codegen changes shader cache FNV-1a keys and requires recompiling `.metallib` caches.

---

## Phase 6 — Capturing & Pre-Compiling Zero-Miss Metal Shaders

Compiling Metal shaders on-device during gameplay causes frame hitches. Once your game boots and plays through menus + representative levels:

1. **Pull runtime-captured pending shaders from Vision Pro:**
   `VXRuntime/src/shader_cache.m` writes `<hash>.metal` + `<hash>.flags` into the writable shader cache's `pending/` folder for every shader compiled on-device.
   ```sh
   source local/env.sh
   mkdir -p build/private/<slug>/shadercache_xros/pending
   xcrun devicectl device copy from \
     --device "$VXRT_DEVICE_ID" \
     --domain-type appDataContainer \
     --domain-identifier "${XROS_BUNDLE_PREFIX}.MyGameVR" \
     --source Documents/shadercache/pending \
     --destination build/private/<slug>/shadercache_xros/pending
   ```
   *(Check `vxrt.log` for the exact writable shader cache path if your launcher places it under `Documents/root/`.)*

2. **Compile all pending shaders for `xros` on your Mac (all CPU cores in parallel):**
   ```sh
   ./tools/shadercache_fill.sh build/private/<slug>/shadercache_xros xros
   ```

3. **Embed the compiled `.metallib` set in your next build:**
   Pass `XROS_SHADER_SET="$PWD/build/private/<slug>/shadercache_xros"` to `make -C VXRuntime -j8 xros-app`. Verify `vxrt.log` reports **`0` shader misses** on subsequent runs!

---

## Phase 7 — M2 Apple Vision Pro Performance & Visual Tuning

Proven defaults for smooth frame pacing and crisp visuals on M2 Apple Vision Pro:
- **Xcode / `Info.plist` (`XROS_EXTRA_APP_FLAGS`):**
  `VXRT_FOVEATION_DEFAULT=1 VXRT_RENDER_QUALITY_DEFAULT=0.50 VXRT_BASE_RESOLUTION_DEFAULT=2048`
- **Runtime environment (`game.json` `"env"`):**
  `VXRT_RENDER_SCALE=0.75`, `VXRT_OVERSCAN=0.08`, `VXRT_SHARPEN=0.25`, `VXRT_REPROJ_FILTER=bilinear`, `VXRT_VISMASK=off`, `VXRT_MSAA_MAX=4`, `VXRT_MAX_ANISOTROPY=8`, `VXRT_GPU_BUDGET_MB=3072`, `VXRT_STAGE_EYE_HEIGHT=1.55`.
- **What to avoid on M2:** Do **not** combine `VXRT_RENDER_QUALITY_DEFAULT=1.0` with `VXRT_REPROJ_FILTER=bicubic` — the 90 Hz compositor takes 10–12 ms/frame and starves the game GPU budget down to 15–20 FPS.

---

## Phase 8 — 3-Layer VisionOS App Icon & GitHub Production Export

### Step 8.1 — Build a 3-Layer VisionOS Icon (`AppIcon.solidimagestack`)
VisionOS icons are circularly masked 3-layer `1024×1024` stacks under `VXRuntime/xros/app/Icon/Assets.xcassets/AppIcon.solidimagestack/`:
- **`Back.solidimagestacklayer/Content.imageset/Back.png`**: `1024×1024` **opaque** RGB PNG (dark radial gradient/background).
- **`Middle.solidimagestacklayer/Content.imageset/Middle.png`**: `1024×1024` RGBA PNG (emblem or soft drop shadow for parallax depth).
- **`Front.solidimagestacklayer/Content.imageset/Front.png`**: `1024×1024` RGBA PNG (foreground logo kept inside the central ~78–80% circular safe zone so edges never clip during 3D parallax tilt).

Generate automatically from any logo PNG:
```sh
python3 tools/make_avp_icon.py /path/to/game_logo.png --preview /tmp/icon_preview.png
```

### Step 8.2 — Update Documentation & Trademark Notices
1. Update `README.md`, `AVP-INSTALL.md`, `AFTER-INSTALL.md`, `AGENTS.md`, `local.example.sh`, and the bottom icon/trademark section of `THIRD_PARTY_NOTICES.md`.
2. Sync generated AI agent rules:
   ```sh
   python3 tools/vxrt_agents.py sync
   python3 tools/vxrt_agents.py check
   ```

### Step 8.3 — Run All Verification Checks & Export Safely to GitHub
```sh
# 1. Core native, OpenXR, unit, and portability checks
./third_party/klepton_openxr/build-test.sh
XROS_PROBE_SDK=xros ./VXRuntime/tests/test_xrizer_xros_static_link.sh
make -C VXRuntime -j8 build/vxrt build/vxrt-aot aot-jump-bound-check xros-settings-check xros-prune-check native-vr-unit-check
./tests/portability_check.sh < /dev/null
python3 tools/vxrt_agents.py check

# 2. Export a clean, audited GitHub repository (zero secrets, zero binaries, zero build/local files)
./tools/export_github.sh /path/to/MyGame-Vision-Pro-Native
```
