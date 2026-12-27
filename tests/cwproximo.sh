#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
b=$(mktemp "${TMPDIR:-/tmp}/nuvio-cwproximo.XXXXXX"); trap 'rm -f "$b"' EXIT
cc -Wall -Wextra -Isrc src/cwordem.c src/idiomacod.c tests/cwproximo.c -o "$b" -lpthread 2>/dev/null || cc -Wall -Wextra -Isrc src/cwordem.c tests/cwproximo.c -o "$b" -lpthread
"$b"
