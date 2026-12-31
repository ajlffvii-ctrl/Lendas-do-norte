"""Construcoes e objetos do mapa novo (geometria propria, com o kit de build_casas.py): cabana de toras com varanda, celeiro e casa da
fazenda, cercas de estacas, carro de boi, poco de degraus, ponte, fardos, toras da praia, o que e das vilas (cabana pequena, casa da praia,
horta, barco, redes, lenha, palheiro, moinho de vento, cais) e o castelo em modulos. Grava src/lugar_data.c.

uso: python3 tools/build_lugares.py [pasta das previas] [so,estes,modelos] [--tabua] [--claro] [--saida=arquivo.c]
  --tabua: telhados de taubilha na fazenda (o normal e colmo); --claro: castelo de pedra clara com telhados vermelhos (o normal e o cinza)
"""
import os
import re
import sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build_props as bp                                                                                  # noqa: E402
import build_casas as bc                                                                                  # noqa: E402
from build_casas import (V, unit, M, MAT, CUT, LIGHT, DARK, GRAIN, WU, IRON, beam, flat_box, stone, log_wall, window, door, lantern,  # noqa: E402
                         roof_shingle, soffit, curve, prof_y, chimney, foundation, steps, stone_wall, _quadwall, _farroof, _fbox, _fwin, tufts, woodpile)

TX = bp.TX


def plank_wall(*a, **k): bc.plank_wall(*a, **k, sombra=False)         # as mata-juntas cobrem os cantos das tabuas: com sombra a parede toda ficava escura


MAT["palha"] = (TX["TX_TRIGO"], V(118, 112, 104))            # colmo: os talos da folha do trigo
MAT["fundo"] = (TX["TX_DIRT"], V(150, 122, 72))              # por baixo do colmo
MAT["rocha"] = (TX["TX_ROCK"], V(150, 148, 142))
MAT["folhagem"] = (TX["TX_BUSHLEAF"], V(150, 150, 140))
CUT |= {"palha", "folhagem"}
PALHA = (.78, .74, .92)                                       # colmo velho, pardo
GASTA, GASTA2 = (1.42, 1.66, 2.10), (1.75, 2.25, 2.90)       # madeira clara e gasta pelo tempo: tabuas e vigas (a faixa das vigas e mais escura)
X, Y, Z = V(1, 0, 0), V(0, 1, 0), V(0, 0, 1)
FRENTE = np.array([[0, 0, -1.0], [0, 1.0, 0], [1.0, 0, 0]])  # a frente do modelo (+x) vira +z


# ---------------------------------------------------------------- telhados
def colmo(m, prof, x0, x1, side, tint=(1, 1, 1), th=0.30, near=True, rows=5):
    """telhado de palha: camada grossa e lisa, com a beira em franja"""
    ts = np.linspace(0, 1, (rows if near else 2) + 1); pts = [V(prof(t)) for t in ts]; nx = 7 if near else 1
    nrm = []
    for i in range(len(pts)):
        a, b = pts[max(i - 1, 0)], pts[min(i + 1, len(pts) - 1)]; t = unit(b - a); n = V(-t[1], t[0]); nrm.append(n if n[1] > 0 else -n)
    P = lambda x, i, k: V(x, pts[i][1] + nrm[i][1] * k, (pts[i][0] + nrm[i][0] * k) * side)

    def q4(a, b, c, d, uv, mat, tn, **kw):
        if side < 0: a, b, c, d = b, a, d, c; uv = [uv[1], uv[0], uv[3], uv[2]]
        m.quad(a, b, c, d, *uv, mat, tn, **kw)
    for i in range(len(pts) - 1):
        for j in range(nx):
            xa, xb = x0 + (x1 - x0) * j / nx, x0 + (x1 - x0) * (j + 1) / nx; k = m.r.uniform(0.92, 1.07) * V(tint)
            q4(P(xa, i, th), P(xb, i, th), P(xb, i + 1, th), P(xa, i + 1, th), [(xa * .5, i * .9), (xb * .5, i * .9), (xb * .5, i * .9 + .9), (xa * .5, i * .9 + .9)], "fundo", k * 0.86)
            if near:                                  # feixes por cima, cada fileira cobrindo a de baixo
                f = 0.05 + 0.03 * m.r.rand(); u = m.r.randint(8) / 8.0; tn = k * m.r.uniform(0.84, 1.14); e = m.r.uniform(0.75, 1.5)
                lo, hi = P(xa, i, th + f + 0.03), P(xb, i, th + f + 0.03); d = (V(0, -0.20, 0.11 * side) if i == 0 else V(0, -0.15, 0.10 * side)) * e
                q4(lo + d, hi + d, P(xb, i + 1, th + 0.02), P(xa, i + 1, th + 0.02), [(u, .98), (u + 1, .98), (u + 1, .42), (u, .42)], "palha", [tn * .66, tn * .66, tn * 1.04, tn * 1.04])
    # testeira e lados
    a, b = P(x0, 0, 0), P(x1, 0, 0); c, d = P(x1, 0, th), P(x0, 0, th)
    q4(a, b, c, d, [(x0 * .5, 0), (x1 * .5, 0), (x1 * .5, .2), (x0 * .5, .2)], "fundo", V(tint) * 0.62)
    for x, s in ((x0, -1), (x1, 1)):
        for i in range(len(pts) - 1):
            q = [P(x, i, 0), P(x, i + 1, 0), P(x, i + 1, th), P(x, i, th)]
            if (s > 0) == (side > 0): q = q[::-1]
            m.quad(*q, (0, 0), (.4, 0), (.4, .2), (0, .2), "fundo", V(tint) * 0.74)


