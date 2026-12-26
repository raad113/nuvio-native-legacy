#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=undefined -DNV_IAAULA_PURO -Isrc src/iaaula.c tests/iaaula.c -o "$d/t"
"$d/t"
