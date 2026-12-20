# AI Realism + Mobile (v1) — charlieornamental/openrw fork

Goal: make the game look as close to real life as feasible, generating
detail as you play, with touchscreen mobile controls and CoD-style
gameplay feel. GPL-3.0 like upstream. **No game assets are included or
distributed** — a legitimate copy of the original PC game is required,
exactly as upstream OpenRW states.

## Plain limits first
Real-time photoreal AI generation of the whole world (diffusion-style,
frame by frame) is **not feasible today** on a phone or typical PC:
current diffusion models take ~0.5–5 s/frame on a strong GPU, need
8–24 GB VRAM, and flicker between frames. Anyone promising that now is
overselling. What IS feasible, and built here:

## Built in v1 (tested)
1. **Realistic post-processing** (`GameShaders.hpp` DefaultPostProcess +
   uniforms in `GameRenderer::renderPostProcess`): unsharp detail
   recovery, ACES filmic tonemap, vibrance, subtle vignette.
   `realismIntensity` 0 = original image, 1 = full grade.
2. **Procedural generation as you play**
   (`rwengine/src/render/ProceduralScatter.hpp`): deterministic seeded
   chunks (vegetation / props / light glow / weather FX) streamed in a
   radius around the player. Same place = same scatter every visit,
   cost bounded by radius, zone-aware density (urban/suburban/rural/
   waterfront). Game layer maps descriptors to models from the
   player's own game data.
3. **Texture upscaling pipeline** (`tools/ai_realism/upscale_textures.py`):
   upscales textures extracted from your own copy x2–x4, seam-aware so
   tiling still wraps, alpha preserved, manifest with hashes. Optional
   `--ai-cmd` hook for a Real-ESRGAN-class AI upscaler you install;
   falls back to Lanczos+detail. Offline/precompute is where AI texture
   enhancement actually works today.
4. **Mobile touch controls + CoD feel**
   (`rwengine/src/core/TouchControls.hpp`): floating left joystick,
   right-side look drag, FIRE / ADS / JUMP / CROUCH-SLIDE / SPRINT /
   RELOAD / WEAPON / INTERACT zones, sprint, ADS (slower move, tighter
   aim), crouch, sprint→crouch slide with decay, HUD layout in
   normalised coordinates for the platform layer to draw.
5. **Mobile performance scaling** (`touch::PerfScaler`): frame-time EMA
   drives render scale (0.5–1.0) and scatter density so weaker phones
   hold frame rate.

Tests: `tests/ai_realism/test_ai_realism.cpp`
`g++ -std=c++17 -I rwengine/src tests/ai_realism/test_ai_realism.cpp -o /tmp/t && /tmp/t`
→ ALL TESTS PASS. Texture tool verified 64→256 px with manifest.

## Not yet wired (next steps, in order)
1. Renderer integration: draw scatter descriptors (instanced), bind
   upscaled texture folder as an override, HUD drawing + touch input
   in the SDL/platform layer.
2. Android build (NDK + SDL2 Android project, GLES3 port of shaders —
   current shaders are desktop GLSL 330). iOS additionally needs a Mac
   + Apple developer account ($99/yr) and Metal/GLES translation;
   sideloading limits apply. Android is the realistic first target.
3. Temporal upscaling (FSR-style) for mobile resolution scaling;
   neural texture compression later.
4. Optional cloud/PC-side AI frame enhancement is a research demo, not
   a playable path (latency + flicker + cost).

## Run (desktop, upstream flow)
Build per upstream README (CMake + Conan), point `game.path` at your
legitimate game copy. Upscale your textures first:
`python3 tools/ai_realism/upscale_textures.py <your-textures> <out> --scale 4`

## v2: real-life-video look + faces (tested model, shaders wired)

Goal restated plainly: footage-like, not photoreal. Real video has
real geometry, real skin, real light transport; a 2001 low-poly game
with camera effects on top gets *closer to footage*, it does not
become real life. Anyone claiming otherwise is overselling.

**Camera/film pass** (`RealismV2.hpp` model + `DefaultPostProcess`
shader, uniforms set in `GameRenderer::renderWorld/renderPostProcess`):
- Motion blur approximation: directional taps along smoothed camera
  screen velocity, 180-degree shutter model, capped subtle. No
  per-object velocity buffer, so fast objects blur with the camera.
- Depth of field approximation: screen-space (foreground/edges soften,
  centre sharp) because no depth buffer reaches post yet.
- Subtle lens barrel distortion + lateral chromatic aberration.
- Auto exposure: slow, clamped, deadband + per-frame cap (no pumping);
  driven by sky/ambient proxy, no GPU readback stall on mobile.
- Colour grade presets (Natural/Cinema/GoldenHour/Overcast/NightCity)
  picked by time of day/weather, cross-faded slowly; white balance,
  film shadow lift, contrast, saturation+vibrance, ACES tonemap.
