# VisionPort Template — Native Darwin / Apple Vision Pro Porting Kit

## Start here

This repository is the standalone **VisionPort Template** for porting 64-bit Windows PC VR games (Direct3D 11/12 + OpenVR via `xrizer` -> `klepton_openxr`, or direct OpenXR via `openxr_guest_bridge.m` -> `klepton_openxr`) to run natively and standalone on **Apple Vision Pro (`xros`)** under strict ahead-of-time (AOT) compilation with zero JIT.

- **Complete manual porting guide (reproducible by hand):** [docs/MANUAL_PORTING_GUIDE.md](docs/MANUAL_PORTING_GUIDE.md)
- **Cross-AI porting skill (Antigravity, Codex, Claude Code, Cursor, Gemini CLI, Copilot):** [.agents/skills/visionport/SKILL.md](.agents/skills/visionport/SKILL.md) (mirrored to `.claude/skills/visionport/SKILL.md` by `python3 tools/vxrt_agents.py sync`; slash command `/visionport` via `.agents/commands/visionport.md`)
- **Install & post-install guides:** [AVP-INSTALL.md](AVP-INSTALL.md), [AFTER-INSTALL.md](AFTER-INSTALL.md)
- **Porting tools:** `tools/pe_triage.py`, `tools/new_game_port.py`, `tools/make_avp_icon.py`, `tools/export_github.sh`, `tools/skyrim_aot_pipeline.py`, `tools/shadercache_fill.sh`, `tools/setup_rust.sh`

> **CRITICAL CONTAINER RULE:**
> **NEVER pass `--remove-existing-content true` to `xcrun devicectl device copy to`.** It wipes the entire `Documents/` / `Documents/root/` app container (including staged game files, overlays, and persistent saves in `Documents/root/steam_cloud/`). Always copy individual files or subdirectories without `--remove-existing-content true`. Re-installing `.app` builds with `xcrun devicectl device install app` preserves `Documents/` automatically.

## Architecture and key files

- **Final target:** Standalone Apple Vision Pro execution configured via git-ignored `local/env.sh` (`XROS_TEAM_ID`, `XROS_BUNDLE_PREFIX`, `VXRT_DEVICE_ID`, `GAME_ASSET_ROOT`, `SKYRIM_ASSET_ROOT="$GAME_ASSET_ROOT"`).
- **Generic data-driven launcher (`VXRuntime/xros/app/Sources/main.m`):** `manifest_game_start()` reads `bundle/game.json` (embedded via `XROS_GAME_CONFIG=ports/<slug>/game.json` in `VXRuntime/xros/app/embed_aot_frameworks.sh`) so new games boot without editing C/Objective-C code. Keep existing launchers (`payday2_start`, `vrchat_start`, `phasmo_start`, `ets2_start`, `skyrimvr_start`) in `main.m` untouched.
- **CPU Recompilation & AOT Pipeline:** Run `./tools/setup_rust.sh` once for `xrizer`, stage game x64 PE files into git-ignored `build/private/<slug>/inputs/`, write or generate `tools/<slug>_aot.json` (see [examples/payday2_aot.example.json](examples/payday2_aot.example.json)), and run `python3 tools/skyrim_aot_pipeline.py --config tools/<slug>_aot.json --out build/private/<slug>/aot-xros --target xros --build`. Keep `VXRuntime/build/xros-xrizer-fixture/game_fw` symlinked to `build/private/<slug>/aot-xros/game_fw`. Arena spans `0x7000000000..0x7040000000` (1024 MB); partition binaries >= 8 MB with `"part_mb": 80`.
- **Generalized Win32 / Steamworks / Networking / Audio Shims (`VXRuntime/src/`):**
  - `loader.c`: `steam_api64` stubs (`SteamNetworking006`, `SteamUser023`, `STEAMHTTP_INTERFACE_VERSION003`, `STEAMINVENTORY_INTERFACE_V003`) + atomic disk-backed `ISteamRemoteStorage` (`Documents/root/steam_cloud/`).
  - `net.c`: Winsock + `wsock32.dll` ordinals `#10/#11/#12`.
  - `client.c` & `aes_gcm.{c,h}`: Full `bcrypt.dll` crypto (AES-GCM/CBC/ECB, PKCS7, SHA-1/256/384/512, MD5, reusable HMAC).
  - `com.c`: COM + 24-byte `HSTRING_HEADER` + WinRT `NetworkInformation`.
  - `d3dcompiler.c`: Clean-room DXBC reflection (`D3DReflect`).
  - `sync.c`, `extras.c`, `audio.m`: `THREAD_PRIORITY_ABOVE_NORMAL`+ and MMCSS mapped to `QOS_CLASS_USER_INTERACTIVE`, pre-resume priority application for `CREATE_SUSPENDED` threads, wait-free Core Audio `render_callback` with dedicated wake thread, and `120 ms` visionOS WASAPI buffer floor (`VXRT_AUDIO_MIN_MS`).
