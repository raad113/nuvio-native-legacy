#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
out="${TMPDIR:-/tmp}/nuvio-legatraso"
cc -O1 -Wall -Wextra -Isrc tests/legatraso.c -o "$out"
"$out"
