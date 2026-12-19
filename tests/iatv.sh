#!/bin/bash
# Nuvio Clean Legacy: the AI on the TV, C side.   bash tests/iatv.sh
set -eu
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc ${flags[@]+"${flags[@]}"} src/iatv.c src/js.c tests/iatv.c -Isrc -o "${TMPDIR:-/tmp}/nuvio-iatv-tests" -O1 -g -Wall -Wextra -Wno-unused-parameter -lm
"${TMPDIR:-/tmp}/nuvio-iatv-tests"
