# VisionPort Template — Native Windows PC VR → Apple Vision Pro Porting Kit

**VisionPort Template** is a complete, standalone template repository and engineering playbook for porting **64-bit Windows PC VR games** (Direct3D 11/12 + OpenVR or OpenXR) to run **natively and standalone on Apple Vision Pro (`visionOS`)**—with no PC streaming, no external SteamVR, and no runtime JIT.

It consolidates the full battle-tested runtime, compiler, VR bridge, audio/threading fixes, and workflow developed across multiple working Vision Pro ports (*Skyrim VR*, *ETS2*, *Phasmophobia*, *VRChat*, and *PAYDAY 2 VR*), plus automation scripts **and** a complete manual porting guide so anyone can either scaffold a port in minutes or recreate every step by hand.

> **No game assets included:** This repository contains only open-source runtime code, AOT translation tooling, build scripts, and documentation. You must supply your own legal Windows PC copy of any game you port.

---

## What's Inside

- **Ahead-of-Time x86-64 → ARM64 Recompiler (`VXRuntime/tools/vxrt_aot.c`, `tools/skyrim_aot_pipeline.py`):** Compiles Windows `.exe` and `.dll` files into signed visionOS `VXA_*.framework` bundles mapped into a fixed 1024 MB arena (`0x7000000000`) with zero runtime JIT.
- **Battle-Tested Win32 / DirectX / Steamworks / Audio Compatibility Layer (`VXRuntime/src/`):**
  - **D3D11 / DXBC → Metal + MetalFX** spatial upscaling & pre-compiled `.metallib` shader caching (`d3d11*.m`, `dxbc.c`, `d3dcompiler.c`, `shader_cache.m`).
  - **OpenVR (`xrizer`) & OpenXR (`openxr_guest_bridge.m`) → `klepton_openxr` → `CompositorServices` + `ARKit`**, including full **PSVR2 Sense controller** tracking and haptics.
  - **Offline `steam_api64` shim + disk-backed `ISteamRemoteStorage`** (`loader.c`) writing game saves atomically to `Documents/root/steam_cloud/`.
  - **Wait-free Core Audio / WASAPI backend** (`audio.m`) with `QOS_CLASS_USER_INTERACTIVE` scheduling for real-time audio/MMCSS threads (`sync.c`, `extras.c`) and a configurable `120 ms` ring buffer floor (`VXRT_AUDIO_MIN_MS`).
  - **Full `bcrypt.dll` crypto** (AES-GCM/CBC/ECB, SHA-1/256/384/512, MD5, HMAC), **WinRT/COM** (`HSTRING_HEADER`, `NetworkInformation`), and **Winsock/`wsock32`** ordinal support.
- **Data-Driven Zero-C-Edit Launcher (`bundle/game.json`):** Drop in a `ports/<slug>/game.json` manifest via `XROS_GAME_CONFIG` and boot a new game without modifying Objective-C code (or add a custom `<slug>_start()` in `main.m` when custom pre-launch logic is needed).
- **Porting Automation Tools (`tools/`):**
  - [tools/pe_triage.py](tools/pe_triage.py) — Pure-Python PE analyzer (arch, engine, SteamStub/anti-cheat, graphics/VR APIs, DLL inventory, arena budget).
  - [tools/new_game_port.py](tools/new_game_port.py) — Scaffolds `tools/<slug>_aot.json`, `ports/<slug>/game.json`, `ports/<slug>/BUILD_COMMANDS.sh`, optional app icon, and game-specific docs.
  - [tools/make_avp_icon.py](tools/make_avp_icon.py) — Builds 3-layer `1024×1024` visionOS `AppIcon.solidimagestack` icons from any logo PNG.
  - [tools/export_github.sh](tools/export_github.sh) — Exports a clean, audited, production-safe GitHub repo (strips `local/`, `build/`, secrets, and binaries).
- **Cross-AI Porting Skill ([.agents/skills/visionport/SKILL.md](.agents/skills/visionport/SKILL.md)):** Compatible with **Antigravity**, **Claude Code**, **OpenAI Codex**, **Cursor**, **Gemini CLI**, and **GitHub Copilot** — synced from a single canonical source via `tools/vxrt_agents.py`.

---

## Compatibility Checklist (What Can Be Ported?)

| Requirement | Supported? | Notes |
| --- | --- | --- |
| **64-bit Windows (`PE32+`, x86-64)** | Yes | 32-bit x86 (`PE32`) is not supported by visionOS AOT. |
| **Direct3D 11** | Best | Mature DXBC → Metal + MetalFX + `.metallib` cache. |
| **Direct3D 12 / Vulkan** | Experimental | Present in `VXRuntime`, higher per-game bring-up effort. |
| **OpenVR or OpenXR** | Yes | OpenVR via `xrizer`; OpenXR via `openxr_guest_bridge.m`. |
| **Offline / Solo / Local Play** | Yes | Built-in `steam_api64` stub + disk-backed cloud saves. |
| **Kernel Anti-Cheat (EAC / BattlEye)** | Offline only | Kernel drivers cannot run on visionOS; online protected servers reject unattested clients. |
| **Apple Vision Pro + Paid Apple Dev Account** | Required | Paid account needed for Increased Memory Limit & Extended Virtual Addressing entitlements. |

---

## Quickstart (Automated Scaffold — or Follow the Manual Guide)

Want to understand or perform **every step by hand**? Go straight to **[docs/MANUAL_PORTING_GUIDE.md](docs/MANUAL_PORTING_GUIDE.md)**.

