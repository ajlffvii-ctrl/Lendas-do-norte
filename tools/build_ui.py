#!/usr/bin/env python3
"""Desenho 2D do jogo (HUD e menus): monta o atlas das letras e mascaras (4 bits) e o dos icones (8 bits) em src/ui_data.c.

Letras: Jost (SIL OFL 1.1, assets/ui/Jost-OFL.txt), em tres corpos. Tudo e desenhado no dobro da tela do PS2 (640x448): no console
o filtro bilinear faz a media de 2x2 pontos, e no emulador com resolucao maior as letras continuam nitidas.
Cada letra ja leva a sombra macia dela (paleta 0: preto transparente -> letra branca); as mascaras usam a paleta 1 (so opacidade).
Icones: assets/ui/icones (feitos com os modelos do proprio jogo).

Uso: python3 tools/build_ui.py [previa.png]"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer
from scipy.ndimage import gaussian_filter

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UI = os.path.join(RAIZ, "assets/ui")
AW, AH = 256, 640                 # atlas das letras: 4 bits, 80 KB (10 paginas do GS)
IC = 48                           # lado de cada icone
SS = 8                            # letras e mascaras: desenhadas 8x maiores e reduzidas

MAIUSC = "ABCDEFGHIJKLMNOPQRSTUVWXYZÀÁÂÃÇÉÊÍÓÔÕÚÜ"
MINUSC = "abcdefghijklmnopqrstuvwxyzàáâãçéêíóôõúü"
NUMSIN = "0123456789.,:;!?-+/%()'\"&<>=[]*#°ºª·×‹›–—•"
# corpo (em pontos do atlas), peso, letras
FONTES = [("P", 23, 540, MAIUSC + MINUSC + NUMSIN), ("M", 28, 520, MAIUSC + MINUSC + NUMSIN), ("G", 38, 500, MAIUSC + "0123456789.,:!?-/'+")]
# letras fora do Latin-1 usam os codigos 128 a 159
EXTRA = {"‹": 128, "›": 129, "–": 130, "—": 131, "•": 132}
ICONES = ["poc_cura", "poc_vigor", "poc_magia", "arco_caca", "arco_longo", "flechas", "esp_ferro", "esp_aco", "machado", "maca",
          "esc_madeira", "esc_ferro", "tr_viajante", "tr_couro", "tr_malha", "tr_aco", "tr_cacador", "tr_linho", "tr_la", "capuz", "tr_azul", "tr_campo"]
CLARO = {"arco_caca": 1.35, "arco_longo": 1.35, "flechas": 1.1}      # escuros demais sobre o losango


def reduz(a, k):
    h, w = a.shape[0] // k, a.shape[1] // k
    return a[:h * k, :w * k].reshape(h, k, w, k).mean((1, 3))


# ---------------------------------------------------------------- letras
def letra(font, ch):
    """cobertura (0..1) da letra, com a origem da caneta e a linha de base em pontos inteiros do atlas"""
    M = 6                                            # folga em volta, em pontos do atlas
    x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")
    w, h = max(1, int(np.ceil(x1 / SS)) + 2 * M), int(np.ceil(-y0 / SS)) + int(np.ceil(max(y1, 0) / SS)) + 2 * M
    ox = -int(np.floor(min(x0, 0) / SS)) + M
    oy = int(np.ceil(-y0 / SS)) + M
    w += ox - M
    im = Image.new("L", (w * SS, h * SS), 0)
    ImageDraw.Draw(im).text((ox * SS, oy * SS), ch, font=font, fill=255, anchor="ls")
    return reduz(np.asarray(im, np.float32) / 255.0, SS), ox, oy


def sombra(c):
    """sombra macia, um ponto para baixo"""
    s = np.zeros_like(c); s[1:] = c[:-1]
    return np.clip(gaussian_filter(s, 1.25) * 1.15, 0, 1) * 0.70


# paleta 0: 0 = nada; 1 a 4 = so sombra; 5 a 15 = letra (cobertura crescente) por cima da sombra
SOMB = np.array([0.0, 0.15, 0.31, 0.47, 0.64])
COB = np.linspace(0.08, 1.0, 11)


def indices(c):
    s = sombra(c)
    q = np.abs(s[..., None] - SOMB).argmin(-1)
    k = np.abs(c[..., None] - COB).argmin(-1) + 5
    return np.where(c > 0.045, k, q).astype(np.uint8)


def paletas():
    p0 = [(0, 0)] + [(0, a) for a in SOMB[1:]]
    for c in COB:
        a = c + 0.60 * (1 - c)
        p0.append((c / a, a))
    p1 = [(1.0, i / 15.0) for i in range(16)]
    f = lambda P: [int(round(g * 128)) * 0x010101 | int(round(a * 128)) << 24 for g, a in P]
    return f(p0), f(p1)


def pares(arq, letras):
    """kerning (em milesimos do corpo) dos pares de letras, da tabela GPOS"""
    f = TTFont(arq)
    cmap = f.getBestCmap(); inv = {}
    for ch in letras:
        if ord(ch) in cmap:
            inv.setdefault(cmap[ord(ch)], []).append(ch)
    out = {}
    if "GPOS" not in f:
        return out
    t = f["GPOS"].table
    looks = sorted({i for r in t.FeatureList.FeatureRecord if r.FeatureTag == "kern" for i in r.Feature.LookupListIndex})
    for i in looks:
        for st in t.LookupList.Lookup[i].SubTable:
            if st.LookupType == 9:
                st = st.ExtSubTable
            if st.LookupType != 2:
                continue
            cov = st.Coverage.glyphs
            if st.Format == 1:
                for g, ps in zip(cov, st.PairSet):
                    for r in ps.PairValueRecord:
                        if g in inv and r.SecondGlyph in inv and r.Value1 is not None:
                            out.setdefault((g, r.SecondGlyph), getattr(r.Value1, "XAdvance", 0) or 0)
            else:
                c1, c2 = st.ClassDef1.classDefs, st.ClassDef2.classDefs
                for g in cov:
                    if g not in inv:
                        continue
                    rec = st.Class1Record[c1.get(g, 0)].Class2Record
                    for g2 in inv:
                        v = rec[c2.get(g2, 0)].Value1
                        if v is not None:
                            out.setdefault((g, g2), getattr(v, "XAdvance", 0) or 0)
    return {(a, b): v for (g, h), v in out.items() if abs(v) >= 12 for a in inv[g] for b in inv[h]}


# ---------------------------------------------------------------- mascaras (mesma escala: 1 = um ponto de 1280x896)
def desenha(w, h, f, k=SS):
    im = Image.new("L", (w * k, h * k), 0)
    f(ImageDraw.Draw(im), k)
    return reduz(np.asarray(im, np.float32) / 255.0, k)


def traco(d, k, pts, w, fecha=False):
    P = [(x * k, y * k) for x, y in pts]
    if fecha:
        P = P + [P[0]]
    d.line(P, fill=255, width=int(round(w * k)))
    r = w * k / 2
    for x, y in P:
        d.ellipse((x - r, y - r, x + r, y + r), fill=255)


def anel(cx, cy, r, w):
    def f(d, k):
        d.ellipse([(cx - r - w / 2) * k, (cy - r - w / 2) * k, (cx + r + w / 2) * k, (cy + r + w / 2) * k], fill=255)
        d.ellipse([(cx - r + w / 2) * k, (cy - r + w / 2) * k, (cx + r - w / 2) * k, (cy + r - w / 2) * k], fill=0)
    return f


def mascaras():
    e = 0.90                                         # simbolos dos botoes
    cruz = [(-4.4, -13), (4.4, -13), (4.4, -4.4), (13, -4.4), (13, 4.4), (4.4, 4.4), (4.4, 13), (-4.4, 13), (-4.4, 4.4), (-13, 4.4), (-13, -4.4), (-4.4, -4.4)]
    cz = [(16 + x, 16 + y) for x, y in cruz]
    S = lambda P: [(11 + x * e, 11 + y * e) for x, y in P]
    M = {}
    M["CHEIO"] = np.ones((8, 8))
    M["LINHA"] = np.tile(np.array([0, 0, 1, 1, 0, 0.0])[:, None], (1, 8))      # traco de 2 pontos: o centro fica entre duas linhas
    M["DISCO"] = desenha(32, 32, lambda d, k: d.ellipse([2 * k, 2 * k, 30 * k, 30 * k], fill=255))
    M["ANEL"] = desenha(32, 32, anel(16, 16, 12.6, 1.5))
    M["B_X"] = desenha(22, 22, lambda d, k: (traco(d, k, S([(-6, -6), (6, 6)]), 2.6), traco(d, k, S([(6, -6), (-6, 6)]), 2.6)))
    M["B_O"] = desenha(22, 22, anel(11, 11, 6.6, 2.6))
    M["B_T"] = desenha(22, 22, lambda d, k: traco(d, k, S([(0, -7.5), (7, 5), (-7, 5)]), 2.6, True))
    M["B_Q"] = desenha(22, 22, lambda d, k: traco(d, k, S([(-6, -6), (6, -6), (6, 6), (-6, 6)]), 2.6, True))
    M["CRUZ"] = desenha(32, 32, lambda d, k: d.polygon([(x * k, y * k) for x, y in cz], fill=255))
    M["CRUZ_T"] = desenha(32, 32, lambda d, k: traco(d, k, cz, 1.6, True))
    M["PILULA"] = desenha(30, 30, lambda d, k: d.rounded_rectangle([2 * k, 2 * k, 28 * k, 28 * k], 7 * k, fill=255))
    M["PILULA_T"] = desenha(30, 30, lambda d, k: d.rounded_rectangle([2 * k, 2 * k, 28 * k, 28 * k], 7 * k, outline=255, width=int(1.7 * k)))
    M["LOSANGO"] = desenha(28, 28, lambda d, k: d.polygon([(14 * k, 2 * k), (26 * k, 14 * k), (14 * k, 26 * k), (2 * k, 14 * k)], fill=255))
    M["CERTO"] = desenha(28, 24, lambda d, k: traco(d, k, [(5, 12), (11, 19), (23, 5)], 3.0))
    # um quarto: anel do nivel (raio 52, traco 5) e o emblema (estrela de quatro pontas, outra girada e o anel), centro em (2, 2)
    M["ANEL_G"] = desenha(60, 60, anel(2, 2, 52, 5))[:, :]
    ang = np.radians(45); c, s = np.cos(ang), np.sin(ang)

    def estrela():
        P1 = [(0, -46), (6, -6), (46, 0), (6, 6), (0, 46), (-6, 6), (-46, 0), (-6, -6)]
        P2 = [(0, -24), (4, -4), (24, 0), (4, 4), (0, 24), (-4, 4), (-24, 0), (-4, -4)]
        P2 = [(x * c - y * s, x * s + y * c) for x, y in P2]
        g = lambda P: desenha(50, 50, lambda d, k: d.polygon([((2 + x) * k, (2 + y) * k) for x, y in P], fill=255))
        o = np.zeros((50, 50))
        for a, m in ((0.55, desenha(50, 50, anel(2, 2, 34, 2.2))), (0.45, g(P2)), (0.92, g(P1))):
            o = o + a * m * (1 - o)
        return o
    M["ESTRELA"] = estrela()
    y, x = np.mgrid[0:34, 0:34]
    r = np.clip(np.hypot(x - 1, y - 1) / 31.0, 0, 1)
    M["SOMBRA"] = (1 - r) ** 2 * (1 + 2 * r)                  # disco macio: um quarto, centro em (1, 1)
    return M


# ---------------------------------------------------------------- encaixe
class Encaixe:
    def __init__(s, w, h):
        s.w, s.h, s.sky = w, h, [(0, 0, w)]

    def poe(s, w, h):
        melhor = None
        for i in range(len(s.sky)):
            x = s.sky[i][0]
            if x + w > s.w:
                break
            y, falta, k = 0, w, i
            while falta > 0:
                y = max(y, s.sky[k][1]); falta -= s.sky[k][2]; k += 1
            if y + h <= s.h and (melhor is None or (y + h, x) < melhor[0]):
                melhor = ((y + h, x), x, y)
        if melhor is None:
            raise SystemExit("nao coube no atlas")
        _, x, y = melhor
        novo = []
        for a, b, l in s.sky:
            if a + l <= x or a >= x + w:
                novo.append((a, b, l)); continue
            if a < x:
                novo.append((a, b, x - a))
            if a + l > x + w:
                novo.append((x + w, b, a + l - x - w))
        novo.append((x, y + h, w)); novo.sort()
        s.sky = novo
        return x, y


def apara(a, lim):
    ys, xs = np.where(a > lim)
    return (ys.min(), ys.max() + 1, xs.min(), xs.max() + 1) if len(ys) else (0, 1, 0, 1)


def atlas_letras():
    img = np.zeros((AH, AW), np.uint8); enc = Encaixe(AW, AH)
    masc, fontes = {}, []
    M = mascaras()
    for nome, m in sorted(M.items(), key=lambda t: -t[1].shape[0]):
        h, w = m.shape
        x, y = enc.poe(w + 1, h + 1)
        img[y:y + h, x:x + w] = np.clip(np.round(m * 15), 0, 15)
        masc[nome] = (x, y, w, h)
    for nome, corpo, peso, letras in FONTES:
        tmp = "/tmp/_jost_%d.ttf" % peso
        instancer.instantiateVariableFont(TTFont(os.path.join(UI, "Jost-wght.ttf")), {"wght": peso}).save(tmp)
        font = ImageFont.truetype(tmp, corpo * SS, layout_engine=ImageFont.Layout.BASIC)
        G = {}
        for ch in letras:
            c, ox, oy = letra(font, ch)
            k = indices(c)
            y0, y1, x0, x1 = apara(k, 0)
            G[ch] = (k[y0:y1, x0:x1], x0 - ox, y0 - oy, font.getlength(ch) / SS)
        for ch in sorted(G, key=lambda c: (-G[c][0].shape[0], -G[c][0].shape[1])):
            k, ox, oy, adv = G[ch]
            h, w = k.shape
            x, y = enc.poe(w + 1, h + 1)
            img[y:y + h, x:x + w] = k
            G[ch] = (x, y, w, h, ox, oy, adv)
        fontes.append((nome, corpo, letras, G, pares(tmp, letras)))
        print(nome, len(letras), "letras; altura usada", max(b for _, b, _ in enc.sky), "pares", len(fontes[-1][4]))
        os.remove(tmp)
    return img, masc, fontes


def codigo(ch):
    return EXTRA.get(ch) or ord(ch)


# ---------------------------------------------------------------- icones
def kmeans(X, k, it=24, seed=3):
    rng = np.random.default_rng(seed)
    C = X[rng.choice(len(X), k, replace=False)].astype(np.float32)
    for _ in range(it):
        d = np.empty(len(X), np.int32)
        for i in range(0, len(X), 8192):
            B = X[i:i + 8192]
            d[i:i + 8192] = ((B ** 2).sum(1)[:, None] - 2 * B @ C.T + (C ** 2).sum(1)[None]).argmin(1)
        n = np.bincount(d, minlength=k)
        S = np.stack([np.bincount(d, X[:, j], k) for j in range(X.shape[1])], 1)
        cheio = n > 0
        C[cheio] = (S[cheio] / n[cheio, None]).astype(np.float32)
        if (~cheio).any():
            C[~cheio] = X[rng.choice(len(X), int((~cheio).sum()))]
    return C, d


def atlas_icones():
    img = np.zeros((256, 256, 4), np.float32); pos = {}
    for i, n in enumerate(ICONES):
        a = np.asarray(Image.open(os.path.join(UI, "icones", n + ".png")).convert("RGBA"), np.float32) / 255.0
        a[..., :3] = np.clip(a[..., :3] * CLARO.get(n, 1.0), 0, 1)
        p = a.copy(); p[..., :3] *= a[..., 3:]
        r = np.stack([np.asarray(Image.fromarray(p[..., c]).resize((IC, IC), Image.LANCZOS)) for c in range(4)], -1)
        r = np.clip(r, 0, 1)
        r[..., :3] = np.clip(r[..., :3] / np.maximum(r[..., 3:], 1e-3), 0, 1)
        x, y = (i % 5) * (IC + 3) + 1, (i // 5) * (IC + 3) + 1
        img[y:y + IC, x:x + IC] = r
        pos[n] = (x, y)
    A = img[..., 3]
    vis = A > 0.03
    X = np.c_[img[vis][:, :3] * 255 * np.sqrt(img[vis][:, 3:]), img[vis][:, 3:] * 200]       # cor pesa menos onde e transparente
    C, d = kmeans(X, 255)
    a = np.clip(C[:, 3] / 200, 0.01, 1); rgb = np.clip(C[:, :3] / np.sqrt(a)[:, None], 0, 255)
    idx = np.zeros((256, 256), np.uint8); idx[vis] = d + 1
    pal = np.zeros((256, 4)); pal[1:, :3] = rgb; pal[1:, 3] = np.round(a * 128)
    return idx, np.round(pal).astype(int), pos


def carr(nome, tipo, v, por=32, fmt="%d", alinha=False):
    v = [fmt % x for x in np.asarray(v).ravel()]
    return "const %s %s[%d]%s = {\n%s\n};" % (tipo, nome, len(v), " __attribute__((aligned(64)))" if alinha else "",
                                             ",\n".join(",".join(v[i:i + por]) for i in range(0, len(v), por)))


def main():
    img, masc, fontes = atlas_letras()
    p0, p1 = paletas()
    idx, pal, pos = atlas_icones()
    clut = lambda p: [p[(k & ~0x18) | ((k & 0x08) << 1) | ((k & 0x10) >> 1)] for k in range(256)]      # ordem do GS (a troca e a propria inversa)
    cor = [int(r) | int(g) << 8 | int(b) << 16 | int(a) << 24 for r, g, b, a in pal]
    cz = []
    for r, g, b, a in pal:
        l = int(min(255, 0.30 * r + 0.59 * g + 0.11 * b))
        cz.append(l | l << 8 | l << 16 | int(a) << 24)
    out = ["/* GERADO por tools/build_ui.py. Nao editar a mao.",
           "   Letras: Jost, Copyright 2020 The Jost Project Authors (SIL Open Font License 1.1, assets/ui/Jost-OFL.txt).",
           "   Icones: feitos com os modelos do jogo (assets/ui/icones). */", '#include "ui_data.h"', ""]
    pk = (img[:, 0::2] | (img[:, 1::2] << 4)).astype(np.uint8)              # PSMT4: o ponto da esquerda nos 4 bits de baixo
    out += [carr("ui_letras_img", "unsigned char", pk, 64, alinha=True), carr("ui_letras_pal", "unsigned int", p0 + p1, 8, "0x%08x", True),
            carr("ui_icones_img", "unsigned char", idx, 64, alinha=True), carr("ui_icones_pal", "unsigned int", clut(cor) + clut(cz), 8, "0x%08x", True)]
    ordem = list(masc)
    out.append("const UiMasc ui_masc[UM_TOTAL] = { %s };" % ", ".join("{ %d, %d, %d, %d }" % masc[n] for n in ordem))
    out.append("const UiMasc ui_icone[IC_TOTAL] = { %s };" % ", ".join("{ %d, %d, %d, %d }" % (pos[n] + (IC, IC)) for n in ICONES))
    nomes = []
    for nome, corpo, letras, G, kern in fontes:
        ls = sorted(letras, key=codigo)
        ind = [0] * 256
        for i, ch in enumerate(ls):
            ind[codigo(ch)] = i + 1
        g = ["{ 0, 0, 0, 0, 0, 0, %d }" % round(corpo * 0.26 * 16)] + ["{ %d, %d, %d, %d, %d, %d, %d }" % (G[c][:6] + (round(G[c][6] * 16),)) for c in ls]
        out.append("static const UiLetra letras_%s[%d] = {\n%s\n};" % (nome, len(g), ",\n".join(", ".join(g[i:i + 6]) for i in range(0, len(g), 6))))
        out.append("static " + carr("indice_" + nome, "unsigned char", ind))
        kk = sorted((codigo(a) << 8 | codigo(b), round(v * corpo * 16 / 1000)) for (a, b), v in kern.items() if round(v * corpo * 16 / 1000))
        out.append("static const UiPar pares_%s[%d] = {\n%s\n};" % (nome, len(kk), ",\n".join(", ".join("{ %d, %d }" % p for p in kk[i:i + 12]) for i in range(0, len(kk), 12))))
        nomes.append("{ %d.0f, letras_%s, indice_%s, pares_%s, %d }" % (corpo, nome, nome, nome, len(kk)))
    out.append("const UiFonte ui_fonte[UF_TOTAL] = {\n    %s\n};" % ",\n    ".join(nomes))
    open(os.path.join(RAIZ, "src/ui_data.c"), "w").write("\n".join(out) + "\n")
    h = """/* GERADO por tools/build_ui.py. Atlas do HUD e dos menus (ver ui.h) */