- Film grain: luma-weighted, 24 fps cadence, off on weak phones.
- Temporal stability: history-blend model (still = stable, fast = no
  ghosting), smoothed grade/wetness/blur-length, no preset pops.

**Sky/sun/fog/shadows/wet** (`Sky` + `WorldObject` shaders):
curved sky gradient, horizon haze band, sun disc + warm halo (sun
warms at low elevation), hemisphere ambient (sky above/ground bounce
below), wrap-diffuse sun, contact darkening (cheap AO), exponential
height fog, wet-reflection approximation (sky tint + sun glint on
upward faces, wet darkening) driven by a rain wetness model that
wets fast and dries slow.

**Mobile budget kept:** `budgetForRenderScale` maps PerfScaler render
scale to taps: weak phones lose DOF/grain/CA first, motion blur drops
to 3 taps; grade/exposure (cheapest, biggest win) always on.
`GameRenderer::setRealismRenderScale` is the hook for PerfScaler.

**Faces** (`FaceRealism.hpp` + `GameShaders::Face` +
`tools/ai_realism/enhance_faces.py`):
- Enhancement pipeline for face textures from your own copy: x4,
  luminance pore/wrinkle detail with chroma (skin tone/identity)
  preserved, generated detail-normal + roughness maps, manifest.
- Optional `--ai-cmd` GFPGAN/CodeFormer hook (your install, your
  assets); AI output is chroma-blended back and rejected by an
  identity guard if mean colour shifts > 0.06. No likeness of any
  real person is generated or distributed.
- Skin shading: SSS wrap + warm terminator bleed, oiliness sheen;
  eyes: wet gloss + catchlight; teeth: ivory cap, enamel gloss.
  Mask convention: mask.r skin, mask.g eyes, mask.b teeth.
- Pore detail LODs out by distance (no shimmer, saves mobile fill).
- Plain limit: head geometry/animation are still low-poly/original,
  so close-ups still read game-like; texture+shading is what improves.
  Face shader still needs ObjectRenderer material tagging to bind
  head materials + mask/detail textures (next wiring step).

Tests extended in `tests/ai_realism/test_ai_realism.cpp` (grade,
exposure no-pump, atmosphere, wetness, budgets, face identity/LOD)
-> ALL TESTS PASS. Face tool verified on a synthetic texture
(64->256 px, mean colour shift 0.007, maps + manifest written).
Shaders are desktop GLSL 330 like the rest; not visually verified
in a running build (no game assets/build env here), GLES3 port is
part of the Android step.

## FPS open-world + assault rifle + bodycam + fast movement + quality

- `rwengine/src/core/FpsMode.hpp` — first-person camera (yaw/pitch clamp,
  stance eye height, head bob, ADS/sprint FOV), original procedural
  assault-rifle viewmodel (16 named boxes, no external assets), full-auto
  750rpm, 30+90 ammo, reload/dry-fire, ADS blend, hip/ADS spread, recoil
  pattern+recovery, muzzle flash, tracers, damage falloff/headshot,
  ray-sphere/AABB hit tests, hip/ADS/sprint/reload viewmodel poses,
  crosshair gap. Open world unchanged; FPS toggles off (vehicles).
- **Bodycam POV (default in FPS):** 115° very wide FOV, chest height
  1.35m, fisheye barrel distortion + edge chromatic aberration +
  vignette (post-shader uniforms), sway/breathing, tilt into strafes and
  turns, footstep/landing jolt, hands/rifle low in frame, optional
  REC-blink + timestamp + battery HUD overlay (toggle).
- **Fast movement (toggle, comfort cap):** sprint 9.5 m/s, slide 11,
  dash 14 (0.28s, 1.6s cooldown), ADS 0.16s, responsive touch look
  (1.6x hip / 0.85x ADS), FOV kick at speed, speed-matched motion blur.
  Comfort mode caps FOV kick/blur.
- `rwengine/src/render/Quality.hpp` — Low/Medium/High/Ultra presets:
  render scale 0.6–1.25, anisotropy 2–16x, mip bias, FXAA, draw-distance
  factor, LOD bias, vehicle distance, scatter density; auto-quality with
  hysteresis (never auto-supersamples). Wired now: 8x anisotropy + mip
  bias in `LoaderTXD.cpp` (was none — blurry roads), FXAA in post shader
  + uniform in `GameRenderer.cpp` (was no AA — jagged edges).
- Mobile: touch FIRE/ADS zones drive rifle; perf scaler + auto quality
  protect frame rate; bodycam is uniforms only.

Limits: viewmodel/HUD/tracer drawing + world raycast binding still need
renderer/platform wiring (logic + geometry + poses tested); shaders
desktop GLSL 330 (GLES3 port = Android step); not visually verified in a
running build (no game assets/build env here); legitimate game copy
required, no GTA assets included.
