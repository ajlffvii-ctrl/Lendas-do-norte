"""Materiais pintados na textura das roupas: linho, la, camurca, couro, botas... Cada funcao recebe o contexto do
assador (assar.Ctx) e devolve RGB 0..255 por amostra."""
import numpy as np

import packlib as pl
from assar import fbm3, noise2, noise3, shade_factor, sst


def line(d, w, soft=0.0012):
    """1 na linha de largura w (m) em volta de d = 0"""
    return 1 - sst(w / 2 - soft, w / 2 + soft, np.abs(d))


def stitches(d, s, w=0.0022, step=0.011, duty=0.62):
    """pespontos: linha tracejada; d = distancia a linha, s = comprimento ao longo dela"""
    on = (np.mod(s, step) < step * duty).astype(float)
    return line(d, w) * on


def mix(c, col, a):
    a = np.clip(a, 0, 1)[:, None]
    return c * (1 - a) + np.asarray(col, float) * a


def linen(u, v, amp=1.0, seed=0):
    """trama do linho: fios mais grossos (nos) na horizontal e na vertical + manchas suaves"""
    a = noise2(u, v, 0.045, 0.0075, seed) * 0.5 + noise2(u, v, 0.09, 0.012, seed + 5) * 0.5
    b = noise2(u, v, 0.0075, 0.045, seed + 1) * 0.5 + noise2(u, v, 0.012, 0.09, seed + 6) * 0.5
    g = noise2(u, v, 0.0045, 0.0045, seed + 2)
    m = noise2(u, v, 0.13, 0.13, seed + 3) * 0.6 + noise2(u, v, 0.05, 0.05, seed + 4) * 0.4
    return 1 + amp * (0.045 * a + 0.045 * b + 0.030 * g + 0.045 * m)


def wool(u, v, amp=1.0, seed=0):
    """la grossa: espinha (sarja em zigue-zague) grande o bastante para aparecer, felpa e nos"""
    per = 0.0115
    zig = np.abs(np.mod(u / 0.046, 1.0) - 0.5) * 2 * 0.046
    t = np.sin((v + zig) / per * 2 * np.pi)
    g = noise2(u, v, 0.0042, 0.0042, seed + 2)
    a = noise2(u, v, 0.030, 0.0065, seed) + noise2(u, v, 0.0065, 0.030, seed + 1)
    m = noise2(u, v, 0.14, 0.14, seed + 3) * 0.6 + noise2(u, v, 0.045, 0.045, seed + 4) * 0.4
    return 1 + amp * (0.050 * t + 0.050 * g + 0.030 * a + 0.055 * m)


def suede(P, amp=1.0, seed=0):
    return 1 + amp * (0.12 * fbm3(P, 0.075, seed) + 0.07 * fbm3(P, 0.022, seed + 7) + 0.03 * noise3(P, 0.005, seed + 9))


def leather(P, amp=1.0, seed=0):
    """couro: manchas, poros e riscos claros de uso"""
    m = 0.10 * fbm3(P, 0.06, seed) + 0.07 * fbm3(P, 0.018, seed + 3) + 0.035 * noise3(P, 0.0048, seed + 5)
    r = np.abs(noise3(P * np.array([1, 2.5, 1.0]), 0.03, seed + 8))
    return 1 + amp * (m + 0.10 * sst(0.10, 0.0, r) * (0.5 + 0.5 * noise3(P, 0.05, seed + 11)))


def wear(col, cur, k=0.9, tint=(1.12, 1.08, 1.0)):
    """uso: cristas mais claras"""
    a = np.clip(cur * 4.0, 0, 1) * k
    return col * (1 + a[:, None] * (np.array(tint) * 1.22 - 1))


# ---------------------------------------------------------------- por roupa

