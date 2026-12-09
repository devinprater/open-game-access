#!/usr/bin/env bash
# build-ffmpeg.sh — static ffmpeg for an Apple slice: device arm64, sim
# arm64, or sim x86_64 (video decode for sceVideocodec/sceMpeg).
#
# PPSSPP v2.0 changed where ffmpeg lives and how it builds: the
# ppsspp-ffmpeg submodule (and its ./configure) is gone, and the same
# source is vendored in-tree at ext/ffmpeg with upstream's own build glue
# in ext/ffmpeg-build (sources.mk + a pre-generated config.h). This script
# therefore no longer configures anything; it sets the slice's compiler
# and target flags and delegates to scripts/build-ffmpeg-vendored.sh,
# which compiles upstream's source list with upstream's config.h and
# archives per library. See that script's header for the recorded
# trade-off (upstream's full PPSSPP component set replaces the old
# --disable-everything minimal set).
#
# Nothing here links anymore — the build is compile + archive only — so
# the old ff-ld-wrap link shim (for swift-clang driving ld64.lld) is gone
# too. The archiver is the toolchain's llvm-ar when present (Mach-O
# objects want an LLVM-indexed archive), falling back to `ar`.
#
# Cross-compiles from WSL with the Swift toolchain's clang + the Darwin
# SDK bundle (same scheme as build-core.sh), or natively on macOS.
# Usage: build-ffmpeg.sh <device|sim> [aarch64|x86_64]
# Env:   PPSPP_SRC (default $HOME/src/ppsspp), FFMPEG_OUT (default
#        $HOME/ffmpeg-ios), FFMPEG_SDK, FFMPEG_CC, FFMPEG_AR.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SLICE="${1:-}"; ARCH="${2:-aarch64}"
[ "$SLICE" = device ] || [ "$SLICE" = sim ] || { echo "usage: $0 <device|sim> [arch]" >&2; exit 1; }

PPSPP_SRC="${PPSPP_SRC:-$HOME/src/ppsspp}"
FF_OUT="${FFMPEG_OUT:-$HOME/ffmpeg-ios}/$SLICE"
[ -d "$PPSPP_SRC/ext/ffmpeg/libavcodec" ] || { echo "!! no vendored ffmpeg at $PPSPP_SRC/ext/ffmpeg" >&2; exit 1; }

DARWIN="$HOME/.swiftpm/swift-sdks/darwin.artifactbundle/Developer/Platforms"
if [ "$SLICE" = device ]; then
  TARGET=arm64-apple-ios17.0
  SDK="${FFMPEG_SDK:-${SDKROOT:-$DARWIN/iPhoneOS.platform/Developer/SDKs/iPhoneOS26.5.sdk}}"
  [ "$ARCH" = aarch64 ] || { echo "!! device slice is arm64-only" >&2; exit 1; }
else
  SDK="${FFMPEG_SDK:-${SDKROOT:-$DARWIN/iPhoneSimulator.platform/Developer/SDKs/iPhoneSimulator26.5.sdk}}"
  if [ "$ARCH" = x86_64 ]; then
    TARGET=x86_64-apple-ios17.0-simulator
  else
    TARGET=arm64-apple-ios17.0-simulator
  fi
fi
[ -d "$SDK" ] || { echo "!! no SDK at $SDK (FFMPEG_SDK to override)" >&2; exit 1; }

CC="${FFMPEG_CC:-/usr/local/swift/bin/clang}"
[ -x "$CC" ] || CC="$(command -v clang || echo clang)"

AR="${FFMPEG_AR:-}"
if [ -z "$AR" ]; then
  for d in "$HOME"/.swiftpm/swift-sdks/darwin.artifactbundle/toolset/bin /usr/local/swift/bin; do
    [ -x "$d/llvm-ar" ] && AR="$d/llvm-ar" && break
  done
  [ -n "$AR" ] || AR="$(command -v llvm-ar || command -v ar)"
fi

PPSPP_SRC="$PPSPP_SRC" CC="$CC" AR="$AR" \
  FFMPEG_EXTRA_CFLAGS="-target $TARGET -isysroot $SDK" \
  FFMPEG_STAMP_TAG="ios-$SLICE-$ARCH target=$TARGET sdk=$SDK" \
  bash "$ROOT/scripts/build-ffmpeg-vendored.sh" "$FF_OUT"
