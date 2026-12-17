#!/bin/bash
# Nuvio Clean Legacy: skip rules.   bash tests/cleanregras.sh
set -eu
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc ${flags[@]+"${flags[@]}"} src/cleanregras.c src/js.c tests/cleanregras.c -Isrc -o "${TMPDIR:-/tmp}/nuvio-cleanregras-tests" \
  -O1 -g -Wall -Wextra -Wno-unused-parameter -lm
"${TMPDIR:-/tmp}/nuvio-cleanregras-tests"