def shirt_mat(cfg):
    base = np.array(cfg["shirt"], float)
    kind = cfg["fabric"]
    pc_ = {}

    def f(c):
        sp = c.pc.sp
        x, y = c.mu[:, 0], c.mu[:, 1]
        weave = wool(x, y, 1.0) if kind == "wool" else linen(x, y, cfg.get("weave", 1.0))
        # variacao de cor: mais quente na luz, mais fria na sombra
        col = base * weave[:, None]
        big = fbm3(c.P, 0.16, 21)
        col = col * (1 + 0.035 * big[:, None] * np.array([1.0, 0.4, -0.6]))
        sh = shade_factor(c, k_side=0.30, k_cur=1.15 if kind != "wool" else 0.9)
        torso = c.isl < 2
        cv = c.pc.cava(c.mu)
        # costuras
        seam = np.zeros(len(x))
        near = y > sp["ya"] - sp["s0"] - 0.05
        seam = np.maximum(seam, 0.55 * line(cv, 0.0045) * near)
        st = np.zeros(len(x))
        st = np.maximum(st, stitches(cv + 0.0085, y, 0.0026) * near * torso)
        yh = sp["hem"] - sp.get("hemdrop", 0.012) * (1 - np.clip(np.abs(x) / sp.get("Wh", sp["W"]), 0, 1) ** 2)
        dh = y - yh
        if kind == "wool":      # barra desfiada: borda clara e irregular
            fr = noise2(x, y, 0.0045, 0.02, 31)
            fz = sst(0.016 + 0.006 * fr, 0.004, dh) * torso
            col = mix(col, base * 1.42 + 12, fz * (0.45 + 0.35 * fr))
            ce = sp["xe"] - np.abs(x)
            fz2 = sst(0.014 + 0.006 * fr, 0.003, ce) * ~torso
            col = mix(col, base * 1.42 + 12, fz2 * (0.45 + 0.35 * fr))
        else:
            st = np.maximum(st, stitches(dh - 0.016, x, 0.0026) * torso)
            seam = np.maximum(seam, 0.30 * line(dh - 0.0195, 0.0035) * torso)
            sh = sh * (1 + 0.05 * sst(0.018, 0.012, dh) * torso)
            # aberturas laterais da barra
            vent = (y < sp["hem"] + sp["vent"] + 0.012) & torso
            xs = sp.get("Wh", sp["W"]) - np.abs(x)
            st = np.maximum(st, stitches(xs - 0.012, y, 0.0024) * vent)
        # lados do tronco: costura
        # fenda e vista (reforco em volta da abertura)
        fr_ = (c.pan < 0.5) & torso if c.pan is not None else torso
        L, w0, nf = sp["slit"], sp["slitw"], sp["nf"]
        t = np.clip((nf + 0.004 - y) / L, 0, 1)
        half = w0 * (1 - t)
        dx = np.abs(x) - half
        if kind != "wool":
            wv = cfg.get("vista", 0.024)
            inb = fr_ & (y > nf - L - 0.026) & (y < nf + 0.05)
            side = line(np.abs(x) - (wv + half * 0.6), 0.0030) * inb
            bot = line(y - (nf - L - 0.024), 0.0030) * (np.abs(x) < wv) * fr_
            st = np.maximum(st, np.maximum(side, bot) * (np.mod(y + x, 0.011) < 0.0072))
            seam = np.maximum(seam, 0.22 * np.maximum(line(np.abs(x) - (wv + half * 0.6 + 0.003), 0.004) * inb,
                                                      line(y - (nf - L - 0.027), 0.004) * (np.abs(x) < wv) * fr_))
            # ilhoses
            for k in range(cfg.get("ilhoses", 4)):
                yy = nf - L * (0.10 + 0.76 * k / max(1, cfg.get("ilhoses", 4) - 1))
                hx = w0 * (1 - np.clip((nf - yy) / L, 0, 1)) + 0.0095
                r = np.hypot(np.abs(x) - hx, y - yy)
                col = mix(col, base * 0.33, sst(0.0046, 0.0028, r) * fr_)
        else:
            seam = np.maximum(seam, 0.4 * line(dx - 0.004, 0.006) * fr_ * (y > nf - L - 0.004) * (y < nf + 0.05))
        sh = sh * (1 - seam)
        col = wear(col, c.cur, 0.35)
        out = col * sh[:, None]
        lum = cfg.get("ponto", 1.35)
        out = mix(out, np.clip(base * lum, 0, 255) * sh[:, None], st * 0.75)
        return out
    return f


