#!/bin/bash
# Nuvio Clean Legacy: lining skips up with this copy.   bash tests/cleanalinhar.sh
set -eu
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc ${flags[@]+"${flags[@]}"} src/cleanalinhar.c src/cleanregras.c src/js.c tests/cleanalinhar.c -Isrc \
  -o "${TMPDIR:-/tmp}/nuvio-cleanalinhar-tests" -O1 -g -Wall -Wextra -Wno-unused-parameter -lm
"${TMPDIR:-/tmp}/nuvio-cleanalinhar-tests"
