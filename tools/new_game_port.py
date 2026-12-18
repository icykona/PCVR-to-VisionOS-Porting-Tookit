#!/usr/bin/env python3
"""new_game_port.py — Scaffold a new Windows PC VR -> Apple Vision Pro port inside VisionPort Template.

What it generates (all reproducible by hand — see docs/MANUAL_PORTING_GUIDE.md):
  1. ports/<slug>/game.json           Data-driven launcher manifest read by VXRuntime (bundle/game.json)
  2. tools/<slug>_aot.json            Pinned AOT pipeline config (auto-populated if --game-dir is given)
  3. ports/<slug>/BUILD_COMMANDS.sh   Ready-to-run AOT, xros-app, codesign, install, and staging commands
  4. local.example.sh                 Updated env template for <SLUG>_ASSET_ROOT (optional with --apply-docs)
  5. README.md / AVP-INSTALL.md / AFTER-INSTALL.md / AGENTS.md (when --apply-docs is passed)
  6. 3-layer visionOS AppIcon.solidimagestack (when --icon <logo.png> is passed)

Example:
  python3 tools/new_game_port.py \
    --slug half_life_alyx \
    --name "Half-Life Alyx" \
    --dir HalfLifeAlyx \
    --exe game/bin/win64/hlvr.exe \
    --appid 546560 \
    --vr-api openvr \
    --args "-vr,-novid" \
    --game-dir "/path/to/Half-Life Alyx" \
    --icon /path/to/logo.png \
    --apply-docs
"""
from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO / "tools"))
import pe_triage  # noqa: E402


def sanitize_slug(raw: str) -> str:
    slug = re.sub(r"[^a-z0-9_]+", "_", raw.strip().lower()).strip("_")
    if not slug:
        raise SystemExit("new_game_port: --slug must contain at least one alphanumeric character")
    return slug


def camel_id(name: str) -> str:
    parts = re.findall(r"[A-Za-z0-9]+", name)
    return "".join(p[:1].upper() + p[1:] for p in parts) or "VisionPortGame"


def build_aot_config(slug: str, name: str, exe_rel: str, game_dir: Path | None) -> tuple[dict, list[str], list[str]]:
    """Build tools/<slug>_aot.json. Returns (config_dict, stage_rel_paths, dll_dirs)."""
    stage_rels: list[str] = [exe_rel]
    dll_dirs: set[str] = set()
    exe_parent = str(Path(exe_rel).parent)
    if exe_parent not in ("", "."):
        dll_dirs.add(exe_parent)

    exe_name = Path(exe_rel).name
    exe_sha = "<FILL_SHA256_OF_MAIN_EXE>"
    exe_part_mb: int | None = 80
    dll_entries = []

    if game_dir:
        rep = pe_triage.analyze_game_dir(game_dir, exe_rel)
        me = rep["main_exe"]
        if not me:
            raise SystemExit(f"new_game_port: could not locate {exe_rel} in {game_dir}")
        exe_rel = me["rel"]
        exe_name = Path(exe_rel).name
        stage_rels = [exe_rel]
        exe_sha = pe_triage.sha256_file(game_dir / exe_rel)
        exe_part_mb = 80 if me["file_size"] >= 8 * 1024 * 1024 else None

        for d in rep["aot_dlls"]:
            stage_rels.append(d["rel"])
            dp = str(Path(d["rel"]).parent)
            if dp not in ("", "."):
                dll_dirs.add(dp)
            entry = {
                "path": f"${{VXRT_PRIVATE_ROOT}}/{slug}/inputs/{d['name']}",
                "sha256": pe_triage.sha256_file(game_dir / d["rel"]),
                "base": d["base"],
                "splits": None,
                "roots": None,
            }
            if d["part_mb"]:
                entry["part_mb"] = d["part_mb"]
            dll_entries.append(entry)

    exe_cfg: dict = {
        "base": "0x140000000",
        "splits": None,
        "roots": None,
    }
    if exe_part_mb:
        exe_cfg["part_mb"] = exe_part_mb

    cfg = {
        "_note": f"{name} (Windows x64) AOT module set for Apple Vision Pro (xros).",
        "original": {
            "path": f"${{SKYRIM_ASSET_ROOT}}/{exe_rel}",
            "sha256": exe_sha,
        },
        "prepared": {
            "path": f"${{VXRT_PRIVATE_ROOT}}/{slug}/inputs/{exe_name}",
            "sha256": exe_sha,
        },
        "exe": exe_cfg,
        "dlls": dll_entries,
        "asset_root": "${SKYRIM_ASSET_ROOT}",
        "dll_roots": [],
        "jobs": 8,
    }
    return cfg, stage_rels, sorted(dll_dirs)


