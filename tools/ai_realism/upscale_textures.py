#!/usr/bin/env python3
"""Upscale textures the user already owns, for use in their own game copy.

No assets are downloaded or distributed by this tool. Point it at texture
images extracted from your own legitimate copy of the game; it writes
enhanced copies to an output folder you control.

Default engine: Lanczos resize + detail enhancement (works everywhere).
Optional AI engine: pass --ai-cmd with a command template containing
{input} {output} {scale}, e.g. a Real-ESRGAN binary you installed:
  --ai-cmd "realesrgan-ncnn-vulkan -i {input} -o {output} -s {scale}"
If the AI command fails for a file, that file falls back to Lanczos.
"""
import argparse, hashlib, json, subprocess, sys
from pathlib import Path
from PIL import Image, ImageEnhance, ImageFilter

EXTS = {".png", ".jpg", ".jpeg", ".bmp", ".tga", ".webp"}

def enhance(img: Image.Image, scale: int) -> Image.Image:
    # Seam-aware: tile 3x3, resize, crop centre so tiling textures keep
    # wrapping without edge bleeding.
    w, h = img.size
    tiled = Image.new(img.mode, (w * 3, h * 3))
    for dx in range(3):
        for dy in range(3):
            tiled.paste(img, (dx * w, dy * h))
    big = tiled.resize((w * 3 * scale, h * 3 * scale), Image.LANCZOS)
    big = big.crop((w * scale, h * scale, w * 2 * scale, h * 2 * scale))
    if big.mode in ("RGB", "RGBA"):
        rgb = big.convert("RGB")
        rgb = rgb.filter(ImageFilter.UnsharpMask(radius=2, percent=85, threshold=2))
        rgb = ImageEnhance.Color(rgb).enhance(1.06)
        rgb = ImageEnhance.Contrast(rgb).enhance(1.04)
        if big.mode == "RGBA":
            rgb = rgb.convert("RGBA")
            rgb.putalpha(big.getchannel("A"))
        return rgb
    return big

def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("input", type=Path, help="folder of your own textures")
    ap.add_argument("output", type=Path)
    ap.add_argument("--scale", type=int, default=4, choices=[2, 3, 4])
    ap.add_argument("--ai-cmd", default=None,
                    help="optional AI upscaler template {input} {output} {scale}")
    a = ap.parse_args()
    if not a.input.is_dir():
        print(f"input folder not found: {a.input}", file=sys.stderr); return 2
    a.output.mkdir(parents=True, exist_ok=True)
    manifest = []
    for src in sorted(a.input.rglob("*")):
        if src.suffix.lower() not in EXTS or not src.is_file():
            continue
        rel = src.relative_to(a.input)
        dst = a.output / rel.with_suffix(".png")
        dst.parent.mkdir(parents=True, exist_ok=True)
        engine = "lanczos+detail"
        done = False
        if a.ai_cmd:
            cmd = a.ai_cmd.format(input=str(src), output=str(dst), scale=a.scale)
            try:
                subprocess.run(cmd, shell=True, check=True, timeout=600,
                               capture_output=True)
                done = dst.exists(); engine = "external-ai"
            except Exception as e:
                print(f"AI failed for {rel} ({e}); falling back")
        if not done:
            with Image.open(src) as img:
                out = enhance(img.convert("RGBA") if img.mode in ("RGBA", "LA", "P") else img.convert("RGB"), a.scale)
                out.save(dst)
            engine = "lanczos+detail"
        manifest.append({"source": str(rel), "output": str(rel.with_suffix('.png')),
                         "scale": a.scale, "engine": engine,
                         "sha256": hashlib.sha256(dst.read_bytes()).hexdigest()})
        print(f"{rel} -> {dst.name} [{engine}]")
    (a.output / "manifest.json").write_text(json.dumps(manifest, indent=2))
    print(f"{len(manifest)} textures upscaled x{a.scale} into {a.output}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
