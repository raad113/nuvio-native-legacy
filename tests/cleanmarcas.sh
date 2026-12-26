#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=undefined -DNV_CLEANMARCAS_PURO -Isrc src/cleanmarcas.c tests/cleanmarcas.c -pthread -o "$d/t"
ASAN_OPTIONS=detect_leaks=0 "$d/t" | tail -1
