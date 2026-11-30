#!/usr/bin/env bash
# Build the GitHub release asset (flat zip root, one exe, no game code):
#   dist/NFLStreet2-GCRecomp-windows-x64-v<VERSION>.zip
# Needs llvm-mingw (LLVM_MINGW, default /workspace/gc-recomp/tools/llvm-mingw) and a
# static SDL2 2.30.9 built with it (SDL2_PREFIX).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; cd "$ROOT"
VERSION="${1:-$(tr -d '[:space:]' < VERSION)}"
LLVM_MINGW="${LLVM_MINGW:-/workspace/gc-recomp/tools/llvm-mingw}"
SDL2_PREFIX="${SDL2_PREFIX:?static SDL2 2.30.9 prefix built with llvm-mingw}"
export PATH="$LLVM_MINGW/bin:$PATH"
STAGE="$(mktemp -d)"; trap 'rm -rf "$STAGE"' EXIT
mkdir -p "$STAGE/rom" "$STAGE/saves" "$STAGE/src" dist
x86_64-w64-mingw32-windres setup/setup.rc -O coff -o "$STAGE/setup_rc.o"
x86_64-w64-mingw32-clang++ -std=c++17 -O2 -municode -static -s -o "$STAGE/NFLStreet2Recomp.exe" \
  setup/nfls2_setup.cpp "$STAGE/setup_rc.o" -lcomdlg32 -lurlmon -ladvapi32 -lshell32 -lole32
rm "$STAGE/setup_rc.o"
git archive HEAD | tar -xf - -C "$STAGE/src"
rm -rf "$STAGE/src/setup" "$STAGE/src/scripts"
cp -r "$SDL2_PREFIX" "$STAGE/sdl2"; touch "$STAGE/sdl2/built"
cp -r licenses "$STAGE/"; cp LICENSE "$STAGE/licenses/NFLStreet2-Recomp-MIT.txt"
cp dist_assets/README.txt "$STAGE/README.txt"
touch "$STAGE/rom/PUT_YOUR_DISC_IMAGE_HERE.txt"
# Hard guards: nothing disc-derived may ship.
if find "$STAGE" \( -iname '*.iso' -o -iname '*.ciso' -o -iname '*.gcm' -o -iname '*.dol' -o -iname '*.raw' \) | grep -q .; then
  echo "make_release_zip: disc-like file in pack" >&2; exit 1; fi
if find "$STAGE" -path '*/gen/*' | grep -q .; then echo "make_release_zip: generated code in pack" >&2; exit 1; fi
[ "$(find "$STAGE" -maxdepth 1 -iname '*.exe' | wc -l)" -eq 1 ] || { echo "expected one top-level exe" >&2; exit 1; }
OUT="$ROOT/dist/NFLStreet2-GCRecomp-windows-x64-v${VERSION}.zip"; rm -f "$OUT"
python3 - "$STAGE" "$OUT" <<'PY'
import os, sys, zipfile
src, out = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for root, dirs, files in os.walk(src):
        dirs.sort()
        rel = os.path.relpath(root, src)
        if rel != "." and not files and not dirs:
            z.writestr(rel.replace(os.sep, "/") + "/", "")
        for f in sorted(files):
            full = os.path.join(root, f)
            z.write(full, os.path.relpath(full, src))
PY
echo "wrote $OUT ($(du -h "$OUT" | cut -f1))"
