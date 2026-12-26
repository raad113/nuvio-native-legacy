#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
cc -O1 -g -Wall -fsanitize=address,undefined -DNV_NAOCRIANCAS_PURO -Isrc src/naocriancas.c tests/naocriancas.c -o "$d/t"
"$d/t"
