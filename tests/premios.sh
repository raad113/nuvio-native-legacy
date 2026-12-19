#!/bin/bash
# Nuvio Clean Legacy: awards from Wikidata on the cast page.   bash tests/premios.sh
set -eu
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc ${flags[@]+"${flags[@]}"} src/premios.c src/js.c tests/premios.c -Isrc -o "${TMPDIR:-/tmp}/nuvio-premios-tests" -O1 -g -Wall -Wextra -lm
"${TMPDIR:-/tmp}/nuvio-premios-tests"
