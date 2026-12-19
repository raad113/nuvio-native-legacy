#!/bin/bash
# Nuvio Clean Legacy: slowest part of the update step.   bash tests/perfupd.sh
set -eu
cd "$(dirname "$0")/.."
cc src/perfupd.c tests/perfupd.c -Isrc $(pkg-config --cflags --libs sdl2) -o "${TMPDIR:-/tmp}/nuvio-perfupd" -Wall -Wextra
"${TMPDIR:-/tmp}/nuvio-perfupd"
