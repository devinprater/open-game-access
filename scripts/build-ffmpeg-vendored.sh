#!/usr/bin/env bash
# build-ffmpeg-vendored.sh — build the five static ffmpeg archives
# (libavcodec, libavformat, libavutil, libswresample, libswscale) from the
# ffmpeg tree PPSSPP v2.0 vendors in-tree at ext/ffmpeg.
#
# Why this exists: up to PPSSPP 1.x, ffmpeg was the `ffmpeg` submodule
# (hrydgard/ppsspp-ffmpeg) and OGA's platform scripts (build-ffmpeg.sh,
# build-ffmpeg-android.sh) ran its ./configure with a minimal
# --disable-everything component set. PPSSPP v2.0 deleted the submodule and
# vendored the SAME source (ppsspp-ffmpeg commit b87f7c6) as regular files
# under ext/ffmpeg — with NO configure script and NO shared_options.sh.
# Upstream's replacement build is ext/ffmpeg-build: a pre-generated
# config.h (portable C, no asm on any platform) plus sources.mk, the fixed
# list of sources PPSSPP builds. This script mirrors upstream's own
# compile (same config.h, same defines, same source list) and differs
# only in packaging: upstream links one combined libffmpeg.a, while OGA's
# consumers extract objects per library, so the objects are archived per
# library directory here.
#
# Trade-off, recorded plainly: per-component selection is gone. The old
# configure flow built a minimal decoder/demuxer set; sources.mk is
# upstream's full PPSSPP set (a superset — everything the old set had is
# in it). The archives grow; the licence picture does not change (the
# vendored tree is LGPL 2.1-or-later, nothing GPL/nonfree enabled).
#
# Usage: build-ffmpeg-vendored.sh <outdir>
# Env:   PPSPP_SRC   (default $HOME/src/ppsspp)
#        CC          (default cc)   AR (default ar)
#        FFMPEG_EXTRA_CFLAGS  extra compile flags (target/sysroot go here)
#        FFMPEG_STAMP_TAG     extra stamp text (platform/arch identifier)
set -euo pipefail

OUT="${1:?usage: build-ffmpeg-vendored.sh <outdir>}"
PPSPP_SRC="${PPSPP_SRC:-$HOME/src/ppsspp}"
FF_SRC="$PPSPP_SRC/ext/ffmpeg"
FF_BUILD="$PPSPP_SRC/ext/ffmpeg-build"
CC="${CC:-cc}"
AR="${AR:-ar}"
EXTRA_CFLAGS="${FFMPEG_EXTRA_CFLAGS:-}"

[ -f "$FF_BUILD/sources.mk" ] || { echo "!! no sources.mk at $FF_BUILD (PPSSPP v2.0+ tree required)" >&2; exit 1; }
[ -d "$FF_SRC/libavcodec" ] || { echo "!! no vendored ffmpeg at $FF_SRC" >&2; exit 1; }

STAMP="ppsspp=$(git -C "$PPSPP_SRC" rev-parse HEAD 2>/dev/null || echo unknown) cc=$CC ar=$AR cflags=$EXTRA_CFLAGS tag=${FFMPEG_STAMP_TAG:-}"
if [ -f "$OUT/lib/libavcodec.a" ] && [ -f "$OUT/stamp" ] && [ "$(cat "$OUT/stamp")" = "$STAMP" ]; then
  echo "== ffmpeg (vendored) up to date at $OUT =="
  exit 0
fi

# The source list, extracted exactly the way upstream's
# ext/ffmpeg-build/CMakeLists.txt extracts it from sources.mk.
SOURCES="$(grep -oE 'lib[a-z]+/[A-Za-z0-9_/]+\.c' "$FF_BUILD/sources.mk" | sort -u)"
echo "== compiling $(echo "$SOURCES" | wc -l) vendored ffmpeg sources =="

OBJ="$OUT/.obj"
mkdir -p "$OBJ" "$OUT/lib" "$OUT/include"
compile_one() { # <src-relative-path>
  local rel="$1" lib obj
  lib="${rel%%/*}"
  obj="$OBJ/${rel%.c}.o"
  mkdir -p "$(dirname "$obj")"
  # shellcheck disable=SC2086
  "$CC" -O2 -fPIC -w -Werror=implicit-function-declaration \
    -DHAVE_AV_CONFIG_H -D_ISOC99_SOURCE -D_FILE_OFFSET_BITS=64 -D_LARGEFILE_SOURCE \
    -I"$FF_SRC" -I"$FF_BUILD" $EXTRA_CFLAGS \
    -c "$FF_SRC/$rel" -o "$obj"
}
export FF_SRC FF_BUILD CC EXTRA_CFLAGS OBJ
export -f compile_one
echo "$SOURCES" | xargs -P "${JOBS:-8}" -I{} /usr/bin/env bash -c 'compile_one "$@"' _ {}

# Archive per library directory (the layout OGA's consumers extract from).
# A library with no sources at this upstream pin (libswresample at v2.0:
# PPSSPP replaced it with its own converter in Core/HW/SimpleAudioDec.cpp
# and sources.mk lists no swresample files) still gets an archive — an
# empty one. Nothing at v2.0 references its symbols, and the many existing
# link lines that name it keep working unchanged.
for lib in libavcodec libavformat libavutil libswresample libswscale; do
  rm -f "$OUT/lib/$lib.a"
  if [ -d "$OBJ/$lib" ]; then
    # shellcheck disable=SC2086
    "$AR" rcs "$OUT/lib/$lib.a" $(find "$OBJ/$lib" -name '*.o' | sort)
  else
    # Apple's ar refuses to create an archive with no members, and some
    # linkers reject a member-less archive with no symbol table. So the
    # "empty" archive holds one stub object with a single private-ish
    # marker symbol that nothing references.
    echo "note: $lib has no sources at this pin; archiving a stub"
    mkdir -p "$OBJ/stub"
    printf 'const char oga_%s_empty_archive = 0;\n' "$lib" > "$OBJ/stub/$lib.c"
    # shellcheck disable=SC2086
    "$CC" -O2 -fPIC -w $EXTRA_CFLAGS -c "$OBJ/stub/$lib.c" -o "$OBJ/stub/$lib.o"
    "$AR" rcs "$OUT/lib/$lib.a" "$OBJ/stub/$lib.o"
  fi
done

# Stage headers the way `make install` laid them out: include/<lib>/*.h.
for lib in libavcodec libavformat libavutil libswresample libswscale; do
  mkdir -p "$OUT/include/$lib"
  # Portable copy that keeps subdirectories (BSD cp on macOS has no
  # --parents).
  dest="$OUT/include/$lib"
  ( cd "$FF_SRC/$lib" && find . -name '*.h' | while IFS= read -r h; do
      mkdir -p "$dest/$(dirname "$h")"
      cp "$h" "$dest/$h"
    done )
done

echo "$STAMP" > "$OUT/stamp"
echo "== ffmpeg (vendored) installed to $OUT =="
ls "$OUT/lib"
