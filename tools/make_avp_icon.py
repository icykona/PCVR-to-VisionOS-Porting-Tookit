#!/usr/bin/env python3
"""make_avp_icon.py — Generate a 3-layer visionOS AppIcon.solidimagestack (Back, Middle, Front).

Usage:
  # From any transparent or opaque logo image (PNG/JPEG):
  python3 tools/make_avp_icon.py /path/to/logo.png [--bg-top "#142438" --bg-bottom "#060B12"] [--scale 0.78] [--preview /tmp/icon.png]

  # Generate the neutral VisionPort geometric template icon (no third-party artwork):
  python3 tools/make_avp_icon.py --template-icon [--preview /tmp/template_icon.png]

Writes 1024x1024 PNGs into:
  VXRuntime/xros/app/Icon/Assets.xcassets/AppIcon.solidimagestack/
    Back.solidimagestacklayer/Content.imageset/Back.png      (opaque RGB)
    Middle.solidimagestacklayer/Content.imageset/Middle.png  (RGBA)
    Front.solidimagestacklayer/Content.imageset/Front.png    (RGBA)
"""
from __future__ import annotations

import argparse
import math
from pathlib import Path

try:
    from PIL import Image, ImageDraw, ImageFilter
except ImportError as exc:
    raise SystemExit("make_avp_icon: Pillow is required (`python3 -m pip install pillow`).") from exc

REPO = Path(__file__).resolve().parents[1]
DEFAULT_ICON_STACK = (
    REPO
    / "VXRuntime"
    / "xros"
    / "app"
    / "Icon"
    / "Assets.xcassets"
    / "AppIcon.solidimagestack"
)
SIZE = 1024


def parse_hex_rgb(s: str) -> tuple[int, int, int]:
    s = s.strip().lstrip("#")
    if len(s) != 6:
        raise ValueError(f"Expected 6-digit hex color, got {s!r}")
    return int(s[0:2], 16), int(s[2:4], 16), int(s[4:6], 16)


def make_radial_bg(center_rgb: tuple[int, int, int], edge_rgb: tuple[int, int, int]) -> Image.Image:
    bg = Image.new("RGBA", (SIZE, SIZE), (*edge_rgb, 255))
    px = bg.load()
    cx = cy = SIZE / 2.0
    max_r = SIZE * 0.56
    cr, cg, cb = center_rgb
    er, eg, eb = edge_rgb
    for y in range(SIZE):
        dy = y - cy
        for x in range(SIZE):
            d = math.hypot(x - cx, dy) / max_r
            t = max(0.0, 1.0 - d)
            g = t * t
            r = int(round(er + (cr - er) * g))
            gr = int(round(eg + (cg - eg) * g))
            b = int(round(eb + (cb - eb) * g))
            px[x, y] = (max(0, min(255, r)), max(0, min(255, gr)), max(0, min(255, b)), 255)
    return bg


def save_stack(stack_dir: Path, back: Image.Image, middle: Image.Image, front: Image.Image, preview_path: str | None) -> None:
    back_out = stack_dir / "Back.solidimagestacklayer" / "Content.imageset" / "Back.png"
    mid_out = stack_dir / "Middle.solidimagestacklayer" / "Content.imageset" / "Middle.png"
    front_out = stack_dir / "Front.solidimagestacklayer" / "Content.imageset" / "Front.png"
    for p in (back_out, mid_out, front_out):
        p.parent.mkdir(parents=True, exist_ok=True)
    back.convert("RGB").save(back_out, "PNG", optimize=True)
    middle.convert("RGBA").save(mid_out, "PNG", optimize=True)
    front.convert("RGBA").save(front_out, "PNG", optimize=True)
    print(f"Wrote 3-layer visionOS AppIcon stack to {stack_dir}")

    if preview_path:
        comp = Image.alpha_composite(back.convert("RGBA"), middle.convert("RGBA"))
        comp = Image.alpha_composite(comp, front.convert("RGBA"))
        mask = Image.new("L", (SIZE, SIZE), 0)
        ImageDraw.Draw(mask).ellipse((0, 0, SIZE - 1, SIZE - 1), fill=255)
        preview = Image.new("RGBA", (SIZE, SIZE), (24, 24, 28, 255))
        preview.paste(comp, (0, 0), mask)
        preview.resize((512, 512), Image.Resampling.LANCZOS).save(preview_path, "PNG")
        print(f"Wrote circular preview to {preview_path}")


