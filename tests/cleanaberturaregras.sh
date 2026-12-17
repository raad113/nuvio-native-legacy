#!/bin/bash
# Nuvio Clean Legacy: opening animation rules.   bash tests/cleanaberturaregras.sh
set -eu
cd "$(dirname "$0")/.."
cc src/cleanaberturaregras.c tests/cleanaberturaregras.c -Isrc -o "${TMPDIR:-/tmp}/nuvio-cab-tests" -O1 -g -Wall -Wextra -lm
"${TMPDIR:-/tmp}/nuvio-cab-tests"
