#!/bin/bash
# Nuvio Clean Legacy: fetching and saving skip lists.   bash tests/cleanstream.sh
set -eu
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc ${flags[@]+"${flags[@]}"} -DNV_CLEANSTREAM_TESTE src/cleanstream.c src/cleanregras.c src/cleanalinhar.c src/cleanancoras.c src/cleanpalavras.c src/js.c tests/cleanstream.c -Isrc \
  -o "${TMPDIR:-/tmp}/nuvio-cleanstream-tests" -O1 -g -Wall -Wextra -Wno-unused-parameter -lpthread -lm
"${TMPDIR:-/tmp}/nuvio-cleanstream-tests"
