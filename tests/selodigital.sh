#!/bin/bash
# Nuvio Clean Legacy: release band on film posters.   bash tests/selodigital.sh
set -eu
cd "$(dirname "$0")/.."
cc -DSELODIGITAL_TESTE -fsanitize=address,undefined src/selodigital.c src/js.c tests/selodigital.c -Isrc -o "${TMPDIR:-/tmp}/nuvio-selodigital" -O1 -g -Wall -Wextra -lm
"${TMPDIR:-/tmp}/nuvio-selodigital"
