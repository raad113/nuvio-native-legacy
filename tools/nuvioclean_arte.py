#!/usr/bin/env python3
"""Nuvio Clean Legacy: makes the Nuvio Clean logo pictures, icon and banner from Nuvio Clean's
own files (repository raad113/nuviotv-clean, checked out next to this one), and draws the
layers of the opening animation's play mark (the shapes of CleanStreamOpeningIntro.kt).
Run once; the outputs are committed.

    python3 tools/nuvioclean_arte.py [path-to-NuvioTv-Clean]
"""
import math, os, sys
from PIL import Image, ImageDraw, ImageFilter

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(RAIZ), "NuvioTv-Clean")
RES = os.path.join(NC, "app", "src", "main", "res")
MARCAS = os.path.join(RAIZ, "deploy", "app", "art", "marcas")
ANDROID = os.path.join(RAIZ, "android", "app", "src", "main", "res")

def hexc(v, a=255):
    return ((v >> 16) & 255, (v >> 8) & 255, v & 255, a)

VERDE, TEAL_M, AZUL, MIOLO, TEAL = 0x3FE08A, 0x2BB5B8, 0x2A8FD0, 0x0F2230, 0x248795

def triangulo(s, pts, r, passos=24):
    """Rounded triangle as in the Kotlin roundedTriangle (quadratic corners)."""
    out = []
    for i in range(3):
        v, ant, prox = pts[i], pts[(i + 2) % 3], pts[(i + 1) % 3]
        def u(a, b):
            dx, dy = a[0] - b[0], a[1] - b[1]; d = math.hypot(dx, dy) or 1
            return dx / d, dy / d
        ua, up = u(ant, v), u(prox, v)
        p1 = (v[0] + ua[0] * r, v[1] + ua[1] * r); p2 = (v[0] + up[0] * r, v[1] + up[1] * r)
        for k in range(passos + 1):
            t = k / passos; w = 1 - t
            out.append((w * w * p1[0] + 2 * w * t * v[0] + t * t * p2[0], w * w * p1[1] + 2 * w * t * v[1] + t * t * p2[1]))
    return out

def escalar(p, c, k):
    return (c[0] + (p[0] - c[0]) * k, c[1] + (p[1] - c[1]) * k)

def camadas(lado=512, ss=4):
    s = lado * ss
    P = [(0.14 * s, 0.08 * s), (0.92 * s, 0.50 * s), (0.14 * s, 0.92 * s)]
    # outer: diagonal gradient green -> teal -> blue (Brush.linearGradient from (0,0) to (s,s))
    grad = Image.new("RGBA", (s, s))
    px = grad.load()
    cores = [hexc(VERDE), hexc(TEAL_M), hexc(AZUL)]
    for y in range(0, s, ss):
        for x in range(0, s, ss):
            f = (x + y) / (2.0 * s); f2 = f * 2
            a, b = (cores[0], cores[1]) if f2 < 1 else (cores[1], cores[2]); t = f2 if f2 < 1 else f2 - 1
            c = tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(4))
            for dy in range(ss):
                for dx in range(ss):
                    px[x + dx, y + dy] = c
    mask = Image.new("L", (s, s), 0); ImageDraw.Draw(mask).polygon(triangulo(s, P, 0.16 * s), fill=255)
    cheia = Image.new("RGBA", (s, s), (0, 0, 0, 0)); cheia.paste(grad, (0, 0), mask)
    centro = (0.40 * s, 0.50 * s)
    miolo = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    ImageDraw.Draw(miolo).polygon(triangulo(s, [escalar(p, centro, 0.50) for p in P], 0.08 * s), fill=hexc(MIOLO))
    c2 = (centro[0] + 0.02 * s, centro[1])
    seta = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    ImageDraw.Draw(seta).polygon(triangulo(s, [escalar(p, c2, 0.22) for p in P], 0.02 * s), fill=(255, 255, 255, 255))
    # soft teal glow (radial), for the stage
    brilho = Image.new("RGBA", (lado, lado), (0, 0, 0, 0)); bp = brilho.load()
    for y in range(lado):
        for x in range(lado):
            d = math.hypot(x - lado / 2, y - lado / 2) / (lado / 2)
            a = max(0.0, 1 - d) ** 2
            bp[x, y] = (255, 255, 255, int(255 * a))   # white: tinted when drawn (GFX_MARCA)
    for nome, im in (("marca-cheia", cheia), ("miolo", miolo), ("seta", seta)):
        im.resize((lado, lado), Image.LANCZOS).save(os.path.join(MARCAS, "nuvioclean-%s.png" % nome))
    brilho.save(os.path.join(MARCAS, "nuvioclean-brilho.png"))