def pants_mat(cfg):
    base = np.array(cfg["pants"], float)
    kind = cfg["pants_kind"]

    def f(c):
        u, v = c.uv[:, 0], c.uv[:, 1]
        if kind == "suede":
            col = base * suede(c.P, 1.0, 3)[:, None]
        elif kind == "patched":
            col = base * linen(u, v, 1.7, 40)[:, None]
        else:
            tw = np.sin((u + v * 1.6) / 0.0125 * 2 * np.pi)
            col = base * (linen(u, v, 0.8, 40) + 0.022 * tw)[:, None]
        big = fbm3(c.P, 0.14, 25)
        col = col * (1 + 0.05 * big[:, None])
        sh = shade_factor(c, k_side=0.32, k_cur=1.25)
        seam = 0.42 * line(u, 0.0045)
        st = stitches(np.abs(u) - 0.0075, v, 0.0024)
        extra = cfg.get("pants_extra")
        col = wear(col, c.cur, cfg.get("pants_wear", 0.5))
        out = col * (sh * (1 - seam))[:, None]
        out = mix(out, np.clip(base * 1.4, 0, 255) * sh[:, None], st * 0.55)
        if extra:
            out = extra(c, out, sh)
        return out
    return f


def boots_mat(cfg):
    base = np.array(cfg["boot"], float)
    tex = pl.img(pl.TEXD + "Peasant/T_Peasant_BaseColor.png", 2048)
    orm = pl.img(pl.TEXD + "Peasant/T_Peasant_ORM.png", 2048)
    import geo

    def f(c):
        uv = np.mod(c.mu, 1.0)
        t = geo.bilinear(tex, uv)
        l = t @ np.array([0.35, 0.45, 0.20])
        k = np.ones(len(l))
        for i, nm in enumerate(c.names):
            m = c.isl == i
            if m.any():
                k[m] = np.clip(l[m] / np.median(l[m]), 0.35, 2.0) ** 0.75
        ao = geo.bilinear(orm, uv)[:, 0] / 255.0
        tone = np.ones(len(l))
        for i, nm in enumerate(c.names):
            m = c.isl == i
            tone[m] = cfg["boot_tone"].get(nm.rstrip("_"), 1.0)
        col = base * (k * tone * (0.5 + 0.5 * ao))[:, None] * leather(c.P, 0.55, 5)[:, None]
        sh = (0.42 + 0.58 * np.clip(c.ao, 0, 1)) * (0.82 + 0.18 * c.sky) * np.clip(1 + 0.9 * c.cur, 0.7, 1.25)
        if cfg.get("rugas"):                          # couro mole: a sombra das rugas vem da malha de alta
            hm = lambda N: 0.60 + 0.40 * (0.5 + 0.5 * N[:, 1])
            sh = sh * np.clip((hm(c.N) / hm(c.Nl)) ** 2.2, 0.6, 1.45)
        # poeira perto do chao
        d = sst(0.10, 0.0, c.P[:, 1]) * (0.35 + 0.35 * noise3(c.P, 0.03, 8))
        out = mix(col * sh[:, None], np.array([112, 98, 78.0]) * sh[:, None], d * cfg.get("poeira", 0.5))
        return out
    return f


def belt_mat(cfg, holes=None):
    base = np.array(cfg["belt"], float)

    def f(c):
        s, a = c.uv[:, 0], c.uv[:, 1]
        a0, a1 = c.pc.a0, c.pc.a1
        e = np.minimum(a - a0, a1 - a)
        col = base * leather(c.P, 0.9, 13)[:, None]
        sh = (0.45 + 0.55 * np.clip(c.ao, 0, 1))
        out = col * sh[:, None]
        out *= (1 - 0.38 * sst(0.0045, 0.0005, e))[:, None]
        out = mix(out, base * 1.5, stitches(e - 0.0070, s, 0.0022, 0.0095) * 0.55 * cfg.get("belt_stitch", 1.0))
        for hs in getattr(c.pc, "holes", []):
            r = np.hypot(s - hs, a - 0.5 * (a0 + a1))
            out = mix(out, base * 0.22, sst(0.0048, 0.0030, r))
        return out
    return f


