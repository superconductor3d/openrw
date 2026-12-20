#!/usr/bin/env python3
"""Enhance face textures from your own game copy: detail, skin, identity.

No assets are downloaded, generated from real people, or distributed.
Point it at face/head textures extracted from your own legitimate copy;
it writes enhanced copies + detail maps to a folder you control.

Identity rule: enhancement adds detail, it does not change who the
character is. Fallback engine preserves chroma (skin tone/hue) exactly
and only sharpens luminance detail. AI engine output is blended back
toward the original chroma, and any file whose mean colour shifts too
far (identity guard, FaceRealism.hpp maxMeanColourShift) is rejected
and replaced with the fallback.

Default engine: x4 Lanczos + luminance detail (pores/wrinkle micro-
contrast) + generated detail-normal and roughness maps.
Optional AI engine: --ai-cmd template {input} {output} {scale}, e.g.
GFPGAN or CodeFormer you installed yourself:
  --ai-cmd "python inference_gfpgan.py -i {input} -o {output} -s {scale}"
  --ai-cmd "python inference_codeformer.py --input_path {input} --output_path {output} --upscale {scale} --fidelity_weight 0.7"
Higher CodeFormer fidelity_weight = closer to original identity.
"""
import argparse, hashlib, json, subprocess, sys
from pathlib import Path
from PIL import Image, ImageFilter, ImageStat

EXTS = {".png", ".jpg", ".jpeg", ".bmp", ".tga", ".webp"}
MAX_MEAN_SHIFT = 0.06  # matches realism::FaceParams::maxMeanColourShift


def mean_rgb(img):
    return [v / 255.0 for v in ImageStat.Stat(img.convert("RGB")).mean]


def identity_ok(orig, enhanced):
    return max(abs(a - b) for a, b in zip(mean_rgb(orig), mean_rgb(enhanced))) <= MAX_MEAN_SHIFT


def preserve_chroma(orig_big, enhanced):
    """Keep enhanced luminance detail, original hue/saturation (identity)."""
    ycbcr_o = orig_big.convert("YCbCr")
    ycbcr_e = enhanced.convert("YCbCr")
    merged = Image.merge("YCbCr", (ycbcr_e.getchannel("Y"),
                                   ycbcr_o.getchannel("Cb"),
                                   ycbcr_o.getchannel("Cr")))
    return merged.convert("RGB")


def fallback_enhance(img, scale):
    big = img.resize((img.width * scale, img.height * scale), Image.LANCZOS)
    # Luminance-only detail: pores/wrinkles/eye-teeth micro-contrast
    # without shifting skin tone.
    y = big.convert("YCbCr").getchannel("Y")
    y = y.filter(ImageFilter.UnsharpMask(radius=2, percent=110, threshold=1))
    ycbcr = big.convert("YCbCr")
    out = Image.merge("YCbCr", (y, ycbcr.getchannel("Cb"),
                                ycbcr.getchannel("Cr"))).convert("RGB")
    return out, big


def detail_normal_map(img, strength=2.2):
    """Tangent-space normal from luminance (pore/wrinkle detail)."""
    g = img.convert("L")
    w, h = g.size
    px = g.load()
    out = Image.new("RGB", (w, h))
    op = out.load()
    for yy in range(h):
        for xx in range(w):
            xl = px[max(xx - 1, 0), yy]; xr = px[min(xx + 1, w - 1), yy]
            yu = px[xx, max(yy - 1, 0)]; yd = px[xx, min(yy + 1, h - 1)]
            dx = (xl - xr) / 255.0 * strength
            dy = (yu - yd) / 255.0 * strength
            inv = 1.0 / max((dx * dx + dy * dy + 1.0) ** 0.5, 1e-6)
            op[xx, yy] = (int((dx * inv * 0.5 + 0.5) * 255),
                          int((dy * inv * 0.5 + 0.5) * 255),
                          int((inv * 0.5 + 0.5) * 255))
    return out


def roughness_map(img):
    """Skin roughness: brighter (oily T-zone highlights) = smoother.
    Eyes/teeth areas are handled by shader mask, not this map."""
    g = img.convert("L")
    return g.point(lambda v: int(200 - (v / 255.0) * 110))  # 90..200


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("input", type=Path, help="folder of your own face textures")
    ap.add_argument("output", type=Path)
    ap.add_argument("--scale", type=int, default=4, choices=[2, 3, 4])
    ap.add_argument("--ai-cmd", default=None,
                    help="optional GFPGAN/CodeFormer template {input} {output} {scale}")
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
        with Image.open(src) as im:
            orig = im.convert("RGB")
        engine, out, big = "luminance-detail", None, None
        if a.ai_cmd:
            tmp = dst.with_suffix(".ai.png")
            cmd = a.ai_cmd.format(input=str(src), output=str(tmp), scale=a.scale)
            try:
                subprocess.run(cmd, shell=True, check=True, timeout=900,
                               capture_output=True)
                if tmp.exists():
                    with Image.open(tmp) as ai:
                        ai = ai.convert("RGB").resize(
                            (orig.width * a.scale, orig.height * a.scale),
                            Image.LANCZOS)
                    big = orig.resize(ai.size, Image.LANCZOS)
                    cand = preserve_chroma(big, ai)
                    if identity_ok(big, cand):
                        out, engine = cand, "external-ai+identity-blend"
                    else:
                        print(f"identity guard rejected AI output for {rel}; fallback")
                    tmp.unlink(missing_ok=True)
            except Exception as e:
                print(f"AI failed for {rel} ({e}); falling back")
        if out is None:
            out, big = fallback_enhance(orig, a.scale)
        assert identity_ok(big, out), f"identity guard failed on {rel}"
        out.save(dst)
        detail_normal_map(out).save(dst.with_name(dst.stem + "_detail_normal.png"))
        roughness_map(out).save(dst.with_name(dst.stem + "_roughness.png"))
        manifest.append({"source": str(rel), "output": str(rel.with_suffix(".png")),
                         "scale": a.scale, "engine": engine,
                         "mean_colour_shift": max(abs(x - y) for x, y in
                                                  zip(mean_rgb(big), mean_rgb(out))),
                         "sha256": hashlib.sha256(dst.read_bytes()).hexdigest()})
        print(f"{rel} -> {dst.name} [{engine}] + detail_normal + roughness")
    (a.output / "manifest.json").write_text(json.dumps(manifest, indent=2))
    print(f"{len(manifest)} face textures enhanced x{a.scale} into {a.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
