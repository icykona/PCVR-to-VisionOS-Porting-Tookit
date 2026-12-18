---
description: Port a Windows x64 PC VR game (Direct3D 11 + OpenVR/OpenXR) to native Apple Vision Pro (visionOS) using VisionPort Template
argument-hint: (optional: game name, path to Windows game folder, or debugging task)
---
Run the VisionPort end-to-end PC VR to Apple Vision Pro (`visionOS`) porting workflow for: {{args}}

1. Read `AGENTS.md` and `.agents/skills/visionport/SKILL.md` first (plus `.agents/skills/visionport/references/debugging-cookbook.md` when troubleshooting crashes, DLL/ordinal misses, saves, audio, shaders, or M2 frame pacing).
2. Follow the phased workflow: PE triage (`tools/pe_triage.py`), scaffolding (`tools/new_game_port.py`), `local/env.sh` signing config, AOT compilation (`tools/skyrim_aot_pipeline.py`), `make -C VXRuntime xros-app`, staging game data under `Documents/root/<ContainerDir>` (**never** pass `--remove-existing-content true`), iterative `vxrt.log` debugging, shader baking (`tools/shadercache_fill.sh`), and verification (`tools/vxrt_agents.py check`, `klepton_openxr/build-test.sh`, `make -C VXRuntime` checks, `./tests/portability_check.sh < /dev/null`).
3. For manual step-by-step instructions, refer to `docs/MANUAL_PORTING_GUIDE.md`.
