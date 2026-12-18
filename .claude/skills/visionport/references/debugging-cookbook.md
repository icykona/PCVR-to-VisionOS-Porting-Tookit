# VisionPort Debugging Cookbook

Concrete failure signatures observed on Apple Vision Pro (`visionOS`) during real PC VR ports and their proven fixes.

## 1. Missing DLLs, Ordinals, and CRT Imports

### Symptom
`vxrt.log` prints:
- `MISSING IMPORT: <dll>!<func>` or `<dll>!#<ordinal>`
- Crash at `0x0` or jump into unmapped thunk immediately on boot or level load.

### Diagnosis & Fix
1. **Check `dll_dirs` in `ports/<slug>/game.json`:** Many games place engine DLLs in `bin/`, `x64/`, `Plugins/`, or `Engine/Binaries/Win64/`. Add those relative folders to `dll_dirs`.
2. **Ordinal imports (common in `wsock32.dll`, `ws2_32.dll`, `oleaut32.dll`, `comctl32.dll`):**
   Inspect the PE import table with `xcrun objdump -p <binary>` or `python3 tools/pe_triage.py`. Map the ordinal to its Windows API name and register both the name and ordinal shim in `VXRuntime/src/`.
3. **Crypto / Random (`bcrypt.dll`, `advapi32.dll`):**
   If a game calls `BCryptGenRandom`, `BCryptOpenAlgorithmProvider`, or `CryptGenRandom` for saves/telemetry/session IDs, implement clean macOS/visionOS `SecRandomCopyBytes` or CommonCrypto-backed shims.
4. **WinRT / COM (`combase.dll`, `WindowsCreateStringReference`):**
   Never store `HSTRING_HEADER` in a single `static` variable—concurrent threads overwrite it and corrupt COM calls. Always use caller-provided storage or thread-local/heap storage.
5. **x86-64 / arm64 build portability:**
   Inside `VXRuntime/src/`, always use `VX_RETURN_ADDRESS()` instead of `vx_x86_return_address()` so both macOS `x86_64` host tests and `visionOS` `arm64` builds compile cleanly.

---

## 2. AOT Translation Misses & 1024 MB Arena Exhaustion

### Symptom
- `Documents/aot.misses` grows during gameplay, or the app hits an unhandled un-translated code address / `SIGBUS` / `SIGSEGV`.
- `tools/skyrim_aot_pipeline.py` fails with overlapping base addresses or exceeds the 1024 MB arena ceiling.

### Diagnosis & Fix
1. **Inspect `Documents/aot.misses`:** Pull it from the headset with `xcrun devicectl device copy from`. Identify which DLL + RVA is executing untranslated code.
2. **Check if a DLL was omitted from `tools/<slug>_aot.json`:** Add any game-specific plugin/engine DLL that executes hot code. Exclude crash handlers (`crashpad`, `bugsplat`, `crash_handler`, `Qt*`) and shimmed system DLLs so they do not waste arena space.
3. **Re-pack base addresses:** Keep `0x00100000` (1 MiB) alignment and headroom after each module's `SizeOfImage`. Re-run `python3 tools/pe_triage.py` to recalculate a tight layout.
4. **SteamStub `.bind` section:** If the entry point sits inside `.bind`, set `"steam_stub": true` in `ports/<slug>/game.json` so the loader handles SteamStub cleanly.

---

## 3. Steam API, Corrupted Saves, and Save-Time Freezes

### Symptom A — "Corrupted save file" on every launch
Game reports its save is corrupted and generates a fresh profile every boot.

### Root Cause & Fix
- The game reads/writes via `ISteamRemoteStorage` (`FileWrite`, `FileRead`, `FileExists`, `GetFileSize`, `GetFileCount`, `GetFileNameAndSize`) or validates the save header against `ISteamUser::GetSteamID()`.
- Ensure `ISteamRemoteStorage` is **disk-backed** under `Documents/root/steam_cloud/` (not a volatile in-memory stub that resets on restart), writes atomically (temp file + rename), and returns a **stable, non-zero SteamID** across launches.
- Verify `steam_appid` in `ports/<slug>/game.json` matches the game's real Steam AppID.

### Symptom B — Hitching or freezing during save sequences
Game freezes for 0.5–3 seconds whenever autosaving or leaving a menu.

### Root Cause & Fix
- Synchronous `fsync`/`F_FULLFSYNC` on the render/main thread or unbuffered byte-by-byte writes inside `WriteFile` / `ISteamRemoteStorage::FileWrite`.
- Check `ISteamInventory::GetAllItems` / DLC ownership callbacks: if a callback never fires or returns an unhandled error code, games often stall waiting for inventory confirmation before flushing saves.
- Buffer writes in memory or flush asynchronously without blocking the main VR compositor frame loop, while keeping atomic file replacement so saves never corrupt on crash.