### 1. Prerequisites
```sh
brew install xcodegen python mingw-w64
python3 -m pip install pillow   # optional, for tools/make_avp_icon.py
mkdir -p local && cp local.example.sh local/env.sh
# Edit local/env.sh with XROS_TEAM_ID, XROS_BUNDLE_PREFIX, VXRT_DEVICE_ID, and GAME_ASSET_ROOT
set -a && source local/env.sh && set +a
./tools/setup_rust.sh
```

### 2. Triage Your Windows PC VR Game
```sh
python3 tools/pe_triage.py "$GAME_ASSET_ROOT"
```

### 3. Scaffold the Port
```sh
python3 tools/new_game_port.py \
  --slug mygame \
  --name "My Game VR" \
  --dir MyGame \
  --exe MyGame.exe \
  --appid 123456 \
  --vr-api openvr \
  --args "-vr,-skip_intro" \
  --game-dir "$GAME_ASSET_ROOT" \
  --icon /path/to/logo.png \
  --apply-docs
```

### 4. Stage Binaries, AOT-Compile, Build, Install & Copy Game Data
```sh
sh ports/mygame/BUILD_COMMANDS.sh stage
sh ports/mygame/BUILD_COMMANDS.sh aot
sh ports/mygame/BUILD_COMMANDS.sh app
sh ports/mygame/BUILD_COMMANDS.sh install
sh ports/mygame/BUILD_COMMANDS.sh copy-data
```

### 5. Debug, Pre-Compile Shaders & Export for GitHub
```sh
sh ports/mygame/BUILD_COMMANDS.sh logs
./tools/shadercache_fill.sh build/private/mygame/shadercache_xros xros
./tools/export_github.sh /path/to/MyGame-Vision-Pro-Native
```

---

## Documentation Map

| File | Purpose |
| --- | --- |
| [docs/MANUAL_PORTING_GUIDE.md](docs/MANUAL_PORTING_GUIDE.md) | **Complete hand-reproducible manual** (Phases 0–8: PE math, AOT JSON, `main.m`, `vxrt.log` debugging cookbook, shader caching, M2 tuning, icon stack, GitHub export) |
| [AVP-INSTALL.md](AVP-INSTALL.md) | End-to-end build, signing, and Vision Pro installation checklist |
| [AFTER-INSTALL.md](AFTER-INSTALL.md) | Game data staging, `Documents/root/steam_cloud/` save backups, shader cache updates, and diagnostics |
| [AGENTS.md](AGENTS.md) | Developer & AI agent invariants, ABI rules, and verification commands |
| [.agents/skills/visionport/SKILL.md](.agents/skills/visionport/SKILL.md) | Cross-AI porting skill & debugging cookbook (Antigravity, Codex, Claude Code, Cursor, Gemini CLI, Copilot) |
| [examples/payday2_aot.example.json](examples/payday2_aot.example.json) | Real-world AOT config reference (PAYDAY 2 VR) |
| [examples/game.example.json](examples/game.example.json) | Reference `bundle/game.json` launcher manifest |
| [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) | Complete upstream, GPL/LGPL, MIT, and Apache license notices |

---

## AI Coding Agent Support (Claude Code, Codex, Antigravity, Cursor, Gemini CLI, Copilot)

All porting skills and slash commands are authored once under `.agents/` and kept in sync across every major AI coding agent via `python3 tools/vxrt_agents.py sync`:

| AI Agent | Skills Path | Commands / Rules / MCP | How to Invoke |
| --- | --- | --- | --- |
| **Antigravity** | `.agents/skills/visionport/` | `AGENTS.md` | Automatic on PC VR → Vision Pro tasks |
| **OpenAI Codex** | `.agents/skills/visionport/` | `AGENTS.md`, `.codex/config.toml` | `$visionport` or automatic |
| **Claude Code** | `.claude/skills/visionport/` *(mirrored)* | `CLAUDE.md`, `.claude/commands/visionport.md`, `.mcp.json` | `/visionport` or automatic |
| **Cursor** | `.agents/skills/visionport/` | `.cursor/rules/vxrt.mdc`, `.cursor/commands/visionport.md`, `.cursor/mcp.json` | `/visionport` or automatic |
| **Gemini CLI** | `.agents/skills/visionport/` | `.gemini/commands/visionport.toml`, `.gemini/settings.json` | `/visionport` or automatic |
| **GitHub Copilot** | `.agents/skills/visionport/` | `.github/copilot-instructions.md` | Automatic |

After editing any file under `.agents/skills/`, `.agents/commands/`, `AGENTS.md`, or `.mcp.json`, run `python3 tools/vxrt_agents.py sync` and verify with `python3 tools/vxrt_agents.py check`.

---

## Developer Verification Checks
```sh
./third_party/klepton_openxr/build-test.sh
XROS_PROBE_SDK=xros ./VXRuntime/tests/test_xrizer_xros_static_link.sh
make -C VXRuntime -j8 build/vxrt build/vxrt-aot aot-jump-bound-check xros-settings-check xros-prune-check native-vr-unit-check
./tests/portability_check.sh < /dev/null
python3 tools/vxrt_agents.py check
```

---

## Credits & Licensing

Built on the **Skyrim VR Vision Pro** (`VXRuntime`) platform, which derives from **[VeRantyx](https://github.com/Ag3497120/VeRantyx)** ([docs/VERANTYX_UPSTREAM_README.md](docs/VERANTYX_UPSTREAM_README.md), MIT [LICENSE](LICENSE)) and integrates:

- **[xrizer](https://github.com/Supreeeme/xrizer)** (GPL-3.0-or-later)
- **Klepton** OpenXR / controller code (MIT)
- Parts adapted from **Wine** and **FFmpeg** (LGPL-2.1-or-later)
- **AMD FidelityFX CAS** (MIT)
- Khronos OpenXR, Khronos Vulkan, and Valve OpenVR headers

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for full license notices. This template is not affiliated with Valve, Khronos, Sony, or Apple.
