# NFL Street 2 (GN7E69) recomp — repo / Switch Ports handoff notes

Public repo: https://github.com/rac08241988/NFLStreet2-Recomp (gcn-recomp vendored, patched, in gcn-recomp/).

What goes in a public repo (no game files — rac08241988 house rule):
- `CMakeLists.txt`, `cmake/toolchain-llvm-mingw-x64.cmake`
- `analysis/` (symbols.txt, splits.txt, overrides.txt, config.yml, gen_symbols.py — names/addresses only, from the
  nflstreet2 decomp; no code bytes), `recomp/` (patches/hle/idle/names/special_calls tables)
- `menu/` (port overlay: kit fast menu adapted to GL 3.3 core, settings glue, Xbox prompt replacer + prompts_rgba.h, icon_rgba.h,
  HD UI loader, MPEG-1 intro player + pl_mpeg/stb third_party; no game textures or videos)
- `setup/` (Windows setup/launcher exe: disc check, pinned portable toolchain download, rebuild from the user's disc, launch)
- `tools/gen_prompts.py` (regenerates the original Xbox-style prompt art), `scripts/make_release_zip.sh`, `dist_assets/README.txt`
- `assets/` (icon.png/.ico from the USA box art, nflstreet2.rc) — box art is EA's artwork; keep or swap per repo policy
- `gcn-recomp-local.patch` (our changes to gcn-recomp 9e93f1bb; apply on a clone, or fork) and `.gitignore`
- PROGRESS.md / ASSESSMENT.md / this file
Never: `work/` (main.dol + split objects), `build*/` (generated C = recompiled game code, exes), `tmp/` (RAM dumps,
frame dumps), `saves/`, any disc image, `videos/`, `textures/hd_ui/`, intro.mpg/.mp4, dumped or upscaled game
textures, the local HD asset pack zip, screenshots only if repo policy allows game imagery.

Build (Linux): clone gcn-recomp at 9e93f1bb into `gcn-recomp/`, `git apply ../gcn-recomp-local.patch`, then
`cmake -S . -B build -G Ninja -DGAME_ISO=/path/GN7E69.iso && ninja -C build nflstreet2`
(needs the user's disc at build time: the DOL is read from it and recompiled).
Build (Windows from Linux): add `-DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-llvm-mingw-x64.cmake -DGCN_OPENXR=OFF`;
pre-build SDL2 2.30.9 with the same toolchain into build-win64/SDL2-2.30.9-<tag>-Release and touch `built`
(gcn-recomp's own SDL2 sub-build does not pass the toolchain). Unset the box's Linux sysroot env
(CPLUS_INCLUDE_PATH, LIBRARY_PATH, PKG_CONFIG_*, CMAKE_PREFIX_PATH) for the cross build.
Native Windows (MSVC/clang-cl) should build straight from CMakeLists (gcn-recomp supports it; untested here).

gcn-recomp changes (MIT upstream, all in gcn-recomp-local.patch), each candidate for upstreaming:
1. mmu.cpp tlbie: invalidate the whole congruence class.
2. CPU-written XFB (EA movie decoders): gcn_cpu_xfb_capture + present path (render_gl.cpp/.h, main loop, render_stub).
3. gencode.cpp: interpreter for PPC code the game generates in the heap (call_indirect fallback).
4. TMEM preloads (GXPreLoadEntireTexture / GXLoadTexObjPreLoaded) sampled from a snapshot (xf.cpp, texture.cpp/.h, cmd.cpp).
5. overlay.h hooks (init/event/draw/captures_input), master volume (audio.cpp), 60 fps present cap (GCN_NO_FPS_CAP),
   GCN_FPS_LOG, GCN_CPU_XFB_LOG. Output post chain (render_gl.cpp): internal scale 1-4x box-resolved to output
   (max 1080 lines, fills the window, no letterbox), FXAA (glsl-fxaa BSD-3) + presets: gcn_set_post,
   gcn_set_internal_scale, gcn_set_output_max_height. Texture replacer hook by texture hash
   (gcn_set_texture_replacer / gcn_texture_cache_flush, texture.cpp) used for the Xbox prompts
   and the local HD UI pack. CPU-XFB movie-frame hook (gcn_set_movie_frame_hook) presents a
   local videos/intro.mpg at the replacement's native resolution. Native screen-space RTGI
   (gcn_set_rtgi 0/1/2) using the EFB depth and color buffers; 2D/HUD is depth-gated and
   stencil-restored when a packed depth-stencil buffer is available. Not ReShade.
   (The old aspect/widescreen override was removed: the game's own 16:9 option drives widescreen.)
6. Portability: `#include <cstdlib>` in runtime.h / cmd.cpp / texture.cpp / heap_trace.cpp (mingw build broke without).

Switch port notes: runtime is SDL2 + OpenGL 3.3 core (glad) + C/C++20, no platform code in the port layer. A Switch
build would need gcn-recomp's GLES 3.2 path (GCN_GL_ES, used for Android) plus a libnx/SDL2 Switch toolchain;
the menu shaders are GLSL 330 core and would need a `#version 300 es` variant. Memory: the game wants 24 MiB guest
RAM + ARAM; generated code is ~30 MB of x86 in the Windows exe.
