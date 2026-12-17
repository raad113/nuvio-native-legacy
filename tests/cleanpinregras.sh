#!/bin/bash
# Nuvio Clean Legacy: PIN wheel rules.   bash tests/cleanpinregras.sh
set -eu
cd "$(dirname "$0")/.."
cc src/cleanpinregras.c src/js.c tests/cleanpinregras.c -Isrc -o "${TMPDIR:-/tmp}/nuvio-cp-tests" -O1 -g -Wall -Wextra -lm
"${TMPDIR:-/tmp}/nuvio-cp-tests"
