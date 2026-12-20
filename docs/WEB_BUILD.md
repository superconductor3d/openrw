# OpenRW Web — running the entire game as a website

## What plays today (this folder)
`index.html` is a self-contained, GitHub Pages-ready player:
- Open-world bodycam FPS demo city: 115° chest POV, assault rifle
  (750 rpm, 30+90, ADS, recoil, tracers, reload), fast sprint,
  touchscreen stick + FIRE/ADS/JUMP/RELOAD/SPRINT, keyboard+mouse.
- Scenery (city blocks, lit windows) generates procedurally as you
  move and is culled behind you — deterministic, same place = same city.
- **Asset picker:** the player picks their legitimate game folder.
  Files are read locally in the browser only (File API), recognised
  (`gta3.img`, `main.scm`, `handling.cfg`, …), progress shown.
  **Nothing is uploaded, hosted, or distributed.** No GTA assets are
  in this repo or on the site — same rule as upstream OpenRW.

## Plain limit
The full C++ engine is **not yet compiled to WebAssembly** and is not
bundled here. Emscripten (`emcc`) was not available in the build
environment, and the engine needs real porting work first (below).
Anyone claiming the whole game already runs in-browser from this fork
would be overselling. This shell is the playable player + loader the
WASM engine plugs into.

## Emscripten feasibility assessment
Feasible, medium-large port — not a recompile:
1. **Graphics:** shaders are desktop GLSL 330; WebGL2 needs GLSL ES
   3.00 (`#version 300 es`, precision, `texture()` etc.). Same port
   Android/GLES3 needs — do once, serve both.
2. **Platform:** SDL2 has an Emscripten port; main loop must become
   `emscripten_set_main_loop` (no blocking loop), threads need
   `-pthread` + COOP/COEP headers (GitHub Pages cannot set them —
   use a host that can, or build single-threaded first).
3. **Dependencies:** Conan deps (Bullet, OpenAL, mpg123, …) each need
   Emscripten builds or wasm ports; audio via WebAudio/OpenAL-soft wasm.
4. **Assets:** mount the picker's files into MEMFS/IDBFS
   (`FS.mount(IDBFS)` + write picked `File`s) so `game.path` points at
   `/game`. Multi-GB installs: stream from the picked folder, cache
   in IndexedDB; browser storage quotas apply.
5. **Size/perf:** expect a multi-MB `.wasm` + JS glue; use
   `-O3 -sALLOW_MEMORY_GROWTH -sUSE_SDL=2 -sUSE_WEBGL2=1`,
   render-scale/perf-scaler from the mobile work to hold frame rate.

## Exact build pipeline (once GLES3 port lands)
```bash
# 1. Install Emscripten SDK (emsdk) and activate
git clone https://github.com/emscripten-core/emsdk && cd emsdk
./emsdk install latest && ./emsdk activate latest && source ./emsdk_env.sh

# 2. Configure the fork for web (new preset/toolchain file)
emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release \
  -DRW_PLATFORM=web -DRW_USE_GLES3=ON
cmake --build build-web -j

# 3. Outputs: build-web/rwgame.js + rwgame.wasm (+ .data if preloaded)
#    Copy beside web/index.html; shell loads it when present and the
#    picker has mounted the user's files at /game.
cp build-web/rwgame.{js,wasm} web/

# 4. Serve locally (WASM needs http, not file://)
python3 -m http.server -d web 8000   # http://localhost:8000
```

## Publish (GitHub Pages)
Settings → Pages → deploy from branch `ai-realism-v1`, folder `/web`
(or copy `web/` to a `gh-pages` branch). The included
`.github/workflows/pages.yml` automates it. Note the COOP/COEP limit
above: single-threaded WASM on Pages; threaded build needs a host
that can send cross-origin-isolation headers.

## Legal
GPL-3.0. Original procedural demo city/rifle only. A legitimate copy
of the original PC game is required for real game data; users supply
their own files locally. Never host or distribute game assets.