- **OpenVR (`xrizer`) / OpenXR (`openxr_guest_bridge.m`) -> `klepton_openxr` -> Vision Pro:**
  - Stereo rendering via `CompositorServices` (`VXApp.swift`, `VXImmersive.swift`, `VXSettings.swift`, `native_vr_present.m`, `xrizer_xros_fixture.{h,m}`, `xrizer_xros_host.m`).
  - PSVR2 Sense controller tracking via `VXNativeXRTracking.swift`, `xrizer_xros_controllers.{h,c}`, and `third_party/klepton_openxr/src/core.c`.
  - Keep `./third_party/klepton_openxr/build-test.sh` passing.
- **D3D11 -> Metal Renderer & Pre-compiled Shader Cache (`d3d11*.m`, `dxbc.c`, `shader_cache.m`):**
  - Embed `.metallib` caches via `XROS_SHADER_SET=build/private/<slug>/shadercache_xros`. Any change to `dxbc.c` MSL codegen changes FNV-1a keys and requires recompiling `.metallib` caches.
- **Tuned M2 Vision Pro Display Defaults:**
  - `XROS_EXTRA_APP_FLAGS="VXRT_FOVEATION_DEFAULT=1 VXRT_RENDER_QUALITY_DEFAULT=0.50 VXRT_BASE_RESOLUTION_DEFAULT=2048"`, plus `VXRT_RENDER_SCALE=0.75`, `VXRT_OVERSCAN=0.08`, `VXRT_SHARPEN=0.25`, `VXRT_REPROJ_FILTER=bilinear`, `VXRT_VISMASK=off`, `VXRT_MSAA_MAX=4`, `VXRT_MAX_ANISOTROPY=8`, `VXRT_GPU_BUDGET_MB=3072`, `VXRT_STAGE_EYE_HEIGHT=1.55`. (Avoid `renderQuality=1.0` + `bicubic` on M2.)
- **Provenance & Licensing:** GPL/LGPL reuse (`xrizer`, `klepton_openxr`, scoped Wine/FFmpeg files) must preserve source/license notices and `THIRD_PARTY_NOTICES.md`. Never copy ReactOS code, never fake ownership, and never commit personal Apple IDs/Team IDs/UDIDs/paths or `local/` / `build/private/` game/AOT/shader artifacts.

## How to work

- Strict AOT on visionOS: no JIT, no debugger-assisted execution, no runtime CPU codegen.
- Use `xcrun objdump` (not `llvm-objdump`) when disassembling PE binaries; exclude `VXRuntime/build/` when grepping.
- Guest-callable C/Objective-C functions must use `WINAPI` and `VX_RETURN_ADDRESS()` (never raw `vx_x86_return_address()` directly) so both macOS `x86_64` and visionOS `arm64` builds compile cleanly.
- After building `VXRuntimeHost.app`, verify `Info.plist`, `Frameworks/VXA_*.framework` count, `bundle/shadercache/*.metallib` count, `bundle/game.json` (if using `XROS_GAME_CONFIG`), and `codesign --verify --deep --strict`.
- Before publishing a port to GitHub, run `./tools/export_github.sh <dest>` so secrets, local configs, and binaries are audited and stripped.

## Verification commands

```sh
./third_party/klepton_openxr/build-test.sh
XROS_PROBE_SDK=xros ./VXRuntime/tests/test_xrizer_xros_static_link.sh
make -C VXRuntime -j8 build/vxrt build/vxrt-aot aot-jump-bound-check xros-settings-check xros-prune-check native-vr-unit-check
./tests/portability_check.sh < /dev/null
python3 tools/vxrt_agents.py check
```

Always distinguish static checks, unit tests, simulator probes, and physical headset verification in your reporting, and report only directly observed commands, file paths, symbols, and outputs.

`AGENTS.md` is the instruction source. After editing it, run `python3 tools/vxrt_agents.py sync` and `python3 tools/vxrt_agents.py check`; do not hand-edit generated agent rules.