def leather_mat(base, amp=0.9, seed=17, edge=None):
    base = np.array(base, float)

    def f(c):
        col = base * leather(c.P, amp, seed)[:, None]
        sh = (0.42 + 0.58 * np.clip(c.ao, 0, 1)) * (0.80 + 0.20 * c.sky)
        col = wear(col, c.cur, 0.6)
        out = col * sh[:, None]
        if hasattr(c.pc, "paint"):
            out = c.pc.paint(c, out, base, sh)
        return out
    return f


def collar_mat(cfg):
    base = np.array(cfg["shirt"], float)

    def f(c):
        s, v = c.uv[:, 0], c.uv[:, 1]
        R, dl, ss, L = c.pc.edge
        if cfg.get("gola_faixa"):                      # gola padre: so a face de fora, ate o alto
            end = np.interp(s, ss, dl[3]); fold = -1.0
        else:
            end = np.interp(s, ss, dl[-1]); fold = dl[4].mean()
        d = np.minimum(np.abs(end - v), np.minimum(s, L - s))
        col = base * 1.03 * (wool(s, v, 0.8, 3) if cfg["fabric"] == "wool" else linen(s, v, cfg.get("weave", 1.0), 50))[:, None]
        sh = (0.58 + 0.42 * np.clip(c.ao, 0, 1)) * (0.84 + 0.16 * c.sky) * np.clip(1 + 0.8 * c.cur, 0.80, 1.2)
        out = col * sh[:, None]
        m = v > fold
        out = mix(out, base * cfg.get("ponto", 1.35) * sh[:, None], stitches(d - 0.0065, s + v, 0.0024) * 0.75 * m)
        out *= (1 - 0.25 * line(d - 0.0085, 0.003) * m - 0.22 * sst(0.0028, 0.0, d))[:, None]
        return out
    return f


def cuff_mat(cfg):
    """punho enrolado: duas voltas do pano (vinco no meio), pregas curtas e a beirada com pesponto"""
    base = np.array(cfg["shirt"], float)

    def f(c):
        s, v = c.uv[:, 0], c.uv[:, 1]
        dl, per = c.pc.dl, c.pc.per
        col = base * 1.02 * linen(s, v, cfg.get("weave", 1.0), 60)[:, None]
        k = 2 * np.pi / per
        w = 0.0020 * np.sin(s * k * 2 + 0.7) + 0.0013 * np.sin(s * k * 5)
        v0, v1 = dl[1], dl[4]
        cr = v0 + (v1 - v0) * 0.56 + w                       # vinco entre as voltas
        d = v - cr
        sh = (0.72 + 0.28 * np.clip(c.ao, 0, 1)) * (0.88 + 0.12 * c.sky)
        vol = np.where(d < 0, 0.90 + 0.18 * np.sin(np.clip((v - v0) / np.maximum(cr - v0, 1e-4), 0, 1) * np.pi),
                       0.88 + 0.18 * np.sin(np.clip((v - cr) / np.maximum(v1 - cr, 1e-4), 0, 1) * np.pi))
        pr = np.sin(s * k * 11 + 2.2 * np.sin(s * k * 3)) * 0.6 + np.sin(s * k * 17 + 1.3) * 0.4
        rug = 1 + 0.075 * pr * sst(v0 - 0.004, v0 + 0.012, v) * sst(v1 + 0.004, v1 - 0.010, v)
        lin = 1 - 0.46 * line(d, 0.0046) - 0.18 * line(d - 0.0035, 0.004)
        out = col * (sh * vol * rug * lin)[:, None]
        out = mix(out, base * cfg.get("ponto", 1.35) * (sh * vol)[:, None], stitches(d + 0.0065, s, 0.0022) * 0.55)
        return out
    return f


