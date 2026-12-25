#!/usr/bin/env python3
"""Arcos, flecha e aljava do heroi e dos bandidos arqueiros -> src/arco_data.c.

Sao partes do modelo (skin.h, HP_BOW, HP_QUIVER e HP_ARROW), desenhadas pela VU1 junto com o corpo. Os ossos delas sao vagas que nenhuma
malha usa (pontas de dedo): o jogo escreve ali, a cada quadro, onde estao a empunhadura, os dois bracos do arco (que vergam quando a corda
e puxada), a corda, a flecha e a aljava (arco_pose em game.c).

  arco    no espaco dele: empunhadura na origem, +y = braco de cima, +z = para onde a flecha vai
  flecha  encaixe da corda na origem, ponta em +z
  aljava  na pose de bind do corpo (homem e mulher), presa no quadril direito; quatro malhas: vazia, com 3, 6 e 9 flechas

Uso: python3 tools/build_arco.py"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import maos    # noqa: E402
from build_cabecas import Malha, malha_c    # noqa: E402

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
O_ARCO, O_CIMA, O_BAIXO, O_CORDA, O_FLECHA, O_ALJAVA = 22, 26, 30, 46, 50, 54       # ossos (skin.h: BO_*)
BACIA = 1
F_DOIS, F_METAL = 2, 32
MADEIRA, CASCA = np.array((128.0, 82, 44)), np.array((92.0, 56, 30))
TEIXO_F, TEIXO_C = np.array((196.0, 158, 104)), np.array((138.0, 78, 40))            # teixo: alburno claro na frente, cerne avermelhado atras
COURO, COURO_E, COURO_C = np.array((112.0, 70, 40)), np.array((62.0, 38, 24)), np.array((150.0, 102, 62))
OSSO, LINHA = np.array((206.0, 192, 160)), np.array((196.0, 184, 156))
ACO, BRONZE = np.array((150.0, 154, 162)), np.array((176.0, 134, 72))
PENA, PENA_V, HASTE = np.array((222.0, 214, 196)), np.array((166.0, 58, 42)), np.array((174.0, 136, 88))


class Pecas:
    def __init__(s):
        s.L = []

    def poe(s, P, N, C, T, osso, peso=None, osso2=None, flg=0):
        n = len(P); P, N, C = [np.asarray(a, float) for a in (P, N, C)]; C = np.tile(C, (n, 1)) if C.ndim == 1 else C
        a = np.broadcast_to(np.asarray(osso, int), n); w = np.ones(n) if peso is None else np.broadcast_to(np.asarray(peso, float), n); b = a if osso2 is None else np.broadcast_to(np.asarray(osso2, int), n)
        N = N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
        s.L.append(Malha(P, N, np.c_[a, b], np.c_[w, 1 - w], C, np.zeros((n, 2)), np.zeros(n, int), np.asarray(T, int).reshape(-1, 3), np.full(len(np.asarray(T).reshape(-1, 3)), flg)))

    def tubo(s, cen, U, V, ru, rv, cor, lados=6, osso=0, peso=None, osso2=None, flg=0, tampa=(0, 0), fase=0.0):
        """aneis ovais em volta de cen (n, 3): eixos U, V (n, 3), raios ru, rv; cor(i, ang) -> rgb. Normais lisas"""
        cen, U, V = [np.asarray(a, float).reshape(-1, 3) for a in (cen, U, V)]; n = len(cen); U, V = np.broadcast_to(U, (n, 3)), np.broadcast_to(V, (n, 3)); ru, rv = np.broadcast_to(ru, n).astype(float), np.broadcast_to(rv, n).astype(float)
        a = fase + np.arange(lados) * 2 * np.pi / lados; ca, sa = np.cos(a), np.sin(a)
        P = cen[:, None] + U[:, None] * (ca * ru[:, None])[..., None] + V[:, None] * (sa * rv[:, None])[..., None]
        # normal: a do oval, inclinada pela variacao do raio
        Na = U[:, None] * (ca / np.maximum(ru, 1e-6)[:, None])[..., None] + V[:, None] * (sa / np.maximum(rv, 1e-6)[:, None])[..., None]; Na /= np.linalg.norm(Na, axis=2, keepdims=True)
        ax = np.gradient(cen, axis=0); dl = np.maximum(np.linalg.norm(ax, axis=1), 1e-9); ax /= dl[:, None]; dr = np.gradient((ru + rv) / 2) / dl; Na = Na - ax[:, None] * np.clip(dr, -1.5, 1.5)[:, None, None]
        C = np.array([[cor(i, q) for q in a] for i in range(n)]) if callable(cor) else np.broadcast_to(np.asarray(cor, float), (n, lados, 3))
        T = []
        s1 = np.sign(np.dot(np.cross(U[0], V[0]), ax[0]))                       # sentido dos triangulos: frente para fora
        for i in range(n - 1):
            for k in range(lados):
                q = (k + 1) % lados; A, B, D, E = i * lados + k, i * lados + q, (i + 1) * lados + q, (i + 1) * lados + k; T += [(A, B, D), (A, D, E)] if s1 > 0 else [(A, D, B), (A, E, D)]
        r = lambda v: None if v is None else np.repeat(np.broadcast_to(v, n), lados)
        s.poe(P.reshape(-1, 3), Na.reshape(-1, 3), C.reshape(-1, 3), T, r(osso), r(peso), r(osso2), flg)
        for lado, i, sg in ((tampa[0], 0, -1), (tampa[1], n - 1, 1)):
            if np.ndim(lado) == 0 and not lado:
                continue
            c = C[i].mean(0) if np.ndim(lado) == 0 else np.asarray(lado, float); M = np.vstack([P[i], cen[i]]); t = [(k, (k + 1) % lados, lados) for k in range(lados)]; t = t if s1 * sg > 0 else [(y, x, z) for x, y, z in t]
            o = None if osso is None else np.broadcast_to(osso, n)[i]; s.poe(M, np.tile(ax[i] * sg, (lados + 1, 1)), c, t, o, None if peso is None else np.broadcast_to(peso, n)[i], None if osso2 is None else np.broadcast_to(osso2, n)[i], flg)

    def pena(s, a, b, lado, alt, cor, osso, ponta=0.35):
        """pena: tira de a ate b que sobe alt para o lado (dois lados)"""
        a, b, lado = [np.asarray(v, float) for v in (a, b, lado)]; d = b - a; n = np.cross(d, lado); P = [a, b, b + lado * alt * 0.55 - d * 0.02, a + d * ponta + lado * alt, a + lado * alt * 0.92]
        s.poe(P, np.tile(n, (5, 1)), np.array([cor * 0.72, cor * 0.72, cor, cor, cor]), [(0, 1, 2), (0, 2, 3), (0, 3, 4)], osso, flg=F_DOIS)

    def malha(s):
        return Malha.junta(s.L)


def arco(hl, longo, leve=False):
    """hl: meia altura (empunhadura ate a ponta). -> malha, e os pontos que o jogo precisa: ponta do braco, raiz do braco, corda parada"""
    p = Pecas(); X, Y, Z = np.eye(3); raiz = 0.085; n = 5 if leve else 9; lad = 4 if leve else 6
    def linha(t):                                              # linha do meio do braco: t = 0 raiz, 1 ponta
        y = raiz + (hl - raiz) * t
        z = -0.150 * t ** 1.75 if longo else -0.012 * t - 0.165 * t ** 2.1 + 0.052 * np.clip((t - 0.70) / 0.30, 0, 1) ** 1.6
        return y, z
    def madeira(t, a):                                         # cor: frente (z+) e costas do arco, veio ao longo do braco
        f = 0.5 + 0.5 * np.sin(a)
        c = TEIXO_C + (TEIXO_F - TEIXO_C) * np.clip(f * 1.6 - 0.5, 0, 1) if longo else CASCA + (MADEIRA * 1.12 - CASCA) * np.clip(f * 1.3 - 0.1, 0, 1)
        return c * (0.93 + 0.10 * np.sin(t * 23.0 + 2.2 * np.cos(a)) * np.cos(t * 9.0))
    for sg, oss in ((1, O_CIMA), (-1, O_BAIXO)):
        t = np.linspace(0, 1, n) ** 0.92; y, z = np.array([linha(q) for q in t]).T; cen = np.c_[np.zeros(n), y * sg, z]
        d = np.gradient(cen, axis=0); d /= np.linalg.norm(d, axis=1, keepdims=True); V = np.cross(np.tile(X, (n, 1)), d) * -sg      # aponta para a frente (z+)
        lar = np.interp(t, [0, 0.10, 0.45, 0.9, 1], [0.0145, 0.0165, 0.0145, 0.0080, 0.0062]) * (0.92 if longo else 1.08)
        esp = np.interp(t, [0, 0.10, 0.45, 0.9, 1], [0.0150, 0.0115, 0.0098, 0.0072, 0.0058]) * (1.25 if longo else 1.0)
        faixa = set() if leve else ({3, 6} if not longo else set())                               # amarracoes de linha no arco de caca
        cor = lambda i, a, t=t, faixa=faixa: (OSSO * (0.86 + 0.14 * np.sin(a)) if longo else COURO_E * 1.1) if i >= n - 1 else LINHA * (0.70 + 0.2 * np.sin(a)) if i in faixa else madeira(t[i], a)
        if faixa:                                              # a amarracao ocupa um pedaco curto: dois aneis a mais em volta dela
            tt = sorted(list(t) + [t[k] + e for k in faixa for e in (-0.026, 0.026)]); tt = np.array(tt); mar = np.array([any(abs(q - t[k]) < 1e-9 for k in faixa) for q in tt])
            y, z = np.array([linha(q) for q in tt]).T; cen = np.c_[np.zeros(len(tt)), y * sg, z]; d = np.gradient(cen, axis=0); d /= np.linalg.norm(d, axis=1, keepdims=True); V = np.cross(np.tile(X, (len(tt), 1)), d) * -sg
            lar, esp = np.interp(tt, t, lar) + mar * 0.0012, np.interp(tt, t, esp) + mar * 0.0012; m = len(tt)
            cor = lambda i, a, tt=tt, mar=mar, m=m: COURO_E * 1.1 if i >= m - 1 else LINHA * (0.62 + 0.2 * np.sin(a)) if mar[i] else madeira(tt[i], a); t = tt
        p.tubo(cen, X, V, lar, esp, cor, lad, oss, np.clip(t, 0, 1), O_ARCO, tampa=(0, 1), fase=np.pi / 4 if lad == 4 else 0.0)
    # punho: madeira grossa por dentro de um enrolado de couro
    y = np.array([-raiz, -0.066, -0.060, 0.060, 0.066, raiz]); r = np.array([0, 1, 1.12, 1.12, 1, 0]); cc = [None, None, COURO_E, COURO_E, None, None]
    ru, rv = 0.0150 + 0.0030 * r, 0.0152 + 0.0045 * r
    if leve:
        p.tubo(np.c_[0 * y[1:5], y[1:5], 0 * y[1:5]][[0, 3]], X, Z, 0.018, 0.020, COURO_E, 4, O_ARCO, fase=np.pi / 4)
    else:
        yy = np.linspace(-0.060, 0.060, 7)                      # voltas do couro: claro e escuro se alternam
        cen = np.r_[y[:2], yy, y[4:]]; ru = np.r_[0.0145, 0.0168, 0.0178 + 0.0010 * (np.arange(7) % 2), 0.0168, 0.0145]; rv = np.r_[0.0150, 0.0185, 0.0196 + 0.0012 * (np.arange(7) % 2), 0.0185, 0.0150]; m = len(cen)
        p.tubo(np.c_[np.zeros(m), cen, np.zeros(m)], X, Z, ru, rv, lambda i, a: (LINHA * 0.72 if i in (1, m - 2) else madeira(0.0, a) if i in (0, m - 1) else (COURO * 0.95 if i % 2 else COURO_E * 1.15)) * (0.88 + 0.12 * np.sin(a)), 6, O_ARCO)
    yt, zt = linha(0.985); z0 = zt - 0.004
    # corda: das pontas ate o meio, com a parte do meio reforcada
    for sg, oss in ((1, O_CIMA), (-1, O_BAIXO)):
        a, b, c = np.array([0, yt * sg, z0]), np.array([0, yt * sg * 0.12, z0]), np.array([0, 0, z0]); f = 0.12
        p.tubo([a, b, c], X, Z, [0.0019, 0.0021, 0.0021], [0.0019, 0.0021, 0.0021], lambda i, q: LINHA if i == 0 else LINHA * 0.62, 3, [oss, O_CORDA, O_CORDA], [1.0, 1 - f, 1.0], [oss, oss, O_CORDA])
    m = p.malha(); return m, dict(raiz=raiz, ponta=(yt, z0), corda=z0)


FL = 0.80                                                      # comprimento da flecha


def flecha(leve=False):
    p = Pecas(); X, Y, Z = np.eye(3)
    p.tubo([[0, 0, 0], [0, 0, 0.012], [0, 0, FL - 0.055]], X, Y, [0.0048, 0.0042, 0.0042], [0.0048, 0.0042, 0.0042], lambda i, a: HASTE * (0.72 if i == 0 else 1.0), 3 if leve else 4, O_FLECHA, tampa=(1, 0))
    if not leve:
        p.tubo([[0, 0, 0.128], [0, 0, 0.140]], X, Y, 0.0052, 0.0052, PENA_V * 0.7, 4, O_FLECHA)
    for k in range(3):
        a = np.pi / 2 + k * 2 * np.pi / 3; u = np.array([np.cos(a), np.sin(a), 0]); p.pena(u * 0.004 + Z * 0.024, u * 0.004 + Z * 0.126, u, 0.019, PENA_V if k == 0 else PENA, O_FLECHA)
    # ponta: folha de aco com nervura
    a, b, c = np.array([0, 0, FL - 0.060]), np.array([0, 0, FL - 0.036]), np.array([0, 0, FL + 0.018])
    for w, h in ((X, Y), (Y, X)):
        k = 0.0135 if w is X else 0.0050
        p.poe([a, b + w * k, c, b - w * k, b + h * 0.0045], [h, h + w * 0.7, h, h - w * 0.7, h], ACO, [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)], O_FLECHA, flg=F_DOIS | F_METAL)
    return p.malha()


# aljava: eixo na pose de bind (boca atras e em cima, fundo na frente e embaixo), para o homem; a mulher usa a altura do quadril dela
ALJ = dict(m=dict(boca=(-0.226, 1.035, -0.165), fundo=(-0.250, 0.560, -0.080), cinto=1.085), f=dict(boca=(-0.226, 1.015, -0.165), fundo=(-0.250, 0.550, -0.080), cinto=1.065))


def aljava(sx, nf, leve=False):
    """nf flechas de fora. Couro costurado em volta de um tubo oval, com boca enrolada, duas cintas, ponteira de bronze e duas tiras ate o cinto"""
    p = Pecas(); g = ALJ[sx]; A, B = np.array(g["boca"]), np.array(g["fundo"]); d = (B - A) / np.linalg.norm(B - A); L = np.linalg.norm(B - A)
    fora = np.array([-1.0, 0, 0]); V = fora - d * (fora @ d); V /= np.linalg.norm(V); U = np.cross(V, d)         # V: para fora do corpo; U: para a frente ou para tras
    lad = 6 if leve else 10; k = lambda t: A + d * L * t
    t = np.array([0.0, 0.30, 0.72, 0.94] if leve else [0.0, 0.10, 0.28, 0.50, 0.72, 0.90, 0.955]); ru, rv = np.interp(t, [0, 0.3, 0.9, 1], [0.050, 0.047, 0.036, 0.030]), np.interp(t, [0, 0.3, 0.9, 1], [0.041, 0.040, 0.032, 0.027])
    som = lambda a: 0.84 + 0.16 * np.sin(a)                     # o lado de dentro, colado no corpo, mais escuro
    p.tubo(k(t[:, None]), U, V, ru, rv, lambda i, a: COURO * som(a) * np.interp(t[i], [0, 0.1, 0.5, 0.95], [0.80, 1.06, 1.0, 0.82]) * (1.0 + 0.05 * np.cos(3 * a + 5 * t[i])), lad, O_ALJAVA)
    # boca: borda enrolada, por fora e por dentro, e o escuro la dentro
    if leve:
        p.tubo([k(-0.012), k(0.035)], U, V, [0.055, 0.054], [0.046, 0.045], lambda i, a: COURO_C * som(a), lad, O_ALJAVA)
    else:
        p.tubo([k(0.045), k(0.036), k(0.004), k(-0.012), k(-0.012), k(0.03)], U, V, [0.050, 0.0555, 0.0575, 0.0540, 0.0480, 0.0440], [0.041, 0.0465, 0.0485, 0.0450, 0.0390, 0.0350], lambda i, a: (COURO_E * 1.05, COURO_C, COURO_C * 1.1, COURO_C, COURO_E * 0.7, COURO_E * 0.35)[i] * som(a), lad, O_ALJAVA)
    p.tubo([k(0.028), k(0.03)], U, V, [0.046, 0.0461], [0.037, 0.0371], COURO_E * 0.30, lad, O_ALJAVA, tampa=(COURO_E * 0.30, 0))
    # cintas de couro escuro, com rebites
    for q, h in ((0.17, 0.040), (0.66, 0.034)):
        r1, r2 = [np.interp([q - h / 2, q + h / 2], [0, 0.3, 0.9, 1], v) + 0.0032 for v in ([0.050, 0.047, 0.036, 0.030], [0.041, 0.040, 0.032, 0.027])]
        if leve:
            p.tubo([k(q - h / 2), k(q + h / 2)], U, V, r1, r2, lambda i, a: COURO_E * som(a), lad, O_ALJAVA)
        else:
            p.tubo([k(q - h / 2 - 0.004), k(q - h / 2), k(q + h / 2), k(q + h / 2 + 0.004)], U, V, np.r_[r1[0] - 0.003, r1, r1[1] - 0.003], np.r_[r2[0] - 0.003, r2, r2[1] - 0.003], lambda i, a: COURO_E * som(a) * (1.35 if i in (1, 2) else 0.8), lad, O_ALJAVA)
            for a in (0.95, np.pi / 2, np.pi - 0.95):          # rebites virados para fora
                c = k(q) + U * np.cos(a) * r1.mean() + V * np.sin(a) * r2.mean(); n = U * np.cos(a) / r1.mean() + V * np.sin(a) / r2.mean(); n /= np.linalg.norm(n); e1 = np.cross(n, d); P = [c + n * 0.0035] + [c + 0.0065 * (e1 * np.cos(b) + d * np.sin(b)) for b in np.arange(4) * np.pi / 2]
                p.poe(P, [n] + [P[j + 1] - c + n * 0.004 for j in range(4)], BRONZE, [(0, 1, 2), (0, 2, 3), (0, 3, 4), (0, 4, 1)], O_ALJAVA, flg=F_METAL | F_DOIS)
    # costura do couro, do lado de fora: a emenda escura com um cadarco cruzado por cima
    if not leve:
        rv_ = lambda q: np.interp(q, [0, 0.3, 0.9, 1], [0.041, 0.040, 0.032, 0.027]); arr_ = lambda q, u, h: k(q) + U * u + V * (rv_(q) * np.sqrt(max(0.0, 1 - (u / np.interp(q, [0, 0.3, 0.9, 1], [0.050, 0.047, 0.036, 0.030])) ** 2)) + h)
        for t0, t1, nx in ((0.200, 0.630, 5), (0.695, 0.910, 2)):
            q = np.linspace(t0, t1, 4); P = np.array([arr_(v, u, 0.0012) for u in (-0.0045, 0.0045) for v in q]); T = [t for i in range(3) for t in ((i, 4 + i, 5 + i), (i, 5 + i, 1 + i))]
            p.poe(P, np.tile(V, (8, 1)), COURO_E * 0.62, T, O_ALJAVA, flg=F_DOIS)
            e = (t1 - t0) / nx
            for i in range(nx):
                a, b = t0 + e * (i + 0.12), t0 + e * (i + 0.88)
                for sg in (-1, 1):
                    A_, B_ = arr_(a, -0.0125 * sg, 0.0022), arr_(b, 0.0125 * sg, 0.0022); w = np.cross(B_ - A_, V); w *= 0.0021 / np.linalg.norm(w); M_ = (A_ + B_) / 2 + V * 0.0022
                    p.poe([A_ - w, A_ + w, M_ - w, M_ + w, B_ - w, B_ + w], np.tile(V, (6, 1)), COURO_C * (1.16 if sg > 0 else 1.05), [(0, 1, 2), (1, 3, 2), (2, 3, 4), (3, 5, 4)], O_ALJAVA, flg=F_DOIS)
    # ponteira de bronze
    q = [0.925, 0.93, 0.985, 1.02] if not leve else [0.925, 1.0]; r = [0.0335, 0.0365, 0.0330, 0.0200] if not leve else [0.036, 0.024]; p.tubo([k(v) for v in q], U, V, r, np.array(r) * 0.90, lambda i, a: BRONZE * (0.72 + 0.28 * np.sin(a)) * (0.7 if i == 0 else 1.0), lad, O_ALJAVA, flg=F_METAL, tampa=(0, BRONZE * 0.6))
    # tiras: do cinto (bacia) ate a cinta de cima e o meio da aljava
    y = g["cinto"]
    for alvo, topo in ((k(0.17) + U * 0.030 + V * 0.020, (-0.172, y, -0.090)), (k(0.17) - U * 0.036 + V * 0.012, (-0.132, y - 0.004, -0.146))):
        topo = np.array(topo); e = alvo - topo; n = V + np.array([0, 0.2, 0]); s_ = np.cross(e, n); s_ /= np.linalg.norm(s_); w = 0.0085; m = (topo + alvo) / 2 + V * 0.010; P = [topo - s_ * w, topo + s_ * w, m - s_ * w, m + s_ * w, alvo - s_ * w, alvo + s_ * w]
        p.poe(P, np.tile(n, (6, 1)), np.array([COURO_E, COURO_E, COURO_E * 1.5, COURO_E * 1.5, COURO_E * 1.1, COURO_E * 1.1]), [(0, 2, 1), (1, 2, 3), (2, 4, 3), (3, 4, 5)], [BACIA, BACIA, O_ALJAVA, O_ALJAVA, O_ALJAVA, O_ALJAVA], [1, 1, .5, .5, 1, 1], [BACIA, BACIA, BACIA, BACIA, O_ALJAVA, O_ALJAVA], F_DOIS)
    # flechas: haste curta e as tres penas, um pouco abertas em leque
    lug = [(0.0, 0.55), (-0.55, -0.1), (0.55, -0.05), (0.15, -0.6), (-0.35, 0.45), (0.62, 0.45), (-0.65, 0.35), (-0.2, -0.05), (0.35, 0.15)]
    for j in range(nf):
        u, v = lug[j]; b = k(0.02) + U * u * 0.036 + V * v * 0.028; e = -d + U * u * 0.13 + V * (v * 0.10 + 0.02); e /= np.linalg.norm(e); h = 0.150 + 0.022 * ((j * 7) % 5 - 2) / 2; r = 0.0040; s1 = np.cross(e, V); s1 /= np.linalg.norm(s1); s2 = np.cross(e, s1)
        p.tubo([b, b + e * (h - 0.004), b + e * h], s1, s2, [r, r, r * 1.15], [r, r, r * 1.15], lambda i, a: HASTE * (0.55 if i == 0 else 0.95 if i == 1 else 0.6), 3, O_ALJAVA, tampa=(0, HASTE * 0.55))
        gi = j * 0.9
        for q in range(2 if leve else 3):
            a = gi + q * 2 * np.pi / 3; w = s1 * np.cos(a) + s2 * np.sin(a); p.pena(b + e * (h - 0.018), b + e * (h - 0.112), w, 0.0195, PENA_V if q == 0 else PENA * (0.92 + 0.04 * (j % 3)), O_ALJAVA)
    return p.malha()


NF = (0, 3, 6, 9)


def main():
    out, L = [], []
    q = lambda nome, m: (print("%-16s %4d vertices %4d triangulos" % (nome, len(m.P), len(m.T))), malha_c(out, nome, m))[1]
    arcos = []; med = []
    for nome, hl, longo in (("caca", 0.62, False), ("longo", 0.74, True)):
        a, g = arco(hl, longo); arcos.append(q("arco_%s" % nome, a)); med.append((hl, g["raiz"], *g["ponta"], g["corda"]))
    arcos.append(q("arco_leve", arco(0.62, False, True)[0]))
    fl = "{ %s,\n    %s }" % (q("flecha", flecha()), q("flecha_leve", flecha(True)))
    alj = []
    for sx in "mf":
        alj.append("{ %s }" % ",\n      ".join(q("aljava_%s%d" % (sx, n), aljava(sx, n)) for n in NF))
    leve = q("aljava_leve_", aljava("m", 6, True))
    with open(os.path.join(RAIZ, "src/arco_data.c"), "w") as f:
        f.write("/* Gerado por tools/build_arco.py - nao editar. Arcos, flecha e aljava. */\n#include \"arco.h\"\n\n" + "\n".join("static " + o if not o.startswith("static") else o for o in out) + "\n\n")
        f.write("const SkinMesh arco_malha[3] = {\n    %s };\nconst SkinMesh flecha_malha[2] = %s;\n" % (",\n    ".join(arcos), fl))
        f.write("const SkinMesh aljava_malha[2][N_ALJAVA] = {\n    %s };\nconst SkinMesh aljava_leve = %s;\n" % (",\n    ".join(alj), leve))
        f.write("const ArcoMed arco_med[2] = { %s };\n" % ", ".join("{ %s }" % ", ".join("%.5ff" % v for v in m) for m in med))
        f.write("const float aljava_boca[2][3] = { %s };\n" % ", ".join("{ %s }" % ", ".join("%.4ff" % v for v in ALJ[s]["boca"]) for s in "mf"))
        f.write("const float arco_gancho[2][3] = { %s };\n" % ", ".join("{ %s }" % ", ".join("%.4ff" % v for v in maos.GANCHO[s]) for s in "mf"))
        f.write("const float arco_punho[2][3] = { %s };\n" % ", ".join("{ %s }" % ", ".join("%.4ff" % v for v in maos.PEGADA[s]) for s in "mf"))
    with open(os.path.join(RAIZ, "src/arco.h"), "w") as f:
        f.write('''/* Arcos, flecha e aljava. Gerado por tools/build_arco.py - nao editar */
#ifndef ARCO_H
#define ARCO_H
#include "skin.h"

#define N_ALJAVA %d
extern const SkinMesh arco_malha[3];                 /* de caca, longo; o leve (de caca) dos bandidos */
extern const SkinMesh flecha_malha[2];               /* do heroi, leve */
extern const SkinMesh aljava_malha[2][N_ALJAVA];     /* [homem, mulher][quantas flechas] */
extern const SkinMesh aljava_leve;                   /* dos bandidos */
static const signed char aljava_flechas[N_ALJAVA] = { %s };
/* medidas no espaco do arco: meia altura, raiz do braco (onde ele verga), ponta (y, z) onde a corda prende, z da corda parada */
typedef struct { float hl, raiz, py, pz, cz; } ArcoMed;
extern const ArcoMed arco_med[2];
extern const float aljava_boca[2][3];                /* centro da boca na pose de bind */
extern const float arco_punho[2][3];                 /* [homem, mulher] meio do punho em relacao ao pulso esquerdo, na pose de bind */
extern const float arco_gancho[2][3];                /* onde os dedos da mao direita prendem a corda, em relacao ao pulso */
#define FLECHA_LEN %.2ff

#endif
''' % (len(NF), ", ".join(str(n) for n in NF), FL))
    print("arco_data.c: %d KB no fonte" % (os.path.getsize(os.path.join(RAIZ, "src/arco_data.c")) // 1024))


if __name__ == "__main__":
    main()
