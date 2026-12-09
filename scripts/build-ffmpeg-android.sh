#!/usr/bin/env bash
# build-ffmpeg-android.sh — static ffmpeg for an Android ABI: arm64-v8a
# or x86_64 (video decode for sceVideocodec/sceMpeg).
#
# This is the Android twin of scripts/build-ffmpeg.sh (the iOS slices),
# and like it, it no longer runs ffmpeg's ./configure: PPSSPP v2.0
# deleted the ppsspp-ffmpeg submodule and vendored the same source
# in-tree at ext/ffmpeg, built upstream's way (ext/ffmpeg-build:
# sources.mk + a pre-generated config.h). Both scripts delegate to
# scripts/build-ffmpeg-vendored.sh with their platform's compiler and
# flags; see that script's header for the recorded trade-off (upstream's
# full PPSSPP component set replaces the old --disable-everything
# minimal set the two scripts used to share verbatim).
#
# Source + pin: the vendored tree of the pinned PPSSPP (PPSSPP_REV in
# scripts/bootstrap-deps.sh: 30ac244e064748164c2ea4a135a597761aa1ab63,
# tag v2.0; the vendored ffmpeg is ppsspp-ffmpeg commit b87f7c6, an
# FFmpeg 3.0.2 base with PPSSPP's Atrac/PMF patches, copied in-tree).
# PPSPP_SRC overrides the location; default $HOME/src/ppsspp.
#
# Toolchain: the Android NDK's LLVM (NDK 28.0.13004108 is what CI and
# the app build use — see .github/workflows/android-apk.yml for why the
# frontend pins 28). Discovery order: $ANDROID_NDK_HOME,
# $ANDROID_NDK_ROOT, $ANDROID_NDK, then $ANDROID_HOME/ndk/<highest>,
# then $HOME/Android/Sdk/ndk/<highest>. API level 24 = the frontend's
# minSdk.
#
# Platform defines follow the old fork's own android_*.sh scripts
# (-DANDROID and friends, from its target-os=linux configure), now
# passed straight to the compiler. Nothing links here (compile +
# archive only), so the old --extra-libs=-latomic is gone.
#
# Stamp-gated inside build-ffmpeg-vendored.sh exactly like the old
# flow: a current build is a no-op.
#
# Usage: build-ffmpeg-android.sh <arm64-v8a|x86_64>
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

ABI="${1:-}"
case "$ABI" in
  arm64-v8a) TRIPLE=aarch64-linux-android ;;
  x86_64)    TRIPLE=x86_64-linux-android ;;
  *) echo "usage: $0 <arm64-v8a|x86_64>" >&2; exit 1 ;;
esac
API="${FFMPEG_ANDROID_API:-24}"

PPSPP_SRC="${PPSPP_SRC:-$HOME/src/ppsspp}"
FF_OUT="${FFMPEG_ANDROID_OUT:-$HOME/ffmpeg-android}/$ABI"
[ -d "$PPSPP_SRC/ext/ffmpeg/libavcodec" ] || { echo "!! no vendored ffmpeg at $PPSPP_SRC/ext/ffmpeg" >&2; exit 1; }

# ---- NDK discovery -------------------------------------------------------
NDK="${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-${ANDROID_NDK:-}}}"
if [ -z "$NDK" ]; then
  for base in "${ANDROID_HOME:-}" "${ANDROID_SDK_ROOT:-}" "$HOME/Android/Sdk"; do
    [ -n "$base" ] && [ -d "$base/ndk" ] || continue
    cand="$(ls -d "$base"/ndk/*/ 2>/dev/null | sort -V | tail -1)"
    [ -n "$cand" ] && NDK="${cand%/}" && break
  done
fi
[ -n "$NDK" ] && [ -d "$NDK" ] || { echo "!! no Android NDK found (set ANDROID_NDK_HOME)" >&2; exit 1; }
case "$(uname)" in
  Darwin) HOST_TAG=darwin-x86_64 ;;
  *)      HOST_TAG=linux-x86_64 ;;
esac
PREBUILT="$NDK/toolchains/llvm/prebuilt/$HOST_TAG"
CC="$PREBUILT/bin/clang"
[ -x "$CC" ] || { echo "!! no NDK clang at $CC" >&2; exit 1; }
TARGET="$TRIPLE$API"
SYSROOT="$PREBUILT/sysroot"

PPSPP_SRC="$PPSPP_SRC" CC="$CC" AR="$PREBUILT/bin/llvm-ar" \
  FFMPEG_EXTRA_CFLAGS="--target=$TARGET --sysroot=$SYSROOT -DANDROID -DANDROID_PLATFORM=android-$API -Dipv6mr_interface=ipv6mr_ifindex -fPIC -fno-short-enums -fno-strict-aliasing" \
  FFMPEG_STAMP_TAG="android-$ABI target=$TARGET ndk=$NDK" \
  bash "$ROOT/scripts/build-ffmpeg-vendored.sh" "$FF_OUT"
