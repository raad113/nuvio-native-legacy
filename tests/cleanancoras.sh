#!/bin/bash
# Nuvio Clean Legacy: scenes placed by dialogue.   bash tests/cleanancoras.sh
set -eu
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc ${flags[@]+"${flags[@]}"} src/cleanancoras.c src/cleanpalavras.c src/cleanalinhar.c src/cleanregras.c src/js.c tests/cleanancoras.c -Isrc -o "${TMPDIR:-/tmp}/nuvio-cleanancoras-tests" -O2 -g -Wall -Wextra -lm
"${TMPDIR:-/tmp}/nuvio-cleanancoras-tests"
