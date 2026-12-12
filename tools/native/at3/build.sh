#!/bin/sh
# Builds the atracdenc ATRAC3 encoder for the XMB hover music (SND0.AT3), from upstream source at a
# pinned commit (LGPL-2.1, not vendored), with tools/native/at3/pcm_io_wav.cpp instead of libsndfile.
# Usage: build.sh native|windows|wasm OUTDIR     (ATRACDENC_SRC=<checkout> reuses a checkout)
#   native   OUTDIR/atracdenc          (system C/C++ compiler; Linux / macOS)
#   windows  OUTDIR/atracdenc.exe      (x86_64-w64-mingw32 cross compiler, static)
#   wasm     OUTDIR/atracdenc.mjs+.wasm (emcmake: Emscripten ES module for the browser converter)
# Needs cmake and git. Also writes atracdenc's license (+ libgha, kissfft notices) to OUTDIR/atracdenc-LICENSE.txt.
set -eu
REPO=https://github.com/dcherednik/atracdenc.git
COMMIT=cb170709f836cb43dc0312455188c791159d81dc
target="$1"; out="$2"
here="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$out"; out="$(cd "$out" && pwd)"
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT
src="${ATRACDENC_SRC:-}"
if [ -z "$src" ]; then
  src="$work/atracdenc"
  git init -q "$src"
  git -C "$src" fetch -q --depth 1 "$REPO" "$COMMIT"
  git -C "$src" checkout -q FETCH_HEAD
  git -C "$src" submodule update -q --init --depth 1
fi
b="$work/build"
case "$target" in
  native)  cmake -S "$here" -B "$b" -DATRACDENC_SRC="$src" -DCMAKE_BUILD_TYPE=Release >/dev/null
           cmake --build "$b" -j4 >/dev/null; cp "$b/atracdenc" "$out/" ;;
  windows) cmake -S "$here" -B "$b" -DATRACDENC_SRC="$src" -DCMAKE_BUILD_TYPE=Release -DCMAKE_SYSTEM_NAME=Windows \
             -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ >/dev/null
           cmake --build "$b" -j4 >/dev/null; cp "$b/atracdenc.exe" "$out/" ;;
  wasm)    emcmake cmake -S "$here" -B "$b" -DATRACDENC_SRC="$src" -DCMAKE_BUILD_TYPE=Release >/dev/null
           cmake --build "$b" -j4 >/dev/null; cp "$b/atracdenc.mjs" "$b/atracdenc.wasm" "$out/" ;;
  *) echo "usage: $0 native|windows|wasm OUTDIR" >&2; exit 2 ;;
esac
# atracdenc's license, then the notices of the BSD-licensed parts built in (libgha, kissfft)
{ cat "$src/LICENSE"
  printf '\n\n==== libgha (src/lib/libgha) ====\n\n'; cat "$src/src/lib/libgha/LICENSE"
  printf '\n\n==== kissfft (src/lib/fft/kissfft_impl) ====\n\n'
  awk 'NR == 1 && /^\/\*/ { on = 1; next } on && /\*\// { exit } on' "$src/src/lib/fft/kissfft_impl/kiss_fft.c"
} > "$out/atracdenc-LICENSE.txt"
echo "atracdenc ($target, $COMMIT) -> $out"