def strap_mat(base):
    base = np.array(base, float)

    def f(c):
        s, a = c.uv[:, 0], c.uv[:, 1]
        w = np.interp(s, c.pc.s, c.pc.w)
        e = w / 2 - np.abs(a)
        sh = (0.45 + 0.55 * np.clip(c.ao, 0, 1)) * (0.85 + 0.15 * c.sky)
        out = base * (leather(c.P, 0.8, 23) * sh)[:, None]
        out *= (1 - 0.35 * sst(0.0035, 0.0, e))[:, None]
        out = mix(out, base * 1.5, stitches(e - 0.0055, s, 0.0021, 0.0095) * 0.5)
        return out
    return f


def bag_mat(base):
    base = np.array(base, float)

    def f(c):
        a, b = c.uv[:, 0], c.uv[:, 1]
        w, h, D = c.pc.dim
        sh = (0.40 + 0.60 * np.clip(c.ao, 0, 1)) * (0.80 + 0.20 * c.sky)
        out = base * (leather(c.P, 1.1, 31) * sh)[:, None]
        # costura entre a frente e o fole
        ex, ey = np.abs(a) - (w / 2 - 0.002), np.abs(b) - (h / 2 - 0.002)
        d = np.maximum(ex, ey)
        out *= (1 - 0.35 * line(d, 0.004))[:, None]
        out = mix(out, base * 1.55, stitches(d + 0.0075, a + b, 0.0022, 0.0100) * 0.55)
        out *= (1 + 0.16 * sst(-0.012, -0.002, d) * sst(0.004, -0.001, d))[:, None]
        return out
    return f


def flap_mat(base):
    base = np.array(base, float)

    def f(c):
        x, t = c.uv[:, 0], -c.uv[:, 1]
        w = c.pc.w / 2 + 0.0035
        xx = np.abs(x) / w
        cut = 0.030 * np.clip((xx - 0.55) / 0.45, 0, 1) ** 2.2
        e = np.minimum(c.pc.end - cut - t, w - np.abs(x))
        sh = (0.42 + 0.58 * np.clip(c.ao, 0, 1)) * (0.82 + 0.18 * c.sky)
        out = base * (leather(c.P, 1.2, 37) * sh)[:, None]
        out *= (1 - 0.40 * sst(0.0045, 0.0, e))[:, None]
        out *= (1 + 0.14 * line(e - 0.0062, 0.0035))[:, None]
        out = mix(out, base * 1.6, stitches(e - 0.0095, x + t, 0.0022, 0.0100) * 0.55)
        # vinco da dobra em cima
        out *= (1 - 0.20 * line(t - 0.052, 0.006))[:, None]
        return out
    return f


# ---------------------------------------------------------------- linho: calca de camurca com ilhoses

def ilhoses_calca(metal=(150, 132, 98), dark=(26, 18, 13), y0=0.12, y1=0.40, n=8, du=0.018):
    def f(c, out, sh):
        u, v = c.uv[:, 0], c.uv[:, 1]
        # reforco ao lado da costura de fora + ilhoses e cordao cruzado
        k = (v < y1 + 0.02)
        out = out * (1 - 0.30 * line(np.abs(u) - 0.031, 0.0040) * k)[:, None]
        st = (y1 - y0) / (n - 1)
        q = np.clip(np.round((v - y0) / st), 0, n - 1)
        yy = y0 + q * st
        r = np.hypot(np.abs(u) - du, v - yy)
        for sg in (1, -1):                           # cordao em X
            a = v - (y0 + (np.floor((v - y0) / st) + 0.5) * st) - sg * u / du * st * 0.5
            out = mix(out, dark, line(a, 0.0042) * (np.abs(u) < du) * (v > y0) * (v < y1) * 0.75)
        out = mix(out, np.array(metal, float), sst(0.0068, 0.0046, r))
        out = mix(out, np.array(dark, float), sst(0.0030, 0.0018, r))
        # costura do joelho
        out = out * (1 - 0.34 * line(v - 0.455 - 0.012 * np.cos(u * 14), 0.0045))[:, None]
        return out
    return f


# ---------------------------------------------------------------- la: remendos da calca