def logos():
    palavra = Image.open(os.path.join(RES, "drawable-nodpi", "app_logo_wordmark.png")).convert("RGBA")
    palavra = palavra.crop(palavra.getbbox())
    # the play mark is the part left of the first fully transparent column
    a = palavra.split()[3]; w, h = palavra.size; corte = None
    for x in range(w):
        if a.crop((x, 0, x + 1, h)).getbbox() is None:
            corte = x; break
    simbolo = palavra.crop((0, 0, corte, h)); simbolo = simbolo.crop(simbolo.getbbox())
    texto = palavra.crop((corte, 0, w, h)); texto = texto.crop(texto.getbbox())
    simbolo.save(os.path.join(MARCAS, "logo-nuvioclean-simbolo.png"))
    palavra.save(os.path.join(MARCAS, "logo-nuvioclean-horizontal.png"))
    # the two words alone, for the opening ("nuvio" white, "clean" mint): split at the widest gap
    ta = texto.split()[3]; tw, th = texto.size; vazias = [ta.crop((x, 0, x + 1, th)).getbbox() is None for x in range(tw)]
    melhor, ini = (0, 0), None
    for x, v in enumerate(vazias + [False]):
        if v and ini is None: ini = x
        if not v and ini is not None:
            if x - ini > melhor[1] - melhor[0]: melhor = (ini, x)
            ini = None
    nuvio = texto.crop((0, 0, melhor[0], th)); clean = texto.crop((melhor[1], 0, tw, th))
    nuvio.crop(nuvio.getbbox()).save(os.path.join(MARCAS, "nuvioclean-palavra-nuvio.png"))
    clean.crop(clean.getbbox()).save(os.path.join(MARCAS, "nuvioclean-palavra-clean.png"))
    # stacked: the mark over "nuvio clean"
    k = 1.6
    sb = simbolo.resize((int(simbolo.width * k), int(simbolo.height * k)), Image.LANCZOS)
    gap = int(h * 0.35)
    W = max(sb.width, texto.width); H = sb.height + gap + texto.height
    marca = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    marca.alpha_composite(sb, ((W - sb.width) // 2, 0)); marca.alpha_composite(texto, ((W - texto.width) // 2, sb.height + gap))
    marca.save(os.path.join(MARCAS, "logo-nuvioclean-marca.png"))

def android():
    ic = Image.open(os.path.join(RES, "mipmap-xxxhdpi", "ic_launcher.png")).convert("RGB").resize((192, 192), Image.LANCZOS)
    ic.save(os.path.join(ANDROID, "mipmap-nodpi", "ic_launcher.png"))
    bn = Image.open(os.path.join(RES, "drawable-nodpi", "tv_banner.png")).convert("RGBA").resize((320, 180), Image.LANCZOS)
    bn.save(os.path.join(ANDROID, "drawable-nodpi", "banner.png"))
    raw = os.path.join(ANDROID, "raw"); os.makedirs(raw, exist_ok=True)
    for f in ("nuvio_clean_opening.ogg", "nuvio_clean_welcome.ogg"):
        with open(os.path.join(RES, "raw", f), "rb") as i, open(os.path.join(raw, f), "wb") as o:
            o.write(i.read())

if __name__ == "__main__":
    camadas(); logos(); android()
    print("ok: Nuvio Clean art written")
