NFL Street 2 Recomp - Windows x64 (NFL Street 2 USA, GameCube, GN7E69)
======================================================================
Static recompilation of the GameCube game to native x64 (SDL2 + OpenGL 3.3), built on gcn-recomp (MIT).
https://github.com/rac08241988/NFLStreet2-Recomp

This zip has NO game code and NO disc image. You need your own disc image:
  NFL Street 2 (USA) GN7E69, .iso or .ciso  (MD5 of the .iso: 6ac216d88f4c833b0cb2fd9424264dce)

First run
1. Unzip anywhere writable (not Program Files).
2. Put your disc image in the rom\ folder (any file name), or just run the exe and pick it.
3. Run NFLStreet2Recomp.exe. It checks the disc, downloads a portable compiler once
   (llvm-mingw, CMake, Ninja, Python; about 250 MB, checksums pinned) into toolchain\,
   recompiles the game from your disc into build\ (a few minutes) and starts it.
After that, NFLStreet2Recomp.exe starts the game straight away.
  NFLStreet2Recomp.exe --rebuild     build again (e.g. after an update)
  set NFLS2_CONSOLE=1                show the game's log console (for bug reports)
Needs Windows 10 1803 or newer (uses the built-in curl.exe and tar.exe) and an internet connection the first time.

Controls (keyboard, port 1)              Controller (XInput/SDL) -> GameCube
  Enter = Start   X = A   Z = B          A -> A    X -> B    B -> X    Y -> Y
  C = X   S = Y   D = Z                  RB -> Z   LT/RT -> L/R   Menu -> Start
  Q = L   W = R   Arrows = stick         left stick, right stick = C-stick, d-pad
  I/J/K/L = d-pad
  Esc / F12 / controller Guide = port menu. F11 or Alt+Enter = borderless fullscreen.

Port menu (fast side panel; arrows/d-pad move, Left/Right/A change, B or Esc closes; the game sees an idle pad while open)
  Shader          None (sharp) / Scanlines / CRT (mask + scanlines) / Sharpen
  Anti-aliasing   FXAA (default) / Off
  Internal res    1x-4x. Above the output size it is supersampling (SSAA): the frame is box-filtered
                  down. Output is always capped at 1080 lines and 60 fps.
  Button Prompts  Xbox (default) / GameCube. Xbox shows the button that does that action with this
                  mapping (e.g. the game's B prompt shows X).
  HD UI           On / Off (default Off). Needs a local textures\hd_ui pack next to the exe.
  Ray-Traced Lighting  Off (default) / Subtle / High. Built-in screen-space GI, not ReShade.
  Display         Fullscreen (default) / Windowed. F11 / Alt+Enter also toggle; the choice is saved.
  Dump Textures   Off (default) / On: writes each unique texture to textures\dumped\<hash>.png (same hash
                  as textures\hd_ui; upscale and copy into textures\hd_ui, then HD UI: On).
  Output, Volume, Memory Card, Disc, Controllers: info / master volume.
  Settings are saved in saves\nfls2_settings.ini.
  Widescreen: use the game's own Options (16:9). The picture always fills the window (no black bars).

Saves
  Memory card slot A = saves\memcard_a.raw. Copy it to back up profiles.
  saves\inputs\ holds an input log per session (safe to delete); saves\shaders.bin is a shader cache.

Optional HD pack (not in this zip; copyrighted game media, keep it with your install only):
  Unzip it next to this exe so you have videos\intro.mpg (MPEG-1 replacement intro;
  the game's own audio still plays) and textures\hd_ui\*.png. intro.mp4 is a preview
  copy; the port only plays the .mpg. If the pack is missing, the disc movie and
  textures are used unchanged.

Known: first run compiles shaders (brief stutters). DLAA is not possible on OpenGL; use 2x-4x + FXAA.

Licenses: licenses\ (port MIT; gcn-recomp MIT; SDL2 zlib; FXAA BSD-3 (Armin Ronacher); llvm-mingw runtime
libc++/libunwind Apache-2.0 with LLVM exception; DejaVu fonts license for the prompt-art lettering;
pl_mpeg MIT; stb public domain / MIT).
Button prompt art is original (Xbox-style, not Microsoft assets). Icon: EA's NFL Street 2 USA box art.
NFL Street 2 is (c) Electronic Arts. This project is not affiliated with EA, the NFL or Nintendo.
