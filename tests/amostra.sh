#!/bin/bash
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
cc -DNV_AMOSTRA_TESTE -D_GNU_SOURCE -O2 -g -Wall tests/amostra.c src/amostra.c -ldl -lrt -pthread -o "$T/t"
"$T/t" | tee "$T/log"
S=$(command -v llvm-symbolizer || ls /usr/bin/llvm-symbolizer-* 2>/dev/null | head -1)
if [ -n "$S" ]; then
  mkdir "$T/bin"; ln -s "$S" "$T/bin/llvm-symbolizer"
  PATH="$T/bin:$PATH" python3 tools/amostra.py "$T/log" "$T/t" "$T/t" | tee "$T/nomes"
  grep -q "quadro.*\|funcaoLenta" "$T/nomes"; echo "amostra names: ok"
else echo "names: not checked (no llvm-symbolizer)"; fi
