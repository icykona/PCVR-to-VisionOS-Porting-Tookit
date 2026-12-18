#!/usr/bin/env python3
"""pe_triage.py — Inspect a Windows x64 PC VR game folder for Apple Vision Pro (VXRuntime) porting.

Usage:
  python3 tools/pe_triage.py "/path/to/WindowsGame" [--exe Relative/Path/Game.exe] [--json]

Pure Python (no third-party dependencies). Parses PE32/PE32+ headers directly to report:
  - Architecture (x86-64 vs unsupported 32-bit x86)
  - Engine & middleware clues (Unity IL2CPP/Mono, Unreal, Diesel, Creation, Wwise, FMOD, PhysX, Bink)
  - Potential blockers (SteamStub .bind section, EasyAntiCheat, BattlEye, Denuvo, .NET CLR)
  - Graphics & VR APIs (D3D11, D3D12, Vulkan, OpenGL, OpenVR, OpenXR)
  - 64-bit DLL inventory with SHA-256, SizeOfImage, and VXRuntime native-shim classification
  - Arena memory budget against the 1024 MB visionOS fixed AOT arena (0x7000000000..0x7040000000)
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import struct
import sys
from pathlib import Path

# DLLs provided natively by VXRuntime (or system stubs) — do NOT AOT-compile these from the game folder.
VXRUNTIME_SHIMMED_DLLS = {
    "steam_api64.dll",
    "steam_api.dll",
    "openvr_api.dll",
    "openxr_loader.dll",
    "xinput1_3.dll",
    "xinput1_4.dll",
    "xinput9_1_0.dll",
    "xaudio2_7.dll",
    "xaudio2_8.dll",
    "xaudio2_9.dll",
    "d3dcompiler_43.dll",
    "d3dcompiler_46.dll",
    "d3dcompiler_47.dll",
    "d3dx9_42.dll",
    "d3dx9_43.dll",
    "d3dx11_43.dll",
    "dxgi.dll",
    "d3d11.dll",
    "d3d12.dll",
    "vulkan-1.dll",
    "opengl32.dll",
    "vcruntime140.dll",
    "vcruntime140_1.dll",
    "msvcp140.dll",
    "msvcp140_1.dll",
    "msvcp140_2.dll",
    "msvcr120.dll",
    "msvcp120.dll",
    "concrt140.dll",
    "ucrtbase.dll",
    "dbghelp.dll",
    "winhttp.dll",
    "wininet.dll",
    "ws2_32.dll",
    "wsock32.dll",
    "bcrypt.dll",
    "crypt32.dll",
    "version.dll",
}

SKIP_DIR_NAMES = {
    "_commonredist",
    "redist",
    "directx",
    "vcredist",
    "__pycache__",
    ".git",
    "easyanticheat",
    "battleye",
    "crash_handler",
    "crashhandler",
    "crashpad",
    "bugsplat",
}


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def parse_pe(path: Path) -> dict | None:
    """Minimal pure-Python PE header, section, and import-DLL parser."""
    try:
        data = path.read_bytes()
    except OSError:
        return None
    if len(data) < 0x40 or data[:2] != b"MZ":
        return None
    pe_off = struct.unpack_from("<I", data, 0x3C)[0]
    if pe_off + 24 > len(data) or data[pe_off : pe_off + 4] != b"PE\x00\x00":
        return None

    machine, num_sections, _, _, _, opt_size, characteristics = struct.unpack_from(
        "<HHIIIHH", data, pe_off + 4
    )
    opt_off = pe_off + 24
    if opt_off + opt_size > len(data) or opt_size < 24:
        return None

    magic = struct.unpack_from("<H", data, opt_off)[0]
    is_pe64 = magic == 0x20B
    is_pe32 = magic == 0x10B
    if not (is_pe64 or is_pe32):
        return None

    if is_pe64:
        image_base = struct.unpack_from("<Q", data, opt_off + 24)[0]
        size_of_image = struct.unpack_from("<I", data, opt_off + 56)[0]
        num_rvas = struct.unpack_from("<I", data, opt_off + 108)[0] if opt_size >= 112 else 0
        dd_off = opt_off + 112
    else:
        image_base = struct.unpack_from("<I", data, opt_off + 28)[0]
        size_of_image = struct.unpack_from("<I", data, opt_off + 56)[0]
        num_rvas = struct.unpack_from("<I", data, opt_off + 92)[0] if opt_size >= 96 else 0
        dd_off = opt_off + 96

    sec_off = opt_off + opt_size
    sections = []
    for i in range(num_sections):
        s_off = sec_off + i * 40
        if s_off + 40 > len(data):
            break
        raw_name = data[s_off : s_off + 8].split(b"\x00", 1)[0].decode("ascii", "replace")
        vsize, vaddr, rsize, rptr = struct.unpack_from("<IIII", data, s_off + 8)
        sections.append((raw_name, vaddr, max(vsize, rsize), rptr, rsize))

    def rva_to_off(rva: int) -> int | None:
        for _, va, span, rp, rs in sections:
            if va <= rva < va + span:
                off = rp + (rva - va)
                if off < len(data):
                    return off
        return None

    imports: list[str] = []
    if num_rvas > 1 and dd_off + 16 <= len(data):
        imp_rva, imp_size = struct.unpack_from("<II", data, dd_off + 8)
        if imp_rva and imp_size:
            cur = rva_to_off(imp_rva)
            while cur is not None and cur + 20 <= len(data):
                _, _, _, name_rva, _ = struct.unpack_from("<IIIII", data, cur)
                if name_rva == 0:
                    break
                n_off = rva_to_off(name_rva)
                if n_off is not None:
                    end = data.find(b"\x00", n_off, min(len(data), n_off + 256))
                    if end > n_off:
                        imports.append(data[n_off:end].decode("ascii", "replace"))
                cur += 20

    has_clr = False
    if num_rvas > 14 and dd_off + 15 * 8 <= len(data):
        clr_rva, clr_sz = struct.unpack_from("<II", data, dd_off + 14 * 8)
        has_clr = bool(clr_rva and clr_sz)

    sec_names = [s[0] for s in sections]
    return {
        "machine": machine,
        "arch": "x86-64" if machine == 0x8664 else ("x86" if machine == 0x14C else f"0x{machine:x}"),
        "is_dll": bool(characteristics & 0x2000),
        "image_base": image_base,
        "size_of_image": size_of_image,
        "file_size": len(data),
        "sections": sec_names,
        "has_bind_section": any(s.lower() == ".bind" for s in sec_names),
        "has_clr": has_clr,
        "imports": sorted(set(imports), key=str.lower),
    }


def analyze_game_dir(game_dir: Path, exe_rel: str | None = None) -> dict:
    game_dir = game_dir.resolve()
    if not game_dir.is_dir():
        raise SystemExit(f"pe_triage: directory not found: {game_dir}")

    exes = []
    dlls = []
    all_names_lower = set()

    for root, dirs, files in os.walk(game_dir):
        rel_root = Path(root).relative_to(game_dir)
        # Prune redist/anticheat folders from AOT scan, but still notice their presence
        for d in list(dirs):
            if d.lower() in SKIP_DIR_NAMES:
                all_names_lower.add(d.lower())
                dirs.remove(d)
        # Don't recurse overly deep into huge asset trees
        if len(rel_root.parts) > 4:
            dirs[:] = []
            continue
        for fname in sorted(files):
            low = fname.lower()
            all_names_lower.add(low)
            if not (low.endswith(".exe") or low.endswith(".dll")):
                continue
            p = Path(root) / fname
            info = parse_pe(p)
            if not info:
                continue
            rel = str(p.relative_to(game_dir))
            entry = {"rel": rel, "name": fname, **info}
            if low.endswith(".exe"):
                exes.append(entry)
            else:
                dlls.append(entry)

    # Pick main exe
    main_exe = None
    if exe_rel:
        for e in exes:
            if e["rel"].lower() == exe_rel.replace("\\", "/").lower() or e["name"].lower() == exe_rel.lower():
                main_exe = e
                break
        if not main_exe:
            raise SystemExit(f"pe_triage: requested exe not found: {exe_rel}")
    else:
        # Prefer largest non-crash-handler, non-launcher x86-64 exe at shallowest depth
        candidates = [
            e for e in exes
            if e["arch"] == "x86-64"
            and not any(k in e["name"].lower() for k in ("crash", "unins", "redist", "setup", "eac", "protected", "launcher"))
        ]
        if not candidates:
            candidates = exes
        if candidates:
            candidates.sort(key=lambda e: (len(Path(e["rel"]).parts), -e["file_size"]))
            main_exe = candidates[0]

    # Engine & middleware detection
    engines = []
    if "unityplayer.dll" in all_names_lower:
        if "gameassembly.dll" in all_names_lower:
            engines.append("Unity (IL2CPP)")
        elif any("mono" in n for n in all_names_lower):
            engines.append("Unity (Mono)")
        else:
            engines.append("Unity")
    if any("unreal" in e["rel"].lower() or "binaries/win64" in e["rel"].lower() for e in exes):
        engines.append("Unreal Engine")
    if any("physx3" in n for n in all_names_lower) and any("bink2" in n for n in all_names_lower):
        engines.append("Custom / Diesel-style (PhysX3 + Bink2)")
    if not engines:
        engines.append("Custom / Native C++")

    # Gather imports across main exe + non-shimmed x64 dlls
    all_imports = set()
    if main_exe:
        all_imports.update(i.lower() for i in main_exe["imports"])
    for d in dlls:
        if d["arch"] == "x86-64":
            all_imports.update(i.lower() for i in d["imports"])

    gfx = []
    if "d3d11.dll" in all_imports:
        gfx.append("Direct3D 11")
    if "d3d12.dll" in all_imports:
        gfx.append("Direct3D 12")
    if "vulkan-1.dll" in all_imports:
        gfx.append("Vulkan")
    if "opengl32.dll" in all_imports:
        gfx.append("OpenGL")

    vr_apis = []
    if "openvr_api.dll" in all_names_lower or "openvr_api.dll" in all_imports or "xrsdkopenvr.dll" in all_names_lower:
        vr_apis.append("OpenVR (via xrizer -> klepton_openxr)")
    if "openxr_loader.dll" in all_names_lower or "openxr_loader.dll" in all_imports or "unityopenxr.dll" in all_names_lower:
        vr_apis.append("OpenXR (via openxr_guest_bridge -> klepton_openxr)")
    if not vr_apis:
        vr_apis.append("Unknown / Statically linked OpenVR (check binary strings for IVRSystem_)")

    warnings = []
    if main_exe and main_exe["arch"] != "x86-64":
        warnings.append(f"BLOCKER: Main executable is {main_exe['arch']} (VXRuntime visionOS AOT supports x86-64 only).")
    if main_exe and main_exe["has_bind_section"]:
        warnings.append("SteamStub detected (.bind section in main exe): check whether Steamless unpacking is required before AOT.")
    if "easyanticheat" in all_names_lower or any("easyanticheat" in n for n in all_names_lower):
        warnings.append("Easy Anti-Cheat present: online protected servers will reject unattested clients; target offline / solo / local mode.")
    if "battleye" in all_names_lower or any("beclient" in n for n in all_names_lower):
        warnings.append("BattlEye anti-cheat present: online protected servers will not work on visionOS.")
    if any(d["has_clr"] for d in exes + dlls):
        warnings.append("Mixed/.NET CLR metadata detected in at least one PE — verify whether managed assemblies run via Mono/IL2CPP or .NET.")

    aot_candidates = []
    shimmed_present = []
    skipped_32bit = []

    seen_dll_names = set()
    for d in dlls:
        low = d["name"].lower()
        if d["arch"] != "x86-64":
            skipped_32bit.append(d["rel"])
            continue
        if low in VXRUNTIME_SHIMMED_DLLS or low.startswith("api-ms-win-"):
            shimmed_present.append(d["rel"])
            continue
        if low in seen_dll_names:
            continue
        seen_dll_names.add(low)
        aot_candidates.append(d)

    # Arena layout simulation (starts at 0x7001030000, 64KB aligned + 1MB padding)
    arena_cursor = 0x7001030000
    arena_limit = 0x7040000000
    planned_dlls = []
    for d in aot_candidates:
        span = ((d["size_of_image"] + 0xFFFF) & ~0xFFFF) + 0x100000
        base = arena_cursor
        arena_cursor = (arena_cursor + span + 0xFFFF) & ~0xFFFF
        planned_dlls.append({
            "rel": d["rel"],
            "name": d["name"],
            "file_size": d["file_size"],
            "size_of_image": d["size_of_image"],
            "base": f"0x{base:x}",
            "part_mb": 80 if d["file_size"] >= 8 * 1024 * 1024 else None,
        })

    arena_used_mb = (arena_cursor - 0x7000000000) / (1024 * 1024)
    if arena_cursor >= arena_limit:
        warnings.append(f"Arena budget exceeded ({arena_used_mb:.1f} MB > 1024 MB): exclude unused optional DLLs or increase XROS_ARENA_MB.")

    return {
        "game_dir": str(game_dir),
        "main_exe": {
            "rel": main_exe["rel"],
            "arch": main_exe["arch"],
            "file_size": main_exe["file_size"],
            "size_of_image": main_exe["size_of_image"],
            "image_base": f"0x{main_exe['image_base']:x}",
            "has_bind_section": main_exe["has_bind_section"],
            "sections": main_exe["sections"],
        } if main_exe else None,
        "engines": engines,
        "graphics_apis": gfx,
        "vr_apis": vr_apis,
        "warnings": warnings,
        "aot_dlls": planned_dlls,
        "shimmed_dlls": sorted(shimmed_present),
        "skipped_32bit_dlls": sorted(skipped_32bit),
        "arena_used_mb": round(arena_used_mb, 1),
        "all_exes": [e["rel"] for e in exes],
    }


def main() -> None:
    ap = argparse.ArgumentParser(description="Triage a Windows x64 PC VR game for VisionPort / VXRuntime.")
    ap.add_argument("game_dir", help="Path to the Windows PC game directory")
    ap.add_argument("--exe", help="Relative path (or filename) of the main game executable")
    ap.add_argument("--json", action="store_true", help="Output machine-readable JSON")
    args = ap.parse_args()

    rep = analyze_game_dir(Path(args.game_dir), args.exe)
    if args.json:
        print(json.dumps(rep, indent=2))
        return

    print(f"=== VisionPort PE Triage: {rep['game_dir']} ===")
    me = rep["main_exe"]
    if me:
        print(f"Main EXE     : {me['rel']} ({me['arch']}, {me['file_size']/1e6:.2f} MB, ImageBase={me['image_base']}, SizeOfImage=0x{me['size_of_image']:x})")
        print(f"Sections     : {', '.join(me['sections'])}")
    else:
        print("Main EXE     : NONE FOUND")
    print(f"Engine clues : {', '.join(rep['engines'])}")
    print(f"Graphics API : {', '.join(rep['graphics_apis']) or 'Unknown'}")
    print(f"VR API       : {', '.join(rep['vr_apis'])}")
    print(f"Arena usage  : {rep['arena_used_mb']} MB / 1024.0 MB ({len(rep['aot_dlls'])} candidate DLLs)")

    if rep["warnings"]:
        print("\nWarnings / Potential Blockers:")
        for w in rep["warnings"]:
            print(f"  [!] {w}")

    print(f"\nAOT Candidate DLLs ({len(rep['aot_dlls'])}):")
    for d in rep["aot_dlls"]:
        part = f" [part_mb={d['part_mb']}]" if d["part_mb"] else ""
        print(f"  {d['base']}  {d['file_size']/1e6:6.2f} MB  {d['rel']}{part}")

    if rep["shimmed_dlls"]:
        print(f"\nVXRuntime-Shimmed DLLs (excluded from AOT, {len(rep['shimmed_dlls'])}):")
        for s in rep["shimmed_dlls"]:
            print(f"  - {s}")

    if rep["skipped_32bit_dlls"]:
        print(f"\nSkipped 32-bit DLLs ({len(rep['skipped_32bit_dlls'])}):")
        for s in rep["skipped_32bit_dlls"]:
            print(f"  - {s}")


if __name__ == "__main__":
    main()
