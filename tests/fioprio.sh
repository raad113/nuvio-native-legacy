#!/bin/bash
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
cc -DNV_FIOPRIO_TESTE -D_GNU_SOURCE -O1 -Wall tests/fioprio.c -pthread -o "$T/t"
"$T/t"
