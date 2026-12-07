# NFL Street 2 Recomp (GameCube → PC)

A static recompilation of **NFL Street 2** (GameCube, USA, `GN7E69`) to native
Windows x64, built on [gcn-recomp](https://github.com/ethannicholas/gcn-recomp)
(MIT, Ethan Nicholas). The PowerPC code on your own disc is translated to C and
compiled for your PC; graphics are GX → OpenGL 3.3, audio and input are SDL2.

**No game code or data is in this repository or its releases.** You supply your
own disc image: NFL Street 2 (USA), disc ID `GN7E69`, `.iso` or `.ciso`
(MD5 of the `.iso`: `6ac216d88f4c833b0cb2fd9424264dce`).

## Features

- Native x64 build of the game, rebuilt on your PC from your own disc.
- Fast in-game side-panel menu (Esc / F12 / Xbox Guide).
- Xbox button prompts: the game's GameCube prompt textures are swapped at load time
  for original Xbox-style art showing the Xbox button that does that action
  (toggle Xbox / GameCube in the menu).
- Anti-aliasing: internal resolution 1x–4x (supersampled down; SSAA) plus FXAA,
  with shader presets (Scanlines, CRT, Sharpen). Output capped at 1080p / 60 fps.
- Widescreen through the game's own 16:9 option; the picture always fills the
  window (no black bars). Starts in borderless fullscreen by default; **Display:
  Fullscreen / Windowed** in the fast menu (saved), F11 / Alt+Enter also toggle.
- Memory card saves next to the exe (`saves\memcard_a.raw`); settings in
  `saves\nfls2_settings.ini`.
- Optional local HD intro: put a `videos\intro.mpg` (MPEG-1) next to the exe
  and the port plays that picture in place of the disc movie, with the game's
  own audio and timing. Falls back to the disc movie if the file is missing.
- Everything optional is found relative to the **install folder** (the folder that has
  `videos\`, `textures\`, `rom\`, `saves\`), not the working directory, so launching
  the game exe from a launcher, shortcut or other folder works. The log is
  `saves\nfls2_runtime.log`.
- **Texture dumper** (v1.2.0): fast-menu **Dump Textures: On / Off** (default Off) writes each
  unique texture the game loads to `textures\dumped\<16-hex-hash>.png`; see "HD texture packs".
- Optional local HD UI pack: `textures\hd_ui\` (hash-named PNGs), toggled
  with **HD UI** in the fast menu. Xbox button prompts still win when enabled.
- Optional native screen-space ray-traced lighting (Off / Subtle / High,
  default Off) built into the OpenGL 3.3 renderer. Not ReShade.
- EA intro/FMV movies, loading screens and menus fixed in the runtime
  (CPU-written XFB, heap-generated PPC code, TMEM preloads).

## Play on Windows (no coding needed)

1. Download `NFLStreet2-GCRecomp-windows-x64-v1.2.0.zip` from the
   [Releases](https://github.com/rac08241988/NFLStreet2-Recomp/releases) page and
   unzip it somewhere writable (not Program Files).
2. Put your disc image in the `rom\` folder, or skip this and pick it in step 3.
3. Run `NFLStreet2Recomp.exe`. The first time it checks your disc, downloads a
   portable compiler (llvm-mingw, CMake, Ninja, embeddable Python; about 250 MB,
   SHA-256 pinned) into `toolchain\`, recompiles the game into `build\` (a few
   minutes) and starts it.
4. Next time, just run `NFLStreet2Recomp.exe`.

An optional local HD asset pack (upscaled intro + UI textures, taken from your
own disc) can be unzipped next to the exe so you have `videos\intro.mpg` and
`textures\hd_ui\`. That pack is not in this repository or the release zip —
it is copyrighted game media and stays with your install only.

`NFLStreet2Recomp.exe --rebuild` rebuilds; `set NFLS2_CONSOLE=1` shows the game's
log console. Needs Windows 10 1803+ (built-in `curl.exe` / `tar.exe`). The zip
root is flat with a single exe, so launchers such as Quiver Launcher pick it up.

## Controls & Shortcuts

Controller layout follows the port's mapping (positional Xbox → GameCube):

| GameCube | Xbox controller | Keyboard |
|---|---|---|
| A | A | X |
| B | X | Z |
| X | B | C |
| Y | Y | S |
| Z | RB | D |
| L / R | LT / RT | Q / W |
| Start | Menu | Enter |
| Control stick | Left stick | Arrow keys |
| C-stick | Right stick | — |
| D-pad | D-pad | I / J / K / L |
| Port menu | Guide | Esc or F12 |
| Fullscreen | — | F11 or Alt+Enter |

In the port menu: up/down moves, left/right/A changes, B or Esc closes. The game
sees an idle pad while the menu is open.

## Menu

| Row | Values |
|---|---|
| Shader | None (sharp) / Scanlines / CRT (mask + scanlines) / Sharpen |
| Anti-aliasing | FXAA (default) / Off |
| Internal res | 1x–4x (2x default); above output size it is supersampled down |
| Button Prompts | Xbox (default) / GameCube |
| HD UI | On / Off (default Off; needs a local `textures\hd_ui` pack) |
| Ray-Traced Lighting | Off (default) / Subtle / High. Native screen-space GI + contact shadows, no ReShade. |
| Display | Fullscreen (default) / Windowed |
| Dump Textures | Off (default) / On: writes `textures\dumped\<hash>.png` |
| Output | fills window, max 1080p / 60 |
| Volume | master volume |
| Memory Card / Disc / Controllers | info |

DLAA is an NVIDIA DirectX/Vulkan feature and is not available on this OpenGL
renderer; 2x–4x internal resolution plus FXAA is the alternative.

## HD texture packs (dump, upscale, drop back in)

1. Turn **Dump Textures** On in the fast menu and play through the screens you want to
   improve. Each unique texture is saved once as `textures\dumped\<16-hex-hash>.png`
   (original size, RGBA). Turn it Off again afterwards (it writes files as it goes).
2. Upscale the PNGs with any tool you like (AI upscaler, Lanczos, ...). Keep the file name.
3. Copy the upscaled PNGs into `textures\hd_ui\` (same `<hash>.png` name; any size,
   e.g. 2x or 4x), set **HD UI: On**. The dumper uses exactly the same hash as the
   `textures\hd_ui` lookup, so files drop straight in. `<hash>_<w>x<h>.png` also works.

Dumping every texture from the disc in one shot (an offline "Dump All Disc Textures") is
not offered: the lookup hash is computed over the GameCube's own tiled texture bytes and,
for palette (CI) textures, over only the palette entries the draw actually uses, so it exists
only at run time; the disc's EA archives would also need a separate format parser. Use the
runtime dumper while playing instead.

## Tested On

The project owner's PC:

- CPU: AMD Ryzen 7 5800X3D
- GPU: NVIDIA GeForce RTX 3070 Ti (8 GB)
- RAM: 32 GB dual-channel
- Storage: NVMe SSD
- OS: Windows and AtlasOS
- Renderer: OpenGL

## Known limitations

- Not every button prompt is replaced yet: A, B, X, L and R are; Y, Z, Start and
  stick prompts still show GameCube art.
- The first run compiles shaders, so expect brief stutters.
- Full games have not been play-tested end to end; please report issues.

## Build from source

The disc is needed at build time: the DOL is read from it and recompiled.

Windows (what the release exe does): CMake + Ninja + llvm-mingw + Python 3:

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DGCN_OPENXR=OFF ^
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DGAME_ISO=C:/path/GN7E69.iso
cmake --build build --target nflstreet2
```

Linux host → Windows exe (llvm-mingw):

```sh
cmake -S . -B build-win64 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-llvm-mingw-x64.cmake \
  -DCMAKE_BUILD_TYPE=Release -DGCN_OPENXR=OFF -DGAME_ISO=/path/GN7E69.iso
ninja -C build-win64 nflstreet2
```

Linux native: `cmake -S . -B build -G Ninja -DGAME_ISO=/path/GN7E69.iso && ninja -C build nflstreet2`.

Release zip: `SDL2_PREFIX=<static SDL2 2.30.9 built with llvm-mingw> scripts/make_release_zip.sh`.
The setup/launcher source is `setup/nfls2_setup.cpp`.

`gcn-recomp/` is gcn-recomp at `9e93f1bb` with `gcn-recomp-local.patch` applied
(tlbie fix, CPU-written XFB present, heap-generated code interpreter, TMEM
preloads, overlay/post-processing/texture-replacement hooks, HD movie-frame hook,
native screen-space RTGI, mingw portability).

## Disc identity

| | |
|---|---|
| Game | NFL Street 2 (USA), GameCube |
| Disc ID | `GN7E69` |
| `.iso` MD5 | `6ac216d88f4c833b0cb2fd9424264dce` |
| DOL SHA-1 | `3561e946e9ff785b68692f87d2ba85d81fd2dcf4` |

`.ciso` images are accepted (disc ID checked).

## Credits

- [gcn-recomp](https://github.com/ethannicholas/gcn-recomp) by Ethan Nicholas (MIT).
- [SDL2](https://libsdl.org) (zlib).
- FXAA shader from [glsl-fxaa](https://github.com/mattdesl/glsl-fxaa) (BSD-3, © 2011 Armin Ronacher).
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) runtime (Apache-2.0 with LLVM exception).
- DejaVu fonts (prompt-art lettering).
- [pl_mpeg](https://github.com/phoboslab/pl_mpeg) by Dominic Szablewski (MIT).
- [stb](https://github.com/nothings/stb) by Sean Barrett (public domain / MIT).
- Symbol names from the community NFL Street 2 decomp work.

## License

Port code: MIT (see `LICENSE`). `gcn-recomp/` keeps its MIT license
(`gcn-recomp/LICENSE`). Third-party notices are in `licenses/`. NFL Street 2 and
its box art (used for the icon) are © Electronic Arts. Not affiliated with EA,
the NFL or Nintendo.
