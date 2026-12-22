#!/bin/bash
# Cache size check on Android: cheap writes, and the limit still kept. See the .c file.
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
cc -DNV_ANDROID -D_GNU_SOURCE -O1 -g -Wall tests/android_cache_ritmo.c src/androidcache.c -Wl,--wrap=fclose -Wl,--wrap=rename -pthread -o "$T/t"
"$T/t"
