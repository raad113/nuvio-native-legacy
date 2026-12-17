#!/bin/bash
# Nuvio Clean Legacy: android.c must compile to nothing outside Android (every build compiles
# src/*.c: LG, Samsung, desktop, web). The opening's JNI code once sat outside #ifdef NV_ANDROID.
set -eu
cd "$(dirname "$0")/.."
cc -fsyntax-only $(sdl2-config --cflags 2>/dev/null) -Isrc src/android.c
echo "ok: android.c outside Android"