#ifndef UI_DATA_H
#define UI_DATA_H

#define UI_LW %d      /* atlas das letras e mascaras: 4 bits por ponto */
#define UI_LH %d
#define UI_IW 256      /* atlas dos icones: 8 bits por ponto */
#define UI_IH 256

typedef struct { unsigned short u, v, w, h; } UiMasc;
typedef struct { unsigned short u, v; unsigned char w, h; signed char ox, oy; unsigned short adv; } UiLetra;      /* adv em 1/16 de ponto */
typedef struct { unsigned short par; short v; } UiPar;                                                            /* idem */
typedef struct { float corpo; const UiLetra *l; const unsigned char *ind; const UiPar *par; int npar; } UiFonte;

enum { UF_P, UF_M, UF_G, UF_TOTAL };
enum { %s, UM_TOTAL };
enum { %s, IC_TOTAL };

extern const unsigned char ui_letras_img[UI_LW * UI_LH / 2], ui_icones_img[UI_IW * UI_IH];
extern const unsigned int ui_letras_pal[32], ui_icones_pal[512];      /* letras: com sombra, so opacidade; icones: cor, cinza (na ordem do GS) */
extern const UiMasc ui_masc[UM_TOTAL], ui_icone[IC_TOTAL];
extern const UiFonte ui_fonte[UF_TOTAL];

#endif
""" % (AW, AH, ", ".join("UM_" + n for n in ordem), ", ".join("IC_" + n.upper() for n in ICONES))
    open(os.path.join(RAIZ, "src/ui_data.h"), "w").write(h)
    if len(sys.argv) > 1:
        P = [np.array([x & 255, x >> 8 & 255, x >> 16 & 255, x >> 24]) for x in p0]
        pa = np.array([p[3] / 128 for p in P]); pc = np.array([p[0] / 128 for p in P])
        bg = 0.45
        v = pc[img] * pa[img] + bg * (1 - pa[img])
        A = Image.fromarray(np.uint8(np.clip(v, 0, 1) * 255)).convert("RGB")
        B = pal[idx]; al = B[..., 3:] / 128.0
        B = Image.fromarray(np.uint8(np.clip(B[..., :3] * al + 60 * (1 - al), 0, 255)))
        S = Image.new("RGB", (AW + 266, AH), (40, 40, 40)); S.paste(A, (0, 0)); S.paste(B, (AW + 10, 0)); S.save(sys.argv[1])


if __name__ == "__main__":
    main()
