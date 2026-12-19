#!/bin/bash
# Nuvio Clean Legacy: default row order.   bash tests/ordempadrao.sh
set -eu
cd "$(dirname "$0")/.."
cc -fsanitize=address,undefined src/ordempadrao.c tests/ordempadrao.c -Isrc -o "${TMPDIR:-/tmp}/nuvio-ordempadrao" -O1 -g -Wall -Wextra
"${TMPDIR:-/tmp}/nuvio-ordempadrao"
