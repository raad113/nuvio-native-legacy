#!/usr/bin/env python3
"""Names for the "amostra" lines of a log (src/amostra.h).

Usage: tools/amostra.py LOG libmain-32.so [libmain-64.so]   (libraries with symbols, from the build's artifacts)
"""
import json
import re
import subprocess
import sys

log, libs = sys.argv[1], {"32": sys.argv[2], "64": sys.argv[-1]}


def nomes(bits, enderecos):
    """Function and line of each address (return addresses point after the call, so one step back)."""
    alvo = [hex((int(e, 16) & ~1) - (1 if chamada else 0)) for e, chamada in enderecos]
    saida = subprocess.run(["llvm-symbolizer", "--obj=" + libs[bits], "--output-style=JSON", "--basenames", *alvo],
                           capture_output=True, text=True, check=True).stdout.strip()
    itens = [json.loads(x) for x in saida.split("\n")] if saida else []
    if len(itens) == 1 and isinstance(itens[0], list):
        itens = itens[0]
    # inlined functions first, then the function they are inside of
    return [" < ".join(f"{s.get('FunctionName') or '?'}:{s.get('Line', 0)}" for s in i.get("Symbol") or []) or "?" for i in itens]


for linha in open(log, encoding="utf-8", errors="replace"):
    m = re.search(r"amostra(32|64) n=(\d+)(.*?) \|(.*)", linha)
    if not m:
        if linha.startswith("[quadro"):
            print(linha.rstrip()[:240])
        continue
    bits, total, onde, quem = m.groups()
    print(f"  {total} samples")
    for parte in onde.split():
        nome, n = parte.rsplit(":", 1)
        if nome.startswith("app+"):
            nome = "app " + nomes(bits, [(nome[4:], False)])[0]
        print(f"    in {n:>3}  {nome}")
    pares = [p.split(":") for p in quem.split()]
    for (_, n), nome in zip(pares, nomes(bits, [(e, True) for e, _ in pares]) if pares else []):
        print(f"    by {n:>3}  {nome}")
