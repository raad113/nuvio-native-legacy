#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
cc -O1 -g -Wall -fsanitize=address,undefined -Isrc src/perfiledit.c src/js.c src/jsw.c tests/perfiledit.c -o "$d/t" -lm
"$d/t"
