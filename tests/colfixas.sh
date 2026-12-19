#!/bin/bash
# Nuvio Clean Legacy: folder lists as Home rows (text core).   bash tests/colfixas.sh
set -eu
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc ${flags[@]+"${flags[@]}"} -DNV_COLFIXAS_PURO src/colfixas.c tests/colfixas.c -Isrc -o "${TMPDIR:-/tmp}/nuvio-colfixas-tests" -O1 -g -Wall -Wextra
"${TMPDIR:-/tmp}/nuvio-colfixas-tests"
