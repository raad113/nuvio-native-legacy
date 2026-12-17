#!/bin/bash
# Nuvio Clean Legacy: logs and crash reports to the owner's server.   bash tests/cleanrelato.sh
set -eu
cd "$(dirname "$0")/.."
cc src/cleanrelato.c tests/cleanrelato.c -Isrc -o "${TMPDIR:-/tmp}/nuvio-cleanrelato-tests" -O1 -g -Wall -Wextra
"${TMPDIR:-/tmp}/nuvio-cleanrelato-tests"
