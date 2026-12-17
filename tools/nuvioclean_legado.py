#!/usr/bin/env python3
"""Nuvio Clean Legacy: the original legacy logos with "CLEAN" added (the owner's choice,
17 December 2026: keep the legacy logo and its colours, and say Nuvio Clean Legacy). Rebuilds,
from the originals in git (commit d4a46d4), the TV banner, the launcher icon's pill and the
in-app "Novo" logo files, in the same Montserrat lettering. Run once; outputs are committed.

    python3 tools/nuvioclean_legado.py
"""
import io, os, subprocess
from PIL import Image, ImageDraw, ImageFont

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
F = os.path.join(RAIZ, "deploy", "app", "fonts")
MARCAS = os.path.join(RAIZ, "deploy", "app", "art", "marcas")
RES = os.path.join(RAIZ, "android", "app", "src", "main", "res")
ORIG = "d4a46d4"
BRANCO = (255, 255, 255, 255)

def original(caminho):
    dados = subprocess.check_output(["git", "-C", RAIZ, "show", "%s:%s" % (ORIG, caminho)])
    return Image.open(io.BytesIO(dados)).convert("RGBA")

def fontes(sz):
    return (ImageFont.truetype(os.path.join(F, "Montserrat-Bold.ttf"), sz),
            ImageFont.truetype(os.path.join(F, "Montserrat-Regular.ttf"), sz))