def remendos(lista):
    """lista: (ilha, u, v, meia largura, meia altura, cor, giro)"""
    def f(c, out, sh):
        u, v = c.uv[:, 0], c.uv[:, 1]
        for q, (nm, u0, v0, a, b, cor, g) in enumerate(lista):
            m = np.array([i for i, k in enumerate(c.names) if k == nm])
            on = np.isin(c.isl, m)
            cs, sn = np.cos(g), np.sin(g)
            x, y = (u - u0) * cs + (v - v0) * sn, -(u - u0) * sn + (v - v0) * cs
            x = x + 0.0025 * noise2(u, v, 0.03, 0.03, 70 + q); y = y + 0.0025 * noise2(u, v, 0.03, 0.03, 80 + q)
            d = np.maximum(np.abs(x) - a, np.abs(y) - b)
            ins = sst(0.0012, -0.0012, d) * on
            tec = np.array(cor, float) * linen(x, y, 1.6, 90 + q)[:, None] * sh[:, None]
            out = mix(out, tec, ins)
            out = out * (1 - 0.42 * line(d - 0.0022, 0.0050) * on)[:, None]              # sombra da borda
            out = out * (1 + 0.13 * line(d + 0.0035, 0.0045) * on)[:, None]
            s = np.where(np.abs(x) - a > np.abs(y) - b, y, x)
            pt = (np.mod(s, 0.0165) < 0.0062) * (np.abs(d + 0.0010) < 0.0072) * on       # pontos grandes por cima da borda
            out = mix(out, np.array([58, 44, 32.0]), pt * 0.80)
        return out
    return f


def bracer_mat(base, cfg):
    base = np.array(base, float)

    def f(c):
        s, v = c.uv[:, 0], c.uv[:, 1]
        L, per = c.pc.len, c.pc.per
        e = np.minimum(v, L - v)
        sh = (0.55 + 0.45 * np.clip(c.ao, 0, 1)) * (0.86 + 0.14 * c.sky)
        out = base * (leather(c.P, 1.2, 43) * sh)[:, None]
        out = out * (1 + 0.20 * line(e - 0.0040, 0.0050) - 0.34 * line(e - 0.0085, 0.0034))[:, None]
        out = mix(out, base * 1.7, stitches(e - 0.0125, s, 0.0022, 0.0100) * 0.45)
        d = np.abs(np.mod(s - c.pc.sf + per / 2, per) - per / 2)                          # abertura por baixo da fivela
        out = out * (1 - 0.45 * line(d - c.pc.gap, 0.0040))[:, None]
        # rebites dos dois lados das fivelas
        for vv in c.pc.vs:
            r = np.hypot(d - c.pc.gap - 0.013, v - vv)
            out = mix(out, np.array(cfg["metal"], float) * 0.9 * sh[:, None], sst(0.0052, 0.0034, r))
        return out
    return f


def knit_mat(base):
    base = np.array(base, float)

    def f(c):
        s, v = c.uv[:, 0], c.uv[:, 1]
        per, dl, k0 = c.pc.per, c.pc.dl, c.pc.k0
        nr = 46
        ph = s / per * nr * 2 * np.pi
        barra = v < dl[k0 - 1] - 0.002
        rib = np.where(barra, 0.13 * np.sin(ph), 0.075 * np.sin(ph) + 0.035 * np.sin(v / 0.0085 * 2 * np.pi + np.where(np.sin(ph) > 0, 0, np.pi)))
        m = 0.07 * noise2(s, v, 0.06, 0.05, 61) + 0.05 * noise2(s, v, 0.006, 0.006, 62)
        sh = (0.52 + 0.48 * np.clip(c.ao, 0, 1)) * (0.84 + 0.16 * c.sky) * np.clip(1 + 0.6 * c.cur, 0.8, 1.2)
        out = base * (sh * (1 + rib + m))[:, None]
        out = out * (1 - 0.40 * line(v - dl[k0 - 1], 0.0060))[:, None]
        return out
    return f


def rim_mat(base):
    base = np.array(base, float)

    def f(c):
        sh = (0.45 + 0.55 * np.clip(c.ao, 0, 1))
        v = c.uv[:, 1]
        dl = c.pc.dl
        out = base * (leather(c.P, 1.0, 47) * sh)[:, None]
        out = out * (1 + 0.18 * line(v - dl[2], 0.004))[:, None]
        return out
    return f
