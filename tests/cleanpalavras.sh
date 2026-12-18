#!/bin/bash
# Nuvio Clean Legacy: swear words in subtitles.   bash tests/cleanpalavras.sh
set -eu
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc ${flags[@]+"${flags[@]}"} src/cleanpalavras.c tests/cleanpalavras.c -Isrc -o "${TMPDIR:-/tmp}/nuvio-cleanpalavras-tests" -O1 -g -Wall -Wextra
"${TMPDIR:-/tmp}/nuvio-cleanpalavras-tests"
