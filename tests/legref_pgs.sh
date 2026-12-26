#!/bin/bash
# Referencia por legenda de imagem (PGS). Precisa de ffmpeg e mkvmerge.  SANITIZE=1
set -euo pipefail
cd "$(dirname "$0")/.."
D=$(mktemp -d "${TMPDIR:-/tmp}/nv-pgs.XXXXXX"); trap 'rm -rf "$D"' EXIT
python3 tests/legref_pgs_sup.py "$D"
ffmpeg -loglevel error -y -f lavfi -t 1510 -i "testsrc2=s=320x180:r=5" -c:v libx264 -preset ultrafast -b:v 200k -g 25 "$D/v.mkv"
mkvmerge -q -o "$D/mm.mkv" "$D/v.mkv" --language 0:eng "$D/f.sup"
ffmpeg -loglevel error -y -copyts -i "$D/v.mkv" -i "$D/f.sup" -map 0 -map 1 -c copy "$D/ff.mkv"
flags=(); [ "${SANITIZE:-0}" = 1 ] && flags+=(-fsanitize=address,undefined -fno-sanitize-recover=all)
cc "${flags[@]}" -Isrc -w -O1 -g src/legref.c src/autosync.c src/legenda.c src/assrender.c tests/legref_pgs.c -pthread -lm -o "$D/t"
"$D/t" "$D/verdade.srt" "$D/ext.srt" "$D/mm.mkv" "$D/ff.mkv"