def generate_template_icon(stack_dir: Path, preview_path: str | None) -> None:
    """Classic basic white Apple/Xcode-style placeholder grid icon (zero third-party IP)."""
    # Back layer: clean bright white with very subtle top-to-bottom tint for depth
    back = Image.new("RGBA", (SIZE, SIZE), (255, 255, 255, 255))
    bpx = back.load()
    for y in range(SIZE):
        t = y / float(SIZE - 1)
        v = int(round(252 - 10 * t))  # #FCFCFC -> #F2F2F2
        for x in range(SIZE):
            bpx[x, y] = (v, v, min(255, v + 2), 255)

    # Render at 2x resolution for crisp anti-aliased lines and circles
    hi = SIZE * 2
    cx = cy = hi // 2

    # Middle layer: orthogonal grid, diagonals, and tangent keylines
    mid_hi = Image.new("RGBA", (hi, hi), (0, 0, 0, 0))
    md = ImageDraw.Draw(mid_hi)
    fine_grid = (212, 216, 224, 255)
    guide_line = (186, 192, 204, 255)

    # Fine square background grid (16x16 divisions)
    step = hi // 16
    for i in range(1, 16):
        pos = i * step
        md.line([(pos, 0), (pos, hi)], fill=fine_grid, width=2)
        md.line([(0, pos), (hi, pos)], fill=fine_grid, width=2)

    # Primary center axes and 45-degree diagonals
    md.line([(cx, 0), (cx, hi)], fill=guide_line, width=4)
    md.line([(0, cy), (hi, cy)], fill=guide_line, width=4)
    md.line([(0, 0), (hi, hi)], fill=guide_line, width=4)
    md.line([(hi, 0), (0, hi)], fill=guide_line, width=4)

    # Keyline horizontal/vertical guides tangent to outer and middle circles
    r_outer = int(round(hi * 0.385))   # 788 px at 2x
    r_mid = int(round(hi * 0.272))     # 557 px at 2x
    r_inner = int(round(hi * 0.165))   # 338 px at 2x
    for r in (r_outer, r_mid):
        md.line([(cx - r, 0), (cx - r, hi)], fill=guide_line, width=3)
        md.line([(cx + r, 0), (cx + r, hi)], fill=guide_line, width=3)
        md.line([(0, cy - r), (hi, cy - r)], fill=guide_line, width=3)
        md.line([(0, cy + r), (hi, cy + r)], fill=guide_line, width=3)

    middle = mid_hi.resize((SIZE, SIZE), Image.Resampling.LANCZOS)

    # Front layer: crisp concentric placeholder circles
    front_hi = Image.new("RGBA", (hi, hi), (0, 0, 0, 0))
    fd = ImageDraw.Draw(front_hi)
    circle_stroke = (156, 162, 174, 255)
    for r, w in ((r_outer, 5), (r_mid, 5), (r_inner, 4)):
        fd.ellipse((cx - r, cy - r, cx + r, cy + r), outline=circle_stroke, width=w)
    front = front_hi.resize((SIZE, SIZE), Image.Resampling.LANCZOS)

    save_stack(stack_dir, back, middle, front, preview_path)


def generate_from_image(
    src_path: Path,
    stack_dir: Path,
    bg_center: tuple[int, int, int],
    bg_edge: tuple[int, int, int],
    scale: float,
    preview_path: str | None,
) -> None:
    src = Image.open(src_path).convert("RGBA")
    # Crop transparent border if present
    bbox = src.getbbox()
    if bbox:
        src = src.crop(bbox)
    sw, sh = src.size
    max_dim = int(round(SIZE * max(0.3, min(0.92, scale))))
    ratio = min(max_dim / sw, max_dim / sh)
    tw, th = max(1, int(round(sw * ratio))), max(1, int(round(sh * ratio)))
    scaled = src.resize((tw, th), Image.Resampling.LANCZOS)
    ox = (SIZE - tw) // 2
    oy = (SIZE - th) // 2

    back = make_radial_bg(bg_center, bg_edge)

    # Middle layer: soft depth shadow behind the logo
    middle = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    alpha = scaled.split()[3]
    sh_fill = Image.new("RGBA", (tw, th), (0, 4, 12, 185))
    middle.paste(sh_fill, (ox, oy + 12), alpha)
    middle = middle.filter(ImageFilter.GaussianBlur(radius=18))

    # Front layer: crisp foreground logo
    front = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    front.paste(scaled, (ox, oy), alpha)

    save_stack(stack_dir, back, middle, front, preview_path)


def main() -> None:
    ap = argparse.ArgumentParser(description="Generate visionOS 3-layer AppIcon.solidimagestack.")
    ap.add_argument("image", nargs="?", help="Input logo image (PNG/JPEG)")
    ap.add_argument("--template-icon", action="store_true", help="Generate the neutral VisionPort template icon")
    ap.add_argument("--stack-dir", default=str(DEFAULT_ICON_STACK), help="Target AppIcon.solidimagestack directory")
    ap.add_argument("--bg-center", default="#142A44", help="Back layer radial center hex color")
    ap.add_argument("--bg-edge", default="#060C16", help="Back layer radial edge hex color")
    ap.add_argument("--scale", type=float, default=0.78, help="Max logo dimension fraction of 1024 (default 0.78)")
    ap.add_argument("--preview", help="Optional path to write a 512x512 circular composite preview PNG")
    args = ap.parse_args()

    stack_dir = Path(args.stack_dir)
    if args.template_icon:
        generate_template_icon(stack_dir, args.preview)
        return
    if not args.image:
        ap.error("Provide an input image path, or pass --template-icon.")
    generate_from_image(
        Path(args.image),
        stack_dir,
        parse_hex_rgb(args.bg_center),
        parse_hex_rgb(args.bg_edge),
        args.scale,
        args.preview,
    )


if __name__ == "__main__":
    main()
