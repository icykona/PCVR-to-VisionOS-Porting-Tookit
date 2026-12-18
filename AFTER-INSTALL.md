# After-Install Guide (Data Staging, Saves, Shaders & Diagnostics)

Once your VisionPort app (`<XROS_BUNDLE_PREFIX>.<BundleSuffix>`) is installed on Apple Vision Pro (see [AVP-INSTALL.md](AVP-INSTALL.md)), use this guide for data management, save backups, zero-miss shader caching, updates, and debugging.

---

## 1. Container Layout on Vision Pro

Inside the app's `Documents/` container (also visible in Vision Pro **Files → On My Apple Vision Pro → `<DisplayName>`**):

| Path | Contents |
| --- | --- |
| `Documents/root/<ContainerDir>/` | Staged Windows PC game folder (read-only base) |
| `Documents/root/overlay_<slug>/` | Writable filesystem overlay for game config/cache writes |
| `Documents/root/steam_cloud/` | Persistent saves written via VXRuntime's disk-backed `ISteamRemoteStorage` |
| `Documents/xdg/{state,config,cache,data}/` | Writable XDG directories for `xrizer` |
| `Documents/vxrt.log` | Primary VXRuntime runtime log (Win32, Steamworks, shaders, audio, frame pacing) |
| `Documents/host_log-*.jsonl` | Structured visionOS host/compositor/tracking telemetry |
| `Documents/aot.misses` | Any x86-64 addresses that missed AOT (should be empty / absent) |

> **CRITICAL:** Never pass `--remove-existing-content true` to `xcrun devicectl device copy to`. It deletes the entire `Documents/` directory.

---

## 2. Save File Backup & Restore

### Back up saves to your Mac
```sh
source local/env.sh
xcrun devicectl device copy from \
  --device "$VXRT_DEVICE_ID" \
  --domain-type appDataContainer \
  --domain-identifier "${XROS_BUNDLE_PREFIX}.<BundleSuffix>" \
  --source Documents/root/steam_cloud \
  --destination ./saves_backup
```

### Restore saves to Vision Pro
```sh
source local/env.sh
xcrun devicectl device copy to \
  --device "$VXRT_DEVICE_ID" \
  --domain-type appDataContainer \
  --domain-identifier "${XROS_BUNDLE_PREFIX}.<BundleSuffix>" \
  --source ./saves_backup \
  --destination Documents/root/steam_cloud
```

---

## 3. Capturing & Pre-Compiling Zero-Miss Metal Shaders

After playing through menus and representative levels on Vision Pro, pull any newly captured pending shaders and pre-compile them into `.metallib` libraries on your Mac:

```sh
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

Then rebuild and reinstall the app with `XROS_SHADER_SET="$PWD/build/private/<slug>/shadercache_xros"` so the game boots with **0 runtime shader misses**.

---

## 4. Pulling Diagnostic Logs from Vision Pro

```sh
source local/env.sh
mkdir -p /tmp/avp_logs
xcrun devicectl device copy from \
  --device "$VXRT_DEVICE_ID" \
  --domain-type appDataContainer \
  --domain-identifier "${XROS_BUNDLE_PREFIX}.<BundleSuffix>" \
  --source Documents/vxrt.log \
  --destination /tmp/avp_logs/vxrt.log
xcrun devicectl device copy from \
  --device "$VXRT_DEVICE_ID" \
  --domain-type appDataContainer \
  --domain-identifier "${XROS_BUNDLE_PREFIX}.<BundleSuffix>" \
  --source Documents/aot.misses \
  --destination /tmp/avp_logs/aot.misses || true
```

Key lines to inspect in `vxrt.log`:
- `shader_cache` hits vs. misses
- `steam_rs: FileWrite(...)` (save persistence)
- `WASAPI client initialized` and `audio gap` (audio smoothness; increase `VXRT_AUDIO_MIN_MS` if needed)
- `unimplemented` / `stub` / `LoadLibrary` (missing Win32 or DLL shims)

---

## 5. Updating After a Steam Game Patch

1. Update your local Windows PC game folder and copy changed `.exe`/`.dll` binaries into `build/private/<slug>/inputs/`.
2. Update SHA-256 hashes (or add new DLLs) in `tools/<slug>_aot.json`.
3. Re-run `tools/skyrim_aot_pipeline.py --config tools/<slug>_aot.json --out build/private/<slug>/aot-xros --target xros --build`.
4. Rebuild and reinstall the `.app` (preserves `Documents/`).
5. Copy updated game files to `Documents/root/<ContainerDir>` **without** `--remove-existing-content true`.