def cumeeira(m, prof, OX, th, tint, near):
    y = prof(1.0)[1] + th
    for side in (1, -1):
        for j in range(5 if near else 1):
            n = 5 if near else 1; xa, xb = -OX - .06 + (2 * OX + .12) * j / n, -OX - .06 + (2 * OX + .12) * (j + 1) / n
            a = [V(xa, y - .20, side * .42), V(xb, y - .20, side * .42), V(xb, y + .13, 0), V(xa, y + .13, 0)]; uv = [(xa * .7, .95), (xb * .7, .95), (xb * .7, .62), (xa * .7, .62)]
            if side < 0: a = [a[1], a[0], a[3], a[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
            m.quad(*a, *uv, "fundo", V(tint) * 0.80)
            if near: m.quad(*[p + V(0, .02, 0) for p in a], *uv, "palha", V(tint) * 1.02)


def telhado(m, tipo, prof, OX, HZ, HX, trim, soft, near=True, tint=(1, 1, 1), sag=0.06, rafters=7, rows=0.36):
    if tipo == "palha":
        for s in (1, -1):
            colmo(m, prof, -OX, OX, s, tint, near=near)
            if near:
                soffit(m, prof, -OX, OX, s, soft, sag=0, nu=2, nv=3, drop=0.03)
                a, b = prof(0.03), prof(0.62)
                for i in range(rafters):
                    x = -HX + .1 + (2 * HX - .2) * i / (rafters - 1); beam(m, (x, b[1] - .09, s * b[0]), (x, a[1] - .09, s * a[0]), .10, .12, tint=V(trim) * .8, caps=(0, 1), faces="sSU", seg=1)
        cumeeira(m, prof, OX, 0.30, tint, near)
    elif near:
        roof_shingle(m, prof, OX, HZ, trim, soft, HX=HX, heads=(0, 0), moss=0.35, sag=sag, nb=2, rows_space=rows, rafters=rafters, tint=tint)
    else:
        _farroof(m, prof, OX, 2, tint, heads=(0, 0), trim=trim); a, b = prof(0.0), prof(1.0)
        for s in (1, -1): q = [V(-OX + .05, a[1] - .06, a[0] * s), V(OX - .05, a[1] - .06, a[0] * s), V(OX - .05, b[1] - .08, 0), V(-OX + .05, b[1] - .08, 0)]; m.quad(*(q if s > 0 else [q[1], q[0], q[3], q[2]]), (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(44, 40, 36), cast=False)      # fundo: sem frestas de ceu entre as fileiras


def tira(m, a, b, w, out, tint, mat="wood", v0=.34):
    """uma tabua de longe: uma face so, de a ate b, largura w, virada para out"""
    a, b, o = V(a), V(b), unit(out); f = unit(b - a); s = np.cross(o, f) * w / 2; L = np.linalg.norm(b - a) * WU; q = [a - s, b - s, b + s, a + s]; uv = [(0, v0), (L, v0), (L, v0 + w * WU), (0, v0 + w * WU)]
    if np.cross(q[1] - q[0], q[2] - q[0]) @ o < 0: q = q[::-1]; uv = uv[::-1]
    m.quad(*q, *uv, mat, tint, cast=False)


def moldura(m, c, d, out, w, h, tint, larg=.11, lados="cbed"):
    """moldura de longe em volta de uma janela ou porta (c = meio): cima, baixo e os lados"""
    c, d, o = V(c) + unit(out) * .02, unit(d), unit(out)
    for l in lados:
        s = 1 if l in "cd" else -1
        if l in "cb": tira(m, c - d * (w / 2 + larg) + Y * s * (h + larg) / 2, c + d * (w / 2 + larg) + Y * s * (h + larg) / 2, larg, o, tint, v0=.02)
        else: tira(m, c + d * s * (w + larg) / 2 - Y * h / 2, c + d * s * (w + larg) / 2 + Y * h / 2, larg, o, tint, v0=.02)


def vidro(m, c, d, out, w, h, mold=None, lados="cb"):
    """janela de longe: o vidro e a moldura"""
    if mold is not None: moldura(m, c, d, out, w, h, mold, lados=lados)
    c, d, o = V(c), unit(d), unit(out); q = [c - d * w / 2 - Y * h / 2, c + d * w / 2 - Y * h / 2, c + d * w / 2 + Y * h / 2, c - d * w / 2 + Y * h / 2]
    if np.cross(q[1] - q[0], q[2] - q[0]) @ o < 0: q = q[::-1]
    m.quad(*q, (.1, .35), (.1 + w * WU, .35), (.1 + w * WU, .35 + h * .1), (.1, .35 + h * .1), "wood", V(.34, .50, .86), cast=False)       # na folha da madeira: o acerto de cor com o modelo de perto nao mexe so nela


def vira(m):
    m.chim = [tuple(m.xf(V(c))) for c in m.chim]
    return m


# ---------------------------------------------------------------- cabana de toras com varanda
def cabana(near=True, seed=71, tone=(1.36, 1.68, 2.30), trim=(1.62, 1.62, 1.60)):
    # toras prateadas pelo tempo, portas e venezianas pardas
    m = M(seed); m.musgo = .45; m.X = (FRENTE, V(0, 0, 0))
    HX, HZ, Y0, p, n = 2.95, 2.55, 0.82, 0.27, 9; YT = Y0 + n * p; XR, ZR = 1.35, 0.15               # recuo da varanda
    prof = curve(HZ + 0.78, YT - 0.22, 2.05, 0.92); roof = prof_y(prof); OX = HX + 0.62
    if not near:
        _fbox(m, (0, Y0 / 2 - .2, 0), (HX + .05, Y0 / 2 + .2, HZ + .05), "stone", V(1, 1, 1))
        for A, B, o in (((HX, ZR), (HX, HZ), (1, 0)), ((XR, -HZ), (XR, ZR), (1, 0)), ((XR, ZR), (HX, ZR), (0, -1)), ((-HX, HZ), (-HX, -HZ), (-1, 0)), ((HX, HZ), (-HX, HZ), (0, 1)), ((-HX, -HZ), (XR, -HZ), (0, -1))):
            _quadwall(m, A, B, o, Y0, YT + .1, 3, None, tone)
        for x in (HX, -HX):
            t = [V(x, YT, HZ), V(x, YT, -HZ), V(x, roof(0), 0)]; m.tri(t if x > 0 else [t[1], t[0], t[2]], [(0, 0.005), (0, 0.305), (roof(0) * WU, .16)], "wood", V(tone) * .95)
        for z in (-HZ + .1, ZR): beam(m, (HX - .1, Y0, z), (HX - .1, YT + .1, z), .15, .15, tint=trim, caps=(0, 0), seg=1)
        m.quad(V(XR + .06, Y0, -.32), V(XR + .06, Y0, -1.28), V(XR + .06, Y0 + 2, -1.28), V(XR + .06, Y0 + 2, -.32), (0, .33), (0, .6), (.9, .6), (.9, .33), "wood", V(1.1, .98, .86))
        vidro(m, (HX + .06, 2.17, 1.35), (0, 0, 1), (1, 0, 0), .84, .84, V(1.22, 1.00, .80)); [tira(m, (HX + .08, 1.70, z), (HX + .08, 2.64, z), .36, (1, 0, 0), V(1.25, 1.10, .92), v0=.02) for z in (.73, 1.97)]
        for sz in (1, -1): vidro(m, (-1.0, 2.17, sz * (HZ + .05)), (1, 0, 0), (0, 0, sz), .84, .84, V(1.22, 1.00, .80)); [tira(m, (-1.0 + e, 1.70, sz * (HZ + .07)), (-1.0 + e, 2.64, sz * (HZ + .07)), .36, (0, 0, sz), V(1.25, 1.10, .92), v0=.02) for e in (-.62, .62)]
        telhado(m, "tabua", prof, OX, HZ, HX, trim, trim, False, (1.16, 1.16, 1.18))
        flat_box(m, (-.9, roof(1.45) + .75, -1.45), (X, Y, Z), (.42, 1.15, .42), None, "xXzZy", "stone", .55, V(1, 1, 1))
        for k in range(2): _fbox(m, (HX + .55 + .34 * k, .32 - .26 * k, -1.0), (.2, .22 - .1 * k, .8), "wood", V(trim) * .9, "xzZy")
        return vira(m)
    foundation(m, HX, HZ, Y0, step=0.70)
    m.quad(V(XR, Y0 - .02, ZR), V(HX + .1, Y0 - .02, ZR), V(HX + .1, Y0 - .02, -HZ - .05), V(XR, Y0 - .02, -HZ - .05), (0, 0), (1, 0), (1, 1), (0, 1), "wood", V(.5, .5, .5))
    for i in range(6):                                 # assoalho da varanda
        z0 = -HZ - .06 + (ZR + HZ + .06) * i / 6; z1 = z0 + (ZR + HZ + .06) / 6 - .015
        beam(m, (XR - .02, Y0 + .02, (z0 + z1) / 2), (HX + .20, Y0 + .02, (z0 + z1) / 2), z1 - z0, .07, strip=LIGHT, tint=V(1.15, 1.25, 1.4) * m.r.uniform(.88, 1.1), caps=(0, 1), seg=2, faces="usS")
    for k in range(3):                                 # tres degraus de tabua
        y = Y0 * (3 - k) / 4.0 - .02; x = HX + .30 + .30 * k
        beam(m, (x, y, -1.85), (x, y, -.22), .32, .07, strip=LIGHT, tint=V(1.15, 1.22, 1.35) * m.r.uniform(.92, 1.08), caps=(1, 1), seg=2)
    for z in (-1.80, -.27): beam(m, (HX + .06, Y0 - .10, z), (HX + 1.15, -.10, z), .08, .24, tint=V(trim) * .8, caps=(0, 1), seg=1)
    w = 1.35                                           # paredes
    log_wall(m, (HX, ZR), (HX, HZ), (1, 0), Y0, n, p, [(w - .50 - ZR, w + .50 - ZR, 1.72, 2.62)], ext=.16, tint=tone, seg=1.5)
    log_wall(m, (XR, -HZ), (XR, ZR), (1, 0), Y0, n, p, [(HZ - 1.30, HZ - .30, 0, Y0 + 2.02), (HZ - 2.22, HZ - 1.62, 1.75, 2.45)], ext=0, tint=tone, seg=1.4)
    log_wall(m, (XR, ZR), (HX, ZR), (0, -1), Y0, n, p, (), ext=.14, tint=tone, half=-p / 2, seg=1.6)
    log_wall(m, (-HX, -HZ), (-HX, HZ), (-1, 0), Y0, n, p, [(HZ - .46, HZ + .46, 1.75, 2.6)], tint=tone, seg=2.6)
    log_wall(m, (HX, HZ), (-HX, HZ), (0, 1), Y0, n + 1, p, [(HX + .5, HX + 1.5, 1.72, 2.62)], tint=tone, half=-p / 2, seg=2.4)
    log_wall(m, (-HX, -HZ), (XR, -HZ), (0, -1), Y0, n + 1, p, [(1.6, 2.6, 1.72, 2.62)], tint=tone, half=-p / 2, seg=2.4)
    for sx in (1, -1):                                 # oitoes
        A, B = ((HX, HZ), (HX, -HZ)) if sx > 0 else ((-HX, -HZ), (-HX, HZ)); zz = (lambda s: HZ - s) if sx > 0 else (lambda s: -HZ + s); y0 = YT + .02
        plank_wall(m, A, B, (sx, 0), y0, lambda s: max(y0, roof(zz(s)) - .01), .27, (), V(tone) * V(1.02, .98, .94), nv=1.6, apex=HZ, off=.02)
        beam(m, (sx * (HX + .03), y0 - .03, HZ + .1), (sx * (HX + .03), y0 - .03, -HZ - .1), .20, .20, tint=trim)
    beam(m, (XR, YT + .02, -HZ + .02), (HX + .1, YT + .02, -HZ + .02), .16, .18, tint=trim, seg=1)
    m.quad(V(XR, YT - .06, -HZ), V(HX, YT - .06, -HZ), V(HX, YT - .06, ZR), V(XR, YT - .06, ZR), (0, .005), (.7, .005), (.7, .3), (0, .3), "wood", V(.52, .50, .48), nu=2, nv=2)     # forro da varanda
    for z in (-HZ + .10, -.02): beam(m, (HX - .02, Y0 + .02, z), (HX - .02, YT - .06, z), .16, .16, tint=V(2.05, 2.10, 2.00), caps=(0, 0), seg=2)
    door(m, (XR, Y0, -.80), (0, 0, -1), (1, 0, 0), .94, 1.96, trim, leaf=(1.5, 1.3, 1.1), dep=.14, crown=False, jw=.16)
    window(m, (XR, 2.10, -1.92), (0, 0, -1), (1, 0, 0), .52, .62, trim, (2, 2), None, depth=.12)
    st = V(1.25, 1.10, .92)
    window(m, (HX, 2.17, w), (0, 0, -1), (1, 0, 0), .84, .84, trim, (3, 3), (.10, .10), st=st, depth=.15)
    window(m, (-1.0, 2.17, HZ), (1, 0, 0), (0, 0, 1), .84, .84, trim, (3, 3), (.10, .16), st=st, depth=.15)
    window(m, (-.85, 2.17, -HZ), (-1, 0, 0), (0, 0, -1), .84, .84, trim, (3, 3), (.12, .10), st=st, depth=.15)
    window(m, (-HX, 2.17, 0), (0, 0, 1), (-1, 0, 0), .76, .78, trim, (2, 3), (.12, .12), st=st, depth=.15)
    telhado(m, "tabua", prof, OX, HZ, HX, trim, V(tone) * .8, True, (1.20, 1.20, 1.22), rafters=7)
    chimney(m, -.9, -1.45, roof(1.45) - .35, roof(0) + .95, w=.92, tiers=5)
    lantern(m, (HX + .13, YT + .78, 0), (1, 0, 0), arm=.30, s=1.1)
    return vira(m)


# ---------------------------------------------------------------- fazenda
def folha_x(m, c, d, out, w, h, tint, trim):
    """folha de porta de celeiro: tabuas e a moldura com o X"""
    c, d, o = V(c), unit(d), unit(out); P = lambda x, y, z: c + d * x + Y * y + o * z; n = max(3, int(round(w / .24)))
    for i in range(n):
        a, b = -w / 2 + w * i / n, -w / 2 + w * (i + 1) / n; u = m.r.rand()
        m.quad(P(a, 0, .05), P(b, 0, .05), P(b, h, .05), P(a, h, .05), (u, LIGHT[0]), (u, LIGHT[1]), (u + h * WU, LIGHT[1]), (u + h * WU, LIGHT[0]), "wood", V(tint) * m.r.uniform(.84, 1.12), nv=2)
    e = .09
    for a, b in (((-w / 2 + .09, .10), (w / 2 - .09, .10)), ((-w / 2 + .09, h - .10), (w / 2 - .09, h - .10)), ((-w / 2 + .09, .02), (-w / 2 + .09, h - .02)), ((w / 2 - .09, .02), (w / 2 - .09, h - .02)),
                 ((-w / 2 + .14, .16), (w / 2 - .14, h - .16)), ((w / 2 - .14, .16), (-w / 2 + .14, h - .16))):
        beam(m, P(a[0], a[1], e), P(b[0], b[1], e), .15 if a[0] == b[0] or a[1] == b[1] else .13, .05, up=o, tint=trim, caps=(0, 0), seg=1, faces="usS")


def celeiro(tipo="palha", near=True, seed=81, tone=GASTA, trim=GASTA2):
    m = M(seed); m.musgo = .45; m.X = (FRENTE, V(0, 0, 0)); HX, HZ, Y0, YE = 4.7, 3.25, 0.28, 3.05
    prof = curve(HZ + .72, YE - .30, 3.55, .95); roof = prof_y(prof); OX = HX + .58; top = roof(HZ) - .02; tt = (1.0, .98, .96) if tipo == "tabua" else PALHA
    gab = lambda sx: ((HX, HZ), (HX, -HZ)) if sx > 0 else ((-HX, -HZ), (-HX, HZ))
    if not near:
        _fbox(m, (0, -.1, 0), (HX + .06, .4, HZ + .06), "stone", V(1, 1, 1), "xXzZy")
        for sz in (1, -1): _quadwall(m, (-HX, sz * HZ) if sz > 0 else (HX, -HZ), (HX, sz * HZ) if sz > 0 else (-HX, -HZ), (0, sz), Y0, top, 5, None, tone, "plank")
        for sx in (1, -1):
            _quadwall(m, *gab(sx), (sx, 0), Y0, top, 4, None, tone, "plank")
            t = [V(sx * HX, top, HZ), V(sx * HX, top, -HZ), V(sx * HX, roof(0), 0)]; m.tri(t if sx > 0 else [t[1], t[0], t[2]], [(0, .005), (0, .305), (3.4 * WU, .16)], "wood", V(tone))
        o = V(1, 0, 0); x = HX + .07; c1, c2 = V(1.10, 1.18, 1.36), V(trim) * 1.05
        m.quad(V(HX + .05, Y0, 1.27), V(HX + .05, Y0, -1.27), V(HX + .05, 2.92, -1.27), V(HX + .05, 2.92, 1.27), (0, .01), (0, .30), (1.2, .30), (1.2, .01), "wood", c1, cast=False); vidro(m, (HX + .05, 4.22, 0), (0, 0, 1), o, .92, .95)
        for a, b, w in (((x, Y0, 1.36), (x, 3.0, 1.36), .17), ((x, Y0, -1.36), (x, 3.0, -1.36), .17), ((x, 3.02, 1.6), (x, 3.02, -1.6), .20), ((x, Y0, 0), (x, 2.9, 0), .12), ((x, .5, 1.2), (x, 2.7, .1), .13), ((x, 2.7, 1.2), (x, .5, .1), .13), ((x, .5, -.1), (x, 2.7, -1.2), .13), ((x, 2.7, -.1), (x, .5, -1.2), .13),
                        ((x, YE + .10, HZ), (x, YE + .10, -HZ), .24), ((x, 3.70, .6), (x, 3.70, -.6), .12), ((x, 4.76, .6), (x, 4.76, -.6), .12)): tira(m, a, b, w, o, c2)
        for sz in (1, -1):
            for X_ in (-2.45, 2.45): vidro(m, (X_, 1.75, sz * (HZ + .04)), (1, 0, 0), (0, 0, sz), .72, .72, c2, "cbed")
            for X_ in (-HX, -HX / 3, HX / 3, HX): tira(m, (X_, Y0, sz * (HZ + .06)), (X_, top, sz * (HZ + .06)), .20, (0, 0, sz), c2)
        telhado(m, tipo, prof, OX, HZ, HX, trim, tone, False, tt)
        return vira(m)
    foundation(m, HX, HZ, Y0, step=.9, skip_front=())
    for sz in (1, -1):
        A, B = ((-HX, HZ), (HX, HZ)) if sz > 0 else ((HX, -HZ), (-HX, -HZ)); hs = [(HX - 2.9, HX - 2.0, 1.35, 2.15), (HX + 2.0, HX + 2.9, 1.35, 2.15)]
        plank_wall(m, A, B, (0, sz), Y0, top, .34, hs, tone, nv=2, batten=True)
        for x in (-2.45, 2.45): window(m, (x, 1.75, sz * HZ), (sz, 0, 0), (0, 0, sz), .72, .72, trim, (2, 2), None, depth=.12)
        for x in (-HX, -HX / 3, HX / 3, HX): beam(m, (x, Y0 - .04, sz * (HZ + .05)), (x, top - .06, sz * (HZ + .05)), .20, .16, up=(0, 0, 1), tint=trim, caps=(0, 0), seg=2)
        beam(m, (-HX, Y0 + .08, sz * (HZ + .07)), (HX, Y0 + .08, sz * (HZ + .07)), .13, .20, tint=V(trim) * .92, seg=4)
    for sx in (1, -1):
        A, B = gab(sx); zz = (lambda s: HZ - s) if sx > 0 else (lambda s: -HZ + s)
        hs = [(HZ - 1.30, HZ + 1.30, 0, 2.95), (HZ - .46, HZ + .46, 3.75, 4.70)] if sx > 0 else [(HZ - .46, HZ + .46, 3.75, 4.70)]
        plank_wall(m, A, B, (sx, 0), Y0, lambda s: roof(zz(s)) - .01, .34, hs, tone, nv=1.3, apex=HZ, batten=True)
        beam(m, (sx * (HX + .07), YE + .10, HZ + .1), (sx * (HX + .07), YE + .10, -HZ - .1), .15, .24, tint=trim, seg=3)
        for s in (1, -1):
            beam(m, (sx * (HX + .07), YE + .2, s * 2.05), (sx * (HX + .07), roof(.75) - .30, s * .62), .10, .16, tint=trim, seg=1)
            beam(m, (sx * (HX + .06), Y0, s * (HZ - .02)), (sx * (HX + .06), top - .06, s * (HZ - .02)), .20, .18, tint=trim, caps=(0, 0), seg=2)
        m.quad(V(sx * (HX - .02), 3.75, .46 * sx), V(sx * (HX - .02), 3.75, -.46 * sx), V(sx * (HX - .02), 4.70, -.46 * sx), V(sx * (HX - .02), 4.70, .46 * sx), (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(20, 16, 13))      # boca do palheiro
        for z in (-.52, .52): beam(m, (sx * (HX + .05), 3.68, z), (sx * (HX + .05), 4.78, z), .11, .12, tint=trim, caps=(0, 0), seg=1)
        for y in (3.70, 4.76): beam(m, (sx * (HX + .05), y, .60), (sx * (HX + .05), y, -.60), .13, .12, tint=trim, seg=1)
        beam(m, (sx * (HX + .04), 3.72, .42), (sx * (HX + .04), 4.72, -.42), .05, .09, tint=V(trim) * .9, caps=(0, 0), seg=1)
    for s in (1, -1): folha_x(m, (HX + .02, Y0 + .02, s * .64), (0, 0, -1), (1, 0, 0), 1.25, 2.62, V(1.30, 1.42, 1.66), V(trim) * 1.02)
    for z in (-1.36, 1.36): beam(m, (HX + .06, Y0, z), (HX + .06, 3.02, z), .16, .20, tint=trim, caps=(0, 0), seg=2)
    beam(m, (HX + .07, 3.02, 1.60), (HX + .07, 3.02, -1.60), .20, .20, tint=V(trim) * 1.05, seg=2)
    beam(m, (HX - .3, roof(0) - .25, 0), (HX + 1.15, roof(0) - .25, 0), .16, .18, tint=trim, seg=1)       # viga da roldana
    telhado(m, tipo, prof, OX, HZ, HX, trim, V(tone) * .9, True, tt, rafters=8, rows=.42)
    c0, s0 = np.cos(.20), np.sin(.20)                      # rodas encostadas na frente e uma folha de janela aberta no palheiro
    for x, r in ((-2.42, .60), (2.36, .66), (2.86, .52)): m.X = (np.array([[1.0, 0, 0], [0, c0, s0], [0, -s0, c0]]), V(x, 0, HX + .34)); roda(m, (0, r, 0), r, True)
    m.X = (FRENTE, V(0, 0, 0)); folha_x(m, (HX + .10, 3.74, .98), (0, 0, -1), (1, 0, 0), .86, .98, V(1.30, 1.42, 1.66), trim)
    m.X = None
    for x, w in ((-1.95, 1.3),): beam(m, (x - w, .42, HX + 1.35), (x + w, .42, HX + 1.35), .34, .08, strip=LIGHT, tint=V(1.4, 1.6, 1.95), seg=2); [beam(m, (x + e, -.1, HX + 1.35), (x + e, .40, HX + 1.35), .26, .12, tint=V(1.5, 1.7, 2.1), caps=(0, 0), seg=1) for e in (-.95, .95)]      # banco
    return m


def casa_baixa(tipo="palha", near=True, seed=91, tone=GASTA, trim=GASTA2):
    m = M(seed); m.musgo = .5; HX, HZ, Y0, YE = 3.0, 2.0, 0.26, 2.35; prof = curve(HZ + .66, YE - .26, 2.35, .95); roof = prof_y(prof); OX = HX + .48; top = roof(HZ) - .02
    tt = (1.0, .98, .96) if tipo == "tabua" else PALHA; gab = lambda sx: ((HX, HZ), (HX, -HZ)) if sx > 0 else ((-HX, -HZ), (-HX, HZ))
    if not near:
        _fbox(m, (0, -.1, 0), (HX + .05, .38, HZ + .05), "stone", V(1, 1, 1), "xXzZy")
        for sz in (1, -1): _quadwall(m, (-HX, HZ) if sz > 0 else (HX, -HZ), (HX, HZ) if sz > 0 else (-HX, -HZ), (0, sz), Y0, top, 4, None, tone, "plank")
        for sx in (1, -1):
            _quadwall(m, *gab(sx), (sx, 0), Y0, top, 3, None, tone, "plank"); t = [V(sx * HX, top, HZ), V(sx * HX, top, -HZ), V(sx * HX, roof(0), 0)]
            m.tri(t if sx > 0 else [t[1], t[0], t[2]], [(0, .005), (0, .305), (2.2 * WU, .16)], "wood", V(tone))
        bc._fdoor(m, HZ - .04, Y0, .95, 1.8, V(1.0, .90, .78)); moldura(m, (0, Y0 + .90, HZ + .07), (1, 0, 0), (0, 0, 1), .95, 1.8, V(trim), .13, "ced")
        for X_ in (-1.75, 1.75): vidro(m, (X_, 1.50, HZ + .05), (1, 0, 0), (0, 0, 1), .64, .62, V(trim)); [tira(m, (X_ + e, 1.12, HZ + .07), (X_ + e, 1.88, HZ + .07), .30, (0, 0, 1), V(1.25, 1.16, 1.04), v0=.02) for e in (-.52, .52)]
        for X_ in (-HX, HX): tira(m, (X_ * .985, Y0, HZ + .05), (X_ * .985, top, HZ + .05), .20, (0, 0, 1), V(trim))
        telhado(m, tipo, prof, OX, HZ, HX, trim, tone, False, tt)
        flat_box(m, (-1.7, roof(0) + .05, -.55), (X, Y, Z), (.32, .85, .32), None, "xXzZy", "stone", .55, V(1, 1, 1)); return m
    foundation(m, HX, HZ, Y0, step=.8, skip_front=((-.55, .55),)); steps(m, 0, HZ + .06, 1.1, Y0, n=1)
    hs = [(HX - .54, HX + .54, 0, 2.02)] + [(HX + x - .42, HX + x + .42, 1.12, 1.88) for x in (-1.75, 1.75)]
    plank_wall(m, (-HX, HZ), (HX, HZ), (0, 1), Y0, top, .30, hs, tone, nv=2); plank_wall(m, (HX, -HZ), (-HX, -HZ), (0, -1), Y0, top, .30, [(HX - .42, HX + .42, 1.12, 1.88)], tone, nv=2)
    for sx in (1, -1):
        A, B = gab(sx); zz = (lambda s: HZ - s) if sx > 0 else (lambda s: -HZ + s); plank_wall(m, A, B, (sx, 0), Y0, lambda s: roof(zz(s)) - .01, .30, (), tone, nv=1.4, apex=HZ)
        beam(m, (sx * (HX + .06), YE, HZ + .08), (sx * (HX + .06), YE, -HZ - .08), .13, .20, tint=trim, seg=2)
        for s in (1, -1): beam(m, (sx * (HX + .01), Y0 - .04, s * (HZ + .01)), (sx * (HX + .01), top - .05, s * (HZ + .01)), .22, .22, tint=trim, caps=(0, 0), seg=2)
    for sz in (1, -1): beam(m, (-HX, top - .16, sz * (HZ + .05)), (HX, top - .16, sz * (HZ + .05)), .12, .17, tint=trim, seg=3)
    door(m, (0, Y0, HZ), (1, 0, 0), (0, 0, 1), .92, 1.72, trim, leaf=(1.2, 1.08, .94), dep=.14, crown=False, jw=.14)
    for x in (-1.75, 1.75): window(m, (x, 1.50, HZ), (1, 0, 0), (0, 0, 1), .66, .62, trim, (2, 2), (.14, .2), st=V(1.25, 1.16, 1.04), depth=.13)
    window(m, (0, 1.50, -HZ), (-1, 0, 0), (0, 0, -1), .66, .62, trim, (2, 2), (.2, .14), st=V(1.25, 1.16, 1.04), depth=.13)
    telhado(m, tipo, prof, OX, HZ, HX, trim, V(tone) * .9, True, tt, rafters=6, rows=.38); chimney(m, -1.7, -.55, roof(.55) - .2, roof(0) + .75, w=.66)
    return m


def cabana2(near=True, seed=73, tone=(1.42, 1.48, 1.58), trim=(1.62, 1.62, 1.60)):
    """cabana pequena de toras, com o oitao e a porta na frente, janelas com floreira e as pontas das toras cruzadas nos cantos"""
    m = M(seed); m.musgo = .5; m.X = (FRENTE, V(0, 0, 0)); HX, HZ, Y0, p, n = 2.55, 2.05, .34, .27, 8; YT = Y0 + n * p
    prof = curve(HZ + .70, YT - .20, 1.90, .94); roof = prof_y(prof); OX = HX + .66; tt = (1.22, 1.16, 1.10)
    lados = (((HX, -HZ), (HX, HZ), (1, 0)), ((-HX, HZ), (-HX, -HZ), (-1, 0)), ((HX, HZ), (-HX, HZ), (0, 1)), ((-HX, -HZ), (HX, -HZ), (0, -1)))
    if not near:
        _fbox(m, (0, Y0 / 2 - .25, 0), (HX + .05, Y0 / 2 + .27, HZ + .05), "stone", V(1, 1, 1))
        for A, B, o in lados: _quadwall(m, A, B, o, Y0, YT + .05, 3, None, tone)
        for x in (HX, -HX):
            t = [V(x, YT, HZ), V(x, YT, -HZ), V(x, roof(0), 0)]; m.tri(t if x > 0 else [t[1], t[0], t[2]], [(0, .005), (0, .305), (roof(0) * WU, .16)], "wood", V(tone) * .95)
        m.quad(V(HX + .06, Y0, .46), V(HX + .06, Y0, -.46), V(HX + .06, Y0 + 1.9, -.46), V(HX + .06, Y0 + 1.9, .46), (0, .33), (0, .6), (.85, .6), (.85, .33), "wood", V(1.1, .98, .86)); moldura(m, (HX + .07, Y0 + .95, 0), (0, 0, 1), (1, 0, 0), .92, 1.9, V(1.25, 1.04, .84), .14, "ced")
        for z in (-1.19, 1.19): vidro(m, (HX + .05, 1.66, z), (0, 0, 1), (1, 0, 0), .58, .74, V(1.25, 1.04, .84), "cbed")
        for sz in (1, -1): vidro(m, (0, 1.66, sz * (HZ + .05)), (1, 0, 0), (0, 0, sz), .72, .74, V(1.22, 1.00, .80)); [tira(m, (e, 1.24, sz * (HZ + .07)), (e, 2.08, sz * (HZ + .07)), .34, (0, 0, sz), V(1.25, 1.10, .92), v0=.02) for e in (-.55, .55)]
        telhado(m, "tabua", prof, OX, HZ, HX, trim, trim, False, tt)
        return vira(m)
    foundation(m, HX, HZ, Y0, step=.72)
    log_wall(m, *lados[0], Y0, n, p, [(HZ - .48, HZ + .48, 0, Y0 + 1.94), (HZ - 1.52, HZ - .86, 1.24, 2.08), (HZ + .86, HZ + 1.52, 1.24, 2.08)], ext=.24, tint=tone, seg=1.4)
    log_wall(m, *lados[1], Y0, n, p, [(HZ - .36, HZ + .36, 1.24, 2.08)], ext=.24, tint=tone, seg=2.2)
    for k in (2, 3): log_wall(m, *lados[k], Y0, n, p, [(HX - .40, HX + .40, 1.24, 2.08)], ext=.24, tint=tone, half=-p / 2, seg=2.4)
    for sx in (1, -1):
        A, B = ((HX, HZ), (HX, -HZ)) if sx > 0 else ((-HX, -HZ), (-HX, HZ)); zz = (lambda q: HZ - q) if sx > 0 else (lambda q: -HZ + q); y0 = YT + .02
        plank_wall(m, A, B, (sx, 0), y0, lambda q: max(y0, roof(zz(q)) - .01), .27, (), V(tone) * V(1.0, .97, .94), nv=1.5, apex=HZ, off=.02); beam(m, (sx * (HX + .03), y0 - .02, HZ + .22), (sx * (HX + .03), y0 - .02, -HZ - .22), .20, .20, tint=trim)
    door(m, (HX, Y0, 0), (0, 0, -1), (1, 0, 0), .90, 1.82, trim, leaf=(1.25, 1.12, .98), dep=.14, crown=False, jw=.15)
    flat_box(m, (HX + .34, .06, 0), (Z, Y, X), (.62, .10, .26), None, "xXzy", "stone", .55, V(1.06, 1.04, 1.0))
    for z in (-1.19, 1.19):                               # janelas da frente, com floreira
        window(m, (HX, 1.66, z), (0, 0, -1), (1, 0, 0), .58, .74, trim, (2, 3), None, depth=.14); beam(m, (HX + .20, 1.14, z + .40), (HX + .20, 1.14, z - .40), .20, .16, strip=LIGHT, tint=V(1.2, 1.12, 1.0), caps=(1, 1), seg=1)
        tufts(m, [(HX + .20, 1.20, z + e) for e in (-.24, 0, .24)], (.20, .28), "flower", V(1.1, 1.1, 1.05))
    window(m, (-HX, 1.66, 0), (0, 0, 1), (-1, 0, 0), .64, .74, trim, (2, 3), None, depth=.14)
    for sz in (1, -1): window(m, (0, 1.66, sz * HZ), (sz, 0, 0), (0, 0, sz), .72, .74, trim, (3, 3), (.12, .12), st=V(1.25, 1.10, .92), depth=.14)
    telhado(m, "tabua", prof, OX, HZ, HX, trim, V(tone) * .8, True, tt, rafters=6); lantern(m, (HX + .02, 2.02, -.70), (1, 0, 0), arm=.26, s=.9)
    return vira(m)


# ---------------------------------------------------------------- o que e das vilas
def horta(near=True):
    """canteiro de 4,6 x 3,4 m: quatro leiras com couves, e duas estacas de feijao"""
    m = M(301); r = m.r; HX, HZ = 2.3, 1.7
    for k in range(4):
        z = -HZ + .42 + .85 * k; P = lambda x, y, w: V(x, y, z + w); t = V(.86, .80, .76) * r.uniform(.92, 1.08); nu = 3 if near else 1
        m.quad(P(-HX, .16, .16), P(HX, .16, .16), P(HX, .16, -.16), P(-HX, .16, -.16), (0, 0), (2.2, 0), (2.2, .2), (0, .2), "dirt", t * 1.12, nu=nu); m.quad(P(-HX, -.10, .40), P(HX, -.10, .40), P(HX, .16, .16), P(-HX, .16, .16), (0, .2), (2.2, .2), (2.2, .4), (0, .4), "dirt", t, nu=nu); m.quad(P(HX, -.10, -.40), P(-HX, -.10, -.40), P(-HX, .16, -.16), P(HX, .16, -.16), (0, .4), (2.2, .4), (2.2, .6), (0, .6), "dirt", t * .86, nu=nu)
        n = 7 if near else 0
        for i in range(n):
            x = -HX + .32 + (2 * HX - .64) * (i + r.uniform(-.12, .12)) / (n - 1); e = r.uniform(.19, .27) * (1.0 if k != 2 else 1.25); g = r.uniform(.86, 1.1) * V(*((.86, 1.10, .92) if k % 2 else (1.10, 1.12, .80)))
            for a in (r.uniform(0, 1.5),):
                for b in (a, a + np.pi / 2):
                    d = V(np.cos(b), 0, np.sin(b)) * e; c = P(x, .10, 0); h = V(0, e * 1.35, 0); m.quad(c - d, c + d, c + d + h, c - d + h, (0, 1), (1, 1), (1, .02), (0, .02), "folhagem", [g * .55, g * .55, g, g], nrm=[Y] * 4)
        if not near: [m.quad(P(-HX + .1, .12, .02 * q), P(HX - .1, .12, .02 * q), P(HX - .1, .46, .02 * q), P(-HX + .1, .46, .02 * q), (0, 1), (6, 1), (6, .1), (0, .1), "folhagem", V(.90, 1.05, .82), nrm=[Y] * 4) if q > 0 else m.quad(P(HX - .1, .12, -.02), P(-HX + .1, .12, -.02), P(-HX + .1, .46, -.02), P(HX - .1, .46, -.02), (0, 1), (6, 1), (6, .1), (0, .1), "folhagem", V(.90, 1.05, .82), nrm=[Y] * 4) for q in (1, -1)]
    if near:
        for x in (-1.7, 1.75): beam(m, (x, -.1, HZ - .42), (x + .06, 1.30, HZ - .46), .05, .05, tint=V(1.0, .95, .9), caps=(0, 1), seg=1); tufts(m, [(x + .02, .10, HZ - .43), (x + .03, .52, HZ - .44)], (.46, .54), "folhagem", V(.95, 1.10, .80))
    return m


def barco(near=True):
    """bote de pesca de 4,4 m, com a borda pintada, dois bancos e os remos dentro"""
    m = M(311); r = m.r; ns = 8 if near else 4; ts = np.linspace(-1, 1, ns + 1); L = 2.2; casco = V(1.45, 1.70, 2.10); borda = V(.60, 1.20, 2.90)
    def sec(t, k=0.0):                                       # quilha, bojo, tabica: (x, y)
        w = (.78 - k) * max(1 - abs(t) ** 2.6, .0) + (.03 if abs(t) > .99 else 0); q = .02 + .30 * max(abs(t) - .45, 0) ** 1.7 + k * .7; g = .52 + .24 * t * t * (1.25 if t > 0 else .9); return [(0, q), (w * .66, q + .12), (w * .94, q + (g - q) * .62), (w, g)]
    for i in range(ns):
        a, b = sec(ts[i]), sec(ts[i + 1]); za, zb = ts[i] * L * (1.0 if ts[i] > -.99 else .97), ts[i + 1] * L; ai, bi = sec(ts[i], .055), sec(ts[i + 1], .055)
        for s in (1, -1):
            for j in range(3):
                q = [V(a[j][0] * s, a[j][1], za), V(b[j][0] * s, b[j][1], zb), V(b[j + 1][0] * s, b[j + 1][1], zb), V(a[j + 1][0] * s, a[j + 1][1], za)]; v0 = .01 + .09 * j; uv = [(za * WU, v0), (zb * WU, v0), (zb * WU, v0 + .08), (za * WU, v0 + .08)]
                if s > 0: q = [q[1], q[0], q[3], q[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
                m.quad(*q, *uv, "wood", (borda if j == 2 else casco) * r.uniform(.94, 1.05))
                q = [V(ai[j][0] * s, ai[j][1], za), V(bi[j][0] * s, bi[j][1], zb), V(bi[j + 1][0] * s, b[j + 1][1] if j == 2 else bi[j + 1][1], zb), V(ai[j + 1][0] * s, a[j + 1][1] if j == 2 else ai[j + 1][1], za)]
                if s < 0: q = [q[1], q[0], q[3], q[2]]
                m.quad(*q, *uv, "wood", V(1.5, 1.65, 1.95) * r.uniform(.92, 1.05))
            q = [V(ai[3][0] * s, a[3][1], za), V(bi[3][0] * s, b[3][1], zb), V(b[3][0] * s, b[3][1] + .015, zb), V(a[3][0] * s, a[3][1] + .015, za)]
            if s < 0: q = [q[1], q[0], q[3], q[2]]
            m.quad(*q, (za * WU, .02), (zb * WU, .02), (zb * WU, .06), (za * WU, .06), "wood", V(1.5, 1.7, 2.0))
    for z in (-.75, .55): beam(m, (-.70, .40, z), (.70, .40, z), .26, .05, strip=LIGHT, tint=V(1.5, 1.7, 2.0), caps=(0, 0), seg=1)
    beam(m, (0, .10, 2.02), (0, .92, 2.22), .07, .10, tint=casco * .8, caps=(0, 1), seg=1); beam(m, (0, .12, -2.05), (0, .80, -2.14), .07, .10, tint=casco * .8, caps=(0, 1), seg=1)
    if near:
        for s in (1, -1): beam(m, (.26 * s, .46, -1.55), (.40 * s, .58, 1.25), .045, .045, tint=V(1.3, 1.35, 1.4), caps=(1, 0), seg=1); beam(m, (.40 * s, .58, 1.20), (.44 * s, .60, 1.72), .14, .03, strip=LIGHT, tint=V(1.35, 1.4, 1.5), caps=(1, 1), seg=1)
    return m


def redes(near=True):
    """rede de pesca secando numa vara entre duas forquilhas, com as boias de cortica"""
    m = M(321); r = m.r; t = V(1.6, 1.9, 2.3); cor = V(104, 92, 70); W, H = 1.75, 1.78
    for s in (1, -1): beam(m, (s * W, -.2, 0), (s * W, H + .22, 0), .11, .11, w1=.08, h1=.08, tint=t, caps=(0, 1), seg=1); beam(m, (s * W, .9, 0), (s * W, .0, .55 * (1 if s > 0 else -1)), .06, .06, tint=t * .9, caps=(0, 0), seg=1)
    beam(m, (-W - .2, H, 0), (W + .2, H, 0), .07, .07, tint=t * 1.05, caps=(1, 1), seg=2 if near else 1)
    nx, ny = (12, 7) if near else (5, 2); w = .016 if near else .040; sg = (3, 4) if near else (2, 2)
    def P(a, b): x = -W + .16 + (2 * W - .32) * a; f = .10 + .34 * b ** 1.4 + .06 * np.sin(a * 11); return V(x * (1 - .05 * b), H - .03 - b * (1.45 - .20 * np.sin(a * np.pi)), f)
    def fio(p, q, d):
        for g in (1, -1): k = [p - d * w, q - d * w, q + d * w, p + d * w]; m.quad(*(k if g > 0 else k[::-1]), (0, 0), (1, 0), (1, 1), (0, 1), "flat", cor * r.uniform(.85, 1.15), cast=False)
    for i in range(nx + 1):
        for j in range(sg[0]): fio(P(i / nx, j / sg[0]), P(i / nx, (j + 1) / sg[0]), X)
    for j in range(1, ny + 1):
        for i in range(sg[1]): fio(P(i / sg[1], j / ny), P((i + 1) / sg[1], j / ny), Y)
    if near:
        for i in range(7): flat_box(m, P((i + .5) / 7, 1.0) + V(0, -.03, 0), (X, Y, Z), (.06, .05, .05), V(168, 124, 78) * r.uniform(.85, 1.1), "xXyzZ")
    return m


def lenha(near=True):
    """monte de lenha debaixo de um telhadinho de tabuas"""
    m = M(331); t = V(1.5, 1.7, 2.0); W = 1.25
    for x in (-W, W):
        beam(m, (x, -.2, .38), (x, 1.72, .38), .11, .11, tint=t * .92, caps=(0, 0), seg=1); beam(m, (x, -.2, -.38), (x, 1.36, -.38), .11, .11, tint=t * .92, caps=(0, 0), seg=1)
        beam(m, (x, 1.70, .44), (x, 1.34, -.44), .08, .10, tint=t * .85, caps=(1, 1), seg=1)
    n = 5 if near else 1
    for i in range(n):
        q0, q1 = i / n, (i + 1) / n; a, b = V(0, 1.84 - .50 * q0, .62 - 1.24 * q0), V(0, 1.84 - .50 * q1, .62 - 1.24 * q1); c = (a + b) / 2; d = b - a; L = np.linalg.norm(d); f = unit(d); up = unit(np.cross(X, f)); up = up if up[1] > 0 else -up
        beam(m, c - X * (W + .22) + up * (.012 * (i % 2)), c + X * (W + .22) + up * (.012 * (i % 2)), L * 1.06, .035, up=up, strip=LIGHT, tint=V(1.3, 1.45, 1.7) * m.r.uniform(.86, 1.1), caps=(1, 1), seg=1)
    if near:
        for sz in (1, -1): woodpile(m, (-(W - .08) * sz, .02, 0), (sz, 0, 0), (0, 0, sz), 2 * W - .16, 1.22, depth=.31, dia=.205, tint=V(1.4, 1.35, 1.28)); m.quad(V(-(W - .1) * sz, .0, .20 * sz), V((W - .1) * sz, .0, .20 * sz), V((W - .1) * sz, 1.00, .20 * sz), V(-(W - .1) * sz, 1.00, .20 * sz), (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(30, 24, 20), cast=False)      # topos dos dois lados
        m.quad(V(-W + .1, .97, .21), V(W - .1, .97, .21), V(W - .1, .97, -.21), V(-W + .1, .97, -.21), (0, .34), (1.1, .34), (1.1, .50), (0, .50), "wood", V(.62, .56, .50), cast=False)
        for sx in (1, -1):          # as achas da ponta, vistas de lado
            for j in range(6):
                y = .02 + .085 + j * .15; kk = m.r.uniform(.75, 1.1); xx = (W - .10 + m.r.uniform(-.01, .01)) * sx; za, zb = -.30 * sx, .30 * sx
                for y0, y1, x0, x1, l in ((y - .08, y, xx - .05 * sx, xx, .72), (y, y + .08, xx, xx - .05 * sx, 1.0)): m.quad(V(x0, y0, -za), V(x0, y0, -zb), V(x1, y1, -zb), V(x1, y1, -za), (0, .36), (.6 * WU, .36), (.6 * WU, .42), (0, .42), "wood", V(1.0, .92, .84) * kk * l, cast=False)
    else: beam(m, (-W + .06, .60, 0), (W - .06, .60, 0), .64, 1.0, strip=LIGHT, tint=V(1.2, 1.1, 1.0), caps=(1, 1), seg=1)
    return m


def palheiro(near=True):
    """monte de feno em volta de um mastro"""
    m = M(341); n = 12 if near else 7; perf = [(1.45, 0), (1.62, .55), (1.42, 1.25), (.98, 2.00), (.46, 2.62), (.10, 2.95)] if near else [(1.45, 0), (1.60, .7), (.98, 2.0), (.10, 2.95)]; t = V(1.06, .94, .80)
    P = lambda k, i, g=1.0: V(np.sin(2 * np.pi * (k % n) / n) * perf[i][0] * g, perf[i][1], np.cos(2 * np.pi * (k % n) / n) * perf[i][0] * g)
    for i in range(len(perf) - 1):
        for k in range(n):
            kk = m.r.uniform(.88, 1.10); m.quad(P(k, i), P(k + 1, i), P(k + 1, i + 1), P(k, i + 1), (k * .4, -perf[i][1] * .5), (k * .4 + .4, -perf[i][1] * .5), (k * .4 + .4, -perf[i + 1][1] * .5), (k * .4, -perf[i + 1][1] * .5), "fundo", t * kk)
            if near and i < 4: u = m.r.randint(8) / 8.0; m.quad(P(k, i, 1.07) - V(0, .10, 0), P(k + 1, i, 1.07) - V(0, .10, 0), P(k + 1, i + 1, 1.05), P(k, i + 1, 1.05), (u, .98), (u + .6, .98), (u + .6, .45), (u, .45), "palha", V(.92, .84, .80) * kk)
    beam(m, (0, 2.7, 0), (.03, 3.55, 0), .08, .08, w1=.05, h1=.05, tint=V(1.0, .95, .9), caps=(0, 1), seg=1)
    return m


EIXO_Y, EIXO_Z = 7.35, 2.62                                 # eixo das pas do moinho, no modelo dele
def moinho(near=True):
    """moinho de vento: pe de pedra, corpo de tabuas que afina, gorro de colmo e o eixo para a frente (as pas sao outro modelo, que gira)"""
    m = M(351); m.musgo = .5; n = 10 if near else 6; perf = [(2.55, -.6, "stone"), (2.45, 1.7, "stone"), (2.36, 1.7, "wood"), (1.92, 4.4, "wood"), (1.52, 6.7, "wood")]; tone = V(1.36, 1.60, 2.05); trim = V(1.65, 2.05, 2.60)
    A = [2 * np.pi * (k + .5) / n for k in range(n + 1)]; P = lambda k, i: V(np.sin(A[k]) * perf[i][0], perf[i][1], np.cos(A[k]) * perf[i][0])
    for i in range(len(perf) - 1):
        if i == 1: continue
        mat = perf[i][2]
        for k in range(n):
            a, b, c, d = P(k, i), P(k + 1, i), P(k + 1, i + 1), P(k, i + 1); L = np.linalg.norm(b - a); h0, h1 = perf[i][1], perf[i + 1][1]
            if mat == "stone": m.quad(a, b, c, d, (k * L * .55, -h0 * .55), (k * L * .55 + L * .55, -h0 * .55), (k * L * .55 + L * .55, -h1 * .55), (k * L * .55, -h1 * .55), "stone", V(1, .99, .96) * m.r.uniform(.94, 1.06), nv=2 if near else 1)
            else:
                nt = 4 if near else 1
                for q in range(nt):
                    f, g = q / nt, (q + 1) / nt; u = m.r.rand(); s0 = LIGHT if m.r.rand() < .7 else DARK; m.quad(a + (b - a) * f, a + (b - a) * g, d + (c - d) * g, d + (c - d) * f, (u, s0[0]), (u, s0[1]), (u + (h1 - h0) * WU, s0[1]), (u + (h1 - h0) * WU, s0[0]), "wood", tone * m.r.uniform(.84, 1.10) * (1.45 if s0 is DARK else 1))
            if near and mat == "wood": beam(m, a * V(1.01, 1, 1.01), d * V(1.01, 1, 1.01), .13, .13, tint=trim, caps=(0, 0), seg=1, cast=False)
    for (i, w) in ((2, .22), (3, .16), (4, .18)):
        if near: [beam(m, P(k, i) * V(1.02, 1, 1.02), P(k + 1, i) * V(1.02, 1, 1.02), w, w, tint=trim, caps=(0, 0), seg=1, cast=False) for k in range(n)]
    y0, y1 = 6.62, 8.75; g0 = 2.10                             # gorro
    for k in range(n):
        for (q0, h0, q1, h1) in (((g0, y0, 1.25, 7.75), (1.25, 7.75, .05, y1)) if near else ((g0, y0, .05, y1),)):
            a, b, c, d = [V(np.sin(A[j]) * q, h, np.cos(A[j]) * q) for j, q, h in ((k, q0, h0), (k + 1, q0, h0), (k + 1, q1, h1), (k, q1, h1))]; kk = V(PALHA) * m.r.uniform(.92, 1.08); m.quad(a, b, c, d, (k * .5, .9), (k * .5 + .5, .9), (k * .5 + .5, .1), (k * .5, .1), "fundo", kk * .92)
            if near: u = m.r.randint(8) / 8.0; e = V(0, -.16, 0); m.quad(a * V(1.05, 1, 1.05) + e, b * V(1.05, 1, 1.05) + e, c + Y * .06, d + Y * .06, (u, .98), (u + .7, .98), (u + .7, .4), (u, .4), "palha", [kk * .7, kk * .7, kk * 1.05, kk * 1.05])
        m.tri([V(0, y0 + .2, 0), V(np.sin(A[k + 1]) * g0, y0, np.cos(A[k + 1]) * g0), V(np.sin(A[k]) * g0, y0, np.cos(A[k]) * g0)], [(0, .35), (.4, .35), (.2, .5)], "wood", V(.5, .5, .52))
    beam(m, (0, EIXO_Y, .4), (0, EIXO_Y, EIXO_Z - .10), .30, .30, tint=trim * .85, caps=(0, 1), seg=1)
    if near:
        c = np.cos(np.pi / n); door(m, (0, .05, 2.52 * c + .02), (1, 0, 0), (0, 0, 1), .96, 1.86, trim, leaf=(1.0, .92, .84), dep=.16, crown=False, jw=.16); flat_box(m, (0, -.05, 2.52 * c + .42), (X, Y, Z), (.75, .12, .34), None, "xXzy", "stone", .55, V(1.05, 1.03, 1.0))
        for k, y in ((3, 3.1), (7, 4.0), (0, 4.6)):
            t = 2 * np.pi * k / n; i = 2 if y < 4.4 else 3; f = (y - perf[i][1]) / (perf[i + 1][1] - perf[i][1]); q = (perf[i][0] * (1 - f) + perf[i + 1][0] * f) * c; o = V(np.sin(t), 0, np.cos(t)); window(m, o * (q + .02) + Y * y, np.cross(Y, o), o, .54, .66, trim, (2, 2), None, depth=.14)
        lantern(m, (-.78, 2.02, 2.52 * c), (0, 0, 1), arm=.28, s=1.0)
    else: m.quad(V(-.5, .0, 2.40), V(.5, .0, 2.40), V(.5, 1.9, 2.40), V(-.5, 1.9, 2.40), (0, .33), (0, .6), (.85, .6), (.85, .33), "wood", V(.8, .72, .64)); m.lamps += [V(-.78, 1.95, 2.8)]
    return m


def pas(near=True):
    """as quatro pas, no plano x y, em volta da origem"""
    m = M(361); m.chao = -30.0; t = V(1.5, 1.75, 2.1); pano = V(214, 204, 178); L = 4.7
    beam(m, (0, 0, -.18), (0, 0, .24), .44, .44, up=Y, tint=t * .8, caps=(1, 1), seg=1)
    for k in range(4):
        a = k * np.pi / 2 + .3; d, s = V(np.cos(a), np.sin(a), 0), V(-np.sin(a), np.cos(a), 0); beam(m, d * .12, d * L, .15, .12, w1=.08, h1=.07, up=Z, tint=t, caps=(0, 1), seg=2 if near else 1)
        for g in (1, -1):                                     # pano, torcido para pegar o vento
            q = [d * .75 + s * .06, d * L * .97 + s * .06, d * L * .97 + s * .86 + Z * .06, d * .75 + s * .98 + Z * .22]; u = [(0, 0), (1, 0), (1, 1), (0, 1)]
            if g < 0: q = q[::-1]
            m.quad(*[p + Z * (.035 * g) for p in q], *u, "flat", [pano * (.80 if g < 0 else 1.0) * f for f in (.90, .96, 1.0, .97)], nu=3 if near and g > 0 else 1)
        if near:
            for f in np.linspace(.16, .97, 7): beam(m, d * L * f - s * .02 + Z * .05, d * L * f + s * (.98 - .12 * f) + Z * (.26 - .16 * f), .045, .045, up=Z, tint=t * .92, caps=(0, 0), seg=1)
            beam(m, d * .75 + s * .98 + Z * .24, d * L * .97 + s * .86 + Z * .10, .045, .045, up=Z, tint=t * .92, caps=(0, 0), seg=1)
    return m


def cais(near=True, L=7.0, W=1.05):
    """trapiche de madeira que entra no mar, ao longo de z; y = 0 e o piso"""
    m = M(371); t = V(1.28, 1.50, 1.85); n = 28 if near else 5
    for i in range(n):
        a, b = -L + 2 * L * i / n, -L + 2 * L * (i + 1) / n; e = .012 if near else 0; w = W + (m.r.uniform(-.04, .06) if near else 0); u = m.r.rand(); s0 = LIGHT if m.r.rand() < .7 else DARK; k = m.r.uniform(.82, 1.12) * (1.3 if s0 is DARK else 1)
        m.quad(V(-w, 0, b - e), V(w, 0, b - e), V(w, 0, a + e), V(-w, 0, a + e), (u, s0[0]), (u + 2 * w * WU, s0[0]), (u + 2 * w * WU, s0[1]), (u, s0[1]), "wood", t * k)
        if near: [m.quad(*(q if s < 0 else [q[1], q[0], q[3], q[2]]), (.68, .64), (.80, .64), (.80, .70), (.68, .70), "wood", V(.9, .88, .86)) for s in (1, -1) for q in ([V(s * w, -.08, a + e), V(s * w, -.08, b - e), V(s * w, 0, b - e), V(s * w, 0, a + e)],)]
    for s in (1, -1):
        beam(m, (s * (W - .22), -.20, -L), (s * (W - .22), -.20, L), .14, .20, tint=t * .7, caps=(1, 1), seg=4 if near else 1)
        for z in np.linspace(-L + .35, L - .25, 6 if near else 4): h = .62 if z > L - 1 or abs(z) < 1.5 else .10; beam(m, (s * W, -2.8, z), (s * W, h, z), .20, .20, tint=t * .82, caps=(0, 1), seg=2 if near else 1)
    if near:
        for z in np.linspace(-L + .35, L - .25, 6): beam(m, (-W, -.36, z), (W, -.36, z), .12, .16, tint=t * .62, caps=(0, 0), seg=1)
        beam(m, (.40, .20, L - 1.40), (.88, .20, L - 1.24), .44, .40, strip=LIGHT, tint=V(1.05, .98, .92), caps=(1, 1), seg=1); lantern(m, (-W, .62, L - .25), (0, 0, 1), arm=.02, s=1.0)
    else: m.lamps += [V(-W, .5, L - .1)]
    return m


# ---------------------------------------------------------------- cercas de estacas
def casa_praia(near=True): return casa_baixa("tabua", near, 93, (1.22, 1.62, 2.36), (1.75, 2.35, 3.30))


def estacas(var=0, near=True):
    """4 m ao longo de x. 0: tabuas largas de topo desigual entre dois moiroes; 1: varas finas roidas; 2: tabuas estreitas, uma caida"""
    m = M(120 + var); r = m.r; t = (V(1.04, 1.0, .94), V(.92, .86, .80), V(1.0, .92, .84))[var]
    w, passo, hh = ((.20, .245, .98), (.10, .185, .95), (.13, .205, .90))[var]
    for x in (-1.94, 1.94) if var != 1 else (-1.94, 0.0, 1.94):
        a = r.uniform(-.03, .03, 2); h = (1.30, 1.12, 1.10)[var] + r.uniform(-.04, .06)
        beam(m, (x, -.3, 0), (x + a[0], h, a[1]), .15, .15, tint=t * .86, caps=(0, 1), seg=1 if not near else 2)
        if near and var == 0: beam(m, (x + a[0], h, a[1]), (x + a[0], h + .10, a[1]), .19, .19, w1=.04, h1=.04, tint=t * .8, caps=(1, 0), seg=1)
    for y in (.28, .74): beam(m, (-1.98, y + r.uniform(-.03, .03), -.055), (1.98, y + r.uniform(-.03, .03), -.055), .05, .11, tint=t * .82, caps=(1, 1) if near else (0, 0), seg=2 if near else 1)
    n = int(3.6 / passo)
    if not near:                                       # de longe: grupos de tabuas
        for i in range(8):
            a, b = -1.80 + 3.6 * i / 8, -1.80 + 3.6 * (i + .82) / 8; h = hh * r.uniform(.86, 1.05); q = [V(a, .04, .02), V(b, .04, .02), V(b, h, .02), V(a, h * .96, .02)]
            for k in (q, [q[1], q[0], q[3], q[2]]): m.quad(*k, (0, .01), (0, .3), (h * WU, .3), (h * WU, .01), "wood", t * r.uniform(.86, 1.1))
        return m
    for i in range(n):
        x = -1.80 + 3.6 * (i + .5) / n; h = hh * r.uniform(.80, 1.10); lean = r.uniform(-.03, .03)
        if var and r.rand() < .07: continue
        if var == 2 and i == n // 2 + 2: lean = .30
        a, b = V(x, .03 + r.uniform(0, .05), .012), V(x + lean * h, h, .012 + r.uniform(-.015, .02))
        beam(m, a, b, w * r.uniform(.85, 1.08), .032, up=(0, 0, 1), strip=LIGHT if r.rand() < .6 else DARK, tint=t * r.uniform(.80, 1.16), caps=(0, 0), seg=1, faces="uU" if var else "uUsS")
        if r.rand() < (.8 if var else .5):              # ponta lascada
            d = unit(b - a); wv = w * .5; o = r.uniform(-.5, .5) * w; p = [b - X * wv, b + X * wv, b + d * r.uniform(.05, .13) + X * o]
            for q in (p, p[::-1]): m.tri([z + V(0, 0, .016 if q is p else -.016) for z in q], [(0, .10), (0, .16), (.06, .13)], "wood", t * .95)
    return m


# ---------------------------------------------------------------- carro de boi, fardos, tina, toras
def roda(m, c, r, near, t=(1.35, 1.62, 2.05)):
    """roda macica de tres pranchas com cintas de ferro, em pe no plano x y"""
    n = 14 if near else 8; c = V(c); a = [2 * np.pi * (k + .5) / n for k in range(n)]; P = lambda t, k, s=1.0: c + V(np.cos(t) * r * s, np.sin(t) * r * s, k)
    for s in (1, -1):
        for k in range(n):
            q = [P(0, .055 * s, 0), P(a[k], .055 * s), P(a[(k + 1) % n], .055 * s)]; q = q if s > 0 else [q[0], q[2], q[1]]
            m.tri(q, [((p - c)[1] * .30 + .5, .16 + (p - c)[0] * .19) for p in q], "wood", V(t) * (.92 + .1 * ((k // 2) % 2)))
    for k in range(n):
        b = a[(k + 1) % n]; m.quad(P(a[k], .055), P(a[k], -.055), P(b, -.055), P(b, .055), (k * .2, .02), (k * .2, .07), (k * .2 + .2, .07), (k * .2 + .2, .02), "wood", V(.80, .78, .78))
    if near:
        s = 1 if c[2] > 0 else -1
        for y in (-.34 * r / .62, .34 * r / .62): beam(m, c + V(-r * .80, y, .075 * s), c + V(r * .80, y, .075 * s), .036, .11, tint=V(t) * 1.10, caps=(1, 1), seg=2, cast=False)
        beam(m, c + V(0, 0, .05 * s), c + V(0, 0, .17 * s), .20, .20, up=Y, tint=V(t) * .9, caps=(0, 1) if s > 0 else (0, 1), seg=1, cast=False); flat_box(m, c + V(0, 0, .19 * s), (X, Y, Z), (.045, .045, .05), IRON * 1.3, "yYxX" + ("z" if s > 0 else "Z"))


def carro(near=True):
    """carro de duas rodas macicas, com as grades de ripas dos lados e os varais no chao. A frente e +z"""
    m = M(131); r = m.r; t = V(1.50, 1.88, 2.60); R = .66; m.X = (np.array([[0, 0, 1.0], [0, 1, 0], [-1.0, 0, 0]]), V(0, 0, 0))      # construido ao longo de x: a frente vira +z
    inc = lambda x: .80 - .115 * x                        # o leito desce para os varais
    for z in (-.80, .80): roda(m, (-.25, R, z), R, near)
    beam(m, (-.25, R, -.95), (-.25, R, .95), .12, .12, tint=t * .7, caps=(1, 1), seg=1)
    for z in (-.46, .46): beam(m, (-1.55, inc(-1.55), z), (2.75, .10, z), .12, .14, w1=.09, h1=.10, tint=t * m.r.uniform(.92, 1.05), caps=(1, 1), seg=4 if near else 2)
    for i in range(5 if near else 1):
        n = 5 if near else 1; z0 = -.60 + 1.2 * i / n; beam(m, (-1.58, inc(-1.58) + .10, z0 + .6 / n), (.98, inc(.98) + .10, z0 + .6 / n), 1.2 / n - (.015 if near else 0), .05, strip=LIGHT, tint=t * r.uniform(.88, 1.08), caps=(1, 1), seg=2 if near else 1)
    for s in (-1, 1):                                    # grades abertas para fora
        e = lambda x, h: V(x, inc(x) + .10 + h, s * (.62 + .30 * h))
        xs = np.linspace(-1.50, .92, 7 if near else 3)
        for k, x in enumerate(xs): beam(m, e(x, -.05), e(x, .86 + (.10 if near else 0) * r.rand()), .055, .055, tint=t * r.uniform(.85, 1.05), caps=(0, 1), seg=1)
        for j in range(8 if near else 2):
            h = (.10 + .095 * j) if near else (.22 + .40 * j)
            if near:
                for q in range(3):
                    a, b = xs[q * 2], xs[q * 2 + 2]; f = .032 * (1 if (j + q) % 2 else -1); o = V(0, 0, f * s)
                    beam(m, e(a - .05, h) + o, e(b + .05, h + r.uniform(-.01, .01)) - o, .022, .055, tint=t * r.uniform(.84, 1.12), caps=(0, 0), seg=1, faces="sSu")
            else: beam(m, e(xs[0], h), e(xs[-1], h), .03, .30, tint=t * .95, caps=(0, 0), seg=1, faces="sS")
        beam(m, e(-1.62, .83), e(1.04, .83), .05, .06, tint=t, caps=(1, 1), seg=2 if near else 1)
    if near: beam(m, (.96, inc(.96) + .16, -.66), (.96, inc(.96) + .16, .66), .06, .16, tint=t * .9, caps=(1, 1), seg=1)
    return m


def fardo(near=True):
    """fardo redondo de feno, deitado (eixo x)"""
    m = M(141); n = 12 if near else 7; r = .68; L = .62; c = V(0, r - .05, 0)
    P = lambda k, x, s=1.0: c + V(x, np.sin(2 * np.pi * k / n) * r * s, np.cos(2 * np.pi * k / n) * r * s); t = V(1.10, 1.0, .82)
    for k in range(n):
        kk = m.r.uniform(.9, 1.08); m.quad(P(k, -L), P(k, L), P(k + 1, L), P(k + 1, -L), (0, k * .3), (.6, k * .3), (.6, k * .3 + .3), (0, k * .3 + .3), "fundo", t * kk, nu=2 if near else 1)
        if near: m.quad(P(k, -L, 1.02), P(k, L, 1.02), P(k + 1, L, 1.02), P(k + 1, -L, 1.02), (.0, .45 + .06 * (k % 5)), (0, .95), (.5, .95), (.5, .45 + .06 * (k % 5)), "palha", V(1.05, .98, .86) * kk)
        for s in (1, -1):
            q = [c + V(L * s, 0, 0), P(k, L * s), P(k + 1, L * s)]; q = q if s < 0 else [q[0], q[2], q[1]]
            m.tri(q, [((p - c)[2] * .6, (p - c)[1] * .6) for p in q], "fundo", t * (.80 + .16 * (k % 2)))
    return m


def tina(near=True):
    """tina baixa de aduelas, com terra e flores"""
    m = M(151); n = 14 if near else 8; r0, r1, h = .82, .92, .52
    for k in range(n):
        a, b = 2 * np.pi * k / n, 2 * np.pi * (k + 1) / n; P = lambda t, r, y: V(np.sin(t) * r, y, np.cos(t) * r); kk = m.r.uniform(.8, 1.12); u = m.r.rand()
        m.quad(P(a, r0, -.05), P(b, r0, -.05), P(b, r1, h), P(a, r1, h), (u, LIGHT[0]), (u, LIGHT[1]), (u + .25, LIGHT[1]), (u + .25, LIGHT[0]), "wood", V(.92, .82, .74) * kk)
        m.quad(P(b, r1 - .07, h - .12), P(a, r1 - .07, h - .12), P(a, r1 - .05, h), P(b, r1 - .05, h), (u, .01), (u, .2), (u + .1, .2), (u + .1, .01), "wood", V(.6, .54, .5) * kk)
        m.quad(P(a, r1, h), P(b, r1, h), P(b, r1 - .06, h), P(a, r1 - .06, h), (0, .02), (.1, .02), (.1, .06), (0, .06), "wood", V(1.05, .95, .85) * kk)
        m.tri([V(0, h - .06, 0), P(a, r1 - .06, h - .10), P(b, r1 - .06, h - .10)], [(0, 0), (.4, 0), (.4, .4)], "dirt", V(.9, .9, .9))
        if near:
            for y in (.10, .40):
                rr = r0 + (r1 - r0) * y / h + .012; m.quad(P(a, rr, y - .025), P(b, rr, y - .025), P(b, rr + .004, y + .025), P(a, rr + .004, y + .025), (0, 0), (1, 0), (1, 1), (0, 1), "flat", IRON * 1.2)
    pts = [(np.cos(q * 2.4) * .16 * np.sqrt(q + .4), h - .10, np.sin(q * 2.4) * .16 * np.sqrt(q + .4)) for q in range(14 if near else 5)]
    tufts(m, pts, (.34, .52), "flower", V(1.1, 1.1, 1.05))
    return m


def tora(near=True):
    """tronco que o mar devolveu: claro, torto, com dois tocos de galho"""
    m = M(161); n = 7 if near else 4; pts = [V(-2.1, .16, .1), V(-.7, .22, -.05), V(.8, .20, .08), V(2.0, .30, -.12)]; rd = [.13, .23, .21, .10]
    lad = lambda i, k: pts[i] + (Y * np.sin(2 * np.pi * k / n) + Z * np.cos(2 * np.pi * k / n)) * rd[i]
    for i in range(3):
        for k in range(n): m.quad(lad(i, k), lad(i + 1, k), lad(i + 1, k + 1), lad(i, k + 1), (i * .5, .01 + .05 * k), (i * .5 + .5, .01 + .05 * k), (i * .5 + .5, .06 + .05 * k), (i * .5, .06 + .05 * k), "wood", V(1.62, 1.92, 2.25) * m.r.uniform(.90, 1.08))
    for i, s in ((0, -1), (3, 1)):
        for k in range(n):
            q = [pts[i], lad(i, k), lad(i, k + 1)]; q = q if s < 0 else [q[0], q[2], q[1]]; m.tri(q, [(.75, .70), (.80, .66), (.80, .74)], "wood", V(1.4, 1.5, 1.6))
    if near:
        for a, b, w in (((-.3, .3, 0), (.1, .95, .35), .10), ((1.1, .25, 0), (1.5, .55, -.55), .08)): beam(m, a, b, w, w, w1=.03, h1=.03, strip=LIGHT, tint=V(1.55, 1.85, 2.15), caps=(0, 0), seg=1)
    return m


# ---------------------------------------------------------------- baus: base e tampa separadas (a tampa gira na dobradica de tras)
BL, BP = 1.04, .70                                          # largura e fundo
LATAO, FERRO, CHUMBO, OURO = V(138, 104, 48), V(74, 72, 74), V(92, 100, 98), V(236, 184, 62)
ESTB = {   # madeira, metal, altura da base, altura do arco da tampa, onde vao as cintas
    "ferro": dict(mad=V(1.30, 1.18, 1.02), met=FERRO, hb=.46, arco=.34, cintas=(-.47, -.17, .17, .47), w=.075),
    "norte": dict(mad=V(.94, .90, .92), met=CHUMBO, hb=.52, arco=.25, cintas=(-.40, 0.0, .40), w=.085),
    "latao": dict(mad=V(1.26, .92, .78), met=LATAO, hb=.44, arco=.36, cintas=(-.485, -.24, 0.0, .24, .485), w=.06)}


def rebite(m, c, n, r, cor):
    """cabeca de prego: piramide baixa"""
    n = unit(n); a = unit(np.cross(n, Y if abs(n[1]) < .9 else X)); b = np.cross(n, a); c = V(c); k = [c + a * r * i + b * r * j for i, j in ((1, 1), (-1, 1), (-1, -1), (1, -1))]
    for i in range(4): m.tri([k[i], k[(i + 1) % 4], c + n * r * .75], [(0, 0), (1, 0), (0, 1)], "flat", cor * (1.18 if i % 2 else .92), cast=False)


def argola(m, c, d, out, w, cor):
    """alca de ferro caida: dois olhais e a barra"""
    c, d, o = V(c), unit(d), unit(out)
    for s in (1, -1): flat_box(m, c + d * w * s + o * .02, (d, Y, o), (.022, .03, .02), cor); flat_box(m, c + d * w * s * .93 + o * .035 - Y * .05, (d, Y, o), (.010, .045, .010), cor * 1.1, "xXz")
    flat_box(m, c - Y * .10 + o * .035, (d, Y, o), (w * .95, .012, .012), cor * 1.1, "yYz")


def cadeado(m, c, cor):
    c = V(c); flat_box(m, c, (X, Y, Z), (.055, .055, .022), cor * 1.25, "xXyYz"); flat_box(m, c + V(0, -.01, .024), (X, Y, Z), (.010, .020, .003), V(16, 14, 13), "z")
    for s in (1, -1): flat_box(m, c + V(.032 * s, .085, 0), (X, Y, Z), (.010, .035, .010), cor * 1.1, "xXz")
    flat_box(m, c + V(0, .118, 0), (X, Y, Z), (.042, .010, .010), cor * 1.2, "yYz")


def bau_base(est, near=True):
    E = ESTB[est]; m = M(191); r = m.r; h, met, mad = E["hb"], E["met"], E["mad"]; hx, hz = BL / 2, BP / 2; y0 = .05
    nt = 3 if near else 1
    for A, B, o in (((-hx, hz), (hx, hz), Z), ((hx, -hz), (-hx, -hz), -Z), ((hx, hz), (hx, -hz), X), ((-hx, -hz), (-hx, hz), -X)):
        a, b = V(A[0], 0, A[1]), V(B[0], 0, B[1]); L = np.linalg.norm(b - a)
        for k in range(nt):
            ya, yb = y0 + (h - y0) * k / nt, y0 + (h - y0) * (k + 1) / nt; u = r.rand(); f = LIGHT if (k + int(L * 9)) % 2 else DARK; e = .006 if near else 0
            m.quad(a + Y * (ya + e), b + Y * (ya + e), b + Y * (yb - e), a + Y * (yb - e), (u, f[1]), (u + L * WU, f[1]), (u + L * WU, f[0]), (u, f[0]), "wood", mad * (1.55 if f is DARK else 1.0) * r.uniform(.90, 1.08))
    if near: flat_box(m, (0, (y0 + h) / 2, 0), (X, Y, Z), (hx - .014, (h - y0) / 2, hz - .014), V(20, 15, 12), "xXzZ")      # frestas
    m.quad(V(-hx, y0, -hz), V(hx, y0, -hz), V(hx, y0, hz), V(-hx, y0, hz), (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(24, 18, 14))
    bx = lambda c, half, f="xXyYzZ", k=1.0: flat_box(m, c, (X, Y, Z), half, met * k * r.uniform(.94, 1.06), f)
    t = .011; w = E["w"]
    for y, q in ((h - .028, .030), (y0 + .030, .032)):         # cintas da borda e do fundo
        for s in (1, -1): bx((0, y, s * hz), (hx + t, q, t), "yYz" if s > 0 else "yYZ"); bx((s * hx, y, 0), (t, q, hz + t), "yYx" if s > 0 else "yYX")
    for x in E["cintas"]:
        for s in (1, -1):
            c = np.clip(x, -hx + w / 2 - t, hx - w / 2 + t)
            if near or s > 0: bx((c, (y0 + h) / 2, s * (hz + .003)), (w / 2, (h - y0) / 2, t), "xXz" if s > 0 else "xXZ", 1.04)
    for sx in (1, -1):
        for sz in (1, -1):
            if near: bx((sx * (hx + .003), (y0 + h) / 2, sz * (hz - w / 2 + t)), (t, (h - y0) / 2, w / 2), "x" if sx > 0 else "X", 1.02)
    if est == "norte":                                       # cavalete: pes largos e escoras entalhadas
        for s in (1, -1):
            beam(m, (s * (hx - .02), .055, -hz - .17), (s * (hx - .02), .055, hz + .17), .20, .13, tint=V(1.05, .98, .95), caps=(1, 1), seg=1)
            for z in (1, -1): beam(m, (s * (hx - .03), .10, z * (hz + .11)), (s * (hx - .03), h - .05, z * (hz + .035)), .11, .06, up=(0, 0, 1), tint=V(1.10, 1.0, .95), caps=(0, 0), seg=1)
    elif est == "latao":
        for sx in (1, -1):
            for sz in (1, -1): flat_box(m, (sx * (hx - .06), .022, sz * (hz - .06)), (X, Y, Z), (.040, .034, .040), met * .9)
    if near:
        for x in E["cintas"]:
            c = np.clip(x, -hx + w / 2 - t, hx - w / 2 + t)
            for y in (y0 + .030, h - .028): rebite(m, (c, y, hz + t + .002), Z, .020, met * 1.3)
        for sx in (1, -1):
            for z in (-hz + w / 2, hz - w / 2):
                for y in (y0 + .030, h - .028): rebite(m, (sx * (hx + t + .002), y, z), X * sx, .020, met * 1.3)
            argola(m, (sx * (hx + .004), h * .62, 0), Z, X * sx, .10, met * 1.05)
        if est == "latao":                                   # treliça dos lados e da frente
            for sx in (1, -1):
                for k in (-1, 1): beam(m, (sx * (hx + .010), y0 + .06, k * .24), (sx * (hx + .010), h - .06, k * .03), .010, .018, up=X, mat="flat", tint=met, caps=(0, 0), seg=1); beam(m, (sx * (hx + .010), y0 + .06, k * .03), (sx * (hx + .010), h - .06, k * .24), .010, .018, up=X, mat="flat", tint=met, caps=(0, 0), seg=1)
            for c in (-.365, .365):
                for k in (-1, 1): beam(m, (c - .08 * k, y0 + .07, hz + .010), (c + .08 * k, h - .07, hz + .010), .018, .010, mat="flat", tint=met, caps=(0, 0), seg=1)
        if est == "norte":
            for x in (-.21, .21): argola(m, (x, h * .72, hz + .004), X, Z, .055, met * .9)
    # por dentro: fundo escuro e o ouro (so aparece com a tampa aberta)
    i = .045
    for A, B in (((-hx + i, hz - i), (hx - i, hz - i)), ((hx - i, -hz + i), (-hx + i, -hz + i)), ((hx - i, hz - i), (hx - i, -hz + i)), ((-hx + i, -hz + i), (-hx + i, hz - i))):
        a, b = V(A[0], 0, A[1]), V(B[0], 0, B[1]); m.quad(b + Y * (h - .20), a + Y * (h - .20), a + Y * h, b + Y * h, (0, .34), (.5, .34), (.5, .5), (0, .5), "wood", V(.62, .54, .48))
    for A, B, C, D in (((-hx, hz), (hx, hz), (hx - i, hz - i), (-hx + i, hz - i)), ((hx, -hz), (-hx, -hz), (-hx + i, -hz + i), (hx - i, -hz + i)), ((hx, hz), (hx, -hz), (hx - i, -hz + i), (hx - i, hz - i)), ((-hx, -hz), (-hx, hz), (-hx + i, hz - i), (-hx + i, -hz + i))):
        m.quad(*[V(p[0], h, p[1]) for p in (A, B, C, D)], (0, .34), (.5, .34), (.5, .36), (0, .36), "wood", V(.95, .85, .78))
    nx, nz = (7, 5) if near else (2, 1); H = lambda a, b: h - .13 + .11 * max(0.0, 1 - (a * a * 1.1 + b * b * 1.2)) + .012 * np.sin(a * 17 + b * 9)
    for a in range(nx):
        for b in range(nz):
            P = lambda q, w_: V((q / nx * 2 - 1) * (hx - i), H(q / nx * 2 - 1, w_ / nz * 2 - 1), (w_ / nz * 2 - 1) * (hz - i)); m.quad(P(a, b + 1), P(a + 1, b + 1), P(a + 1, b), P(a, b), (0, 0), (1, 0), (1, 1), (0, 1), "flat", OURO * r.uniform(.62, 1.18))
    if near:
        for k in range(16):                                    # moedas por cima do monte
            a, b = r.uniform(-.75, .75), r.uniform(-.72, .72); c = V(a * (hx - i), H(a, b) + .012, b * (hz - i)); n = unit(V(r.uniform(-.5, .5), 1, r.uniform(-.5, .5))); u = unit(np.cross(n, Z)); v = np.cross(n, u); R_ = .034
            m.quad(*[c + (u * np.cos(q) + v * np.sin(q)) * R_ for q in (0, np.pi / 2, np.pi, 1.5 * np.pi)], (0, 0), (1, 0), (1, 1), (0, 1), "flat", OURO * r.uniform(1.0, 1.35))
    return m


def bau_tampa(est, near=True):
    """tampa em arco. Sai girada: a frente e +x e a dobradica fica na origem, para o jogo abrir com a inclinacao do objeto"""
    E = ESTB[est]; m = M(193); m.chao = -9.0; r = m.r; h, met, mad, ar = E["hb"], E["met"], E["mad"], E["arco"]; hx, hz = BL / 2 + .012, BP / 2 + .012; hb = .075; R3 = np.array([[0, 0, 1.0], [0, 1, 0], [-1.0, 0, 0]]); m.X = (R3, R3 @ V(0, 0, hz))
    n = 8 if near else 4; th = [np.pi * k / n for k in range(n + 1)]; P = lambda x, a, k=0.0: V(x, hb + np.sin(a) * (ar + k), np.cos(a) * (hz + k)); L = 2 * hx
    for s in (1, -1): m.quad(*([V(-hx, 0, hz), V(hx, 0, hz), V(hx, hb, hz), V(-hx, hb, hz)] if s > 0 else [V(hx, 0, -hz), V(-hx, 0, -hz), V(-hx, hb, -hz), V(hx, hb, -hz)]), (0, .02), (L * WU, .02), (L * WU, .10), (0, .10), "wood", mad)
    for k in range(n):
        u, v0 = r.rand(), .01 + .036 * (k % 8); kk = r.uniform(.88, 1.10); m.quad(P(-hx, th[k]), P(hx, th[k]), P(hx, th[k + 1]), P(-hx, th[k + 1]), (u, v0), (u + L * WU, v0), (u + L * WU, v0 + .034), (u, v0 + .034), "wood", mad * kk)
        m.quad(P(hx, th[k], -.02), P(-hx, th[k], -.02), P(-hx, th[k + 1], -.02), P(hx, th[k + 1], -.02), (0, .34), (.6, .34), (.6, .38), (0, .38), "wood", V(.50, .42, .38))       # por dentro
        for s in (1, -1):
            q = [V(s * hx, hb, 0), P(s * hx, th[k]), P(s * hx, th[k + 1])]; q = q if s < 0 else [q[0], q[2], q[1]]; m.tri(q, [((p[2] + .4) * WU, .02 + (p[1] - hb) * .55) for p in q], "wood", mad * .92)
    for s in (1, -1): q = [V(s * hx, 0, hz), V(s * hx, 0, -hz), V(s * hx, hb, -hz), V(s * hx, hb, hz)]; m.quad(*(q if s > 0 else [q[1], q[0], q[3], q[2]]), (0, .02), (hz * 2 * WU, .02), (hz * 2 * WU, .10), (0, .10), "wood", mad * .92)
    bx = lambda c, half, f="xXyYzZ", k=1.0: flat_box(m, c, (X, Y, Z), half, met * k * r.uniform(.94, 1.06), f)
    t = .011; w = E["w"]
    for s in (1, -1): bx((0, .032, s * hz), (hx + t, .030, t), "yYz" if s > 0 else "yYZ"); bx((s * hx, .032, 0), (t, .030, hz + t), "yYx" if s > 0 else "yYX")
    for x in E["cintas"]:                                    # cintas por cima do arco
        c = np.clip(x, -hx + w / 2 - t, hx - w / 2 + t); a, b = c - w / 2, c + w / 2; K = met * 1.05
        for k in range(n):
            m.quad(P(a, th[k], t), P(b, th[k], t), P(b, th[k + 1], t), P(a, th[k + 1], t), (0, 0), (1, 0), (1, 1), (0, 1), "flat", K)
            if near:
                m.quad(P(b, th[k], t), P(b, th[k], -.002), P(b, th[k + 1], -.002), P(b, th[k + 1], t), (0, 0), (1, 0), (1, 1), (0, 1), "flat", K * .85); m.quad(P(a, th[k], -.002), P(a, th[k], t), P(a, th[k + 1], t), P(a, th[k + 1], -.002), (0, 0), (1, 0), (1, 1), (0, 1), "flat", K * .85)
        if near:
            for a_ in (.35, 1.0, np.pi - 1.0, np.pi - .35) if abs(c) < .3 else (.35, .9, 1.571, np.pi - .9, np.pi - .35): rebite(m, P(c, a_, t + .001), V(0, np.sin(a_), np.cos(a_)), .020, met * 1.3)
    if near and est != "norte":                              # arco de metal nas pontas
        for s in (1, -1):
            for k in range(n):
                f = lambda q, a_: V(s * (hx + .008), hb + np.sin(a_) * ar * q, np.cos(a_) * hz * q); q = [f(1.02, th[k]), f(1.02, th[k + 1]), f(.80, th[k + 1]), f(.80, th[k])]; m.quad(*(q if s < 0 else q[::-1]), (0, 0), (1, 0), (1, 1), (0, 1), "flat", met * 1.0)
                if est == "latao" and k % 2 == 0: p0, p1 = f(.80, th[k]), f(.30, (th[k] + th[k + 1]) / 2); beam(m, p0, p1, .010, .016, up=X, mat="flat", tint=met, caps=(0, 0), seg=1)
    if est == "norte":                                       # cabecas de dragao nas pontas da cumeeira
        for s in (1, -1): bc.dragon(m, (s * (hx - .10), hb + ar - .03, 0), (s, 0, 0), .24 if near else .22, .06, V(.80, .74, .76), small=2)
    if near:                                                  # fecho, chapa e cadeado
        flat_box(m, (0, .01, hz + .022), (X, Y, Z), (.050, .075, .010), met * 1.12, "xXyYz"); cadeado(m, (0, -.115, hz + .040), met * 1.1 if est != "latao" else V(120, 104, 74))
    else: flat_box(m, (0, -.05, hz + .02), (X, Y, Z), (.055, .10, .012), met * 1.1, "xXz")
    return m


# ---------------------------------------------------------------- poco de degraus
def anel(m, r0, r1, y0, y1, n, mat, tint, dentro=False, uvs=.55, jit=0.0, fase=0.0, topo=True):
    """aro de pedras: parede de fora (e de dentro) e o topo"""
    for k in range(n):
        a, b = 2 * np.pi * (k + fase) / n, 2 * np.pi * (k + 1 + fase) / n; P = lambda t, r, y: V(np.sin(t) * r, y, np.cos(t) * r); kk = V(tint) * m.r.uniform(.84, 1.14); L = r1 * (b - a); dy = m.r.uniform(-jit, jit); u = m.r.rand()
        m.quad(P(a, r1, y0), P(b, r1, y0), P(b, r1, y1 + dy), P(a, r1, y1 + dy), (u, 0), (u + L * uvs, 0), (u + L * uvs, -(y1 - y0) * uvs), (u, -(y1 - y0) * uvs), mat, kk)
        if topo: m.quad(P(a, r1, y1 + dy), P(b, r1, y1 + dy), P(b, r0, y1 + dy), P(a, r0, y1 + dy), (u, 0), (u + L * uvs, 0), (u + L * uvs, (r1 - r0) * uvs), (u, (r1 - r0) * uvs), mat, kk * 1.08)
        if dentro: m.quad(P(b, r0, y0), P(a, r0, y0), P(a, r0, y1 + dy), P(b, r0, y1 + dy), (u, 0), (u + L * uvs, 0), (u + L * uvs, -(y1 - y0) * uvs), (u, -(y1 - y0) * uvs), mat, kk * .8)


def poco(near=True):
    """poco de pedra sobre tres degraus redondos, com o sarilho, a corda e o balde"""
    m = M(171); m.musgo = 1.9; n = 16 if near else 8; t = V(1.02, 1.0, .94)
    for k, (r, h) in enumerate(((1.62, .17), (1.38, .34), (1.16, .50)) if near else ((1.62, .17), (1.28, .42))): anel(m, r - (.30 if near else .52), r, -.25 if k == 0 else h - .19, h, n, "stone", t * (.94 + .03 * k), jit=.012 if near else 0, fase=.5 * k)
    if near:
        for k in range(3): anel(m, .68, .92, .50 + .26 * k, .76 + .26 * k, 12, "stone", t, dentro=k == 2, uvs=.62, jit=0, fase=.5 * (k % 2), topo=False)
        anel(m, .66, .95, 1.26, 1.36, 12, "stone", t * 1.08, dentro=True, jit=.014)
    else: anel(m, .68, .92, .42, 1.34, 8, "stone", t, dentro=True)
    nn = 12 if near else 6                               # agua la embaixo
    for k in range(nn):
        a, b = 2 * np.pi * k / nn, 2 * np.pi * (k + 1) / nn; m.tri([V(0, .86, 0), V(np.sin(a) * .70, .86, np.cos(a) * .70), V(np.sin(b) * .70, .86, np.cos(b) * .70)], [(0, 0), (1, 0), (0, 1)], "flat", V(16, 22, 24))
    w = V(.76, .70, .66)
    for s in (1, -1):
        beam(m, (s * .80, .50, 0), (s * .80, 2.42, 0), .20, .20, tint=w, caps=(0, 1), seg=3 if near else 1)
        if near: beam(m, (s * .80, 2.36, 0), (s * .80, 2.54, 0), .25, .25, tint=w * .9, caps=(1, 1), seg=1)
        beam(m, (s * .74, 1.70, 0), (s * .36, 2.14, 0), .09, .11, tint=w * .9, caps=(0, 0), seg=1)
    ns = 8 if near else 4; ry = 2.18; P = lambda k, x, r: V(x, ry + np.sin(2 * np.pi * k / ns) * r, np.cos(2 * np.pi * k / ns) * r)
    for k in range(ns): m.quad(P(k, -1.04, .095), P(k, 1.04, .095), P(k + 1, 1.04, .095), P(k + 1, -1.04, .095), (0, .05 + k * .03), (.9, .05 + k * .03), (.9, .08 + k * .03), (0, .08 + k * .03), "wood", w * 1.1, nu=3 if near else 1)
    corda = V(168, 140, 96)
    if near:
        for q in range(6):
            x0, x1 = -.27 + .09 * q, -.19 + .09 * q
            for k in range(ns):
                xm = (x0 + x1) / 2; m.quad(P(k, x0, .125), P(k, xm, .15), P(k + 1, xm, .15), P(k + 1, x0, .125), (0, 0), (1, 0), (1, 1), (0, 1), "flat", corda * .8); m.quad(P(k, xm, .15), P(k, x1, .125), P(k + 1, x1, .125), P(k + 1, xm, .15), (0, 0), (1, 0), (1, 1), (0, 1), "flat", corda)
        flat_box(m, (.10, 1.92, .14), (X, Y, Z), (.014, .28, .014), corda, "xXzZ")
        for k in range(8):                               # balde
            a, b = 2 * np.pi * k / 8, 2 * np.pi * (k + 1) / 8; Q = lambda t, r, y: V(.10 + np.sin(t) * r, y, .14 + np.cos(t) * r)
            m.quad(Q(a, .13, 1.24), Q(b, .13, 1.24), Q(b, .17, 1.52), Q(a, .17, 1.52), (k * .1, .02), (k * .1, .08), (k * .1 + .13, .08), (k * .1 + .13, .02), "wood", w * m.r.uniform(.85, 1.1)); m.quad(Q(b, .15, 1.30), Q(a, .15, 1.30), Q(a, .155, 1.52), Q(b, .155, 1.52), (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(40, 32, 26))
            for y in (1.29, 1.46): m.quad(Q(a, .137 + (y - 1.24) * .143, y - .014), Q(b, .137 + (y - 1.24) * .143, y - .014), Q(b, .139 + (y - 1.24) * .143, y + .014), Q(a, .139 + (y - 1.24) * .143, y + .014), (0, 0), (1, 0), (1, 1), (0, 1), "flat", IRON * 1.4)
        for s in (1, -1): beam(m, (.10 + .16 * s, 1.52, .14), (.10, 1.68, .14), .014, .014, mat="flat", tint=IRON * 1.5, caps=(0, 0), seg=1)
        flat_box(m, (1.10, ry, 0), (X, Y, Z), (.09, .028, .028), IRON * 1.4, "xyYzZ"); flat_box(m, (1.17, ry - .15, .10), (X, unit(V(0, -1, .7)), unit(V(0, .7, 1))), (.02, .19, .026), IRON * 1.4); flat_box(m, (1.27, ry - .30, .205), (X, Y, Z), (.12, .026, .026), IRON * 1.5)
    return m


# ---------------------------------------------------------------- ponte
def ponte(near=True, L=7.6, W=1.75):
    """ponte de madeira sobre dois pegoes de pedra; o tabuleiro corre em z, com o meio um palmo mais alto. y = 0 e o nivel da estrada"""
    m = M(181); t = V(.96, .92, .88); arco = lambda z: .34 * (1 - (z / L) ** 2) + .05; n = 26 if near else 6
    for i in range(n):
        z0, z1 = -L + 2 * L * i / n, -L + 2 * L * (i + 1) / n; a, b = arco(z0), arco(z1); k = m.r.uniform(.80, 1.14); u = m.r.rand(); e = .012 if near else 0; w = W + (m.r.uniform(-.05, .06) if near else 0); s0 = LIGHT if m.r.rand() < .65 else DARK
        m.quad(V(-w, b, z1 - e), V(w, b, z1 - e), V(w, a, z0 + e), V(-w, a, z0 + e), (u, s0[0]), (u + 2 * w * WU, s0[0]), (u + 2 * w * WU, s0[1]), (u, s0[1]), "wood", t * k, nu=2 if near else 1)
        for s in (1, -1):
            q = [V(s * w, a - .09, z0 + e), V(s * w, b - .09, z1 - e), V(s * w, b, z1 - e), V(s * w, a, z0 + e)]; q = q if s < 0 else [q[1], q[0], q[3], q[2]]; m.quad(*q, *[(.68, .64), (.80, .64), (.80, .70), (.68, .70)], "wood", V(.8, .75, .7))
    for s in (1, -1):
        zs = np.linspace(-L, L, 7 if near else 3)
        for j in range(len(zs) - 1): beam(m, (s * (W - .35), arco(zs[j]) - .24, zs[j]), (s * (W - .35), arco(zs[j + 1]) - .24, zs[j + 1]), .22, .30, tint=t * .72, caps=(0, 0), seg=1)
        ps = np.linspace(-L + .3, L - .3, 7 if near else 4)
        for z in ps: beam(m, (s * (W - .02), arco(z) - .30, z), (s * (W - .02), arco(z) + 1.02, z), .13, .13, tint=t * .86, caps=(0, 1), seg=1)
        for j in range(len(ps) - 1):
            a, b = ps[j], ps[j + 1]
            for h, d in ((.98, .10), (.52, .08)): beam(m, (s * (W - .02), arco(a) + h, a - .05), (s * (W - .02), arco(b) + h, b + .05), .07, d, tint=t * m.r.uniform(.9, 1.1), caps=(0, 0), seg=1)
    for z in (-3.0, 3.0):                                # cavaletes no leito
        for s in (1, -1): beam(m, (s * (W + .10), -2.7, z), (s * (W - .45), arco(z) - .30, z), .20, .20, tint=t * .60, caps=(0, 0), seg=2 if near else 1)
        beam(m, (-W - .1, arco(z) - .42, z), (W + .1, arco(z) - .42, z), .20, .22, tint=t * .66, seg=1)
        if near: beam(m, (-W - .02, -1.7, z + .12), (W - .1, arco(z) - .55, z + .12), .07, .13, tint=t * .62, seg=1)
    for z in (-L, L):                                    # encontros de pedra
        s = np.sign(z); flat_box(m, (0, -.86, z - s * .15), (X, Y, Z), (W + .30, .86, .75), None, "xXzZ", "stone", .55, V(.96, .95, .92))
        m.quad(V(-W - .3, 0.0, z + .60 if s < 0 else z + .60), V(W + .3, 0.0, z + .60), V(W + .3, 0.0, z - .90), V(-W - .3, 0.0, z - .90), (0, 0), (2, 0), (2, .8), (0, .8), "stone", V(.95, .94, .9))
        if near:
            for k in range(8): stone(m, ((W + .26) * (1 if k % 2 else -1) + m.r.uniform(-.1, .1), .10 - .4 * (k // 2) * .5, z + m.r.uniform(-.5, .5)), (.52, .40, .60), m.r.uniform(-.3, .3), .04, "xXzZy")
    return m


# ---------------------------------------------------------------- castelo
EST = {"A": dict(par="stone", uvs=.40, tom=V(1.16, 1.07, .94), qn=V(1.30, 1.20, 1.05), teto=V(.74, .76, .84)), "B": dict(par="tijolo", uvs=.40, tom=V(1.24, 1.08, .86), qn=V(1.40, 1.24, 1.0), teto=V(1.75, .74, .50))}
MAT["tijolo"] = (TX["TX_MASONRY"], np.ones(3) * MAT["stone"][1].mean() * 1.06)


def parede(m, a, b, y0, y1, E, tint=1.0, nu=1, nv=2, u0=0.0):
    """pano de muralha de a a b (x, z), visto da direita de quem anda de a para b"""
    a, b = V(a[0], 0, a[1]), V(b[0], 0, b[1]); L = np.linalg.norm(b - a); s = E["uvs"]
    m.quad(a + Y * y0, b + Y * y0, b + Y * y1, a + Y * y1, (u0, -y0 * s), (u0 + L * s, -y0 * s), (u0 + L * s, -y1 * s), (u0, -y1 * s), E["par"], E["tom"] * tint, nu=nu, nv=nv)


def bloco(m, c, h, E, faces="xXzZy", tint=1.0, ax=(X, Y, Z)): flat_box(m, c, ax, h, None, faces, E["par"], E["uvs"], E["qn"] * tint * m.r.uniform(.93, 1.07))


def seteira(m, c, out, h=1.1):
    o = unit(out); d = np.cross(Y, o); c = V(c); P = lambda x, y, z: c + d * x + Y * y + o * z
    m.quad(P(-.09, -h / 2, .03), P(.09, -h / 2, .03), P(.09, h / 2, .03), P(-.09, h / 2, .03), (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(14, 13, 14))
    for s in (1, -1): flat_box(m, P(s * .19, 0, .05), (d, Y, o), (.09, h / 2 + .10, .07), None, "xXz", "stone", .6, V(1.25, 1.2, 1.12))


def ameias(m, a, b, y, E, near, w=1.0, gap=.85, h=1.0, th=.45):
    """dentes ao longo de a-b (x, z), na beira de fora (direita de quem anda)"""
    a, b = V(a[0], 0, a[1]), V(b[0], 0, b[1]); L = np.linalg.norm(b - a); d = (b - a) / L; o = np.cross(Y, d) * -1; n = max(1, int(round(L / (w + gap)))); p = L / n
    for i in range(n): bloco(m, a + d * p * (i + .5) - o * (th / 2 - .06) + Y * (y + h / 2), (w * p / (w + gap) / 2, h / 2, th / 2), E, "xXzZy" if near else "xXzy", ax=(d, Y, o))
    q = a - o * (th / 2 - .06) + Y * (y + .14); bloco(m, q + d * L / 2, (L / 2, .14, th / 2), E, "zZy", .94, (d, Y, o))


def torre(est="A", near=True, r=3.3, h=12.0, seed=201, teto=None, porta=False):
    """torre redonda: base alargada, corpo, colar saliente com ameias; com teto, cone de telha"""
    m = M(seed); m.musgo = .45; E = EST[est]; n = 14 if near else 8; A = [2 * np.pi * (k + .5) / n for k in range(n + 1)]; P = lambda t, q, y: V(np.sin(t) * q, y, np.cos(t) * q); s = E["uvs"]; teto = teto if teto is not None else est == "B"
    per = 2 * np.pi * r; ur = max(1, round(per * s)) / n
    def faixa(q0, q1, y0, y1, tint, nv=1):
        for k in range(n): m.quad(P(A[k], q0, y0), P(A[k + 1], q0, y0), P(A[k + 1], q1, y1), P(A[k], q1, y1), (k * ur, -y0 * s), (k * ur + ur, -y0 * s), (k * ur + ur, -y1 * s), (k * ur, -y1 * s), E["par"], E["tom"] * tint, nv=nv, nrm=[P(A[k], 1, .2), P(A[k + 1], 1, .2), P(A[k + 1], 1, .2), P(A[k], 1, .2)])
    faixa(r + .55, r + .29, -4.6, 0.0, .92); faixa(r + .29, r, 0.0, 1.6, .95); faixa(r, r, 1.6, h, 1.0, 3 if near else 1); faixa(r, r + .42, h, h + .55, .80); faixa(r + .42, r + .42, h + .55, h + 1.25, 1.04)
    top = h + 1.25
    if near:
        for k in range(n):                              # misulas debaixo do colar
            t = A[k]; o = P(t, 1, 0); bloco(m, P(t, r + .20, h + .10), (.16, .34, .24), E, "xXzY", .86, (np.cross(Y, o), Y, o))
    if teto:
        H = r * 1.75; q = r + .95; nt = n; ut = 2.0
        for k in range(nt):
            for (q0, y0, q1, y1, v0, v1) in ((q, top - .15, q * .52, top + H * .46, .745, .25), (q * .52, top + H * .46, .02, top + H, .745, .0)) if near else ((q, top - .15, .02, top + H, .745, 0.0),):
                m.quad(P(A[k], q0, y0), P(A[k + 1], q0, y0), P(A[k + 1], q1, y1), P(A[k], q1, y1), (k * .55, v0), (k * .55 + .55, v0), (k * .55 + .55, v1), (k * .55, v1), "nord", E["teto"] * m.r.uniform(.90, 1.08))
            m.tri([P(A[k + 1], q, top - .15), P(A[k], q, top - .15), V(0, top + .30, 0)], [(0, .35), (.4, .35), (.2, .55)], "wood", V(.5, .46, .44))
        beam(m, (0, top + H - .1, 0), (0, top + H + 1.3, 0), .09, .09, w1=.03, h1=.03, mat="flat", tint=IRON * 1.3, caps=(0, 0), seg=1)
    else:
        for k in range(n): m.tri([V(0, top - .35, 0), P(A[k], r + .42, top - .35), P(A[k + 1], r + .42, top - .35)], [(0, 0), (1.4, 0), (1.4, 1)], "stone", V(.82, .82, .82))
        for k in range(0, n, 2):
            t = (A[k] + A[k + 1]) / 2; o = P(t, 1, 0); w = np.pi * (r + .42) / n * 1.02; bloco(m, P(t, r + .18, top + .45), (w, .50, .24), E, "xXzZy", 1.0, (np.cross(Y, o), Y, o))
        for k in range(n): m.quad(P(A[k + 1], r - .06, top - .35), P(A[k], r - .06, top - .35), P(A[k], r - .06, top), P(A[k + 1], r - .06, top), (0, 0), (.6, 0), (.6, .2), (0, .2), E["par"], E["tom"] * .8); m.quad(P(A[k], r + .42, top), P(A[k + 1], r + .42, top), P(A[k + 1], r - .06, top), P(A[k], r - .06, top), (0, 0), (.6, 0), (.6, .2), (0, .2), E["par"], E["qn"])
    if near:
        for t, y in ((0.0, 5.0), (1.6, 7.6), (3.2, 5.2), (4.7, 8.2)): seteira(m, P(t, r * np.cos(np.pi / n) + .01, y), P(t, 1, 0))
    return m


def muro(est="A", near=True, L=7.85, h=7.2, th=1.7, seed=211):
    """lance de muralha ao longo de x, com a frente em +z: talude, pano, passadico e ameias"""
    m = M(seed); m.musgo = .45; E = EST[est]; a, b = -L / 2 - .05, L / 2 + .05; z = th / 2; s = E["uvs"]; nu = 3 if near else 1
    for y0, y1 in ((-3.0, 0.0), (0.0, 1.4)):
        f = lambda y: z + .45 * (1.4 - y) / 4.4; m.quad(V(a, y0, f(y0)), V(b, y0, f(y0)), V(b, y1, f(y1)), V(a, y1, f(y1)), (0, -y0 * s), (L * s, -y0 * s), (L * s, -y1 * s), (0, -y1 * s), E["par"], E["tom"] * .94, nu=nu)
    parede(m, (a, z), (b, z), 1.4, h, E, 1.0, nu, 2 if near else 1); parede(m, (b, -z), (a, -z), -3, 0, E, .94, nu); parede(m, (b, -z), (a, -z), 0, h, E, .94, nu, 2 if near else 1)
    m.quad(V(a, h, z), V(b, h, z), V(b, h, -z), V(a, h, -z), (0, 0), (L * s, 0), (L * s, th * s), (0, th * s), "stone", V(.90, .90, .90), nu=nu)
    ameias(m, (a, z + .08), (b, z + .08), h, E, near)
    if near:
        for x in np.linspace(a + .9, b - .9, 6): bloco(m, (x, h - .28, z + .10), (.16, .20, .16), E, "xXzY", .86)
        seteira(m, (0, 3.9, z), (0, 0, 1)); m.quad(V(a, h - .10, z + .13), V(b, h - .10, z + .13), V(b, h + .02, z + .13), V(a, h + .02, z + .13), (0, 0), (L * s, 0), (L * s, .05), (0, .05), E["par"], E["qn"])
    return m


def portao(est="A", near=True, L=7.85, seed=221):
    """casa do portao: arco com a grade erguida, folhas abertas, duas meias torres. A frente (de fora) e +z"""
    m = M(seed); m.musgo = .45; E = EST[est]; s = E["uvs"]; h, w, ha, z0, z1 = 9.4, 1.75, 2.9, 2.2, -1.9; nu = 1
    arco = [(w * np.cos(t), ha + w * .92 * np.sin(t)) for t in np.linspace(0, np.pi, 9 if near else 5)]
    for zz, sg in ((z0, 1), (z1, -1)):                   # frente e fundo com o vao em arco
        for x0, x1 in ((-L / 2 - .05, -w), (w, L / 2 + .05)): [parede(m, *(((x0, zz), (x1, zz)) if sg > 0 else ((x1, zz), (x0, zz))), y0, y1, E, 1.0, 1, nv_, x0 * s) for y0, y1, nv_ in ((-3, 0, 1), (0, h, 3 if near else 1))]
        for i in range(len(arco) - 1):
            (xa, ya), (xb, yb) = arco[i], arco[i + 1]; q = [V(xb, yb, zz), V(xa, ya, zz), V(xa, h, zz), V(xb, h, zz)]; uv = [(p[0] * s, -p[1] * s) for p in q]
            if sg < 0: q = [q[1], q[0], q[3], q[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
            m.quad(*q, *uv, E["par"], E["tom"])
            if near and sg > 0:                          # aduelas
                c = V(0, ha, zz); f = lambda x, y, k: V(x * k, ha + (y - ha) * k, zz + .10); m.quad(f(xb, yb, 1.0), f(xa, ya, 1.0), f(xa, ya, 1.26), f(xb, yb, 1.26), (0, 0), (.25, 0), (.25, .22), (0, .22), E["par"], E["qn"] * m.r.uniform(.92, 1.1))
    for i in range(len(arco) - 1):                       # abobada
        (xa, ya), (xb, yb) = arco[i], arco[i + 1]; m.quad(V(xa, ya, z0), V(xb, yb, z0), V(xb, yb, z1), V(xa, ya, z1), (0, 0), (.4, 0), (.4, 4.1 * s), (0, 4.1 * s), "stone", V(.62, .60, .58), nv=2 if near else 1)
    for x, sg in ((-w, 1), (w, -1)):
        q = [V(x, -.6, z1), V(x, -.6, z0), V(x, ha, z0), V(x, ha, z1)]; uv = [(0, 0), (4.1 * s, 0), (4.1 * s, -3.5 * s), (0, -3.5 * s)]
        if sg > 0: q = [q[1], q[0], q[3], q[2]]
        m.quad(*q, *uv, "stone", V(.72, .70, .68), nu=2 if near else 1)
    parede(m, (-L / 2 - .05, z1), (-L / 2 - .05, z0), 5, h, E); parede(m, (L / 2 + .05, z0), (L / 2 + .05, z1), 5, h, E)
    m.quad(V(-L / 2, h, z0), V(L / 2, h, z0), V(L / 2, h, z1), V(-L / 2, h, z1), (0, 0), (L * s, 0), (L * s, 4 * s), (0, 4 * s), "stone", V(.86, .86, .86))
    ameias(m, (-L / 2 + 1.5, z0 + .30), (L / 2 - 1.5, z0 + .30), h, E, near); ameias(m, (L / 2, z1 - .05), (-L / 2, z1 - .05), h, E, near)
    n = 6 if near else 3                                  # meias torres
    for c in (-1, 1):
        cx = c * (L / 2 - 1.0); r = 1.45; P = lambda t, q, y: V(cx - np.cos(t) * q, y, z0 - .1 + np.sin(t) * q); A = np.linspace(0, np.pi, n + 1)
        for k in range(n):
            for q0, q1, y0, y1, tt in ((r + .35, r + .22, -3, 0, .92), (r + .22, r, 0, 1.4, .95), (r, r, 1.4, h + .6, 1.0), (r, r + .28, h + .6, h + 1.0, .82), (r + .28, r + .28, h + 1.0, h + 1.6, 1.03)): m.quad(P(A[k], q0, y0), P(A[k + 1], q0, y0), P(A[k + 1], q1, y1), P(A[k], q1, y1), (k * .30, -y0 * s), (k * .30 + .30, -y0 * s), (k * .30 + .30, -y1 * s), (k * .30, -y1 * s), E["par"], E["tom"] * tt, nv=2 if near and y1 - y0 > 4 else 1)
            m.tri([V(cx, h + 1.3, z0 - .1), P(A[k], r + .28, h + 1.3), P(A[k + 1], r + .28, h + 1.3)], [(0, 0), (.7, 0), (.7, .5)], "stone", V(.84, .84, .84))
            if k % 2 == 0: t = (A[k] + A[k + 1]) / 2; o = V(-np.cos(t), 0, np.sin(t)); bloco(m, P(t, r + .10, h + 2.0), (.36, .42, .18), E, "xXzZy", 1.0, (np.cross(Y, o), Y, o))
        if near: seteira(m, P(np.pi / 2, r + .01, 4.4), (0, 0, 1)); seteira(m, P(np.pi / 2, r + .01, 7.6), (0, 0, 1), .9)
    t = V(.80, .74, .68)
    if near:
        for x in np.linspace(-w + .18, w - .18, 8): beam(m, (x, 3.35, 1.5), (x, ha + w * .92 * np.sqrt(max(0, 1 - (x / w) ** 2)) + .05, 1.5), .06, .06, mat="flat", tint=IRON * 1.2, caps=(1, 0), seg=1)       # grade erguida
        for y in (3.55, 4.05): flat_box(m, (0, y, 1.5), (X, Y, Z), (w * (1 if y < 3.8 else .82), .04, .03), IRON * 1.2, "yYzZ")
        for c in (-1, 1): folha_x(m, (c * (w - .10), .02, -.65), (0, 0, c), (-c, 0, 0), 1.6, 3.0, V(.80, .70, .60), t)
        lantern(m, (-w - .55, 3.1, z0 + .02), (0, 0, 1), arm=.4, s=1.4); lantern(m, (w + .55, 3.1, z0 + .02), (0, 0, 1), arm=.4, s=1.4)
    else: m.lamps += [V(-w - .55, 2.8, z0 + .5), V(w + .55, 2.8, z0 + .5)]
    return m


def torreao(est="A", near=True, seed=231):
    """torre de menagem: corpo quadrado com quatro guaritas, janelas acesas, porta com escada; no estilo B, telhado de telha"""
    m = M(seed); m.musgo = .45; E = EST[est]; s = E["uvs"]; HX, HZ, h = 6.2, 5.2, 14.5; q = [(HX, HZ), (HX, -HZ), (-HX, -HZ), (-HX, HZ)]
    for i in range(4):
        a, b = V(*q[i]), V(*q[(i + 1) % 4]); L = np.linalg.norm(b - a); c = [V(p[0], 0, p[1]) for p in (a, b)]; o = unit(np.cross(c[1] - c[0], Y)) * -1; o = o if o @ (c[0] + c[1]) > 0 else -o
        A, B = (q[i], q[(i + 1) % 4]); A, B = (B, A) if np.cross(V(B[0] - A[0], 0, B[1] - A[1]), Y) @ o < 0 else (A, B)
        ex = lambda p, k: (p[0] + np.sign(p[0]) * k, p[1] + np.sign(p[1]) * k)
        for y0, y1 in ((-3.0, 0.0), (0.0, 1.8)):
            f = lambda P_, y: V(ex(P_, .5 * (1.8 - y) / 4.8)[0], y, ex(P_, .5 * (1.8 - y) / 4.8)[1]); m.quad(f(A, y0), f(B, y0), f(B, y1), f(A, y1), (0, -y0 * s), (L * s, -y0 * s), (L * s, -y1 * s), (0, -y1 * s), E["par"], E["tom"] * .95, nu=5 if near else 1)
        parede(m, A, B, 1.8, h, E, 1.0, 5 if near else 1, 6 if near else 1)
        e0, e1 = ex(A, .35), ex(B, .35); m.quad(V(A[0], h - .5, A[1]), V(B[0], h - .5, B[1]), V(e1[0], h, e1[1]), V(e0[0], h, e0[1]), (0, 0), (L * s, 0), (L * s, .3), (0, .3), E["par"], E["tom"] * .8, nu=2 if near else 1); parede(m, e0, e1, h, h + .8, E, 1.05, 2 if near else 1, 1); ameias(m, e0, e1, h + .8, E, near)
        d = V(B[0] - A[0], 0, B[1] - A[1]) / L
        if near:
            for f in (.3, .5, .7):
                for y in (5.0, 9.22):
                    p = V(A[0], y, A[1]) + d * L * f
                    if y < 7 and f == .5 and i % 2 == 0: continue                     # a porta e as costas dela
                    window(m, p, d, o, .62, 1.15, V(.7, .66, .62), (2, 3), None, depth=.12, rec=.035); flat_box(m, p + Y * .80 + o * .06, (d, Y, o), (.52, .13, .10), None, "xXyYz", "stone", .6, V(1.3, 1.24, 1.14)); flat_box(m, p - Y * .72 + o * .08, (d, Y, o), (.50, .08, .12), None, "xXyYz", "stone", .6, V(1.25, 1.2, 1.1))
    m.quad(V(-HX, h, HZ), V(HX, h, HZ), V(HX, h, -HZ), V(-HX, h, -HZ), (0, 0), (5, 0), (5, 4), (0, 4), "stone", V(.85, .85, .85))
    h2 = h + 7.6; BX, BZ = 3.3, 2.9; q2 = [(BX, BZ), (BX, -BZ), (-BX, -BZ), (-BX, BZ)]                                     # a torre alta do meio
    for i in range(4):
        A, B = q2[i], q2[(i + 1) % 4]; o = unit(V(A[0] + B[0], 0, A[1] + B[1])); A, B = (B, A) if np.cross(V(B[0] - A[0], 0, B[1] - A[1]), Y) @ o < 0 else (A, B); L = np.hypot(B[0] - A[0], B[1] - A[1]); d = V(B[0] - A[0], 0, B[1] - A[1]) / L; ex = lambda p, k: (p[0] + np.sign(p[0]) * k, p[1] + np.sign(p[1]) * k)
        parede(m, A, B, h, h2, E, 1.0, 3 if near else 1, 4 if near else 1); e0, e1 = ex(A, .42), ex(B, .42); m.quad(V(A[0], h2 - .6, A[1]), V(B[0], h2 - .6, B[1]), V(e1[0], h2, e1[1]), V(e0[0], h2, e0[1]), (0, 0), (L * s, 0), (L * s, .3), (0, .3), E["par"], E["tom"] * .8); parede(m, e0, e1, h2, h2 + .9, E, 1.05); ameias(m, e0, e1, h2 + .9, E, near, w=.9, gap=.75)
        if near:
            for f in ((.32, .68) if i % 2 else (.5,)):
                p_ = V(A[0], h + 4.4, A[1]) + d * L * f; window(m, p_, d, o, .56, 1.15, V(.7, .66, .62), (2, 3), None, depth=.12, rec=.035); flat_box(m, p_ + Y * .80 + o * .06, (d, Y, o), (.46, .13, .10), None, "xXyYz", "stone", .6, V(1.3, 1.24, 1.14))
            for f in np.linspace(.10, .90, 6): c_ = V(A[0], h2 - .32, A[1]) + d * L * f + o * .20; bloco(m, c_, (.15, .30, .24), E, "xXzY", .86, (d, Y, o))
    m.quad(V(-BX, h2, BZ), V(BX, h2, BZ), V(BX, h2, -BZ), V(-BX, h2, -BZ), (0, 0), (2.6, 0), (2.6, 2.3), (0, 2.3), "stone", V(.85, .85, .85))
    for sx, sz in ((1, 1), (1, -1), (-1, 1), (-1, -1)):   # guaritas nos cantos
        c = V(sx * (HX + .15), 0, sz * (HZ + .15)); n = 8 if near else 5; r = 1.25; P = lambda k, rr, y: c + V(np.sin(2 * np.pi * k / n) * rr, y, np.cos(2 * np.pi * k / n) * rr)
        for k in range(n):
            for r0, r1, y0, y1, tt in ((.25, r, h - 2.6, h - .9, .78), (r, r, h - .9, h + 2.7, 1.02), (r, r + .22, h + 2.7, h + 3.0, .84), (r + .22, r + .22, h + 3.0, h + 3.5, 1.05)): m.quad(P(k, r0, y0), P(k + 1, r0, y0), P(k + 1, r1, y1), P(k, r1, y1), (k * .25, -y0 * s), (k * .25 + .25, -y0 * s), (k * .25 + .25, -y1 * s), (k * .25, -y1 * s), E["par"], E["tom"] * tt)
            H = r * (2.6 if est == "B" else 0)
            if H: m.quad(P(k, r + .50, h + 3.4), P(k + 1, r + .50, h + 3.4), P(k + 1, .02, h + 3.4 + H), P(k, .02, h + 3.4 + H), (k * .4, .745), (k * .4 + .4, .745), (k * .4 + .4, 0), (k * .4, 0), "nord", E["teto"]); m.tri([P(k + 1, r + .5, h + 3.4), P(k, r + .5, h + 3.4), c + Y * (h + 3.6)], [(0, .35), (.4, .35), (.2, .5)], "wood", V(.5, .46, .44))
            else:
                m.tri([c + Y * (h + 3.2), P(k, r + .22, h + 3.2), P(k + 1, r + .22, h + 3.2)], [(0, 0), (.6, 0), (.6, .5)], "stone", V(.84, .84, .84))
                if k % 2 == 0: o = unit(P(k + .5, 1, 0) - c); bloco(m, P(k + .5, r + .10, h + 3.85), (.34, .36, .15), E, "xXzZy", 1.0, (np.cross(Y, o), Y, o))
        if near: seteira(m, c + V(sx, 0, sz) * (r * .70 / 1) * .98 + Y * (h + .9), V(sx, 0, sz), .8)
    if est == "B":                                        # telhado de quatro aguas
        t0, t1 = h + 1.0, h + 5.6; R = [V(HX - 2.6, t1, 0), V(-HX + 2.6, t1, 0)]; b = [V(HX - .1, t0, HZ - .1), V(HX - .1, t0, -HZ + .1), V(-HX + .1, t0, -HZ + .1), V(-HX + .1, t0, HZ - .1)]
        for p in ([b[3], b[0], R[0], R[1]], [b[1], b[2], R[1], R[0]]): m.quad(*p, (0, .745), (7.4, .745), (5.6, 0), (1.8, 0), "nord", E["teto"], nu=4 if near else 1, nv=2 if near else 1)
        for p in ([b[0], b[1], R[0]], [b[2], b[3], R[1]]): m.tri(p, [(0, .745), (6.2, .745), (3.1, 0)], "nord", E["teto"] * .95)
    else:                                                 # mastro com a bandeira
        beam(m, (0, h2, 0), (0, h2 + 7.6, 0), .16, .16, w1=.08, h1=.08, tint=V(.7, .66, .62), caps=(0, 0), seg=1); f = [V(.05, h2 + 7.4, 0), V(3.3, h2 + 7.0, .40), V(3.0, h2 + 5.4, .30), V(.05, h2 + 5.6, 0)]
        for p in (f, [f[1], f[0], f[3], f[2]]): m.quad(*p, (0, 0), (1, 0), (1, 1), (0, 1), "flat", [V(150, 34, 28), V(120, 26, 22), V(112, 24, 20), V(140, 32, 26)])
    # entrada do lado +x: um corpo saliente de pedra com a porta, o patamar e a escada
    xp = HX + .64; bloco(m, (HX + .22, 1.5, 0), (.42, 3.1, 1.80), E, "xzZ", .92); bloco(m, (HX + .28, 4.72, 0), (.46, .13, 1.94), E, "xzZyY", 1.05)
    bloco(m, (xp + .46, -.025, 0), (.50, .775, 1.55), E, "xzZy", 1.02)
    for k in range(3): bloco(m, (xp + 1.14 + .36 * k, .06 - .19 * k, 0), (.19, .50, 1.55 + .10 * k), E, "xzZy", 1.02)
    if near:
        door(m, (xp, .75, 0), (0, 0, -1), (1, 0, 0), 1.7, 2.7, V(1.05, .95, .85), leaf=(.80, .68, .56), double=True, dep=.24, crown=False, jw=.28)
        for z in (1.52, -1.52): lantern(m, (xp, 3.35, z), (1, 0, 0), s=1.3)
    else: m.quad(V(xp + .04, .75, 1.1), V(xp + .04, .75, -1.1), V(xp + .04, 3.6, -1.1), V(xp + .04, 3.6, 1.1), (0, .33), (0, .6), (1.1, .6), (1.1, .33), "wood", V(.7, .6, .5)); m.lamps += [V(xp + .5, 3.1, 1.52), V(xp + .5, 3.1, -1.52)]
    return m


def palacio(est="A", near=True, seed=251):
    """salao do castelo: paredes altas com contrafortes e janelas, telhado de duas aguas de ardosia. A cumeeira corre em x, a frente e +z"""
    m = M(seed); m.musgo = .45; E = EST[est]; s = E["uvs"]; HX, HZ, h, H = 5.2, 2.6, 6.6, 4.3; teto = E["teto"] * 1.35; m.sol = V(-.45, .78, -.52); q = [(HX, HZ), (HX, -HZ), (-HX, -HZ), (-HX, HZ)]
    parede(m, (-HX, HZ), (HX, HZ), -1.0, h, E, 1.0, 5 if near else 1, 4 if near else 1); parede(m, (HX, -HZ), (-HX, -HZ), -1.0, h, E, .96, 4 if near else 1, 3 if near else 1); parede(m, (HX, HZ), (HX, -HZ), -1.0, h, E, .98, 2 if near else 1, 3 if near else 1); parede(m, (-HX, -HZ), (-HX, HZ), -1.0, h, E, .98, 2 if near else 1, 3 if near else 1)
    for sx in (1, -1):                                       # oitoes um pouco mais altos que o telhado
        t = [V(sx * HX, h, HZ + .12), V(sx * HX, h, -HZ - .12), V(sx * HX, h + H + .55, 0)]; uv = [(p[2] * s, -p[1] * s) for p in t]; k = (0, 1, 2) if sx > 0 else (1, 0, 2); m.tri([t[i] for i in k], [uv[i] for i in k], E["par"], E["tom"] * .98); t = [p - X * (sx * .5) for p in t]; m.tri([t[i] for i in k][::-1], [uv[i] for i in k][::-1], E["par"], E["tom"] * .85)
        for sz in (1, -1): a_, b_ = V(sx * (HX - .25), h + .05, sz * (HZ + .12)), V(sx * (HX - .25), h + H + .60, 0); beam(m, a_, b_, .56, .16, mat=E["par"], tint=E["qn"], caps=(1, 0), seg=3 if near else 1)
    n = 6 if near else 1
    for sz in (1, -1): k = [V(-HX + .3, h - .20, sz * (HZ + .30)), V(HX - .3, h - .20, sz * (HZ + .30)), V(HX - .3, h + H - .06, 0), V(-HX + .3, h + H - .06, 0)]; m.quad(*(k if sz > 0 else [k[1], k[0], k[3], k[2]]), (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(58, 54, 54), cast=False)
    for sz in (1, -1):
        for i in range(n):
            xa, xb = -HX + .45 + (2 * HX - .9) * i / n, -HX + .45 + (2 * HX - .9) * (i + 1) / n
            for (f0, f1, v0, v1) in ((0, .5, .745, .25), (.5, 1, .745, .25)) if near else ((0, 1, .745, 0),):
                P = lambda x, f: V(x, h - .16 + (H + .16) * f, sz * (HZ + .34) * (1 - f)); k = [P(xa, f0), P(xb, f0), P(xb, f1), P(xa, f1)]; uv = [(xa / 1.6, v0), (xb / 1.6, v0), (xb / 1.6, v1), (xa / 1.6, v1)]
                if sz < 0: k = [k[1], k[0], k[3], k[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
                m.quad(*k, *uv, "nord", teto * m.r.uniform(.90, 1.10))
    if near:
        for x in np.linspace(-HX + .9, HX - .9, 5):
            for sz in (1, -1): bloco(m, (x + 1.05 if x < HX - 1 else x, 1.9, sz * (HZ + .22)), (.26, 2.9, .24), E, "xXzy" if sz > 0 else "xXZy", 1.0) if x < HX - 1 else None
            for y, hh in ((2.2, 1.25), (4.9, 1.0)):
                if abs(x) < .3 and y < 3: continue
                window(m, (x, y, HZ), (1, 0, 0), (0, 0, 1), .62, hh, V(.7, .66, .62), (2, 3), None, depth=.12, rec=.035); flat_box(m, (x, y + hh / 2 + .16, HZ + .06), (X, Y, Z), (.50, .12, .10), None, "xXyYz", "stone", .6, V(1.3, 1.24, 1.14))
        door(m, (0, .0, HZ), (1, 0, 0), (0, 0, 1), 1.5, 2.5, V(1.05, .95, .85), leaf=(.80, .68, .56), double=True, dep=.22, crown=False, jw=.24); lantern(m, (1.25, 2.9, HZ), (0, 0, 1), s=1.2)
        beam(m, (-HX + .3, h + H + .02, 0), (HX - .3, h + H + .02, 0), .26, .16, tint=V(.62, .62, .66), seg=4)
    else: m.lamps += [V(1.25, 2.7, HZ + .5)]
    return m


def torrinha(est="A", near=True): return torre(est, near, r=1.55, h=12.6, seed=261, teto=True)


def mureta(est="A", near=True):
    """muro baixo da subida, 4 m ao longo de x, com ameias largas; a frente (de fora) e +z"""
    m = M(271); m.musgo = .25; E = EST[est]; s = E["uvs"]; a, b, z, h = -2.06, 2.06, .28, 1.05
    parede(m, (a, z), (b, z), -1.8, h, E, .96, 2 if near else 1, 2 if near else 1); parede(m, (b, -z), (a, -z), -1.8, h, E, .94, 2 if near else 1, 1); m.quad(V(a, h, z), V(b, h, z), V(b, h, -z), V(a, h, -z), (0, 0), (4 * s, 0), (4 * s, .56 * s), (0, .56 * s), E["par"], E["qn"] * .95, nu=2 if near else 1)
    for x in (-1.10, 1.10): bloco(m, (x, h + .26, 0), (.62, .27, z), E, "xXzZy", 1.0)
    for x in (a, b): parede(m, *(((x, -z), (x, z)) if x < 0 else ((x, z), (x, -z))), -1.8, h, E, .9)
    return m


# planta do castelo: modelo, x, z, giro (e escala). A frente das pecas e +z; o portao olha para +x (leste)
TX_, TZ_ = 19.0, 15.1
CANTO = {(-1, -1): 1.22, (-1, 1): 1.32, (1, -1): .98, (1, 1): 1.10}      # torres dos cantos, cada uma de uma altura
def planta():
    L = 7.85; P = [("TORRE", sx * TX_, sz * TZ_, 0.0, CANTO[sx, sz]) for sx in (1, -1) for sz in (1, -1)] + [("TORRE", 0.0, sz * (TZ_ + .6), 0.0, .82) for sz in (1, -1)]
    for i in range(4):
        x = -11.775 + L * i; P.append(("MURO", x, TZ_, 0.0)); P.append(("MURO", x, -TZ_, np.pi))
    for i in range(3):
        z = -L + L * i; P.append(("MURO", -TX_, z, -np.pi / 2)); P.append(("PORTAO" if i == 1 else "MURO", TX_, z, np.pi / 2))
    return P + [("TORREAO", -8.6, 0.0, 0.0), ("PALACIO", 8.0, 9.6, np.pi), ("TORRINHA", 1.6, 10.9, 0.0), ("TORRINHA", -15.4, -6.6, 0.0, 1.28)]


def castelo_minimo(est="A"):
    """o castelo de muito longe: uns poucos blocos com a mesma silhueta"""
    m = M(242); m.musgo = .45; E = dict(EST[est], uvs=.16); s = E["uvs"]
    def prisma(x, z, r, y0, y1, n, tint=1.0, cone=0.0, r1=None):
        A = [2 * np.pi * (k + .5) / n for k in range(n + 1)]; r1 = r if r1 is None else r1; P = lambda k, q, y: V(x + np.sin(A[k]) * q, y, z + np.cos(A[k]) * q)
        for k in range(n):
            m.quad(P(k, r, y0), P(k + 1, r, y0), P(k + 1, r1, y1), P(k, r1, y1), (k * .5, -y0 * s), (k * .5 + .5, -y0 * s), (k * .5 + .5, -y1 * s), (k * .5, -y1 * s), E["par"], E["tom"] * tint)
            if cone: m.tri([P(k, r1 * 1.25, y1), P(k + 1, r1 * 1.25, y1), V(x, y1 + cone, z)], [(0, .745), (.6, .745), (.3, 0)], "nord", E["teto"])
            else: m.tri([P(k, r1, y1), P(k + 1, r1, y1), V(x, y1 - .3, z)], [(0, 0), (.8, 0), (.4, .4)], "stone", V(.84, .84, .84))
    def caixa(x, z, hx, hz, y0, y1, tint=1.0):
        q = [(x - hx, z + hz), (x + hx, z + hz), (x + hx, z - hz), (x - hx, z - hz)]
        for i in range(4): parede(m, q[i], q[(i + 1) % 4], y0, y1, E, tint)
        m.quad(V(q[0][0], y1, q[0][1]), V(q[1][0], y1, q[1][1]), V(q[2][0], y1, q[2][1]), V(q[3][0], y1, q[3][1]), (0, 0), (2, 0), (2, 2), (0, 2), "stone", V(.86, .86, .86))
    for nome, x, z, g, *esc in planta():
        e = esc[0] if esc else 1.0
        if nome == "TORRE": prisma(x, z, 3.55 * e, -3 * e, 11.9 * e, 6, r1=3.3 * e); prisma(x, z, 3.75 * e, 11.9 * e, 13.6 * e, 6, 1.04)
        elif nome == "TORRINHA": prisma(x, z, 1.6 * e, -1, 13.8 * e, 5, cone=3.0 * e)
        elif nome == "TORREAO": caixa(x, z, 6.4, 5.4, -2, 16.4); caixa(x, z, 3.5, 3.1, 14.5, 23.8)
        elif nome == "PALACIO":
            caixa(x, z, 5.2, 2.6, -1, 6.6)
            for sz in (1, -1): k = [V(x - 5.2, 6.5, z + 2.9 * sz), V(x + 5.2, 6.5, z + 2.9 * sz), V(x + 5.2, 10.9, z), V(x - 5.2, 10.9, z)]; uv = [(0, .745), (6, .745), (6, 0), (0, 0)]; k, uv = (k, uv) if sz > 0 else ([k[1], k[0], k[3], k[2]], [uv[1], uv[0], uv[3], uv[2]]); m.quad(*k, *uv, "nord", E["teto"])
    caixa(0, TZ_, TX_, .85, -3, 7.9); caixa(0, -TZ_, TX_, .85, -3, 7.9); caixa(-TX_, 0, .85, TZ_, -3, 7.9); caixa(TX_, 0, .85, TZ_, -3, 7.9); caixa(TX_, 0, 2.1, 3.9, -3, 10.2)
    m.quad(V(-8.6, 30.9, .05), V(-5.3, 30.5, .3), V(-5.5, 28.9, .3), V(-8.6, 29.1, .05), (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(140, 32, 26)); m.quad(V(-5.3, 30.5, .3), V(-8.6, 30.9, .05), V(-8.6, 29.1, .05), V(-5.5, 28.9, .3), (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(120, 28, 22))
    return m


def castelo_longe(est="A"):
    """o castelo inteiro de longe, numa malha so"""
    m = M(241); m.musgo = .45; fn = {"TORRE": torre, "MURO": muro, "PORTAO": portao, "TORREAO": torreao, "PALACIO": palacio, "TORRINHA": torrinha}
    for nome, x, z, g, *esc in planta():
        q = fn[nome](est, False); e = esc[0] if esc else 1.0; c, s = np.cos(g), np.sin(g); R = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]]); k0 = len(m.P)
        for i in range(len(q.P)):
            m.P.append(q.P[i] @ R.T * e + V(x, 0, z)); m.UV.append(q.UV[i]); m.T.append(q.T[i]); m.C.append(q.C[i]); m.N.append(q.N[i] @ R.T); m.cast.append(q.cast[i])
        m.Q += [k0 + i for i in q.Q]
    return m


def modelos(teto="palha", est="A"):
    f = lambda fn, *a: (lambda: fn(*a, True), lambda: fn(*a, False))
    return [("CABANA", *f(cabana)), ("CELEIRO", *f(celeiro, teto)), ("CASA_BAIXA", *f(casa_baixa, teto)), ("CERCA1", *f(estacas, 0)), ("CERCA2", *f(estacas, 1)), ("CERCA3", *f(estacas, 2)), ("CARRO", *f(carro)), ("POCO", *f(poco)),
            ("PONTE", *f(ponte)), ("FARDO", *f(fardo)), ("TINA", *f(tina)), ("TORA", *f(tora)),
            ("CABANA2", *f(cabana2)), ("CASA_PRAIA", lambda: casa_praia(True), lambda: casa_praia(False)), ("HORTA", *f(horta)), ("BARCO", *f(barco)), ("REDES", *f(redes)), ("LENHA", *f(lenha)), ("PALHEIRO", *f(palheiro)), ("MOINHO", *f(moinho)), ("PAS", *f(pas)), ("CAIS", *f(cais)),
            ("BAU_FERRO", *f(bau_base, "ferro")), ("BAU_FERRO_T", *f(bau_tampa, "ferro")), ("BAU_NORTE", *f(bau_base, "norte")), ("BAU_NORTE_T", *f(bau_tampa, "norte")),
            ("BAU_LATAO", *f(bau_base, "latao")), ("BAU_LATAO_T", *f(bau_tampa, "latao")), ("CAST_TORRE", *f(torre, est)), ("CAST_MURO", *f(muro, est)), ("CAST_PORTAO", *f(portao, est)), ("CAST_TORREAO", *f(torreao, est)),
            ("CAST_PALACIO", *f(palacio, est)), ("CAST_TORRINHA", *f(torrinha, est)), ("CAST_MURETA", *f(mureta, est)),
            ("CASTELO", lambda: castelo_minimo(est), lambda: castelo_longe(est))]      # sempre na memoria: o de muito longe e o de quando se esta longe demais das pecas


# ---------------------------------------------------------------- saida
def folhas(d):
    """faces prontas -> Malha de build_natureza (para as previas)"""
    import build_natureza as bn
    m = bn.Malha(); pos, uv, col, tex = bp.pack(d, "previa"); i = 0
    for k, n in (("quads", 4), ("tris", 3)):
        for f in range(len(d[k])):
            t = tex[(0 if k == "quads" else len(d["quads"])) + f]; m.face(t & 0x3f, pos[i:i + n] / bp.PS, col[i:i + n, :3], uv[i:i + n] / bp.US); i += n
    return m


def previa(itens, arq, W=640, H=480, cols=3, fundo=(150, 176, 204)):
    """itens: (nome, Malha, giro em graus, inclinacao, margem)"""
    import build_natureza as bn
    from PIL import Image, ImageDraw
    tx = bn.Tex(); fo = Image.new("RGB", (W * cols, H * ((len(itens) + cols - 1) // cols)), fundo)
    for k, (nome, m, giro, inc, zoom) in enumerate(itens):
        g, i = np.radians(giro), np.radians(inc); pts = np.array([q[0] for _, v in m.f for q in v]); lo, hi = pts.min(0), pts.max(0); lo[1] = max(lo[1], -.1); cen = (lo + hi) / 2; R = np.linalg.norm(hi - lo) / 2; dist = R * 2.7 / zoom
        f = V(np.sin(g) * np.cos(i), -np.sin(i), -np.cos(g) * np.cos(i)); r = unit(np.cross(f, Y)); u = np.cross(r, f); o = cen - f * dist; F = H * 1.18
        cam = lambda p: (W / 2 + (p - o) @ r / max((p - o) @ f, .05) * F, H / 2 - (p - o) @ u / max((p - o) @ f, .05) * F, (p - o) @ f)
        im = bn.desenha([m], tx, W, H, cam, (*fundo, 255), True); im = Image.fromarray(np.clip(im[..., :3], 0, 255).astype(np.uint8)); ImageDraw.Draw(im).text((8, 6), nome, fill=(255, 255, 0)); fo.paste(im, ((k % cols) * W, (k // cols) * H))
    fo.save(arq)


def main():
    a = [x for x in sys.argv[1:] if not x.startswith("--")]; prev = a[0] if a else None; so = a[1].split(",") if len(a) > 1 else None
    teto = "tabua" if "--tabua" in sys.argv else "palha"; est = "B" if "--claro" in sys.argv else "A"; lista = modelos(teto, est)
    h = open(os.path.join(HERE, "..", "src", "props.h")).read(); enum = re.sub(r"/\*.*?\*/", "", h[h.index("PM_CABANA = PM_COUNT0"):h.index("PM_COUNT }")], flags=re.S).split(",")
    assert [e.split("=")[0].strip()[3:] for e in enum if e.strip()] == [q[0] for q in lista]
    if so: lista = [q for q in lista if q[0] in so]
    linhas = ["/* gerado por tools/build_lugares.py: cabana, fazenda, cercas, carro de boi, poco, ponte e castelo (geometria propria) */", '#include "props.h"', ""]; tab, chims, lamps, it, tot = [], [], [], [], 0
    import cor_longe
    tex_im = cor_longe.imagens(TX)
    for nome, perto, longe in lista:
        for lod, fn in (("perto", perto), ("longe", longe)):
            if fn is None: tab.append("    { 0, 0, 0, 0, 0, 0, 0.0f, 0.0f },"); chims += [None] * (lod == "perto"); lamps += [[]] * (lod == "perto"); continue
            q = fn(); bc.SUN = unit(getattr(q, "sol", V(.50, .78, .46))); d = bc.finish(q, nome + ("" if lod == "perto" else " longe"), getattr(q, "chao", 0.0), cull=nome not in ("CASTELO", "PAS") and not nome.startswith("BAU"))
            if lod == "perto": de_perto = d; chims.append(d["chim"][0] if d["chim"] else None); lamps.append(d["lamps"][:4])
            elif perto and nome != "CASTELO": cor_longe.igualar(de_perto, d, tex_im, nome)
            c = "lg_%s_%s" % (nome.lower(), lod); esc = bp.PS
            if nome.startswith("CAST"): bp.PS = 1024.0                # passa de 16 m: passos maiores (e o jogo dobra a escala)
            if prev: it.append((nome + " " + lod, folhas(d), 32, 12, 1.0))
            pos, uv, col, tex = bp.pack(d, c); assert np.abs(uv).max(initial=0) < 8 * bp.US, c; bp.carr(linhas, "short", c + "_p", pos); bp.carr(linhas, "short", c + "_u", uv); bp.carr(linhas, "unsigned char", c + "_c", col); bp.carr(linhas, "unsigned char", c + "_t", tex)
            P = pos / bp.PS; bp.PS = esc; tot += len(pos) * 14 + len(tex); tab.append("    { %d, %d, %s_p, %s_u, %s_c, %s_t, %.3ff, %.3ff }," % (len(d["quads"]), len(d["tris"]), c, c, c, c, P[:, 1].max(), np.hypot(P[:, 0], P[:, 2]).max()))
    linhas += ["", "const PropLod lugar_lods[(PM_COUNT - PM_COUNT0) * 2] = {"] + tab + ["};", "const float lugar_chimney[PM_COUNT - PM_COUNT0][3] = {"] + ["    { %.3ff, %.3ff, %.3ff }," % tuple(c if c is not None else (0.0, -1.0, 0.0)) for c in chims] + ["};", "const float lugar_lamps[PM_COUNT - PM_COUNT0][4][3] = {"]
    for l in lamps: linhas.append("    { %s }," % ", ".join("{ %.3ff, %.3ff, %.3ff }" % tuple(x) for x in ([tuple(q) for q in l] + [(0.0, -1.0, 0.0)] * 4)[:4]))
    linhas.append("};")
    saida = [x[8:] for x in sys.argv[1:] if x.startswith("--saida=")] or [os.path.join(HERE, "..", "src", "lugar_data.c")]
    if not so: open(saida[0], "w").write("\n".join(linhas) + "\n")
    print("dados: %d KB" % (tot // 1024))
    if prev: os.makedirs(prev, exist_ok=True); previa(it, os.path.join(prev, "lugares%s%s.png" % ("_palha" if teto == "palha" else "", "_claro" if est == "B" else "")), cols=4 if len(it) > 8 else 2)


if __name__ == "__main__":
    main()