def render_template(src: Path, dst: Path, subs: dict[str, str]) -> None:
    text = src.read_text(encoding="utf-8")
    for k, v in subs.items():
        text = text.replace("{{" + k + "}}", v)
    dst.write_text(text, encoding="utf-8")


def main() -> None:
    ap = argparse.ArgumentParser(description="Scaffold a new Apple Vision Pro port from VisionPort Template.")
    ap.add_argument("--slug", required=True, help="Short lowercase identifier (e.g. payday2, boneworks)")
    ap.add_argument("--name", required=True, help="Human-readable display name (e.g. 'PAYDAY 2 VR')")
    ap.add_argument("--dir", help="Container subdirectory under Documents/root/ (default: CamelCase of --name)")
    ap.add_argument("--exe", required=True, help="Executable path relative to game folder (e.g. Game.exe or Bin/Win64/Game.exe)")
    ap.add_argument("--appid", default="0", help="Steam AppID (default: 0)")
    ap.add_argument("--vr-api", choices=("openvr", "openxr"), default="openvr", help="Game VR API (default: openvr)")
    ap.add_argument("--args", default="", help="Comma-separated CLI arguments (e.g. '-vr,-skip_intro')")
    ap.add_argument("--game-dir", help="Optional path to local Windows game install to auto-scan PE files & SHA-256s")
    ap.add_argument("--icon", help="Optional path to logo PNG/JPEG to generate AppIcon.solidimagestack")
    ap.add_argument("--apply-docs", action="store_true", help="Render README.md, AVP-INSTALL.md, AFTER-INSTALL.md, AGENTS.md, and local.example.sh for this game")
    args = ap.parse_args()

    slug = sanitize_slug(args.slug)
    bundle_suffix = camel_id(args.name)
    container_dir = args.dir or bundle_suffix
    env_var = f"{slug.upper()}_ASSET_ROOT"
    cli_args = [a.strip() for a in args.args.split(",") if a.strip()]
    game_dir = Path(args.game_dir).resolve() if args.game_dir else None

    aot_cfg, stage_rels, dll_dirs = build_aot_config(slug, args.name, args.exe.replace("\\", "/"), game_dir)

    # 1. Write tools/<slug>_aot.json
    aot_path = REPO / "tools" / f"{slug}_aot.json"
    aot_path.write_text(json.dumps(aot_cfg, indent=1) + "\n", encoding="utf-8")

    # 2. Write ports/<slug>/game.json
    port_dir = REPO / "ports" / slug
    port_dir.mkdir(parents=True, exist_ok=True)
    game_manifest = {
        "slug": slug,
        "display_name": args.name,
        "dir": container_dir,
        "exe": aot_cfg["original"]["path"].replace("${SKYRIM_ASSET_ROOT}/", ""),
        "workdir": "",
        "args": cli_args,
        "steam_appid": str(args.appid),
        "steam_stub": True,
        "openxr_direct": args.vr_api == "openxr",
        "dll_dirs": dll_dirs,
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
            "VXRT_AUDIO_MIN_MS": "120",
        },
    }
    manifest_path = port_dir / "game.json"
    manifest_path.write_text(json.dumps(game_manifest, indent=2) + "\n", encoding="utf-8")

    # 3. Write ports/<slug>/BUILD_COMMANDS.sh
    stage_lines = "\n".join(
        f'cp "${{{env_var}}}/{rel}" "build/private/{slug}/inputs/{Path(rel).name}"'
        for rel in stage_rels
    )
    build_sh = f"""#!/bin/sh
# Generated build/install commands for {args.name} ({slug})
# Run sections step-by-step or execute with: sh ports/{slug}/BUILD_COMMANDS.sh <stage|aot|app|install|copy-data|logs>
set -eu
R=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
cd "$R"
set -a && . ./local/env.sh && set +a

APP="$R/VXRuntime/build/xros-xrizer-fixture/derived/Build/Products/Debug-xros/VXRuntimeHost.app"
BUNDLE_ID="${{XROS_BUNDLE_PREFIX}}.{bundle_suffix}"

case "${{1:-help}}" in
  toolchain)
    ./tools/setup_rust.sh
    ;;
  stage)
    mkdir -p "build/private/{slug}/inputs"
{chr(10).join("    " + ln for ln in stage_lines.splitlines())}
    echo "Staged {len(stage_rels)} PE files into build/private/{slug}/inputs/"
    ;;
  aot)
    python3 tools/skyrim_aot_pipeline.py \\
      --config "tools/{slug}_aot.json" \\
      --out "build/private/{slug}/aot-xros" \\
      --target xros --build
    mkdir -p VXRuntime/build/xros-xrizer-fixture
    ln -sfn "$R/build/private/{slug}/aot-xros/game_fw" VXRuntime/build/xros-xrizer-fixture/game_fw
    ls -d "$R/build/private/{slug}/aot-xros/game_fw"/VXA_*.framework
    ;;
  app)
    make -C VXRuntime -j8 xros-app \\
      XROS_SDK=xros \\
      XROS_XRIZER_GAME=1 \\
      XROS_FIXTURE_BUNDLE_ID="$BUNDLE_ID" \\
      XROS_DISPLAY_NAME="{args.name}" \\
      XROS_DEFAULT_LAUNCH="-game {slug} -xrizer -immersive" \\
      XROS_GAME_CONFIG="$R/ports/{slug}/game.json" \\
      XROS_GAME_FW="$R/build/private/{slug}/aot-xros/game_fw" \\
      XROS_SHADER_SET="$R/build/private/{slug}/shadercache_xros" \\
      XROS_EXTRA_APP_FLAGS="VXRT_FOVEATION_DEFAULT=1 VXRT_RENDER_QUALITY_DEFAULT=0.50 VXRT_BASE_RESOLUTION_DEFAULT=2048"
    codesign --verify --deep --strict "$APP"
    ;;
  install)
    codesign --verify --deep --strict "$APP"
    xcrun devicectl --timeout 180 device install app --device "$VXRT_DEVICE_ID" "$APP"
    ;;
  copy-data)
    # CRITICAL: Never pass --remove-existing-content true (it wipes Documents/ including saves!)
    xcrun devicectl --timeout 3600 device copy to \\
      --device "$VXRT_DEVICE_ID" \\
      --domain-type appDataContainer \\
      --domain-identifier "$BUNDLE_ID" \\
      --source "${{{env_var}}}" \\
      --destination "Documents/root/{container_dir}"
    ;;
  logs)
    mkdir -p "/tmp/{slug}_logs"
    xcrun devicectl device copy from --device "$VXRT_DEVICE_ID" \\
      --domain-type appDataContainer --domain-identifier "$BUNDLE_ID" \\
      --source Documents/vxrt.log --destination "/tmp/{slug}_logs/vxrt.log" || true
    xcrun devicectl device copy from --device "$VXRT_DEVICE_ID" \\
      --domain-type appDataContainer --domain-identifier "$BUNDLE_ID" \\
      --source Documents/aot.misses --destination "/tmp/{slug}_logs/aot.misses" || true
    echo "Logs copied to /tmp/{slug}_logs/"
    ;;
  *)
    echo "Usage: $0 <toolchain|stage|aot|app|install|copy-data|logs>"
    ;;
esac
"""
    build_sh_path = port_dir / "BUILD_COMMANDS.sh"
    build_sh_path.write_text(build_sh, encoding="utf-8")
    os.chmod(build_sh_path, 0o755)

    # 4. Optional icon generation
    if args.icon:
        subprocess.run(
            [sys.executable, str(REPO / "tools" / "make_avp_icon.py"), args.icon],
            check=True,
        )

    # 5. Optional doc rendering from templates/
    if args.apply_docs:
        subs = {
            "SLUG": slug,
            "DISPLAY_NAME": args.name,
            "BUNDLE_SUFFIX": bundle_suffix,
            "CONTAINER_DIR": container_dir,
            "EXE_REL": game_manifest["exe"],
            "EXE_NAME": Path(game_manifest["exe"]).name,
            "STEAM_APPID": str(args.appid),
            "ENV_VAR": env_var,
            "VR_API": "OpenXR" if args.vr_api == "openxr" else "OpenVR",
            "DLL_COUNT": str(len(aot_cfg["dlls"])),
            "STAGE_COMMANDS": stage_lines,
        }
        tmpl_dir = REPO / "templates"
        for name in ("README.md", "AVP-INSTALL.md", "AFTER-INSTALL.md", "AGENTS.md", "local.example.sh"):
            src = tmpl_dir / f"{name}.tmpl"
            if src.exists():
                render_template(src, REPO / name, subs)
        subprocess.run([sys.executable, str(REPO / "tools" / "vxrt_agents.py"), "sync"], check=True)

    print(f"Scaffolded port '{slug}' ({args.name}):")
    print(f"  - {aot_path.relative_to(REPO)} ({len(aot_cfg['dlls'])} DLLs)")
    print(f"  - {manifest_path.relative_to(REPO)}")
    print(f"  - {build_sh_path.relative_to(REPO)}")
    if not game_dir:
        print("  Note: --game-dir not supplied; fill SHA-256s and DLL entries in tools/<slug>_aot.json (see docs/MANUAL_PORTING_GUIDE.md).")


if __name__ == "__main__":
    main()
