#!/bin/bash
# Arabic films and shows in Arabic (src/arabe.c): answers read, applied, kept on disk. No network.
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
cc $(pkg-config --cflags sdl2) -Isrc -O1 -g -fsanitize=address,undefined tests/arabe.c tests/arabe_dados.c src/js.c -o "$T/t" $(pkg-config --libs sdl2) -pthread
ASAN_OPTIONS=detect_leaks=0 "$T/t"