---

## 4. In-Game Audio Stuttering & Crackles

### Symptom
Audio plays cleanly in menus, then crackles, pops, or stutters during combat, heavy asset streaming, or shader compilation.

### Diagnosis & Fix
1. **Increase WASAPI buffer headroom (`VXRT_AUDIO_MIN_MS`):** Check `vxrt.log` for `WASAPI client initialized` and `audio gap`. Set `VXRT_AUDIO_MIN_MS` (e.g. `40`–`60`) in `ports/<slug>/game.json` (`env`) if the ring buffer starves under load.
2. **Thread priority & QoS:** Ensure the game's audio mixer thread (Wwise `AK::EventManager` / `AudioMgr`, FMOD mixer, or XAudio2 mastering thread) runs at elevated pthread QoS (`QOS_CLASS_USER_INTERACTIVE` or real-time audio priority) so background decompression/file I/O threads do not preempt it.
3. **Avoid synchronous logging on the audio path:** Remove or rate-limit `vxrt.log` prints triggered inside WASAPI/DirectSound/XAudio2 callbacks—`fprintf`/`fflush` inside an audio callback guarantees stutter.
4. **Confirm shader cache is baked:** Uncached Metal PSO compilation stalls CPU threads for 50–200 ms, which immediately manifests as audio dropouts. Bake shaders (Section 5) before diagnosing further.

---

## 5. Shader Capture & Offline Metal Baking (Zero Stutter)

### Symptom
First time an effect, explosion, or level loads, the frame freezes for 100–500 ms and `vxrt.log` logs `shader_cache` misses.

### Fix Workflow
1. Play through menus, representative levels, weapons, and VFX so DXMT writes pending shaders into `Documents/shadercache/pending` on the headset.
2. Pull the pending shaders back to your Mac and compile them into `.metallib` libraries:
   ```bash
   source local/env.sh
   mkdir -p build/private/<slug>/shadercache_xros/pending
   xcrun devicectl device copy from \
     --device "$VXRT_DEVICE_ID" \
     --domain-type appDataContainer \
     --domain-identifier "${XROS_BUNDLE_PREFIX}.<BundleSuffix>" \
     --source Documents/shadercache/pending \
     --destination build/private/<slug>/shadercache_xros/pending

   ./tools/shadercache_fill.sh build/private/<slug>/shadercache_xros xros
   ```
3. Rebuild and reinstall the `.app` passing `XROS_SHADER_SET="$PWD/build/private/<slug>/shadercache_xros"` so the game boots with **0 runtime shader misses**.

---

## 6. Apple Vision Pro (M2) Display & Frame Pacing Tuning

Start conservative on M2 via `XROS_EXTRA_APP_FLAGS` so the compositor hits locked cadence before raising visuals:

| Build Flag (`XROS_EXTRA_APP_FLAGS`) | Recommended M2 Baseline | Notes |
|---|---|---|
| `VXRT_FOVEATION_DEFAULT=1` | `1` (enabled) | Keep enabled to reduce peripheral fragment load on M2. |
| `VXRT_RENDER_QUALITY_DEFAULT=0.50` | `0.50` – `0.75` | Raise only after GPU frame time stays comfortably under budget. |
| `VXRT_BASE_RESOLUTION_DEFAULT=2048` | `2048` | Good clarity-to-bandwidth balance for M2 stereo rendering. |

Also inspect `Documents/host_log-*.jsonl` alongside `Documents/vxrt.log` for compositor frame pacing and tracking telemetry.

---

## 7. Quick Log Triage Commands

```bash
source local/env.sh
mkdir -p /tmp/avp_logs
xcrun devicectl device copy from \
  --device "$VXRT_DEVICE_ID" \
  --domain-type appDataContainer \
  --domain-identifier "${XROS_BUNDLE_PREFIX}.<BundleSuffix>" \
  --source Documents/vxrt.log \
  --destination /tmp/avp_logs/vxrt.log

# Top missing imports, errors, and crashes
grep -E "MISSING|UNIMPL|unimplemented|FATAL|CRASH|SIG|ERROR|Exception|audio gap|shader_cache" /tmp/avp_logs/vxrt.log | head -n 80

# Most frequent repeated warnings (often audio/render stutter culprits)
sort /tmp/avp_logs/vxrt.log | uniq -c | sort -rn | head -n 25
```