def texto(cap):
    """'NUVIO CLEAN LEGACY' with capital letters `cap` px high, transparent, tightly cropped."""
    sz = int(cap * 1.4)
    while True:
        b, r = fontes(sz)
        d = ImageDraw.Draw(Image.new("RGBA", (10, 10)))
        bb = d.textbbox((0, 0), "NUVIO", font=b)
        if bb[3] - bb[1] <= cap: break
        sz -= 1
    partes = [("NUVIO", b), (" CLEAN", r), (" LEGACY", r)]
    w = int(sum(d.textlength(t, font=f) for t, f in partes)) + 4
    im = Image.new("RGBA", (w, int(cap * 2)), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    x = 0
    for t, f in partes:
        d.text((x, -bb[1] + cap * 0.5), t, font=f, fill=BRANCO); x += d.textlength(t, font=f)
    return im.crop(im.getbbox())

def simbolo_e_texto(im, vertical):
    """Splits an original logo into its play mark and its text (at the widest transparent gap)."""
    a = im.split()[3]; w, h = im.size
    linhas = [a.crop((0, y, w, y + 1)).getbbox() is None for y in range(h)] if vertical else \
             [a.crop((x, 0, x + 1, h)).getbbox() is None for x in range(w)]
    melhor, ini = (0, 0), None
    for i, v in enumerate(linhas + [False]):
        if v and ini is None: ini = i
        if not v and ini is not None:
            if ini > 0 and i - ini > melhor[1] - melhor[0]: melhor = (ini, i)
            ini = None
    if vertical:
        s, t = im.crop((0, 0, w, melhor[0])), im.crop((0, melhor[1], w, h))
    else:
        s, t = im.crop((0, 0, melhor[0], h)), im.crop((melhor[1], 0, w, h))
    return s.crop(s.getbbox()), t.crop(t.getbbox()), melhor[1] - melhor[0]

def logos():
    hz = original("deploy/app/art/marcas/logo-novo-horizontal.png")
    s, t, gap = simbolo_e_texto(hz, False)
    nt = texto(t.height)
    out = Image.new("RGBA", (s.width + gap + nt.width, hz.height), (0, 0, 0, 0))
    out.alpha_composite(s, (0, (hz.height - s.height) // 2)); out.alpha_composite(nt, (s.width + gap, (hz.height - nt.height) // 2))
    out.save(os.path.join(MARCAS, "logo-novo-horizontal.png"))
    mc = original("deploy/app/art/marcas/logo-novo-marca.png")
    s, t, gap = simbolo_e_texto(mc, True)
    nt = texto(t.height)
    W = max(s.width, nt.width)
    out = Image.new("RGBA", (W, s.height + gap + nt.height), (0, 0, 0, 0))
    out.alpha_composite(s, ((W - s.width) // 2, 0)); out.alpha_composite(nt, ((W - nt.width) // 2, s.height + gap))
    out.save(os.path.join(MARCAS, "logo-novo-marca.png"))

def banner():
    bg = original("android/app/src/main/res/drawable-nodpi/banner.png").getpixel((5, 5))
    W, H = 1280, 720
    sym = original("deploy/app/art/marcas/logo-novo-simbolo.png"); sym = sym.crop(sym.getbbox())
    cap = 80
    while True:   # the same share of the width as the original banner (about 78 %)
        nt = texto(cap); sh = cap * 1.9; sw = sym.width * sh / sym.height; gap = cap * 0.45
        if sw + gap + nt.width <= W * 0.78: break
        cap -= 1
    im = Image.new("RGBA", (W, H), bg)
    x = (W - (sw + gap + nt.width)) / 2
    im.alpha_composite(sym.resize((int(sw), int(sh)), Image.LANCZOS), (int(x), int((H - sh) / 2)))
    im.alpha_composite(nt, (int(x + sw + gap), int((H - nt.height) / 2)))
    im.resize((320, 180), Image.LANCZOS).save(os.path.join(RES, "drawable-nodpi", "banner.png"))

def icone():
    ic = original("android/app/src/main/res/mipmap-nodpi/ic_launcher.png").convert("RGB")
    # the white pill at the bottom (33..158 x 134..160 in the 192 px icon): "CLEAN LEGACY" in it
    x0, x1, y0, y1 = 33, 158, 134, 160
    grande = ic.resize((ic.width * 4, ic.height * 4), Image.LANCZOS)
    d = ImageDraw.Draw(grande)
    d.rounded_rectangle((x0 * 4 - 8, y0 * 4, x1 * 4 + 8, y1 * 4), radius=(y1 - y0) * 2, fill=(250, 250, 251))
    cor = ic.getpixel((3, 3))
    sz = 60
    while True:
        f = ImageFont.truetype(os.path.join(F, "Montserrat-Bold.ttf"), sz)
        bb = d.textbbox((0, 0), "CLEAN LEGACY", font=f)
        if bb[2] - bb[0] <= (x1 - x0) * 4 - 40 and bb[3] - bb[1] <= (y1 - y0) * 4 * 0.5: break
        sz -= 1
    tx = (x0 + x1) * 2 - (bb[2] - bb[0]) / 2 - bb[0]; ty = (y0 + y1) * 2 - (bb[3] - bb[1]) / 2 - bb[1]
    d.text((tx, ty), "CLEAN LEGACY", font=f, fill=cor)
    grande.resize(ic.size, Image.LANCZOS).save(os.path.join(RES, "mipmap-nodpi", "ic_launcher.png"))

def palavras():
    """The opening's words with the original logo (cleanabertura.c): "NUVIO" and "CLEAN LEGACY"."""
    for nome, txt, fonte in (("nuvio", "NUVIO", "Montserrat-Bold.ttf"), ("clean", "CLEAN LEGACY", "Montserrat-Regular.ttf")):
        f = ImageFont.truetype(os.path.join(F, fonte), 160)
        d = ImageDraw.Draw(Image.new("RGBA", (10, 10)))
        bb = d.textbbox((0, 0), txt, font=f)
        im = Image.new("RGBA", (bb[2] - bb[0] + 20, bb[3] - bb[1] + 20), (0, 0, 0, 0))
        ImageDraw.Draw(im).text((10 - bb[0], 10 - bb[1]), txt, font=f, fill=BRANCO)
        im.crop(im.getbbox()).save(os.path.join(MARCAS, "legado-palavra-%s.png" % nome))

if __name__ == "__main__":
    logos(); banner(); icone(); palavras()
    print("ok: legacy logos with CLEAN written")
