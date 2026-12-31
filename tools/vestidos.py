#!/usr/bin/env python3
"""Vestidos da heroina: o azul de aldea (corpete de cadarco, camisa de linho e saia comprida franzida) e o de camponesa (corpete roxo, camisa
verde de manga bufante, avental, sobressaia presa dos lados e saia de baixo). Feitos como as outras roupas (build_clothes.py): pano cortado,
costurado e simulado em cima do corpo; textura de 256 x 256 pintada a partir da simulacao.

A saia vai numa malha separada, com ossos proprios: 16 cadeias em volta da cintura, 4 trechos em cada uma (src/saia.h). O jogo mexe nelas:
a saia pende da cintura, as pernas a empurram por dentro e ela balanca com o passo. As mulheres das vilas usam malhas mais leves (VILA): de
perto com a mesma saia, de longe com ela presa na bacia e nas coxas.
Maos e capuz saem da roupa de linho que ja esta no jogo (src/outfit_data_f.c).

Uso: python3 tools/vestidos.py [dir_src]        (depois de build_maos.py, corta_pescocos.py e patch_capuz.py)"""
import hashlib
import os
import pickle
import re
import sys
import tempfile

import cv2
import numpy as np
from scipy.interpolate import PchipInterpolator
from scipy.spatial import cKDTree

import armaduras as ar
import assar
import build_base as bb
import build_clothes as bc
import garment as gm
import geo
import materiais as mt
import pecas as pp
import simroupa as sr
from pecas import Piece, Ring, Surf, nrmz, sst

HERE = os.path.dirname(os.path.abspath(__file__)); SRC = os.path.join(HERE, "..", "src")
CACHE = os.environ.get("CLOTH_CACHE", os.path.join(tempfile.gettempdir(), "lendas_roupas"))
NOMES = ("azul", "campo")
CINTO = 1.108                                                    # altura do cinto (m)
NC, NS = 16, 4                                                   # cadeias em volta e trechos em cada uma
NOS = dict(azul=(1.100, 0.900, 0.670, 0.420, 0.128), campo=(1.100, 0.900, 0.680, 0.460, 0.225))      # altura das juntas, da cintura a barra

COR = {
    "azul": dict(camisa=(206, 194, 172), corpete=(63, 70, 85), saia=(61, 68, 83), cinto=(118, 66, 49), metal=(132, 108, 84), bota=(108, 80, 61), cordao=(50, 45, 44), meia=(126, 114, 98)),
    "campo": dict(camisa=(160, 164, 142), corpete=(86, 63, 78), saia=(80, 80, 57), saia2=(71, 70, 49), avental=(192, 175, 150), cinto=(64, 46, 36), metal=(196, 154, 84), bota=(70, 65, 62), cordao=(46, 38, 33), meia=(88, 80, 70)),
}


# ---------------------------------------------------------------- corpo e simulacao

class Corpo:
    def __init__(s):
        s.B, s.Ln, s.bN = bb.posto("f"); B = s.B; s.P = s.bN[:len(B.wP)]; s.S = B.skin(s.Ln); s.G = B.globals(s.Ln); s.BW = bc.body_weights(B); s.tors = B.vcls == 0
        M = np.load(os.path.join(HERE, "poses_corpo.npz"))["f2"][0]; s.Sref = np.concatenate([M, np.tile([[[0, 0, 0, 1.0]]], (len(M), 1, 1))], 1)
        s.J = lambda n: s.G[B.idx[n]][:3, 3]; s.ix = bb.espelho_ossos(B); s.anel = Ring(s.bN, B.torso, (0, CINTO - 0.004, -0.02), (0, 1, 0), rmax=0.30, pad=0.006); s.zc = s.anel.c[2]


def guardado(nome, chave, f):
    """simulacao pronta em CLOTH_CACHE, se nada mudou"""
    os.makedirs(CACHE, exist_ok=True); cod = open(sr.__file__).read() + open(gm.__file__).read() + open(os.path.join(HERE, "geolib.c")).read()
    arq = os.path.join(CACHE, "vestido_%s_%s.pkl" % (nome, hashlib.md5((repr(chave) + cod).encode()).hexdigest()[:12]))
    if os.path.exists(arq):
        return pickle.load(open(arq, "rb"))
    r = f(); pickle.dump(r, open(arq, "wb")); return r


def molde_camisa(nome):
    sp = sr.specs("f", "linen"); sp.update(y_belt=CINTO, yw=1.10, hem=0.985, vent=0.02, blouse=0.004, belt_h=0.036, W=0.250, Ww=0.214, Wh=0.236)
    if nome == "azul":                                           # manga comprida demais para o braco: enruga no antebraco
        sp.update(nx=0.072, ny=1.542, nf=1.470, slit=0.070, slitw=0.005, xe=0.800, xl=0.41, s0=0.112, s1=0.088, s2=0.060, cuff_t=0.905, cuff_h=0.018, cuff_pad=0.0050, bend=3.5e-7, thick=0.006)
    else:                                                        # manga bufante, presa no punho
        sp.update(nx=0.080, ny=1.540, nf=1.440, slit=0.105, slitw=0.012, xe=0.785, xl=0.42, s0=0.124, s1=0.146, s2=0.132, cuff_t=0.870, cuff_h=0.020, cuff_pad=0.0070, bend=1.6e-6, thick=0.006)
    return sp


def camisa_sim(c, nome):
    sp = molde_camisa(nome)

    def f():
        r = sr.build_shirt(c.B, c.Sref, sp, None, lambda *a: None); r["cl"].names = [(a, b, None) for a, b, _ in r["cl"].names]; return r
    return guardado(nome + "_camisa", sorted(sp.items(), key=str), f)


def cone(L, U0, U1, h):
    """meia saia aberta no plano: um setor de anel. uv, triangulos, t (0 = meio da frente, 1 = meio das costas) e s (m, da cintura para baixo)"""
    k = (U1 - U0) / L; r0 = U0 / k; nr, nc = int(round(L / h)) + 1, int(round(0.5 * (U0 + U1) / h)) + 1; t, s = np.meshgrid(np.linspace(0, 1, nc), np.linspace(0, L, nr))
    uv = np.stack([(r0 + s) * np.sin(t * k), -(r0 + s) * np.cos(t * k)], -1); i = np.arange(nr * nc).reshape(nr, nc); a, b, c, d = i[:-1, :-1], i[:-1, 1:], i[1:, 1:], i[1:, :-1]
    par = (np.add.outer(np.arange(nr - 1), np.arange(nc - 1)) % 2 == 1)[..., None]; q = lambda *v: np.stack(v, -1)
    T = np.concatenate([np.where(par, q(a, d, b), q(a, d, c)), np.where(par, q(b, d, c), q(a, c, b))]).reshape(-1, 3); return uv.reshape(-1, 2), T, t.ravel(), s.ravel()


def saia_sim(c, nome, L, U0, U1, N, barra, seed, bend=(6e-6, 1.5e-6), h=0.021, topo=CINTO - 0.002, pad=0.0, por_cima=None, puxa=()):
    """meia saia franzida (x >= 0; o meio fica preso no plano x = 0). U0, U1: meia volta de pano em cima e embaixo; N: pregas; barra: raio dela.
    por_cima: (P, T) do que ja esta vestido; puxa: (azimute, s, quanto sobe, raio) dos lugares presos mais acima"""
    def f():
        uv, T, t, s = cone(L, U0, U1, h); R = c.anel; w = 1 + 0.22 * np.random.RandomState(seed).uniform(-1, 1, N); fase = np.interp(t, np.r_[0, np.cumsum(w)] / w.sum(), np.arange(N + 1)); az = np.pi * t
        d = np.c_[np.sin(az), 0 * az, np.cos(az)]; tt = np.arctan2(d @ R.v, d @ R.u); base = R.point(np.zeros(len(t)), R.rad(tt) + pad, tt); r0 = np.hypot(base[:, 0], base[:, 2] - c.zc); inc = np.arcsin(min((barra - 0.13) / L, 0.6))
        r = r0 + s * np.sin(inc) + (0.006 + 0.030 * sst(0, 0.5, s / L)) * np.cos(2 * np.pi * fase); x = np.c_[np.sin(az) * r, topo - s * np.cos(inc), c.zc + np.cos(az) * r]; meio = (t == 0) | (t == 1); x[meio, 0] = 0
        cl = gm.Cloth(); cl.x = x; cl.uv = uv; cl.T = T; cl.pan = np.zeros(len(x), int); cl.l0s = np.ones((len(x), 2)); cl.names = []; cl.attr.update(meio=meio.astype(float), t=t, s=s); cl.finish(bend_c=bend[0])
        bP, bT = c.P, c.B.torso
        if por_cima is not None:
            bP, bT = np.vstack([c.P, por_cima[0]]), np.vstack([c.B.torso, por_cima[1] + len(c.P)])
        still = lambda n: np.repeat(bP[None], n + 1, 0)

        def presos(k=1.0):
            tg, tk = cl.x.copy(), np.where(cl.attr["s"] < 0.026, 0.3, 0.0)
            for a, s_, sobe, raio in puxa:
                m = np.hypot((cl.attr["t"] * np.pi - a) * 0.24, cl.attr["s"] - s_) < raio; tg[m, 1] = np.maximum(tg[m, 1], topo - s_ + sobe * k); tk[m] = 0.06
            return tg, tk
        kw = dict(thick=0.007, fric=0.2, selfd=0.014, gravity=9.8)
        tg, tk = presos(0.0); cl.run(still(60), bT, damp=4.0, tgt0=tg, tgt1=tg, tk=tk, **kw)
        for k in np.linspace(0.15, 1, 8) if puxa else ():
            tg, tk = presos(k); cl.run(still(10), bT, damp=4.0, tgt0=tg, tgt1=tg, tk=tk, **kw)
        tg, tk = presos(); cl.run(still(90), bT, damp=1.5, tgt0=tg, tgt1=tg, tk=tk, **kw); cl.refine(bend_c=bend[1]); tg, tk = presos()
        cl.run(still(70), bT, damp=2.5, tgt0=tg, tgt1=tg, tk=tk, thick=0.006, fric=0.3, selfd=0.0085, gravity=9.8, sub=20)
        return dict(x=cl.x, T=cl.T, uv=cl.uv, t=cl.attr["t"], s=cl.attr["s"], L=L)
    return guardado(nome, (L, U0, U1, N, barra, seed, bend, h, topo, pad, puxa, None if por_cima is None else (len(por_cima[0]), float(np.abs(por_cima[0]).sum()))), f)


def filtra_aberta(G, sl, sc):
    from scipy.ndimage import gaussian_filter1d as g1
    G = g1(G, sc, axis=1, mode="nearest") if sc else G; return g1(G, sl, axis=0, mode="nearest") if sl else G


# ---------------------------------------------------------------- pecas em metades

def metade(q):
    """fica so com o lado esquerdo (x >= 0), cortado reto no meio"""
    P0, W0 = q.P, q.W; pp.cut_piece(q, lambda x, mu, lab: -x[:, 0]); q.P[np.abs(q.P[:, 0]) < 1e-6, 0] = 0.0
    if W0 is not None:
        q.W = bc.near_w(q.P, P0, W0, 4, 4)
    return q


def inteiro(q, ix):
    """a metade esquerda mais a direita espelhada, com a mesma textura; ix: par de cada osso"""
    n = len(q.P); o = q.copy(); sx = np.array([-1.0, 1, 1]); P = np.vstack([q.P, q.P * sx]); P[np.abs(P[:, 0]) < 0.0006, 0] = 0.0; W = np.vstack([q.W, q.W[:, ix]]); m = P[:, 0] == 0; W[m] = 0.5 * (W[m] + W[m][:, ix])
    T = np.vstack([q.T, q.T[:, [0, 2, 1]] + n]); o.A = np.vstack([q.A, q.A[:, [0, 2, 1]]]); o.isl = np.r_[q.isl, q.isl]; o.side = np.r_[np.ones(len(q.T), int), -np.ones(len(q.T), int)]; o.mirror = True
    fi, iv = pp.weld(P, 1e-5); o.T = iv[T]; o.P, o.W = P[fi], W[fi]
    if q.col is not None:
        o.col = np.vstack([q.col, q.col])[fi]
    if getattr(q, "Pb", None) is not None:
        o.Pb = np.vstack([q.Pb, q.Pb * sx])[fi]
    if getattr(q, "baixa", None) is not None:
        o.baixa = (iv[np.vstack([q.baixa[0], q.baixa[0][:, [0, 2, 1]] + n])], np.vstack([q.baixa[1], q.baixa[1][:, [0, 2, 1]]]))
    o.leves = [(iv[np.vstack([t, t[:, [0, 2, 1]] + n])], np.vstack([a, a[:, [0, 2, 1]]])) for t, a in getattr(q, "leves", ())]
    ok = pp.drop_small(o.P, o.T); o.T, o.A, o.isl, o.side = o.T[ok], o.A[ok], o.isl[ok], o.side[ok]; o.N = geo.vnormals(o.P, o.T); return o


def reduz(pc, alvo, seam=8.0, barra=None, zc=0.0, passo=None):
    """malha do jogo de uma peca espelhada: reduz o lado esquerdo e copia, para as duas metades ficarem iguais"""
    e = pc.side > 0; T, A, g = pc.T[e], pc.A[e], pc.isl[e]; W = pc.W[:, np.nonzero(pc.W.max(0) > 0.02)[0]]; a, b, _, _ = ar.lacos(T); X = np.abs(pc.P[:, 0]) < 1e-6; fixo = np.zeros(len(pc.P), np.uint8); fixo[a[X[a] & ~X[b]]] = 1; fixo[b[X[b] & ~X[a]]] = 1      # cantos do meio
    if barra is not None:                                        # pontas das pregas na barra da saia
        for ids, _ in beiradas(Piece("", pc.P, T), barra):
            q = pc.P[ids]
            if passo:                                            # beirada que um vivo cobre: vertices espacados por igual
                d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]; fixo[ids[[int(np.argmin(np.abs(d - v))) for v in np.arange(0, d[-1], passo)]]] = 1; continue
            r = np.hypot(q[:, 0], q[:, 2] - zc); r = np.convolve(np.pad(r, 2, mode="edge"), np.ones(5) / 5, "valid"); u = [0]
            for i in range(1, len(r)):                           # extremos com pelo menos 5 mm de diferenca
                v = r[u[-1]:i + 1]
                if i == len(r) - 1 or abs(r[i] - r[u[-1]]) > 0.005 and (r[min(i + 1, len(r) - 1)] - r[i]) * (r[i] - r[u[-1]]) <= 0:
                    u.append(i)
            fixo[ids[u]] = 1
    T, A, k = geo.decimate(pc.P, T, A, alvo, grp=g, bone=W, bone_w=0.5, seam_w=seam, lock=fixo); N = nrmz(assar.smooth_v(pc.N, pc.T, 4, len(pc.P)))
    _, m = cKDTree(pc.P).query(pc.P * [-1, 1, 1]); return np.vstack([T, m[T][:, [0, 2, 1]]]), np.vstack([A, A[:, [0, 2, 1]]]), N, np.r_[np.nonzero(e)[0][k], np.nonzero(e)[0][k]]


def suave(P, T, it):
    """alisa sem encolher a beirada (ela so alisa ao longo dela mesma)"""
    n = len(P); a, b, _, _ = ar.lacos(T); m = np.zeros(n, bool); m[a] = True; k = np.zeros(n); np.add.at(k, a, 1); np.add.at(k, b, 1)
    for _ in range(it):
        Q = assar.smooth_v(P, T, 1, n); S = np.zeros((n, 3)); np.add.at(S, a, P[b]); np.add.at(S, b, P[a]); Q[m] = 0.5 * P[m] + 0.5 * S[m] / np.maximum(k[m], 1)[:, None]; P = Q
    return P


# ---------------------------------------------------------------- mangas

MANGA = dict(azul=dict(corte=0.655, t0=0.08, t1=0.36, fim=0.962), campo=dict(corte=0.640, t0=-0.04, t1=0.22, fim=0.878))
CAVA = ((1.60, 0.142), (1.485, 0.142), (1.455, 0.132), (1.415, 0.126), (1.380, 0.130), (1.352, 0.146), (1.330, 0.180), (1.318, 0.300))
na_cava = lambda P: np.abs(P[:, 0]) - np.where(P[:, 1] > 1.332, np.interp(P[:, 1], *np.array(CAVA)[::-1].T), 0.176)      # > 0: para fora da cava do corpete


def filtra(G, sl, sc):
    """media gaussiana de uma grade fechada nas colunas (sl linhas, sc colunas)"""
    from scipy.ndimage import gaussian_filter1d as g1
    H = g1(G, sc, axis=1, mode="wrap") if sc else G; return g1(H, sl, axis=0, mode="nearest") if sl else H


def manga(c, cam, nome, sh, laco, nf=24, R=84):
    """manga esquerda em grade, da cava (por baixo do corpete) ao punho: em cima e o pano simulado; do cotovelo para baixo, um tubo desenhado em
    volta do antebraco, com as rugas do comprimento que sobra (azul) ou o bufante franzido no punho (campo)"""
    B, m, sp = c.B, MANGA[nome], cam.sp; e, w = c.J("lowerarm_l"), c.J("hand_l"); ax = w - e; L = np.linalg.norm(ax); ax = ax / L; pano = cam.pan[cam.A].mean(1) > 0.5; yu = sp["ya"] - sp["s0"] - 0.28 * sp["r"]; C2 = 2 * nf
    bv = [(geo.BVH(np.c_[cam.mu, np.zeros(len(cam.mu))], cam.A[k]), cam.T[k]) for k in (~pano, pano)]
    a, b, _, _ = ar.lacos(cam.A[~pano]); q = cam.mu[np.unique(np.r_[a, b])]; q = q[q[:, 0] > 0.09]; bordas = []
    for s in (1, -1):                                            # costura de cima e a de baixo da manga, no molde
        o = q[(q[:, 1] - sp["ya"]) * s > 0]; o = o[(o[:, 0] > sp["W"] + 0.02) | (s > 0)]; bordas.append(o[np.argsort(o[:, 0])])
    alto = lambda x: np.interp(x, bordas[0][:, 0], bordas[0][:, 1]); baixo = lambda x: np.where(x < bordas[1][0, 0], yu, np.interp(x, bordas[1][:, 0], bordas[1][:, 1]))
    f = np.abs((np.arange(C2) + nf) % C2 - nf) / nf; tras = np.arange(C2) > nf; f = np.where(tras, (C2 - np.arange(C2)) / nf, np.arange(C2) / nf)

    def ponto(x, j):                                             # x no molde, coluna j -> posicao
        y = alto(x) * (1 - f[j]) + baixo(x) * f[j]; P = np.zeros((len(x), 3))
        for k, (b_, T_) in enumerate(bv):
            s = tras[j] == bool(k); tri, bc_, _ = b_.closest(np.c_[x[s], y[s], np.zeros(s.sum())]); P[s] = (cam.P[T_[tri]] * bc_[:, :, None]).sum(1)
        return P, np.c_[x, y]
    xs = np.linspace(0.10, m["corte"], 150); J, X = np.meshgrid(np.arange(C2), xs); P, _ = ponto(X.ravel(), J.ravel()); fora = (na_cava(P).reshape(X.shape) > (-0.028 if nome == "azul" else -0.036)) | (X > sp["W"] - 0.020); x0 = np.array([xs[max(np.nonzero(~fora[:, j])[0].max(initial=0), 0)] for j in range(C2)]); x0 = filtra(np.min([np.roll(x0, i) for i in range(-4, 5)], 0)[None], 0, 2.2)[0]
    k = np.linspace(0, 1, R)[:, None]; X = x0[None] * (1 - k) + m["corte"] * k; J = np.tile(np.arange(C2), (R, 1)); P, MU = ponto(X.ravel(), J.ravel()); G = P.reshape(R, C2, 3); braco = geo.BVH(c.bN, np.vstack([B.arm[1], B.torso]))

    def afasta(G, k):                                            # nunca encosta na pele
        dd, tri, bc_ = braco.signed(G.reshape(-1, 3), 0.3); p = braco.point(tri, bc_); o = nrmz(G.reshape(-1, 3) - p) * np.where(dd < 0, -1, 1)[:, None]; return G + (o * np.maximum(k - dd, 0)[:, None]).reshape(G.shape)
    G = filtra(G, 3.6, 2.4)                                      # so o caimento: as dobras da simulacao nao cabem numa grade
    for k_ in (0.0085, 0.0085, 0.0075):
        G = filtra(afasta(G, k_), 1.2, 1.0)
    o_ = c.J("upperarm_l"); eb = nrmz((e - o_)[None])[0]; q = G - o_; ao = q @ eb; rd = q - ao[..., None] * eb; rr = np.linalg.norm(rd, axis=2); de = nrmz(rd); so = np.maximum(de @ nrmz((np.array([1.0, 0.10, -0.25]) - eb * eb[0])[None])[0], 0) ** 0.7; Lb = np.linalg.norm(e - o_)
    for j in range(C2):                                          # por fora do braco o pano cai reto do ombro, sem cavar debaixo do deltoide
        k_ = np.nonzero((ao[:, j] > -0.01) & (ao[:, j] < Lb * 0.92))[0]; x_, y_ = ao[k_, j], rr[k_, j]; H_ = []
        for p_ in sorted(zip(x_, y_)):
            while len(H_) > 1 and (H_[-1][0] - H_[-2][0]) * (p_[1] - H_[-2][1]) >= (H_[-1][1] - H_[-2][1]) * (p_[0] - H_[-2][0]):
                H_.pop()
            H_.append(p_)
        G[k_, j] += de[k_, j] * ((np.interp(x_, *np.array(H_).T) - y_) * 0.75 * so[k_, j])[:, None]
    G = filtra(G, 1.5, 1.0); mu = MU.reshape(R, C2, 2)

    # ---- a boca da manga sai de dentro da cava do corpete: laco = (beirada, para fora dela no pano, normal)
    Lc, Lo, Ln_ = laco; c0 = Lc.mean(0); _, _, V = np.linalg.svd(Lc - c0); n_ = V[2] * np.sign(V[2][0]); e1, e2 = V[0], np.cross(n_, V[0]); fi = np.unwrap(np.arctan2((Lc - c0) @ e2, (Lc - c0) @ e1)); fi = fi if fi[-1] > fi[0] else fi; o = np.argsort(np.mod(fi, 2 * np.pi)); fx = np.mod(fi, 2 * np.pi)[o]
    no_laco = lambda A, x: np.stack([np.interp(np.mod(x, 2 * np.pi), np.r_[fx[-1] - 2 * np.pi, fx, fx[0] + 2 * np.pi], np.r_[A[o][-1, i], A[o][:, i], A[o][0, i]]) for i in range(3)], -1); alt = (G - c0) @ n_; r0 = np.array([np.interp(0.0, alt[:40, j], np.arange(40)) if (np.diff(alt[:40, j]) > 0).all() else max(int(np.argmax(alt[:, j] > 0)) - 0.5, 0) for j in range(C2)]); r0 = np.clip(filtra(r0[None], 0, 1.5)[0], 0, 36)
    pega = lambda A, q: np.stack([np.stack([np.interp(q[:, j], np.arange(R), A[:, j, i]) for i in range(A.shape[2])], -1) for j in range(C2)], 1); q = np.vstack([r0, r0, r0 + (R - 1 - r0) * np.linspace(0, 1, R - 2)[:, None]]); G, mu = pega(G, q), pega(mu, q); d = G[2] - c0; fj = np.unwrap(np.arctan2(d @ e2, d @ e1)); vt = np.sign(fj[-1] - fj[0]) * 2 * np.pi / C2 * np.arange(C2); fj = filtra((fj - vt)[None], 0, 1.5)[0] + vt
    pe_, fo_, no_ = no_laco(Lc, fj), nrmz(no_laco(Lo, fj)), nrmz(no_laco(Ln_, fj)); ds = np.cumsum(np.linalg.norm(np.diff(G[2:], axis=0), axis=2), 0); ds = np.vstack([np.zeros((3, C2)), ds]); G = G + (pe_ - no_ * 0.0032 - G[2])[None] * (1 - sst(0.0, 0.090, ds))[..., None]; G[1] = pe_ - fo_ * 0.007 - no_ * 0.0048; G[0] = pe_ - fo_ * 0.016 - no_ * 0.0060; perto_cava = 1 - sst(0.0, 0.055, ds)

    # ---- o antebraco: centro e raio em cada altura
    ta = np.linspace(-0.2, 1.0, 25); An = [Ring(c.bN, B.arm[1], e + ax * L * t, ax, rmax=0.09, pad=0.0) for t in ta]; Ce = pp.smooth_loop(np.array([a_.c for a_ in An]), 4, closed=False); u, vv = An[0].u, An[0].v; th = np.linspace(-np.pi, np.pi, 73)[:-1]
    Ra = pp.smooth_loop(np.array([a_.rad(th) for a_ in An]), 2, closed=False); t = ((G - e) @ ax / L); tm = np.maximum.accumulate(t.mean(1)); rb = int(np.argmax(tm >= m["t1"])); tl = tm.copy(); tl[rb:] = tm[rb] + (m["fim"] - tm[rb]) * np.linspace(0, 1, R - rb)
    cen = np.stack([np.interp(t.ravel(), ta, Ce[:, i]) for i in range(3)], -1).reshape(G.shape); d = G - cen; an = np.arctan2(d @ vv, d @ u); z = (np.exp(1j * an) * ((t > 0.08) & (t < 0.42))).sum(0); aj = np.unwrap(np.angle(z)); volta = np.sign(aj[-1] - aj[0]); aj = aj - volta * 2 * np.pi * np.arange(C2) / C2; aj = filtra(aj[None], 0, 2.0)[0] + volta * 2 * np.pi * np.arange(C2) / C2
    TL = np.tile(tl[:, None], (1, C2)); AJ = np.tile(aj, (R, 1)); i = np.interp(TL, ta, np.arange(len(ta))); i0 = np.clip(i.astype(int), 0, len(ta) - 2); fr = (i - i0)[..., None]; q = (np.mod(AJ + np.pi, 2 * np.pi)) / (2 * np.pi) * 72; q0 = np.floor(q).astype(int) % 72; g = q - np.floor(q)
    ra = (Ra[i0, q0] * (1 - g) + Ra[i0, (q0 + 1) % 72] * g) * (1 - fr[..., 0]) + (Ra[i0 + 1, q0] * (1 - g) + Ra[i0 + 1, (q0 + 1) % 72] * g) * fr[..., 0]; s = TL * L; n3 = lambda esc, esct, sem: mt.noise3(np.c_[np.cos(AJ).ravel() * esc, np.sin(AJ).ravel() * esc, (s / esct).ravel()], 1.0, sem).reshape(R, C2)
    if nome == "azul":
        r = ra + np.interp(TL, [-0.1, 0.08, 0.36, 0.6, 0.8, 0.93, 0.962], [0.027, 0.024, 0.017, 0.0135, 0.0115, 0.0072, 0.0060])
    else:                                                        # bufante: cresce ate perto do punho e franze nele
        r = filtra(ra, 0, 8.0) + np.interp(TL, [-0.1, 0.10, 0.30, 0.48, 0.60, 0.70, 0.775, 0.826, 0.856, 0.878], [0.030, 0.036, 0.0445, 0.0510, 0.0530, 0.0510, 0.0440, 0.0320, 0.0190, 0.0070]) + 0.0035 * np.cos(AJ - np.arctan2(-vv[1], -u[1])) * np.interp(TL, [0.2, 0.6, 0.85], [0, 1, 0])
    Pt = np.stack([np.interp(TL.ravel(), ta, Ce[:, i_]) for i_ in range(3)], -1).reshape(R, C2, 3) + (np.cos(AJ)[..., None] * u + np.sin(AJ)[..., None] * vv) * r[..., None]; kk = sst(m["t0"], m["t1"], tl)[:, None, None]; G = G * (1 - kk) + Pt * kk; meio = (1 - np.abs(2 * kk - 1)) ** 0.5; G = G * (1 - meio) + filtra(G, 1.6, 1.0) * meio
    # ---- rugas e franzidos, para fora e para dentro do caimento
    ce_ = filtra(G, 3, 0).mean(1, keepdims=True); fo = nrmz(G - ce_); sl = np.r_[0, np.cumsum(np.linalg.norm(np.diff(ce_[:, 0], axis=0), axis=1))]; s = np.tile((sl - np.interp(0.0, tl, sl))[:, None], (1, C2)); fim = sl[-1] - np.tile(sl[:, None], (1, C2))      # s: 0 no cotovelo
    if nome == "azul":                                           # vincos quebrados, atravessados, uns por cima dos outros; quase nada em cima
        h, larg = 0, np.interp(s, [-0.20, -0.02, 0.06], [2.1, 1.35, 1.0]); s2 = np.cumsum(np.gradient(s, axis=0) / larg, 0)
        for esc, lam, giro, fase, peso, sem in ((0.50, 0.040, 0.60, 0.4, 1.0, 5), (0.66, 0.030, -0.55, 2.1, 0.80, 9), (1.0, 0.019, 0.30, 4.0, 0.35, 14)):
            n1 = mt.noise3(np.c_[np.cos(AJ).ravel() * 0.9, np.sin(AJ).ravel() * 0.9, s2.ravel() / 0.07], 1.0, sem + 1).reshape(R, C2); ang = s2 / lam + giro * np.sin(AJ + fase) + 0.5 * n1
            n1 = mt.noise3(np.c_[(np.cos(AJ) * esc).ravel(), (np.sin(AJ) * esc).ravel(), ang.ravel()], 1.0, sem).reshape(R, C2); h = h + peso * (1 - np.minimum(np.abs(n1) * 3.2, 1.0)) ** 1.5
        dr = sst(0.0, 0.02, ds) * np.interp(s, [-0.26, -0.16, -0.03, 0.08, 1.0], [0.0006, 0.0022, 0.0050, 0.0068, 0.0068]) * np.interp(fim, [0.006, 0.013, 0.030], [0, 0.45, 1.0]) * (0.42 - h * 0.85)
    else:                                                        # pregas do franzido no ombro e no punho
        fz = 0.55 * np.cos(9 * AJ + 0.4 + 1.2 * np.sin(AJ)) + 0.40 * np.cos(14 * AJ + 1.9 + np.sin(2 * AJ) + 1.5 * s / 0.2) + 0.25 * np.cos(5 * AJ + 3.0); fo_ = np.interp(ds, [0.0, 0.006, 0.05, 0.12], [0.0, 0.0036, 0.0024, 0.0])
        dr = sst(0.0, 0.006, ds) * (np.maximum(np.interp(TL, [-0.4, 0.0, 0.3, 0.62, 0.80, 0.878], [0.0010, 0.0022, 0.0040, 0.0068, 0.0070, 0.0014]), fo_)) * fz
    G = afasta(afasta(G + fo * dr[..., None], 0.0045 * sst(0.0, 0.03, ds).ravel()), 0.0045 * sst(0.0, 0.03, ds).ravel())
    fora = G - np.stack([np.interp(np.arange(R), np.arange(R), filtra(G, 3, 0).mean(1)[:, i_]) for i_ in range(3)], -1)[:, None]
    if nome == "azul":                                           # a barra dobra para dentro
        o = nrmz(fora[-1]); G = np.concatenate([G, (G[-1] - o * 0.0024 + ax * 0.0004)[None], (G[-1] - o * 0.0048 - ax * 0.007)[None]]); fora = np.concatenate([fora, (ax + 0.2 * o)[None], -o[None]]); mu = np.concatenate([mu, mu[-1:], mu[-1:]])
    q = ar.grade("manga", G, "manga", fora, fecha=True, dens=1.0); q.grade_ = G.shape[:2]; q.V1 = float(-q.uv[:, 1].min()); q.volta = float(np.ptp(q.uv[:, 0])); q.u0 = float(q.uv[nf, 0]); q.molde = mu.reshape(-1, 2); q.presa = np.concatenate([perto_cava, np.zeros((len(G) - R, C2))]).ravel(); q.tl = np.r_[tl, [m["fim"]] * (len(G) - R)]
    su = np.r_[0, np.cumsum(np.linalg.norm(np.diff(filtra(G[:R], 1.0, 1.0)[:, [0, 1, C2 - 1]].mean(1), axis=0), axis=1))]; perto = lambda v_, x_: int(np.argmin(np.abs(v_ - x_)))
    lin = [0, 2] + [perto(su, x_ * su[int(np.argmin(np.abs(tl)))]) for x_ in (0.10, 0.20, 0.31, 0.46, 0.72, 0.94)] + [perto(tl, x_) for x_ in ((0.10, 0.28, 0.48, 0.68, 0.86) if nome == "azul" else (0.08, 0.24, 0.42, 0.58, 0.71, 0.80, 0.848))] + [R - 1] + ([R + 1] if nome == "azul" else [])
    q.lin, q.colu = sorted(set(lin)), list(range(0, C2, C2 // 12)); ar.baixa(q, q.lin, q.colu, dobra=False, fecha=True); q.Pb = encosta(q, filtra(G, 0.8, 1.3).reshape(-1, 3)); return q


def encosta(q, P0, it=4):
    """posicoes da malha do jogo (q.baixa) para ela ficar, em media, em cima da malha fina; as que nao entram nela nao mudam"""
    T = q.baixa[0]; P = P0.copy(); n = len(P); us = np.unique(T); alta = q.T; w = np.linalg.norm(np.cross(q.P[alta[:, 1]] - q.P[alta[:, 0]], q.P[alta[:, 2]] - q.P[alta[:, 0]]), axis=1); m = q.P[alta].mean(1)
    for _ in range(it):
        b = geo.BVH(P, T); tri, bc_, _ = b.closest(m); fn = b.fn[tri]; res = ((m - b.point(tri, bc_)) * fn).sum(1) * w; S = np.zeros((n, 3)); W = np.zeros(n)
        for k in range(3):
            np.add.at(S, T[tri][:, k], fn * (res * bc_[:, k])[:, None]); np.add.at(W, T[tri][:, k], w * bc_[:, k])
        P[us] += np.clip(S[us] / np.maximum(W[us], 1e-12)[:, None], -0.004, 0.004) * 1.1
    out = q.P.copy(); out[us] = P[us]; return out


# ---------------------------------------------------------------- corpete

curva = lambda y0, h, x1, p: (lambda x: np.where(x < x1, y0 + h * np.clip(x / x1, 0, 1) ** p, 9.0))
DECOTE = dict(azul=(curva(1.352, 0.17, 0.110, 2.8), curva(1.418, 0.09, 0.110, 3.0)), campo=(curva(1.350, 0.17, 0.103, 5.5), curva(1.418, 0.09, 0.108, 3.6)))


def no_decote(P, nome):
    """altura acima da linha do decote (> 0: pele ou camisa a mostra); a frente e as costas se juntam no ombro"""
    x = np.abs(P[:, 0]); f, c_ = (np.minimum(g(x), 1.60) for g in DECOTE[nome]); return P[:, 1] - (c_ + (f - c_) * sst(-0.060, -0.005, P[:, 2]))


def corpete(cx, nome, folga=0.0060):
    """casca justa em volta do tronco, sem mangas: o molde sai da camisa ja vestida"""
    cy, cx_ = np.array(CAVA)[::-1].T; dec = lambda x, mu, lab: no_decote(x, nome); baixo = lambda x, mu, lab: CINTO - 0.014 - x[:, 1]
    cv = lambda x, mu, lab: np.where(lab > 1.5, 1.0, np.where(x[:, 1] > 1.30, np.abs(x[:, 0]) - np.interp(x[:, 1], cy, cx_), -0.2))
    q = ar.casca(cx, "corpete", dec, "corpete", folga, fs=(cv, baixo), alisa=30); C = cx["corpo"]; n = len(q.P)
    for it in range(9):                                          # nada mais perto da pele do que a folga (o busto furava o contorno alisado)
        d, tri, b = C.bvh.signed(q.P, 0.3); s = np.maximum(folga - d, 0); p = C.bvh.point(tri, b); o = nrmz(q.P - p) * np.where(d < 0, -1, 1)[:, None]
        if it < 7:
            s = np.maximum(s, assar.smooth_v(s, q.T, 10, n) * 1.3)
        q.P = q.P + o * s[:, None]
        if it < 8:
            q.P = q.P + (suave(q.P, q.T, 4) - q.P) * assar.smooth_v((s > 1e-5) * 1.0, q.T, 3, n)[:, None]
    q.P = suave(q.P, q.T, 2); q.N = geo.vnormals(q.P, q.T); return q, (dec, cv, baixo)


def beiradas(q, vale):
    """beiradas da peca em ordem: [(vertices, fechada)]; vale(P) -> arestas que contam (pelo meio delas)"""
    a, b, _, _ = ar.lacos(q.T); m = vale(q.P[a], q.P[b]); prox = dict(zip(a[m].tolist(), b[m].tolist())); out = []
    for ini in sorted(set(prox) - set(prox.values())) + sorted(prox):
        if ini not in prox:
            continue
        c = [ini]
        while c[-1] in prox:
            c.append(prox.pop(c[-1]))
        out.append((np.array(c[:-1] if c[-1] == c[0] else c), c[-1] == c[0]))
    return out


def vivo(q, ids, fecha, n, corre=0.0, larg=0.0080, fino=4):
    """vivo: a tira que debrua uma beirada do corpete. n trechos na malha do jogo; corre: onde comeca (m, beirada aberta)"""
    from scipy.ndimage import gaussian_filter1d as g1
    p = q.P[np.r_[ids, ids[:1]] if fecha else ids]; d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; x = np.arange(0, d[-1], 0.001); p = np.stack([np.interp(x, d, p[:, i]) for i in range(3)], -1); md = "wrap" if fecha else "nearest"
    s = p.copy(); s = g1(s, 7, axis=0, mode=md); s = s + (g1(p, 7, axis=0, mode=md) - g1(s, 7, axis=0, mode=md)) if fecha else np.where(np.minimum(x, x[-1] - x)[:, None] < 0.012, p, s); d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.vstack([s, s[:1]]) if fecha else s, axis=0), axis=1))]; L = d[-1]; s = np.vstack([s, s[:1]]) if fecha else s
    m = n * fino; u = np.linspace(corre, L, m + 1)[:m if fecha else m + 1]; C = np.stack([np.interp(u, d, s[:, i]) for i in range(3)], -1); kd = cKDTree(q.P); _, k = kd.query(C, 10); N = q.N[k].mean(1); N = nrmz(g1(N, 2.0, axis=0, mode=md)); tg = np.roll(C, -1, 0) - np.roll(C, 1, 0) if fecha else np.gradient(C, axis=0)
    O = nrmz(np.cross(nrmz(tg), N)); _, k = kd.query(C, 30); lado = ((q.P[k].mean(1) - C) * O).sum(1).sum(); O = O * (-1 if lado > 0 else 1); N = nrmz(np.cross(O, nrmz(tg))) * 1.0; N = N * np.where((N * q.N[k].mean(1)).sum(1) < 0, -1, 1)[:, None]
    prof = ((-larg, 0.0016, -0.5, 1.0), (-larg * 0.5, 0.0030, -0.1, 1.0), (0.0002, 0.0030, 0.5, 1.0), (0.0016, 0.0008, 1.0, 0.1), (0.0004, -0.0040, 0.9, -0.5)); G = np.array([C + O * a + N * b for a, b, _, _ in prof]); F = np.array([nrmz(O * a + N * b) for _, _, a, b in prof])
    w = np.r_[0, np.cumsum(np.linalg.norm(np.diff(G.mean(1) * 0 + np.array([[a, b, 0] for a, b, _, _ in prof]), axis=0), axis=1))]; U = np.r_[u, L] if fecha else u; UV = np.stack([np.tile(U, (len(prof), 1)), np.tile(w[:, None], (1, len(U)))], -1); pc = pp.grid("vivo", G, UV, F, "vivo", closed=fecha, dens=0.95, two=True); pc.N = F.reshape(-1, 3); pc.grade_ = G.shape[:2]; pc.larg = w; pc.linha = (C, O, N)
    ar.baixa(pc, [0, 2, 4], list(range(0, m, fino)) + ([] if fecha else [m]), dobra=False, fecha=fecha); pc.W = bc.near_w(pc.P, q.P, q.W, 5); return pc


def gola_aberta(c, sh, sup, n=45):
    """gola de camisa aberta: pe em volta do pescoco e as abas viradas para fora, com a ponta na frente, assentadas no que esta por baixo (sup)"""
    cv, _ = pp.resample3(pp.neck_curve(sh), n); cv = 0.5 * (cv + cv[::-1] * [-1, 1, 1]); cv = pp.smooth_loop(cv, 3, closed=False); cv[n // 2, 0] = 0; ctr = cv.mean(0); o = cv - ctr; o[:, 1] = 0; o = nrmz(o); up = np.array([0, 1.0, 0]); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(cv, axis=0), axis=1))]; e = np.minimum(L, L[-1] - L); sg = np.sign(cv[:, 0] + 1e-9)
    H = np.interp(e, [0, 0.03, 0.09], [0.017, 0.024, 0.030]); m = np.interp(e, [0, 0.02, 0.05, 0.09, 0.14], [0.064, 0.056, 0.042, 0.033, 0.030]); fr = sst(0.085, 0.0, e)[:, None]; dr = nrmz(o * (1 - fr) + np.c_[0.30 * sg, -np.ones(n), np.full(n, 0.35)] * fr); bv = sup.b; p = cv.copy(); passo = m / 24
    pt = lambda q: (lambda tri, b, _: (bv.point(tri, b), bv.fn[tri]))(*bv.closest(q))
    p, nn = pt(p); nn = nn * np.where((nn * (o * 0.5 + up)).sum(1) < 0, -1, 1)[:, None]
    for _ in range(24):                                          # anda por cima da roupa, do pe da gola ate onde a aba termina
        d = nrmz(dr - nn * (dr * nn).sum(1)[:, None]); p, n2 = pt(p + d * passo[:, None]); n2 = n2 * np.where((n2 * nn).sum(1) < 0, -1, 1)[:, None]; nn = nrmz(nn * 0.6 + n2 * 0.4)
    E = pp.smooth_loop(p + nn * 0.0040, 2, closed=False); rows, outs = [], []
    for k in np.linspace(0, 1, 5):
        rows.append(cv - up * 0.003 * (1 - k) + (up + 0.10 * o) * (H * k)[:, None]); outs.append(-o)
    top = rows[-1]; rho = 0.0040
    for a in (0.7, 1.5, 2.3):
        rows.append(top + o * (rho * (1 - np.cos(a))) + up * (rho * np.sin(a))); outs.append(nrmz(up * np.sin(a) - o * np.cos(a)))
    T = rows[-1]; cor = nrmz(E - T)
    for u in np.linspace(0, 1, 9)[1:]:
        K = 0.5 * (T + E) + nrmz(o + nn + up * 0.3) * 0.0075; q = (1 - u) ** 2 * T + 2 * u * (1 - u) * K + u * u * E; a, b_ = pt(q); b_ = b_ * np.where((b_ * nn).sum(1) < 0, -1, 1)[:, None]; h = ((q - a) * b_).sum(1); q = q + b_ * np.maximum(0.0036 - h, 0)[:, None] * (np.linalg.norm(q - a, axis=1) < 0.02)[:, None]; rows.append(q); outs.append(nrmz(np.cross(cor, np.gradient(q, axis=0))))
    G, O = np.array(rows), np.array(outs); s = np.sign((O[8:] * (o + nn)).sum(2)); O[8:] *= np.where(s == 0, 1, s)[..., None]; dl = np.zeros(G.shape[:2]); dl[1:] = np.cumsum(np.linalg.norm(np.diff(G, axis=0), axis=2), axis=0); pc = pp.grid("gola", G, np.stack([np.tile(L, (len(G), 1)), dl], -1), O, "gola", two=True, dens=1.0); pc.N = nrmz(assar.smooth_v(O.reshape(-1, 3), pc.T, 1, len(pc.P))); pc.grade_ = G.shape[:2]; pc.edge = (len(G) - 1, dl, L, L[-1])
    ar.baixa(pc, [0, 4, 7, 11, len(G) - 1], [0, 2, 5, 8, 11, 14, 17, 20, 24, 27, 30, 33, 36, 39, 42, 44], dobra=False); return pc


# ---------------------------------------------------------------- cadeias da saia

class Cadeias:
    """ossos da saia: 0 = cintura (vai com o cinto); 1 + NS * k + j = trecho j da cadeia k. A cadeia k fica no azimute 2 pi k / NC (0 = frente)"""

    def __init__(s, nome, zc, P):
        """P: pontos da saia de fora (os dois lados), para medir o raio medio em cada direcao e altura"""
        s.y = np.array(NOS[nome]); s.zc = zc; az, r = np.arctan2(P[:, 0], P[:, 2] - zc), np.hypot(P[:, 0], P[:, 2] - zc); s.r = np.zeros((NC, NS + 1))
        for k in range(NC):
            d = np.abs(np.angle(np.exp(1j * (az - 2 * np.pi * k / NC))))
            for j, y in enumerate(s.y):
                e = np.abs(P[:, 1] - min(y, P[:, 1].max() - 0.004)); q = (d < 0.21) & (e < 0.016); s.r[k, j] = r[q].mean() if q.sum() > 3 else r[np.argsort(d + e * 8)[:12]].mean()
        s.r = 0.5 * (s.r + s.r[(-np.arange(NC)) % NC]); s.r[:, 2] = np.minimum(s.r[:, 2], s.r[:, 1] + (s.r[:, 3] - s.r[:, 1]) * (s.y[1] - s.y[2]) / (s.y[1] - s.y[3]) + 0.008)      # (a barra da sobressaia fica por fora da cadeia)
        s.ix = np.array([0] + [1 + NS * ((NC - k) % NC) + j for k in range(NC) for j in range(NS)])

    def pesos(s, P):                                             # (de uma cadeia para a outra o peso muda macio, senao a barra faz bico em cada uma)
        n = len(P); f = np.mod(np.arctan2(P[:, 0], P[:, 2] - s.zc), 2 * np.pi) / (2 * np.pi / NC); k0 = np.floor(f).astype(int) % NC; w = f - np.floor(f); w = 0.3 * w + 0.7 * w * w * (3 - 2 * w); j = np.clip(np.searchsorted(-s.y, -P[:, 1]) - 1, 0, NS - 1); W = np.zeros((n, 1 + NC * NS))
        i = np.arange(n); np.add.at(W, (i, 1 + NS * k0 + j), 1 - w); np.add.at(W, (i, 1 + NS * ((k0 + 1) % NC) + j), w); a = P[:, 1] > s.y[0] - 0.010; W[a] = 0; W[a, 0] = 1; return W

    def rigido(s, P, y=None):
        """a peca inteira num trecho so (bolsa, argolas)"""
        c = P.mean(0)
        return np.tile(s.pesos(np.array([[c[0], c[1] if y is None else y, c[2]]])), (len(P), 1))


# ---------------------------------------------------------------- pintura

def tecido_mat(base, seed, trama=1.0, extra=None, gasto=0.35, k_ao=0.95):
    """pano tingido: trama, manchas suaves, sombra das dobras; extra(c) -> (costuras, pespontos, cor do pesponto, funcao final)"""
    base = np.array(base, float)

    def f(c):
        u, v = c.uv[:, 0], c.uv[:, 1]; col = base * mt.linen(u, v, trama, seed)[:, None]; big = mt.fbm3(c.P, 0.16, seed + 3); med = mt.fbm3(c.P, 0.045, seed + 9)
        col = col * (1 + 0.045 * big[:, None] * np.array([1.0, 0.5, -0.4]) + 0.035 * med[:, None]); sh = mt.shade_factor(c, k_side=0.36, k_cur=1.30, k_ao=k_ao); seam, st, cst, fim = extra(c) if extra else (0.0, 0.0, base * 1.4, None)
        sh = sh * (1 - np.clip(seam, 0, 0.8)); out = mt.wear(col, c.cur, gasto) * sh[:, None]; out = mt.mix(out, np.clip(cst, 0, 255) * sh[:, None], np.clip(st, 0, 1) * np.ones(len(u)) * 0.72)
        return out if fim is None else fim(out, sh)
    return f


def saia_mat(cor, L, seed, barro=0.0, terra=(122, 108, 86), gomos=(0.30, 0.66), sombra=None):
    """saia: costura dos gomos, bainha com pesponto e a barra suja de terra. L: comprimento, ou funcao de t (barra curva)"""
    def extra(c):
        t, s = c.mu[:, 0], c.mu[:, 1]; d = (L(t) if callable(L) else L) - s; larg = np.hypot(c.uv[:, 0], c.uv[:, 1]); seam = 0.30 * mt.line(d - 0.0225, 0.0042); st = mt.stitches(d - 0.0180, t * 1.6, 0.0030, 0.011)
        for g in gomos:
            seam = np.maximum(seam, 0.24 * mt.line((t - g) * larg * 0.9, 0.0042))

        def fim(out, sh):
            if sombra is not None:
                out = out * sombra(c)[:, None]
            if barro <= 0:
                return out
            n = mt.noise2(t * 1.7, s, 0.105, 0.20, seed + 20) * 0.6 + mt.noise2(t * 1.7, s, 0.040, 0.055, seed + 21) * 0.4; alto = barro * (0.62 + 0.62 * n); m = sst(1.0, 0.0, d / np.maximum(alto, 0.012)) * (0.62 + 0.38 * mt.noise2(t * 1.7, s, 0.012, 0.016, seed + 22))
            return mt.mix(out, np.array(terra, float) * (0.40 + 0.60 * sh)[:, None], np.clip(m, 0, 1) * 0.66)
        return seam, st, np.array(cor) * 1.45, fim
    return tecido_mat(cor, seed, 1.05, extra, 0.45, 0.62)


def corpete_mat(cor, cor_camisa, nome, seed=11):
    """corpete: abertura da frente com a camisa aparecendo, ilhoses, pences ou recortes, vivo no decote e na cava"""
    ys = linhas_ilhos(nome); camisa = np.array(cor_camisa, float)

    def extra(c):
        x, y, z = np.abs(c.P[:, 0]), c.P[:, 1], c.P[:, 2]; f = z > -0.01; g = vao(y, nome); s = c.uv[:, 0] + c.uv[:, 1]; seam = np.zeros(len(x)); st = np.zeros(len(x)); d, sd = c.pc.borda(c.P)
        seam = np.maximum(seam, 0.40 * mt.line(d - 0.0078, 0.0036)); st = np.maximum(st, mt.stitches(d - 0.0118, sd, 0.0024, 0.0095) * 0.8)      # vivo do decote e da cava
        az = np.degrees(np.arctan2(x, z + 0.02))
        if nome == "azul":                                       # pences da cintura ate debaixo do busto
            for x0, x1, y1 in ((0.056, 0.068, 1.250), (0.098, 0.106, 1.215)):
                xs = np.interp(y, [1.11, y1], [x0, x1]); seam = np.maximum(seam, 0.30 * mt.line(x - xs, 0.0036) * f * sst(y1 + 0.01, y1 - 0.03, y))
        else:                                                    # recorte princesa ate a cava, com pesponto dos dois lados
            xs = np.interp(y, [1.10, 1.18, 1.26, 1.32, 1.37, 1.41], [0.050, 0.056, 0.074, 0.096, 0.116, 0.128]); seam = np.maximum(seam, 0.44 * mt.line(x - xs, 0.0040) * f); st = np.maximum(st, mt.stitches(np.abs(x - xs) - 0.0062, y, 0.0024, 0.0095) * f * 0.9)
        seam = np.maximum(seam, 0.36 * mt.line((az - 97) * 0.0022, 0.0040)); seam = np.maximum(seam, 0.34 * mt.line(x, 0.0040) * ~f); seam = np.maximum(seam, 0.30 * mt.line(x - np.interp(y, [1.10, 1.30, 1.44], [0.050, 0.070, 0.102]), 0.0038) * ~f)
        seam = np.maximum(seam, 0.42 * mt.line(x - g - 0.0030, 0.0040) * f); st = np.maximum(st, mt.stitches(x - g - 0.0200, y, 0.0026, 0.010) * f); seam = np.maximum(seam, 0.20 * mt.line(x - g - 0.0232, 0.0038) * f)

        def fim(out, sh):
            m = sst(g + 0.0010, g - 0.0014, x) * f; dentro = camisa * mt.linen(c.uv[:, 0], c.uv[:, 1], 1.2, seed + 30)[:, None] * (0.50 + 0.34 * sst(g, g * 0.25, x) + 0.05 * np.sin(y / 0.0105 * 2 * np.pi + 2 * np.sin(y * 90)))[:, None] * (0.5 + 0.5 * np.clip(c.ao, 0, 1))[:, None]
            out = mt.mix(out, dentro, m)
            for yy in ys:                                        # ilhoses: aro claro e o furo
                r = np.hypot(x - vao(yy, nome) - 0.0092, y - yy) + 9 * ~f; out = mt.mix(out, np.clip(np.array(cor) * 1.55 + 14, 0, 255) * (0.4 + 0.6 * sh)[:, None], sst(0.0062, 0.0050, r) * 0.65); out = mt.mix(out, np.array([22.0, 18, 18]), sst(0.0040, 0.0026, r))
            return out
        return seam, st, np.array(cor) * 1.60 + 8, fim
    return tecido_mat(cor, seed, 0.9, extra, 0.45)


def vao(y, nome):
    """meia largura da abertura da frente do corpete"""
    return np.interp(y, [1.11, 1.22, 1.36], [0.0060, 0.0085, 0.0112] if nome == "azul" else [0.0070, 0.0100, 0.0128])


def linhas_ilhos(nome):
    return np.linspace(1.342 if nome == "azul" else 1.334, 1.142, 8 if nome == "azul" else 9)


def avental_mat(cor, L, larg0, larg1, seed=41):
    """avental: bainha com pesponto escuro em volta e o bolso duplo"""
    cor = np.array(cor, float)

    def extra(c):
        x, y = np.abs(c.uv[:, 0]), -c.uv[:, 1]; w = 0.5 * (larg0 + (larg1 - larg0) * y / L); d = np.minimum(w - x, L - y); s = x + y; seam = 0.26 * mt.line(d - 0.0150, 0.0040); st = mt.stitches(d - 0.0112, s, 0.0032, 0.0135)
        bw, b0, b1 = 0.1120 - 0.005 * sst(0.275, 0.130, y), 0.128, 0.272; e = np.maximum(x - bw, np.maximum(b0 - y, y - b1)); seam = np.maximum(seam, 0.52 * mt.line(e, 0.0042)); seam = np.maximum(seam, 0.40 * sst(0.012, 0.0, y - b0) * (y > b0) * (x < bw) * 0.5)
        st = np.maximum(st, mt.stitches(e + 0.0072, s, 0.0030, 0.0135) * (e < 0) * (y > b0 + 0.004)); st = np.maximum(st, mt.stitches(x, y, 0.0032, 0.0135) * (y > b0) * (y < b1)); seam = np.maximum(seam, 0.30 * mt.line(y - b0 - 0.0135, 0.0036) * (x < bw))
        fr = mt.noise2(c.uv[:, 0], y, 0.0095, 0.10, seed + 2) * np.exp(-y / 0.045)

        def fim(out, sh):
            m = mt.fbm3(c.P, 0.075, seed + 5); return out * (1 + 0.16 * fr)[:, None] * (1 - 0.10 * sst(0.1, 0.6, m))[:, None] * np.where((e < 0)[:, None], 1.035, 1.0)
        return seam, st, cor * np.array([0.52, 0.46, 0.40]), fim
    return tecido_mat(cor, seed, 1.25, extra, 0.30)


def punho_mat(cor, seed=53):
    """punho da manga bufante: faixa de linho com pesponto e um botao"""
    cor = np.array(cor, float)

    def extra(c):
        s, v = c.uv[:, 0], c.uv[:, 1]; v0, v1 = c.pc.faixa; d = np.minimum(v - v0, v1 - v); seam = 0.25 * mt.line(d - 0.0072, 0.0034); st = mt.stitches(d - 0.0046, s, 0.0024, 0.0095); seam = np.maximum(seam, 0.48 * mt.line(s - c.pc.fecho - 0.011, 0.0034))
        r = np.hypot(s - c.pc.fecho, v - 0.5 * (v0 + v1))

        def fim(out, sh):
            out = out * (1 - 0.40 * sst(0.0092, 0.0058, r))[:, None]; return mt.mix(out, np.array([104.0, 80, 56]) * (0.75 + 0.4 * sst(0.0058, 0.0, np.hypot(s - c.pc.fecho + 0.0016, v - 0.5 * (v0 + v1) - 0.0016)))[:, None], sst(0.0060, 0.0048, r))
        return seam, st, cor * 1.4, fim
    return tecido_mat(cor, seed, 1.0, extra)


def tranca_mat(cor):
    """couro trancado: tres tiras que se cruzam"""
    cor = np.array(cor, float)

    def f(c):
        s, a = c.uv[:, 0], c.uv[:, 1]; a0, a1 = c.pc.a0, c.pc.a1; q = np.clip((a - a0) / (a1 - a0), 0, 1) * 2 - 1; p = 0.040; z = np.abs(q); ph = s / p + 0.5 * (q < 0) - 0.42 * z; u = np.mod(ph, 1.0); g = np.sin(np.pi * u); luz = 0.42 + 0.72 * g ** 0.7 + 0.10 * np.sin(2 * np.pi * u)
        corte = np.minimum(sst(0.0, 0.14, u), sst(1.0, 0.86, u)) * (1 - 0.45 * mt.line(q, 0.10, 0.05)); sh = (0.50 + 0.50 * np.clip(c.ao, 0, 1)) * (0.85 + 0.15 * c.sky); fio = 1 + 0.10 * np.sin(ph * 40 + z * 9)
        return cor * (mt.leather(c.P, 0.6, 61) * luz * (0.42 + 0.58 * corte) * sh * fio * (1 - 0.30 * sst(0.80, 1.0, z)))[:, None] * 1.18
    return f


def camisa_mat(cfg, sh, franzido):
    """o peito da camisa de linho (o que aparece no decote), com o franzido em volta do pescoco"""
    base = mt.shirt_mat(cfg); x = pp.merge_seams(sh["cl"].x, sh["cl"].S); kd = cKDTree(pp.neck_curve(sh, x)); f0, z0 = (0.34, 0.030) if franzido else (0.20, 0.050)

    def f(c):
        out = base(c); d, _ = kd.query(c.P); a = np.arctan2(c.P[:, 0], c.P[:, 2] + 0.03); fr = mt.noise2(a * 0.085, d, 0.0085, 0.080, 71); out = out * (1 + f0 * np.clip(fr * 1.3, -0.9, 0.9) * np.exp(-np.maximum(d - 0.006, 0) / z0))[:, None]
        dd = no_decote(c.P, c.pc.nome); return out * (1 - 0.34 * sst(0.012, -0.004, dd))[:, None]      # sombra debaixo do corpete
    return f


def manga_mat(cor, nome, trama=1.0, seed=80):
    """manga de linho: sombra das rugas, costura de baixo do braco e a barra (azul) ou o franzido (campo)"""
    cor = np.array(cor, float)

    def extra(c):
        u, v = c.uv[:, 0], -c.uv[:, 1]; q = c.pc; V1 = q.V1; seam = 0.22 * mt.line(np.abs(np.mod(u - q.u0 + q.volta / 2, q.volta) - q.volta / 2), 0.0050); st = np.zeros(len(u))
        if nome == "azul":
            d = V1 - v; seam = np.maximum(seam, 0.34 * mt.line(d - 0.0150, 0.0050)); st = mt.stitches(d - 0.0110, u, 0.0028, 0.0100)

        def fim(out, sh):
            dd = np.where(c.P[:, 1] > 1.335, na_cava(c.P), 1.0); out = out * (1 - 0.30 * sst(0.014, -0.004, dd) * (v < 0.10) * sst(1.350, 1.395, c.P[:, 1]))[:, None]
            if nome == "campo":
                fr = mt.noise2(u, v, 0.0085, 0.11, seed + 1); k = np.exp(-np.maximum(dd, 0) / 0.045) * (v < 0.16) + np.exp(-np.maximum(V1 - v, 0) / 0.050); out = out * (1 + 0.26 * np.clip(fr * 1.3, -0.9, 0.9) * np.clip(k, 0, 1))[:, None]
            return out
        return seam, st, cor * (0.80 if nome == "azul" else 1.25), fim
    return tecido_mat(cor, seed, trama, extra, 0.12, 0.50)


def vivo_mat(cor, seed=90):
    cor = np.array(cor, float)

    def extra(c):
        s, v = c.uv[:, 0], c.uv[:, 1]; w = c.pc.larg; st = mt.stitches(v - w[1] * 0.75, s, 0.0026, 0.0095) * 0.85

        def fim(out, sh):
            return out * (0.90 + 0.22 * np.exp(-((v - w[2]) / 0.0022) ** 2) - 0.40 * sst(w[3], w[4], v))[:, None]
        return np.zeros(len(s)), st, cor * 1.60 + 8, fim
    return tecido_mat(cor, seed, 0.8, extra, 0.45)


def meia_cor(P, cor, seed=5):
    return np.array(cor, float) * (0.92 + 0.10 * mt.noise3(P, 0.05, seed))[:, None]


# ---------------------------------------------------------------- saias em grade

def escolhe(G, n, eixo=1, fixos=()):
    """n linhas ou colunas da grade fina que melhor repetem a forma dela: vai pondo a que esta mais longe da reta entre as vizinhas"""
    H = np.moveaxis(G, eixo, 0); m = len(H); q = sorted(set([0, m - 1]) | set(fixos)); x = np.arange(m)
    while len(q) < n:
        k = np.clip(np.searchsorted(q, x, side="right") - 1, 0, len(q) - 2); a, b = np.array(q)[k], np.array(q)[k + 1]; w = ((x - a) / (b - a)).reshape(-1, *[1] * (H.ndim - 1)); e = (np.linalg.norm(H - H[a] * (1 - w) - H[b] * w, axis=2) ** 2).mean(1); e[q] = 0; q = sorted(q + [int(np.argmax(e))])
    return q


def nas_cadeias(G, zc, l0=4, mais=()):
    """colunas da grade que ficam mais perto do azimute de cada cadeia: com um vertice ali em todas as camadas, elas dobram nos mesmos lugares e
    uma nao fura a outra quando as pernas empurram o pano"""
    a = np.arctan2(G[l0:, :, 0], G[l0:, :, 2] - zc); out = []
    for v in list(2 * np.pi * np.arange(1, NC // 2) / NC) + list(mais):
        e = np.abs(a - v).mean(0); j = int(np.argmin(e))
        if e[j] < 0.10 and 0 < j < G.shape[1] - 1:
            out.append(j)
    return out


def polar(q, zc, t):
    """azimute (0 = frente, pi = costas) e raio de cada ponto da meia saia; a prega funda do meio pode passar do eixo, e ai conta como a ponta, no fundo"""
    a, r = np.arctan2(q[..., 0], q[..., 2] - zc), np.hypot(q[..., 0], q[..., 2] - zc); f, k = (t < 0.15) & (np.abs(a) > 1.6), (t > 0.85) & (np.abs(a) < 1.6); return np.where(f, 0.0, np.where(k, np.pi, a)), np.where(f | k, 0.0, r)


def saia_grade(c, nome, r, barra, topo, larg, ncol, alturas, molda=None, dens=0.6, nc=193, folga=0.007, passo=0.019, mais=()):
    """metade da saia simulada (r) numa grade regular: colunas no fio do pano, da linha topo(t) ate a barra(t). Na malha do jogo ficam ncol colunas e
    uma linha em cada altura pedida (as das juntas das cadeias, iguais em todas as camadas). molda(G, S, T) -> muda a forma antes"""
    b = geo.BVH(np.c_[r["t"], r["s"] / r["L"], np.zeros(len(r["t"]))], r["T"])

    def ponto(t, s):
        tri, w, _ = b.closest(np.c_[t.ravel(), s.ravel() / r["L"], np.zeros(t.size)]); return (r["x"][r["T"][tri]] * w[:, :, None]).sum(1).reshape(*t.shape, 3)
    t = np.linspace(0, 1, nc); s0, s1 = topo(t) * np.ones(nc), barra(t) * np.ones(nc); so = np.linspace(0, r["L"], 60); ys = ponto(*np.meshgrid(np.linspace(0, 1, 40), so))[..., 1].mean(1); lev = [float(np.interp(-y, -ys, so)) for y in alturas]
    for _ in range(2):                                           # dentro das pregas a barra nao fica pendurada mais baixo que por fora
        q = ponto(t, s1); az = polar(q, c.zc, t)[0]; y = np.array([q[np.abs(az - a) < 0.16, 1].max() for a in az]); y = filtra_aberta(y[np.argsort(az)][:, None], 5.0, 0)[np.argsort(np.argsort(az)), 0]; s1 = s1 - np.maximum(y - folga - q[:, 1], 0)
    nv = len(lev) + 1; mar = 0.6 / nv * (s1 - s0); lim = [s0] + [np.clip(v, s0 + mar * (i + 1), s1 - mar * (nv - 1 - i)) for i, v in enumerate(lev)] + [s1]; S, linhas = [s0], [0]
    for a, b_ in zip(lim, lim[1:]):
        m = max(4, int(round((b_ - a).mean() / passo))); S += [a + (b_ - a) * k / m for k in range(1, m + 1)]; linhas.append(linhas[-1] + m)
    S = np.array(S); nl = len(S); T = np.tile(t, (nl, 1)); G = ponto(T, S)
    if molda:
        G, S, T = molda(G, S, T)
    G[:, -1, 0] = 0
    if np.abs(G[:, 0, 0]).max() < 0.02:
        G[:, 0, 0] = 0
    fo = G - [0, 0, c.zc]; fo[..., 1] = 0; q = pp.grid(nome, G, np.stack([T * larg, -S], -1), fo, nome, mu=np.stack([T, S], -1), dens=dens, two=True); q.N = geo.vnormals(q.P, q.T); F = fo.reshape(-1, 3); e = q.T; fn = np.cross(q.P[e[:, 1]] - q.P[e[:, 0]], q.P[e[:, 2]] - q.P[e[:, 0]])
    q.grade_ = (nl, nc); s_ = np.sign((q.N * F).sum(1).reshape(nl, nc).sum(0)); lado = np.sign((q.N * F).sum()); q.N = q.N * lado; q.T, q.A = malha_grade(nl, nc, q.N, G); q.linhas_, q.colunas_ = linhas, escolhe(G[4:], ncol, 1, nas_cadeias(G, c.zc, 4, mais)); ar.baixa(q, q.linhas_, q.colunas_, dobra=False); T_, A_ = q.baixa; q.baixa = lado_certo(q, T_, A_); q.Pb = q.P.copy(); return q


def monotono(a):
    """azimute das colunas sem as voltas das pregas"""
    return filtra_aberta(np.maximum.accumulate(filtra_aberta(a, 1.5, 6.0), 1), 0, 2.0)


def costas_lisas(a, q, S, fora):
    """no meio das costas, onde as duas metades se encontram, o pano vai liso, com um vale raso (a prega funda dali parecia um rasgo): as colunas
    se repartem por igual ate a costura. a, q: azimute e raio; fora(a, largura, alisa): contorno. -> a, q e o peso do trecho liso"""
    liso = monotono(a); m = a.shape[1] - 1; j = np.arange(m + 1); B = 2.40; g = filtra_aberta(np.array([[np.interp(B, v, j)] for v in liso]), 3.0, 0)[:, 0]
    e = np.clip((j - g[:, None]) / (m - g[:, None]), 0, 1); reto = filtra_aberta(np.where(e > 0, B + (np.pi - B) * e, liso), 1.0, 5.0); w = sst(16, 7, m - j); reto = reto * (1 - w) + (B + (np.pi - B) * e) * w; k = sst(0.02, 0.10, S) * sst(B - 0.35, B, liso); a = a * (1 - k) + reto * k
    y = k; k = k * sst(B + 0.20, B + 0.58, a); return a, q * (1 - k) + (fora(a, 0.10, 0.10) - 0.004 - 0.016 * np.exp(-((np.pi - a) / 0.13) ** 2)) * k, y


def rasa(c, r, fundo=0.045, frente=False):
    """molda de saia_grade: o fundo das pregas nao passa de fundo (m) para dentro do contorno, senao as pernas furam ele.
    frente: o meio da frente tambem vai liso"""
    f = raio_fora(np.vstack([r["x"], r["x"] * [-1, 1, 1]]), np.vstack([r["T"], r["T"][:, [0, 2, 1]] + len(r["x"])]), c.zc)

    def molda(G, S, T):
        a, q = polar(G, c.zc, T); fora = lambda a, l0, l1: contorno(f, np.pi - np.abs(np.pi - np.clip(a, 0, np.pi)), G[..., 1], l0, l1)
        q = q + (np.maximum(q, fora(a, 0.13, 0.10) - fundo) - q) * sst(0.03, 0.16, S); a, q, k = costas_lisas(a, q, S, fora)
        if frente:
            b, q, w = costas_lisas(np.pi - a[:, ::-1], q[:, ::-1], S[:, ::-1], lambda a, l0, l1: fora(np.pi - a, l0, l1)); a, q, k = np.pi - b[:, ::-1], q[:, ::-1], np.maximum(k, w[:, ::-1])
        y = G[..., 1] * (1 - k) + np.median(G[..., 1], 1, keepdims=True) * k; return np.stack([np.sin(a) * q, y, c.zc + np.cos(a) * q], -1), S, T
    return molda


def malha_grade(nl, nc, N, G):
    """triangulos da grade, todos virados para o mesmo lado (numa prega que dobra, a normal vai junto com o pano)"""
    i = np.arange(nl * nc).reshape(nl, nc); a, b, d, e = i[:-1, :-1].ravel(), i[:-1, 1:].ravel(), i[1:, 1:].ravel(), i[1:, :-1].ravel(); T = np.vstack([np.c_[a, e, b], np.c_[b, e, d]]); P = G.reshape(-1, 3); fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    if (fn * N[T].mean(1)).sum() < 0:
        T = T[:, [0, 2, 1]]
    return T, T.copy()


def lado_certo(q, T, A):
    """os triangulos da malha do jogo com a mesma orientacao da grade fina (o pano e um so, mesmo onde ele dobra)"""
    nc = q.grade_[1]; l, k = T // nc, T % nc; area = (k[:, 1] - k[:, 0]) * (l[:, 2] - l[:, 0]) - (k[:, 2] - k[:, 0]) * (l[:, 1] - l[:, 0]); r = q.T[0]; l, k = r // nc, r % nc; s = np.sign((k[1] - k[0]) * (l[2] - l[0]) - (k[2] - k[0]) * (l[1] - l[0])); v = np.sign(area) != s; T, A = T.copy(), A.copy(); T[v] = T[v][:, [0, 2, 1]]; A[v] = A[v][:, [0, 2, 1]]; return T, A


# ---------------------------------------------------------------- camadas da saia de camponesa

BABADO = 0.72                                                    # azimute (rad) onde o drapeado da frente esta preso, embaixo dos cantos do avental


def barra_cima(t):
    """comprimento da sobressaia (m) em cada direcao: desce devagar ate o meio da frente, onde o pano faz a barriga do drapeado; mais curta dos lados"""
    return PchipInterpolator([-0.25, 0, 0.25, 0.45, 0.60, 0.73, 0.86, 1.12, 1.28, 1.42, 1.60, 1.95, 2.45, 2.85, np.pi], [0.778, 0.785, 0.778, 0.760, 0.737, 0.715, 0.704, 0.696, 0.665, 0.617, 0.568, 0.574, 0.628, 0.658, 0.668])(np.pi * np.asarray(t))


def fase_drape(A, S):
    """dobras em U da frente: linhas que saem dos dois pontos presos (azimute BABADO, embaixo do avental) e caem no meio, cada vez mais largas para
    baixo. -> x (0 = meio, 1 = ponto preso), folga ate os pontos presos, queda da linha (m) e a fase da dobra (0 e 1 = vales)"""
    x = np.clip(np.abs(A) / BABADO, 0, 1); g = 1 - x ** 2.5; d = np.clip((S - 0.355) / np.maximum(g, 0.03), 0, 3); n = (-0.058 + np.sqrt(0.058 ** 2 + 0.034 * d)) / 0.017; return x, g, d, n - np.floor(n)


def drapeado(A, S):
    """quanto o pano sai do contorno (m)"""
    x, g, d, p = fase_drape(A, S); fim = barra_cima(A / np.pi) - S; r = 0.0150 * (0.5 - 0.5 * np.cos(2 * np.pi * p) - 0.40) * g ** 0.6 * (1 - 0.45 * np.clip(d / 0.42, 0, 1)) * sst(0.37, 0.44, S) * (0.35 + 0.65 * sst(0.0, 0.075, fim)) + 0.012 * np.cos(x * np.pi / 2) * sst(0.40, 0.76, S)
    return r + sst(0.40, 0.56, S) * (0.0075 * np.exp(-((A - BABADO) / 0.050) ** 2) - 0.0085 * np.exp(-((A - BABADO - 0.115) / 0.050) ** 2))      # o rolo da beirada e o vale ao lado dele


def sombra_drape(zc):
    """luz e sombra das dobras do drapeado, para a pintura da sobressaia"""
    def f(c):
        A = np.abs(np.arctan2(c.P[:, 0], c.P[:, 2] - zc)); S = (CINTO - 0.002 - c.P[:, 1]) / 0.985; x, g, d, p = fase_drape(A, S); fim = barra_cima(A / np.pi) - S; k = g ** 0.35 * sst(0.38, 0.45, S) * (1 - 0.62 * np.clip(d / 0.42, 0, 1)) * sst(0.0, 0.05, fim) * (x < 1)
        s = 1 - 0.54 * k * np.exp(-(np.minimum(p, 1 - p) / 0.16) ** 2) + 0.17 * k * np.exp(-((p - 0.42) / 0.22) ** 2) - 0.26 * np.exp(-(x / 0.42) ** 2) * np.exp(-((S - 0.485) / 0.045) ** 2); s = np.maximum(s, 0.50); b = sst(0.42, 0.60, S); return s * (1 - 0.30 * b * np.exp(-((A - BABADO - 0.085) / 0.040) ** 2) + 0.07 * b * np.exp(-((A - BABADO + 0.010) / 0.050) ** 2))
    return f


def camadas(c):
    """-> as duas saias em grade: a de cima, com o drapeado na frente, e a de baixo"""
    r1 = saia_sim(c, "campo_cima", 0.88, 0.62, 2.41, 12, 0.425, 2, bend=(8e-6, 2e-6)); L2 = CINTO - 0.002 - NOS["campo"][-1] + 0.008; r2 = saia_sim(c, "campo_baixo", L2, 0.60, 1.75, 12, 0.36, 5, bend=(6e-6, 1.5e-6))
    espelho = lambda x, T: (np.vstack([x, x * [-1, 1, 1]]), np.vstack([T, T[:, [0, 2, 1]] + len(x)])); fr = raio_fora(*espelho(r1["x"], r1["T"]), c.zc)

    def abre(G, S, T):                                           # mais rodada dos lados; na frente, lisa, com as dobras do drapeado
        a, r = polar(G, c.zc, T); fora = lambda a, l0, l1: contorno(fr, np.pi - np.abs(np.pi - np.clip(a, 0, np.pi)), G[..., 1], l0, l1)
        liso = monotono(a); m = a.shape[1] - 1; j = np.arange(m + 1); B = 1.00; g = filtra_aberta(np.array([[np.interp(B, v, j)] for v in liso]), 3.0, 0)[:, 0]      # na frente as colunas se repartem por igual
        e = np.clip(j / g[:, None], 0, 1); reto = filtra_aberta(np.where(e < 1, B * e, liso), 1.0, 5.0); w = sst(16, 7, j); reto = reto * (1 - w) + B * e * w; q = sst(B + 0.35, B, liso); liso = liso * (1 - q) + reto * q
        k = sst(0.92, 1.35, liso); S = S * k + filtra_aberta(S, 0, 12.0) * (1 - k); e = (barra_cima(liso[-1] / np.pi) - S[-1]) * np.clip((S - 0.30) / (S[-1] - 0.30), 0, 1); S = S + e; w = sst(0.04, 0.12, S) * (1 - k); G = G.copy(); G[..., 1] = (G[..., 1] - 0.985 * e) * (1 - w) + (CINTO - 0.002 - 0.985 * S) * w      # e a barra segue o desenho
        a, r = liso * (1 - k) + a * k, (fora(liso, 0.12, 0.16) + 0.003 + drapeado(liso, S)) * (1 - k) + r * k
        r = r + (np.maximum(r, fora(a, 0.13, 0.10) - 0.045) - r) * sst(0.03, 0.16, S); a, r, _ = costas_lisas(a, r, S, fora)
        r = r * (1 + 0.10 * sst(0.12, 0.55, S) * (0.35 + 0.65 * np.sin(np.clip(a, 0, np.pi)) ** 2)); return np.stack([np.sin(a) * r, G[..., 1], c.zc + np.cos(a) * r], -1), S + barra_cima(T) - barra_cima(liso / np.pi), T
    cima = saia_grade(c, "saia", r1, barra_cima, lambda t: 0.0 * t, 1.10, 31, (1.050, NOS["campo"][1], NOS["campo"][2], NOS["campo"][3]), abre, dens=0.66, passo=0.010, mais=(0.13, 0.26, 0.52, 0.66, 0.90)); T, A = cima.baixa; az = np.abs(np.arctan2(cima.P[:, 0], cima.P[:, 2] - c.zc)); k = ((cima.P[:, 1] > 0.73) & (az < 0.62))[T].all(1); cima.baixa = T[~k], A[~k]      # o que o avental cobre sempre nao vai para o jogo
    sob = saia_grade(c, "saia2", r2, lambda t: r2["L"] + 0 * t, lambda t: barra_cima(t) - np.interp(np.pi * t, [0, 0.9, 1.3], [0.12, 0.12, 0.075]), 0.90, 25, (0.565, NOS["campo"][3]), rasa(c, r2, 0.040, True), dens=0.58); return cima, sob


def contorno(f, AZ, Y, larg, liso):
    """raio de fora alisado: em cada altura, o maior num raio de larg (rad), suavizado; f: raio_fora"""
    from scipy.ndimage import gaussian_filter1d as g1, maximum_filter1d as mx
    a = np.linspace(-np.pi - 0.6, np.pi + 0.6, 301); h = a[1] - a[0]; out = np.zeros(AZ.shape)
    R = np.array([f(a, np.full(len(a), y)) for y in Y.mean(1)])
    for i, r in enumerate(R):
        k = ~np.isnan(r); r = np.interp(a, a[k], r[k]); R[i] = np.maximum(r, r[::-1])
    R = g1(g1(mx(R, int(2 * larg / h) + 1, axis=1, mode="nearest"), liso / h, axis=1, mode="nearest"), 1.2, axis=0, mode="nearest")
    for i in range(len(AZ)):
        out[i] = np.interp(AZ[i], a, R[i])
    return out


def avental(c, por_baixo, L, larg0, larg1, nl=65, nc=17):
    """metade do avental em grade: pano liso, preso no cinto, caindo por cima das saias (por_baixo: P, T)"""
    f = raio_fora(*por_baixo, c.zc); a = np.linspace(0, 1.5, 61); s = np.linspace(0, L, nl); y = CINTO - 0.002 - s * 0.975; A = np.tile(a, (nl, 1)); R = contorno(f, A, np.tile(y[:, None], (1, 61)), 0.13, 0.13); R = np.maximum.accumulate(R, 0) + np.interp(s, [0, 0.02, 0.07], [0.0018, 0.0025, 0.0075])[:, None]; G = np.zeros((nl, nc, 3)); T = np.linspace(0, 1, nc)
    for i in range(nl):
        w = 0.5 * (larg0 + (larg1 - larg0) * s[i] / L); r = R[i]; x = np.c_[np.sin(a) * r, np.cos(a) * r]; d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(x, axis=0), axis=1))]; ai = np.interp(T * w, d, a); ri = np.interp(ai, a, r) + 0.0042 * np.cos(2 * np.pi * (T * w / 0.047 + 0.5 * np.sin(T * 5))) * np.exp(-s[i] / 0.13) * float(sst(0.012, 0.055, s[i])); G[i] = np.c_[np.sin(ai) * ri, np.full(nc, y[i]), c.zc + np.cos(ai) * ri]
    G[:, 0, 0] = 0; t_, s_ = np.meshgrid(T, s); w = 0.5 * (larg0 + (larg1 - larg0) * s_ / L); fo = G - [0, 0, c.zc]; fo[..., 1] = 0; q = pp.grid("avental", G, np.stack([t_ * w, -s_], -1), fo, "avental", dens=0.95, two=True); N = geo.vnormals(q.P, q.T); q.N = N * np.where((N * fo.reshape(-1, 3)).sum(1) < 0, -1, 1)[:, None]; q.grade_ = (nl, nc)
    q.linhas_, q.colunas_ = [0] + [int(np.argmin(np.abs(y - v))) for v in (1.050, 0.975, 0.900, 0.790, 0.680)] + [nl - 1], sorted({0, 3, nc - 1} | set(nas_cadeias(G, c.zc, 24))); ar.baixa(q, q.linhas_, q.colunas_, dobra=False); q.Pb = q.P.copy(); return q


def raio_fora(P, T, zc, dentro=False):
    """funcao (azimute, y) -> raio da superficie, visto de fora (ou de dentro); nan onde nao tem"""
    b = geo.BVH(P, T)

    def f(az, y):
        d = np.c_[np.sin(az), 0 * az, np.cos(az)]; o = np.array([0, 0, zc]) + np.c_[0 * az, y, 0 * az]
        if dentro:
            tri, t, _ = b.rays(o, d, 0.0, 0.8); return np.where(tri >= 0, t, np.nan)
        o = o + d * 0.8; tri, t, _ = b.rays(o, -d, 0.0, 0.8); return np.where(tri >= 0, 0.8 - t, np.nan)
    return f


def so_grandes(q, frac=0.05):
    """joga fora os pedacos soltos pequenos que um corte deixou"""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    e = np.vstack([q.T[:, [0, 1]], q.T[:, [1, 2]]]); n = len(q.P); _, lab = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(n, n)), directed=False); l = lab[q.T[:, 0]]; k = np.bincount(l)[l] > frac * len(l); q.T, q.A, q.isl = q.T[k], q.A[k], q.isl[k]
    u = np.unique(q.T); rm = np.zeros(n, int); rm[u] = np.arange(len(u)); q.P, q.N, q.T = q.P[u], q.N[u], rm[q.T]; return q


def separa(P, T, outra, zc, gap, fino=False, it=12):
    """empurra os vertices da malha (P, T) para fora de outra (P, T) que fica por dentro dela, com folga gap: confere pontos espalhados nas faces das duas"""
    P = P.copy(); n = len(P); m = 1 if fino else 6; q = np.array([(i, j, m - i - j) for i in range(m + 1) for j in range(m + 1 - i)]) / m; f = raio_fora(*outra, zc); po = np.einsum("sk,tkc->tsc", q, outra[0][outra[1]]).reshape(-1, 3); cil = lambda x: (np.arctan2(x[:, 0], x[:, 2] - zc), np.hypot(x[:, 0], x[:, 2] - zc)); ao, ro = cil(po); d = np.c_[np.sin(ao), 0 * ao, np.cos(ao)]; o = np.c_[0 * ao, po[:, 1], 0 * ao + zc]
    for _ in range(it):
        mv = np.zeros(n); x = np.einsum("sk,tkc->tsc", q, P[T]); s = x.shape; x = x.reshape(-1, 3); az, r = cil(x); R = f(az, x[:, 1]); fa = np.where(np.isnan(R), 0, np.maximum(gap - r + np.nan_to_num(R), 0)).reshape(s[:2])
        for k in range(3):
            np.maximum.at(mv, T[:, k], (fa * np.minimum(q[None, :, k] * 1.6, 1.0)).max(1))
        b = geo.BVH(P, T); tri, dist, uv = b.rays(o, d, 0.0, 0.8); k = np.nonzero(tri >= 0)[0]; fb = np.maximum(gap - dist[k] + ro[k], 0); fb = np.where(fb > 0.10, 0, fb); w = np.c_[1 - uv[k, 0] - uv[k, 1], uv[k, 0], uv[k, 1]]
        for i in range(3):
            np.maximum.at(mv, T[tri[k]][:, i], fb * np.minimum(w[:, i] * 1.6, 1.0))
        if mv.max() < 2e-4:
            break
        if fino:                                                 # sem degraus na malha que vai para a pintura
            mv = np.maximum(mv, assar.smooth_v(mv, T, 14, n) * 1.25)
        c_ = P - [0, 0, zc]; r = np.maximum(np.hypot(c_[:, 0], c_[:, 2]), 1e-6); P[:, 0] += mv * c_[:, 0] / r; P[:, 2] += mv * c_[:, 2] / r
    return P, float(mv.max())


# ---------------------------------------------------------------- pecas pequenas

def cruza(A, nA, C, nC, cor, rad=0.0023, alto=0.0034):
    """cadarco cruzado entre duas fileiras de ilhoses"""
    out = []
    for k in range(len(A) - 1):
        for a, na, b, nb, z in ((A[k], nA[k], C[k + 1], nC[k + 1], 0.0), (C[k], nC[k], A[k + 1], nA[k + 1], 0.0016)):
            out.append(pp.tube("c", np.array([a + na * (alto + z), b + nb * (alto + z)]), rad, cor, nrm0=nrmz((na + nb)[None])[0]))
    return out


def pendura(surf, x, y0, y1, n, off, z0=0.6):
    """pontos caindo na frente, encostados no que esta atras: x(k) com k de 0 a 1"""
    k = np.linspace(0, 1, n); P = np.c_[[x(a) for a in k], y0 + (y1 - y0) * k, np.full(n, z0)]; h, p, _ = surf.cast(P, (0, 0, -1.0), 1.2); z = np.where(h, p[:, 2], np.nan); z = np.interp(k, k[~np.isnan(z)], z[~np.isnan(z)]); q = np.maximum.accumulate(z - 0.02 * k * n / 12) + 0.02 * k * n / 12; P[:, 2] = np.maximum(z, q - 0.004) + off; return P


def cordao(P, rad, cor):
    return pp.tube("c", P, rad, cor, nrm0=(0, 0, 1.0))


def argola(nome, o, X, Y, Z, raio, r, cor, n=7):
    """argola de metal: n lados, 3 faces"""
    a = np.arange(n) / n * 2 * np.pi; d = np.outer(np.cos(a), X) + np.outer(np.sin(a), Y); prof = ((-1.0, 0.0), (0.0, 1.0), (1.0, 0.0)); G = np.array([o + d * (raio + r * p) + np.asarray(Z) * (r * h) for p, h in prof]); O = np.array([nrmz(d * p + np.asarray(Z) * (h + 0.25)) for p, h in prof])
    g = pp.grid(nome, G, np.zeros((3, n + 1, 2)), O, "metal", closed=True); g.uv = g.mu = None; g.A = g.T.copy(); g.islands = []; g.isl = np.zeros(len(g.T), int); g.flags = 32; g.N = O.reshape(-1, 3); g.col = np.tile(np.asarray(cor, float), (len(g.P), 1)); return g


def bota(c, alto=0.302):
    """bota de couro mole: o pe (do pacote), com a costura curva, e por dentro dele o cano em grade, enrugado no tornozelo -> (pe, cano)"""
    B = c.B; pe = pp.boots_piece(B, "f", "baixa"); fica = [i for i, n in enumerate(pe.islands) if n == "pe" or n.startswith("sola")]; k = np.isin(pe.isl, fica); pe.T, pe.A, pe.isl = pe.T[k], pe.A[k], pe.isl[k]; P0, W0 = pe.P.copy(), pe.W.copy(); u = np.unique(pe.T); ip = pe.islands.index("pe")
    pp.cut_piece(pe, lambda x, mu, lab: np.where(lab == ip, x[:, 1] - (0.098 + 0.034 * sst(-0.075, -0.012, x[:, 2])), -1.0)); pe.W = bc.near_w(pe.P, P0[u], W0[u], 4, 4); pe.side = np.sign(pe.P[pe.T][:, :, 0].mean(1)).astype(int); pe.name = pe.mat = "botas"
    T = B.torso; q = c.P[T]; perna = T[(q[:, :, 0].min(1) > 0) & (q[:, :, 1].max(1) < 0.50)]; ys = np.linspace(0.070, alto, 30); an = np.arange(40) / 40 * 2 * np.pi - np.pi; Rs = [Ring(c.P, perna, (0.115, max(y, 0.088), -0.055), (0, 1, 0), rmax=0.13, pad=0.0) for y in ys]; C = np.array([[R.c[0], y, R.c[2]] for R, y in zip(Rs, ys)]); C = pp.smooth_loop(C, 5, closed=False); r = pp.smooth_loop(np.array([R.rad(an) for R in Rs]), 4, closed=False)
    TH, Y = np.meshgrid(an, ys); r = r * 0.75 + 0.25 * r.mean(1, keepdims=True) + np.interp(Y, [0.07, 0.10, 0.16, 0.24, alto], [0.009, 0.011, 0.014, 0.014, 0.0135]); env = sst(0.088, 0.115, Y) * sst(alto - 0.010, alto - 0.075, Y); w1 = np.sin(Y / 0.047 * 2 * np.pi + 1.4 * np.sin(TH + 0.5) + 0.8 * np.sin(2 * TH + 1.0)); w2 = np.sin(Y / 0.029 * 2 * np.pi + 2.0 * np.sin(TH - 1.0)); r = r + env * (0.0050 * np.sign(w1) * np.abs(w1) ** 0.8 * (0.6 + 0.4 * np.cos(TH * 1.0 + 0.8)) + 0.0014 * w2)
    d = np.stack([np.cos(TH) * Rs[0].u[i] + np.sin(TH) * Rs[0].v[i] for i in range(3)], -1); G = C[:, None] + d * r[..., None]; f = geo.BVH(pe.P, pe.T[(pe.side > 0) & (pe.isl == ip)]); o = C[:, None] + d * 0.16; tri, t_, _ = f.rays(o.reshape(-1, 3), -d.reshape(-1, 3), 0.0, 0.16); rp = np.where(tri >= 0, 0.16 - t_, 9.0).reshape(r.shape); z_ = (C[:, None] + d * r[..., None])[..., 2]; yb = 0.098 + 0.034 * sst(-0.075, -0.012, z_[6]); rb_ = np.array([np.interp(yb[k] - 0.006, ys, np.where(rp[:, k] > 1, np.nan, rp[:, k])) if np.isfinite(np.interp(yb[k] - 0.006, ys, np.where(rp[:, k] > 1, np.nan, rp[:, k]))) else 0.05 for k in range(40)]); rb_ = filtra(rb_[None], 0, 1.0)[0]; r = np.minimum(r, np.where(Y < yb, np.minimum(rp, rb_) - 0.0040, rb_ - 0.0040 + (Y - yb) * 0.75))
    G = C[:, None] + d * r[..., None]; G = np.concatenate([G, (G[-1] - d[-1] * 0.0045 + [0, 0.0006, 0])[None], (G[26] - d[26] * 0.0055)[None]]); F = np.concatenate([d, d[-1:] * 0.2 + [0, 1.0, 0], -d[-1:]]); q = ar.grade("cano", G, "cano", F, fecha=True, dens=0.70); q.grade_ = G.shape[:2]; ar.baixa(q, [0, 4, 7, 11, 16, 22, 29, 30, 31], list(range(0, 40, 4)), dobra=False, fecha=True); q.Pb = encosta(q, np.concatenate([filtra(G[:30], 1.6, 1.6), G[30:]]).reshape(-1, 3)); q.isl[:] = 0
    s = np.nonzero((c.B.vcls == 0) & (c.P[:, 0] > 0) & (c.P[:, 1] < 0.55))[0]; q.W = bc.near_w(q.P, c.P[s], c.BW[s], 10); q.topo = float(q.uv[:, 1].max()); return pe, q


def cano_mat(cor, seed=33):
    """cano de couro mole: rugas, costura de tras e a boca com pesponto"""
    cor = np.array(cor, float)

    def f(c):
        q = c.pc; hm = lambda N: 0.60 + 0.40 * (0.5 + 0.5 * N[:, 1]); sh = (0.42 + 0.58 * np.clip(c.ao, 0, 1)) * (0.82 + 0.18 * c.sky) * np.clip(1 + 0.9 * c.cur, 0.7, 1.25) * np.clip((hm(c.N) / hm(c.Nl)) ** 2.2, 0.6, 1.45); d = q.topo - c.uv[:, 1]; at = np.degrees(np.arctan2(np.abs(c.P[:, 0]) - 0.117, -(c.P[:, 2] + 0.06)))
        sh = sh * (1 - 0.35 * mt.line(at * 0.0009, 0.0040) - 0.30 * mt.line(d - 0.0150, 0.0040)); out = mt.wear(cor * mt.leather(c.P, 0.8, seed)[:, None], c.cur, 0.8) * sh[:, None]; return mt.mix(out, cor * 1.6 * sh[:, None], mt.stitches(d - 0.0105, c.uv[:, 0], 0.0028, 0.010) * 0.6)
    return f


# ---------------------------------------------------------------- montagem

def do_jogo(nome="linen"):
    """maos e capuz da roupa que ja esta no jogo: na pose de ligacao, com pesos prontos e a imagem dela"""
    t = open(os.path.join(SRC, "outfit_data_f.c")).read()

    def le(campo, k=1, ty=int):
        m = re.search(r" of_f_%s_%s\[\d+\][^=]*= \{(.*?)\};" % (nome, campo), t, re.S); a = np.array([float(x) for x in re.findall(r"-?\d+(?:\.\d+)?", re.sub(r"(?<=\d)f", "", m.group(1)))]).astype(ty); return a.reshape(-1, k) if k > 1 else a
    P, N, b, w, C, U, T, F = le("pos", 3, float), le("nrm", 3) / 127.0, le("wb", 2), le("ww"), le("vcol", 3), le("uv", 2) / 32768.0, le("tri0", 3), le("flg0"); nt0 = int(re.search(r"const SkinMesh of_f_%s\[4\] = \{\s*\{ \d+, (\d+)," % nome, t).group(1))
    m = re.search(r"of_f_%s_pal\[256\][^=]*= \{(.*?)\};" % nome, t, re.S); pal = np.array([int(x, 16) for x in re.findall(r"0x[0-9a-f]+", m.group(1))]); pal = np.stack([pal & 255, pal >> 8 & 255, pal >> 16 & 255], -1).astype(float); img = pal[le("gs")[bc.CAB:bc.CAB + 65536].astype(np.uint8).reshape(256, 256)]
    return dict(P=P, N=nrmz(N), b=b, w=w, C=C.astype(float), U=U, T=T, F=F, maos=np.nonzero(F[:nt0] == 8)[0], capuz=np.arange(nt0, len(T)), img=img)


def punho(c, cor, mats):
    """punho da manga bufante: faixa com botao; a ponta da manga entra nele"""
    e, w = c.J("lowerarm_l"), c.J("hand_l"); ax = w - e; L = np.linalg.norm(ax); ax = ax / L; t0, t1 = 0.856, 0.985
    pu = pp.bracer("punho_l", c.bN, c.B.arm[1], e, ax, L, t0, t1, n=12, rows=2, pad=0.0088, th=0.0045, flare=0.0012); pu.mat = pu.name = "punho"; pu.faixa = (0.0, (t1 - t0) * L); C, r0, ts, ang, u, v, _ = pu.fr; lado = np.array([0.9, 0.1, -0.3])
    pu.fecho = float(np.interp((np.arctan2(lado @ v, lado @ u) + np.pi) % (2 * np.pi), np.r_[ang + np.pi, 2 * np.pi], pu.per_s)); sel = np.nonzero((c.B.vcls >= 1) & (c.B.wP[:, 0] > 0))[0]; pu.W = bc.near_w(pu.P, c.P[sel], c.BW[sel], 8); pu.dens = 0.9; mats["punho"] = punho_mat(cor["camisa"]); return pu


def monta(nome, c, log=print):
    """-> (pecas do corpo, pecas da saia, materiais, cadeias)"""
    B, cor = c.B, COR[nome]; mats = {}; ps, sa = [], []; sh = camisa_sim(c, nome); sp = sh["sp"]
    cfg = dict(shirt=cor["camisa"], fabric="linen", weave=1.0, vista=0.020, ilhoses=0, ponto=0.80 if nome == "azul" else 1.25, belt=cor["cinto"], belt_stitch=0.0, boot=cor["bota"], poeira=0.5, rugas=nome == "campo", boot_tone=dict(cano=1.0, pe=1.0, canhao=0.9, presilha=0.8, sola=0.45))
    cam = pp.shirt_piece(sh); pp.desdobra(B, c.bN, cam, sp); inteira = ar.clona(cam, "inteira", ""); inteira.cava = cam.cava; tronco = lambda P: bc.near_w(P, c.P[c.tors], c.BW[c.tors], 10)
    cx = dict(B=B, key="f", sp=sp, bN=c.bN, camisa=cam, inteira=inteira, corpo=ar.Corpo(B, c.bN), bc=bc, sim=dict(shirt=sh), S=c.S, ps=sa, mats=mats, cfg=cfg, tachas=[])

    # ---- corpete
    cor_, fs = corpete(cx, nome); cor_.W = tronco(cor_.P); q = sst(CINTO + 0.050, CINTO + 0.012, cor_.P[:, 1])[:, None]; cor_.W = cor_.W * (1 - q) + bc.rigid(B, len(cor_.P), spine_01=1.0) * q; cor_ = metade(cor_); vivos = []
    for ids, fecha in beiradas(cor_, lambda a, b: (np.maximum(a[:, 0], b[:, 0]) > 1e-5) & (a[:, 1] + b[:, 1] > 2 * (CINTO + 0.03))):
        if len(ids) < 30:
            continue
        if not fecha and cor_.P[ids[0], 2] < cor_.P[ids[-1], 2]:
            ids = ids[::-1]
        v = vivo(cor_, ids, fecha, 20 if fecha else 17, corre=0.0 if fecha else 0.0118)
        if not fecha:                                            # o fim, no meio das costas, encosta no lado espelhado
            v.P.reshape(*v.grade_, 3)[:, -1, 0] = 0.0
        v.name = "vivo_c" if fecha else "vivo_d"; vivos.append(v)
    assert sorted(v.name for v in vivos) == ["vivo_c", "vivo_d"], [v.name for v in vivos]

    # ---- mangas: saem de dentro da cava
    mg = manga(c, cam, nome, sh, next(v.linha for v in vivos if v.name == "vivo_c")); q = Piece("molde", mg.P, mg.T, uv=mg.molde, mu=mg.molde, isl=np.zeros(len(mg.T), int)); q.cava = cam.cava; k = mg.presa[:, None]; mg.W = bc.shirt_weights(B, c.bN, q, sp, c.G) * (1 - k) + bc.near_w(mg.P, cor_.P, cor_.W, 6) * k
    baixo_dele = geo.BVH(cor_.P, cor_.T)

    def por_baixo(q, gap, d):                                    # d (por ponto): > 0 fora do corpete. Afunda o que fica debaixo dele
        k = np.nonzero(d < 0.045)[0]; tri, b, _ = baixo_dele.closest(q.P[k]); p = baixo_dele.point(tri, b); nn = nrmz((cor_.N[cor_.T[tri]] * b[:, :, None]).sum(1)); h = ((q.P[k] - p) * nn).sum(1); q.P[k] -= nn * np.maximum(h + gap - np.maximum(d[k], 0) * 1.1, 0)[:, None]; q.N = geo.vnormals(q.P, q.T) if q.name == "camisa" else q.N

    # ---- o peito da camisa (so o que o decote mostra)
    pp.cut_piece(cam, lambda x, mu, lab: np.where(lab > 1.5, 1.0, np.maximum(-(no_decote(x, nome) + 0.026), na_cava(x) + 0.010))); por_baixo(cam, 0.0045, no_decote(cam.P, nome)); cam = metade(cam); cam.W = tronco(cam.P); cam.P[np.abs(cam.P[:, 0]) < 1e-6, 0] = 0
    cam = inteiro(cam, c.ix); cam.name = cam.mat = "camisa"; cam.flags = 2; cam.sp, cam.cava, cam.ytop, cam.nome = sp, inteira.cava, None, nome; mats["camisa"] = camisa_mat(cfg, sh, nome == "azul"); cam.alvo = 150; ps.append(cam)
    mg = inteiro(mg, c.ix); mg.name = "manga"; mg.flags = 2; mats["manga"] = manga_mat(cor["camisa"], nome); ps.append(mg)
    if nome == "campo":
        ps.append(inteiro(punho(c, cor, mats), c.ix))
    cor_ = inteiro(cor_, c.ix); ar.linha_borda(cor_, fora=lambda P: P[:, 1] < CINTO + 0.02); cor_.name = cor_.mat = "corpete"; cor_.alvo = 380; cor_.barra, cor_.passo = lambda a, b: a[:, 1] + b[:, 1] > 2 * (CINTO + 0.03), 0.026; mats["corpete"] = corpete_mat(cor["corpete"], cor["camisa"], nome); ps.append(cor_); mats["vivo"] = vivo_mat(cor["corpete"])
    for v in vivos:
        nm = v.name; v = inteiro(v, c.ix); v.name = nm; v.flags |= 2; ps.append(v)

    # ---- cadarco da frente
    ys = linhas_ilhos(nome); su = Surf([(cor_.P, cor_.T)]); pt = np.c_[vao(ys, nome) + 0.0092, ys, np.full(len(ys), 0.5)]; hit, p, n = su.cast(pt, (0, 0, -1.0), 0.8); sx = np.array([-1.0, 1, 1]); cad = pp.join("cadarco", cruza(p, n, p * sx, n * sx, cor["cordao"]))
    no = cordao(np.array([p[0] + n[0] * 0.004, 0.5 * (p[0] + p[0] * sx) + [0, 0.002, 0.007], p[0] * sx + n[0] * sx * 0.004]), 0.0023, cor["cordao"]); cad = pp.join("cadarco", [cad, no]); cad.W = bc.near_w(cad.P, cor_.P, cor_.W, 6); ps.append(cad)

    # ---- saias
    if nome == "azul":
        L = CINTO - 0.002 - NOS[nome][-1] + 0.012; r = saia_sim(c, "azul_saia", L, 0.64, 1.70, 16, 0.345, 2, bend=(4e-6, 9e-7)); feitas = [saia_grade(c, "saia", r, lambda t: L + 0 * t, lambda t: 0 * t, 0.90, 36, (1.050,) + NOS["azul"][1:4], rasa(c, r), dens=0.60)]; mats["saia"] = saia_mat(cor["saia"], L, 3, barro=0.17)
    else:
        feitas = list(camadas(c)); mats["saia"] = saia_mat(cor["saia"], barra_cima, 3, barro=0.035, sombra=sombra_drape(c.zc)); mats["saia2"] = saia_mat(cor["saia2"], CINTO - 0.002 - NOS[nome][-1] + 0.008, 13, barro=0.13);
    fora = np.vstack([q.P for q in feitas]); fora = np.vstack([fora, fora * [-1, 1, 1]]); az = np.round(np.arctan2(fora[:, 0], fora[:, 2] - c.zc) / 0.10); yy = np.round(fora[:, 1] / 0.02); rr = np.hypot(fora[:, 0], fora[:, 2] - c.zc); ch = az * 1000 + yy; u, iv = np.unique(ch, return_inverse=True); mx = np.zeros(len(u)); np.maximum.at(mx, iv.ravel(), rr)
    rig = Cadeias(nome, c.zc, fora[rr > mx[iv.ravel()] - 0.045])
    for k, q in enumerate(feitas):
        q.leves = grades_leves(q, c.zc, nome); q.W = rig.pesos(q.P); nm = q.name; q = inteiro(q, rig.ix); q.name = nm; feitas[k] = q; sa.append(q)
    surf = Surf([(q.P, q.T) for q in feitas] + [(cor_.P, cor_.T)])
    if nome == "campo":
        LA, l0, l1 = 0.462, 0.290, 0.430; tudo_ = Surf([(q.P, q.T) for q in feitas]); q = avental(c, (tudo_.P, tudo_.T), LA, l0, l1); q.leves = grades_leves(q, c.zc, nome); q.W = rig.pesos(q.P); q = inteiro(q, rig.ix); q.name = "avental"; mats["avental"] = avental_mat(cor["avental"], LA, l0, l1)
        sa.append(q); feitas.append(q); surf = Surf([(q.P, q.T) for q in feitas] + [(cor_.P, cor_.T)])

    # ---- cinto: por cima do franzido
    R = c.anel; hb = 0.034 if nome == "azul" else 0.030; Q = np.vstack([q.P for q in feitas] + [cor_.P]); a, r_, t_ = R.coords(Q); a = a + R.c[1] - CINTO; near = np.abs(a) < hb * 0.5 + 0.004; tb = np.linspace(-np.pi, np.pi, 73)[:-1]
    rm = np.array([np.percentile(r_[near][np.abs((t_[near] - x + np.pi) % (2 * np.pi) - np.pi) < 0.12], 92) for x in tb]); rm = pp.smooth_loop(np.minimum(rm, R.rad(tb) + (0.012 if nome == "azul" else 0.020))[:, None], 6)[:, 0] + 0.0015; rb = lambda x: np.interp(x, tb, rm, period=2 * np.pi); Rb = Ring(c.bN, B.torso, (0, CINTO, c.zc), (0, 1, 0), rmax=0.30, pad=0.0); Rb.c = np.array([R.c[0], CINTO, R.c[2]])
    cin = pp.band("cinto", Rb, rb, -hb / 2, hb / 2, 0.0048 if nome == "azul" else 0.0070, 26 if nome == "azul" else 22, "cinto", dens=1.0, fundo=0.018, rows=2 if nome == "azul" else 3, bulge=0.0012 if nome == "azul" else 0.0040); cin.a0, cin.a1 = -hb / 2, hb / 2; cinta = lambda P: bc.rigid(B, len(P), spine_01=1.0); cin.W = cinta(cin.P); ps.append(cin); mats["cinto"] = mt.belt_mat(cfg) if nome == "azul" else tranca_mat(cor["cinto"])

    def no_anel(phi, a=0.0, dr=0.0):
        d = np.array([np.sin(phi), 0, np.cos(phi)]); t = np.arctan2(d @ Rb.v, d @ Rb.u); return Rb.point(np.array([a]), np.array([rb(t) + dr]), np.array([t]))[0], d
    esp = 0.0048 if nome == "azul" else 0.0095; up = np.array([0, 1.0, 0])
    if nome == "azul":                                           # argola, a volta do no e a ponta comprida
        o, d = no_anel(0.02, 0.0, esp + 0.0012); f = pp.buckle_piece("fivela", o, np.cross(up, d), up, d, 0.040, hb + 0.012, 0.0058, 0.0040, cor["metal"], prong=False); f.W = cinta(f.P); ps.append(f)
        fita = lambda q, N, larg, nm, tp=None: pp.ribbon_piece(nm, q, N, larg, "tira", th=0.0032, dens=0.90, taper=tp); a0, d0 = no_anel(0.10, 0.0, esp + 0.0040); a1, _ = no_anel(0.24, 0.004, esp + 0.0062); a2, _ = no_anel(0.34, 0.003, esp + 0.0028)
        v = fita(np.array([a0 - [0.012, 0, 0], a0, a1, a2]), np.tile(nrmz((d0 + [0.12, 0, 0])[None]), (4, 1)), hb * 0.92, "volta"); v.W = cinta(v.P); ps.append(v)
        y0 = CINTO - hb * 0.5; alto = [no_anel(0.155, hb * 0.5 + 0.004, 0.003)[0], no_anel(0.155, hb * 0.5 - 0.002, esp + 0.0095)[0], no_anel(0.158, 0.0, esp + 0.0115)[0], no_anel(0.162, -hb * 0.5 - 0.004, esp + 0.0100)[0]]; q = pendura(surf, lambda k: alto[-1][0] + 0.022 * k, y0 - 0.030, 0.590, 12, 0.0062); q[0, 2] = max(q[0, 2], alto[-1][2] - 0.004)
        cam_ = np.vstack([alto, q]); N = np.tile(np.array([0.06, 0.0, 1.0]), (len(cam_), 1)); N[0] = [0, 0.9, 0.5]; tp = np.ones(len(cam_)); tp[-1] = 0.34; tp[-2] = 0.96; rab = fita(cam_, N, 0.0310, "rabicho", tp); rab.W = rig.pesos(rab.P); rab.W[np.tile(np.arange(len(cam_)) < 4, 5)] = np.eye(1 + NC * NS)[0]; sa.append(rab); mats["tira"] = mt.strap_mat(cor["cinto"])
        o = no_anel(-0.02, -hb * 0.5 - 0.004, 0.006)[0]; pcs = []                 # pontas do cadarco, saindo debaixo do cinto
        for x0, x1, y1 in ((-0.004, 0.012, 0.830), (-0.012, -0.018, 0.770)):
            q = pendura(surf, lambda k: o[0] + x0 + (x1 - x0) * k + 0.004 * np.sin(k * 7), y0 - 0.002, y1, 8, 0.0040); pcs.append(cordao(q, np.r_[np.full(7, 0.0022), 0.0032], cor["cordao"]))
        q = np.array([(0, 0, 0.004), (-0.017, -0.012, 0.008), (-0.024, -0.038, 0.007), (-0.012, -0.050, 0.005), (-0.002, -0.022, 0.006)]) + [o[0] - 0.004, y0 - 0.004, o[2]]; h_, p_, _ = surf.cast(np.c_[q[:, :2], np.full(5, 0.6)], (0, 0, -1.0), 1.2); q[:, 2] = np.where(h_, np.maximum(q[:, 2], p_[:, 2] + 0.004), q[:, 2]); pcs.append(cordao(q, 0.0022, cor["cordao"])); k_ = pp.join("pontas", pcs); k_.W = rig.pesos(k_.P); sa.append(k_)
    else:                                                        # fivela de latao, ponta trancada, argolas e a bolsa
        o, d = no_anel(-0.10, 0.0, esp + 0.0010); f = pp.buckle_piece("fivela", o, np.cross(up, d), up, d, 0.040, hb + 0.016, 0.0062, 0.0046, cor["metal"]); f.W = cinta(f.P); ps.append(f)
        alto = [no_anel(0.06, hb * 0.5 + 0.004, 0.004)[0], no_anel(0.06, hb * 0.5 - 0.002, esp + 0.0080)[0], no_anel(0.06, 0.0, esp + 0.0105)[0], no_anel(0.06, -hb * 0.5 - 0.004, esp + 0.0090)[0]]; q = pendura(surf, lambda k: alto[-1][0] + 0.004 * k, CINTO - 0.045, CINTO - 0.150, 4, 0.0065); path = np.vstack([alto, q]); N = np.tile(np.array([0.03, 0.0, 1.0]), (len(path), 1)); N[0] = [0, 0.9, 0.5]
        rab = pp.ribbon_piece("rabicho", path, N, 0.0250, "tranca", th=0.0060, dens=1.0, crown=0.0030); rab.a0, rab.a1 = -0.0125, 0.0125; rab.W = rig.pesos(rab.P); rab.W[np.tile(np.arange(len(path)) < 4, 5)] = np.eye(1 + NC * NS)[0]; sa.append(rab); mats["tranca"] = tranca_mat(cor["cinto"])
        e = path[-1]; X, Y, Z = np.array([1.0, 0, 0]), up, np.array([0, 0, 1.0]); t = []
        for (w0, y_, z_), (w1, y2, z2) in (((0.0135, 0.004, 0.008), (0.0115, -0.012, 0.009)), ((0.0115, -0.012, 0.009), (0.0035, -0.026, 0.006))):
            t += [[(-w0, y_, z_), (w0, y_, z_), (w1, y2, z2), (-w1, y2, z2)], [(w0, y_, z_), (w0, y_, 0.0), (w1, y2, 0.0), (w1, y2, z2)], [(-w0, y_, 0.0), (-w0, y_, z_), (-w1, y2, z2), (-w1, y2, 0.0)]]
        V = np.array(t).reshape(-1, 3) + e; T = np.concatenate([[[4 * i, 4 * i + 3, 4 * i + 1], [4 * i + 1, 4 * i + 3, 4 * i + 2]] for i in range(len(t))]); pon = Piece("ponteira", V, T, mat="metal", col=np.tile(np.array(cor["metal"], float), (len(V), 1)), flags=32); pon.W = np.tile(rig.pesos(e[None]), (len(V), 1)); sa.append(pon)
        for phi, nm in ((-0.42, "a"), (0.62, "b")):
            o, d = no_anel(phi, 0.0, esp + 0.001); X_ = nrmz(np.cross(up, d)[None])[0]; q = np.array([no_anel(phi, hb * 0.5 + 0.003, 0.002)[0], no_anel(phi, hb * 0.35, esp + 0.0025)[0], no_anel(phi, -hb * 0.5, esp + 0.0030)[0], no_anel(phi, -hb * 0.5 - 0.018, esp + 0.0060)[0]]); s_ = pp.ribbon_piece("alcinha_" + nm, q, np.tile(d, (4, 1)), 0.0125, "tira", th=0.0028, dens=0.8); s_.W = np.tile(rig.pesos(np.array([[o[0], 1.0, o[2]]])), (len(s_.P), 1)); s_.W[np.tile(np.arange(4) < 3, 5)] = np.eye(1 + NC * NS)[0]; sa.append(s_)
            g = argola("argola_" + nm, q[-1] - up * 0.0150 + d * 0.002, X_, up, d, 0.0125, 0.0028, cor["metal"]); g.W = np.tile(rig.pesos(np.array([[o[0], 1.0, o[2]]])), (len(g.P), 1)); sa.append(g)
        mats["tira"] = mt.strap_mat(tuple(1.05 * np.array(cor["cinto"]))); n0 = len(sa); ar.bolsa_do_cinto(cx, -0.90, 0.092, 0.092, 0.034, surf, (84, 56, 42), (76, 50, 38), cor["metal"], desce=0.008, perna="thigh_r")
        for q in sa[n0:]:
            q.W = np.tile(rig.pesos(np.array([[np.sin(-0.86) * 0.2, 1.02, c.zc + np.cos(-0.86) * 0.2]])), (len(q.P), 1))
            if q.name == "fecho":
                q.mat = "tira"
        ta = cx["tachas"][0]; ta.W = np.tile(sa[-1].W[:1], (len(ta.P), 1)); ta.name = "rebite"; sa.append(ta)

    # ---- gola
    if nome == "azul":
        g = pp.band_collar(sh, H=0.0135, inset=0.001, up_=-0.002, name="gola", open_=0.030, th=0.0030); g.grade_ = (7, 50); ar.baixa(g, [0, 2, 4, 6], [0, 2, 5, 8, 12, 16, 20, 24, 25, 29, 33, 37, 41, 44, 47, 49], dobra=False); mats["gola"] = mt.collar_mat(dict(cfg, gola_faixa=True, ponto=1.2))
    else:
        g = gola_aberta(c, sh, Surf([(q.P, q.T) for q in (cor_, cam, mg)])); mats["gola"] = mt.collar_mat(cfg)
    g.W = tronco(g.P); g.flags |= 2; ps.append(g)

    # ---- pernas: meias e sapato ou bota
    if nome == "azul":
        bo = pp.boots_piece(B, "f", "sapato"); y1 = bo.cut
    else:
        bo, ca = bota(c); y1 = 0.302; ca = inteiro(ca, c.ix); ca.name = "cano"; ca.flags |= 2; ps.append(ca); mats["cano"] = cano_mat(cor["bota"])
    q = Piece("", bo.P, bo.T[bo.side > 0]); q.N, q.W = bo.N, bo.W; ids, _ = max((b for b in beiradas(q, lambda a, b: (a[:, 1] + b[:, 1] > 0.150))), key=lambda b: len(b[0])); v = vivo(q, ids, True, 14, larg=0.0075); v = inteiro(v, c.ix); v.name = "borda_pe"; v.mat = "bordape"; v.flags |= 2; ps.append(v); mats["bordape"] = vivo_mat(tuple(0.92 * np.array(cor["bota"])), 95)
    bo.name = bo.mat = "botas"; bo.flags |= 2; bo.alvo = 200 if nome == "azul" else 190; bo.barra, bo.passo = lambda a, b: a[:, 1] + b[:, 1] > 0.150, 0.020; bo.dens = {n_: 0.35 if n_.startswith("sola") else 0.70 for n_ in bo.islands}; mats["botas"] = mt.boots_mat(cfg); ps.append(bo)
    T = B.torso[(c.P[B.torso][:, :, 1].min(1) > y1 - 0.045) & (c.P[B.torso][:, :, 1].max(1) < 0.665) & (c.P[B.torso][:, :, 0].mean(1) > 0)]; u, iv = np.unique(T, return_inverse=True); q = Piece("meias", c.P[u], iv.reshape(-1, 3), col=np.zeros((len(u), 3)), mat="meias", flags=2); N = q.N; q.P = q.P + N * 0.0022 * sst(y1 - 0.02, y1 + 0.03, q.P[:, 1])[:, None]; q.W = c.BW[u]; q.col = meia_cor(q.P, cor["meia"]); q = inteiro(q, c.ix); q.name = "meias"; q.alvo = 130 if nome == "azul" else 90; ps.append(q)
    return ps, sa, mats, rig, sh


# ---------------------------------------------------------------- textura e malhas do jogo

for _n in ("camisa", "manga", "corpete", "vivo", "vivo_c", "vivo_d", "cadarco", "gola", "punho", "botas", "cano", "borda_pe", "bordal", "bordar", "meias", "cinto", "volta", "fivela", "capuz"):
    bc.REGIAO.setdefault(_n, 0)


def faz_camadas(por, zc, leve, log=print):
    """de dentro para fora: botas, saia de baixo, sobressaia, avental. leve: na malha do jogo; senao, na fina"""
    def m(n):
        q = por[n]; return (q.Pb if leve and getattr(q, "Pb", None) is not None else q.P), (q.lod[0] if leve else q.T)

    def poe(n, P):
        q = por[n]
        if leve and getattr(q, "Pb", None) is not None:
            q.Pb = P
        else:
            q.P = P
    junto = lambda *ns: (np.vstack([m(n)[0] for n in ns]), np.vstack([m(n)[1] + k for n, k in zip(ns, np.cumsum([0] + [len(m(n)[0]) for n in ns[:-1]]))])); f = []
    for n, outros, gap in (("saia2", ("cano", "meias"), 0.0080), ("saia", ("saia2",), 0.0085), ("avental", ("saia",), 0.0080)):
        P, r = separa(*m(n), junto(*outros), zc, gap, not leve); poe(n, P); f.append(r)
    log("  camadas%s: folga que faltou %s mm" % (" do jogo" if leve else "", " ".join("%.1f" % (r * 1e3) for r in f)))


def assa(ps, sa, c, jogo, log=print):
    """pinta tudo numa textura so e escolhe a malha do jogo de cada peca. O capuz (do linho) entra com a imagem dele"""
    tudo = ps + sa; por = {q.name: q for q in tudo}; corpo = c.B.torso
    if "avental" in por:
        faz_camadas(por, c.zc, False, log)
    bvh = assar.prepare(tudo, c.P, corpo[(c.P[corpo][:, :, 1].min(1) > 0.60)]); lows = {}; por["gola"].ao = np.maximum(por["gola"].ao, 0.60)
    for n in ("saia", "saia2"):                         # o pano balanca e mostra o que estava coberto: nada fica preto
        if n in por:
            por[n].ao = 0.42 + 0.58 * por[n].ao; por[n].sky = 0.35 + 0.65 * por[n].sky
    for q in tudo:
        if q.uv is not None and hasattr(q, "alvo") and q.name != "botas":
            ar.separa_ilhas(q)
        q.lod = reduz(q, q.alvo // (2 if q.uv is not None or q.name == "meias" else 1), barra=getattr(q, "barra", None), zc=c.zc, passo=getattr(q, "passo", None)) if getattr(q, "alvo", None) and getattr(q, "side", None) is not None else assar.reduce_piece(q, getattr(q, "alvo", None) or q.target); lows[q.name] = q.lod[:3]
    if "avental" in por:                                           # camadas da saia: nenhuma fura a outra na malha do jogo, nem as botas
        faz_camadas(por, c.zc, True, log)
    T = jogo["T"][jogo["capuz"]]; tx = jogo["F"][jogo["capuz"]] & 64 > 0; T = T[tx]; u, iv = np.unique(T, return_inverse=True); cap = Piece("capuz", jogo["P"][u], iv.reshape(-1, 3), uv=jogo["U"][u] * 256 / 150.0, mu=jogo["U"][u], mat="capuz", N=jogo["N"][u], dens=0.62); cap.ao = cap.sky = np.ones(len(u)); cap.cur = np.zeros(len(u)); cap.u = u; ar.separa_ilhas(cap); img = jogo["img"]
    mats = dict(capuz=lambda q: geo.bilinear(img.astype(np.float32), q.mu)); at = assar.Atlas(tudo + [cap], verbose=False); return at, lows, bvh, cap, mats


def malha_saia(sa, rig, img):
    """as pecas da saia numa malha so, com os ossos das cadeias"""
    blur = np.clip(np.stack([cv2.GaussianBlur(np.asarray(img, np.float32)[..., k], (0, 0), 1.2) for k in range(3)], -1), 0, 255); G = dict(pos=[], nrm=[], b=[], w=[], uv=[], col=[], tri=[], flg=[]); off = 0
    for q in sorted(sa, key=lambda q: (q.uv is None, q.flags & 32)):
        T, A, N = q.lod[:3]; tex = q.uv is not None; u, iv = np.unique(np.c_[T.ravel(), A.ravel() if tex else np.zeros(T.size, int)], axis=0, return_inverse=True); p, a = u.T; o, w = bc.top2(q.W); uv = q.auv[a] if tex else np.zeros((len(p), 2)); xy = np.clip((uv * 256).astype(int), 0, 255)
        for k, v in (("pos", q.P[p]), ("nrm", N[p]), ("b", o[p]), ("w", w[p]), ("uv", uv), ("col", blur[xy[:, 1], xy[:, 0]] if tex else q.col[p]), ("tri", iv.reshape(-1, 3) + off), ("flg", np.full(len(T), (64 if tex else 0) | (q.flags & 32)))):
            G[k].append(v)
        off += len(p)
    return {k: np.concatenate(v) for k, v in G.items()}


def constroi(nome, log=print):
    c = Corpo(); jogo = do_jogo(); ps, sa, mats, rig, sh = monta(nome, c, log); at, lows, bvh, cap, m2 = assa(ps, sa, c, jogo, log); mats.update(m2); img, cov = assar.paint(ps + sa + [cap], at, lows, bvh, mats); idx, pal = assar.palette(np.clip(img, 0, 255), cov); q = pal[idx]; bc.NOMES[:] = list(c.B.sk.names)
    for p in ps + sa:                                            # a malha do jogo das pecas em grade fica em cima da fina
        if getattr(p, "Pb", None) is not None:
            p.P = p.Pb
    for p in ps:
        p.lods = [p.lod[:2], None, None]
    S = bc.com_juntas(c.S, c.B.sk); X = np.diag([-1.0, 1, 1, 1]); g, err = bc.game_arrays(ps, q, S, "vestido", X @ S[c.ix] @ X); pecas_ = np.repeat(bc.game_arrays.pecas[0], [t[0] for t in bc.game_arrays.pecas[1]]); g = dict(pos=g["pos"], nrm=g["nrm"], b=g["b"], w=g["w"], uv=g["uv"], col=g["col"], tri=g["tri"][0], flg=g["flg"][0])

    def junta(T, uv=None):                                       # pedacos que ja vem do jogo
        u, iv = np.unique(T, return_inverse=True); n = len(g["pos"])
        for k, v in (("pos", jogo["P"][u]), ("nrm", jogo["N"][u]), ("b", jogo["b"][u]), ("w", jogo["w"][u]), ("uv", np.zeros((len(u), 2)) if uv is None else uv), ("col", jogo["C"][u]), ("tri", iv.reshape(-1, 3) + n)):
            g[k] = np.concatenate([g[k], v])
    junta(jogo["T"][jogo["maos"]]); g["flg"] = np.r_[g["flg"], jogo["F"][jogo["maos"]]]; g["nv0"], g["nt0"] = len(g["pos"]), len(g["tri"]); f = jogo["F"][jogo["capuz"]]; Tc = jogo["T"][jogo["capuz"]]; junta(Tc[f & 64 > 0], cap.auv); junta(Tc[f & 64 == 0]); g["flg"] = np.r_[g["flg"], f[f & 64 > 0], f[f & 64 == 0]]
    s = malha_saia(sa, rig, q); log("%s: corpo %d triangulos (+%d do capuz), %d vertices; saia %d triangulos, %d vertices; %.0f texels/m; volta ao bind %.2g mm" % (nome, g["nt0"], len(g["tri"]) - g["nt0"], len(g["pos"]), len(s["tri"]), len(s["pos"]), at.D, err * 1000)); v = vila(nome, c, S, g, pecas_, sa, rig, jogo, q, log); iS = lambda o: np.linalg.inv(S[c.B.idx[o]]); return dict(vila=v, corpo=g, saia=s, rig=rig, idx=idx, pal=pal, img=q, ps=ps, sa=sa, base=iS("spine_01"), pel=iS("pelvis")[:3, :3] @ [0, -1.0, 0], es=esferas(c, S, ps))


# ---------------------------------------------------------------- src/vestido_data.c

def folgas(s, rig):
    """em cada cadeia e trecho: quanto o pano mais de dentro (fundo das pregas, camadas de baixo) fica para dentro da linha da cadeia"""
    P = s["pos"]; r = np.hypot(P[:, 0], P[:, 2] - rig.zc); az = np.arctan2(P[:, 0], P[:, 2] - rig.zc); F = np.zeros((NC, NS))
    for k in range(NC):
        d = np.abs(np.angle(np.exp(1j * (az - 2 * np.pi * k / NC)))) < 0.30; linha = np.interp(-P[:, 1], -rig.y, rig.r[k])
        for j in range(NS):
            q = d & (P[:, 1] < rig.y[j] + 0.02) & (P[:, 1] > rig.y[j + 1] - 0.03); F[k, j] = np.clip(0.50 * (linha - r)[q].max(initial=0), 0, 0.028) if q.any() else 0      # (empurrada, a prega se abre: so uma parte dela conta)
    F = 0.5 * (F + F[(-np.arange(NC)) % NC]); return np.tile(F.mean(1, keepdims=True), (1, NS))      # a mesma na cadeia toda, senao ela da um salto na junta


def esferas(c, S, ps):
    """as pernas (com meias e botas) como esferas, medidas em cortes da malha: (osso, lugar na pose de ligacao, lugar na pose da costura, raio)"""
    out = []; V = np.vstack([c.P[c.P[:, 1] < 0.86]] + [q.P for q in ps if q.P[:, 1].max() < 0.86])

    def corte(sg, eixo, v, larg, livre):
        """centro e raio do corte da perna: eixo 1 = altura, 2 = ao longo do pe"""
        q = V[(np.abs(V[:, eixo] - v) < larg) & (V[:, 0] * sg > 0.006) & livre(V)]; o = 3 - eixo; p = np.zeros(3); p[eixo] = v; p[0] = 0.5 * (q[:, 0].min() + q[:, 0].max()); p[o] = 0.5 * (q[:, o].min() + q[:, o].max()); return p, float(np.percentile(np.hypot(q[:, 0] - p[0], q[:, o] - p[o]), 94))
    for sd in "lr":
        hip, kne, ank = (c.J(n + sd) for n in ("thigh_", "calf_", "foot_")); sg = np.sign(hip[0]); pe = V[(V[:, 0] * sg > 0.006) & (V[:, 1] < 0.085)]; z0, z1 = pe[:, 2].min(), pe[:, 2].max()
        for osso, lista in (("thigh_", [corte(sg, 1, hip[1] + (kne - hip)[1] * f, 0.030, lambda q: q[:, 0] == q[:, 0]) for f in (0.30, 0.52, 0.74, 0.93)]), ("calf_", [corte(sg, 1, kne[1] + (ank - kne)[1] * f, 0.030, lambda q: q[:, 2] < 0.05) for f in (0.10, 0.30, 0.52, 0.74, 0.94)]),
                            ("foot_", [corte(sg, 2, z, 0.022, lambda q: q[:, 1] < 0.095) for z in (z0 + 0.042, 0.5 * (z0 + z1) + 0.020)]), ("ball_", [corte(sg, 2, z1 - 0.034, 0.024, lambda q: q[:, 1] < 0.095)])):
            for p, r in lista:
                i = c.B.idx[osso + sd]; out.append((i, (np.linalg.inv(S[i]) @ np.r_[p, 1])[:3], p, r))
    return out


def soltas(rig, F, es):
    """a mesma conta do jogo (saia_ossos em skin.c), com as pernas da pose da costura: quanto cada esfera das coxas ja passaria da saia em
    repouso (o quadril encosta no pano). Canelas e pes empurram inteiros"""
    out = np.zeros((NC, len(es))); p = np.array([e[2] for e in es]) - [0, rig.y[0], rig.zc]; ro = np.array([e[3] for e in es]); a = 2 * np.pi * (np.arange(NC) + 0.5) / NC
    pn = np.outer(np.sin(a), p[:, 0]) + np.outer(np.cos(a), p[:, 2]); s = np.abs(np.outer(np.cos(a), p[:, 0]) - np.outer(np.sin(a), p[:, 2])) - 0.1989 * np.maximum(pn, 0); lado = pn * 1.0196 - 1.10 * np.maximum(s, 0); h = np.maximum(lado, np.roll(lado, 1, 0)); D = rig.y[0] - rig.y
    for k in range(NC):
        for i in range(len(es)):
            for j in range(NS):
                if i % 12 < 4 and -p[i, 1] > D[j] - 0.02:
                    an = np.arctan2(rig.r[k, j + 1] - rig.r[k, j], D[j + 1] - D[j]); out[k, i] = max(out[k, i], ((h[k, i] - rig.r[k, j]) * np.cos(an) - (-p[i, 1] - D[j]) * np.sin(an) + ro[i] * 1.0196 + F[k, j] - 0.002) / np.cos(an))
    return out


# ---------------------------------------------------------------- malhas leves: as mulheres das vilas

# corpo: triangulos de perto e de longe, sem as maos. Cada peca em grade da saia: (linhas, colunas de meia volta) de perto e de longe, escolhidas
# entre as que a malha da heroina usa. tiras: triangulos do que pende do cinto (0 = nao vai). As pernas por baixo da saia nao vao
VILA = dict(azul=dict(corpo=(1230, 340), saia=(((0, 1, 2, 3, 4, 5), 19), ((0, 1, 2, 4, 5), 10)), tiras=dict(rabicho=(40, 10))),
            campo=dict(corpo=(1330, 400), saia=(((0, 1, 2, 3, 4, 5), 19), ((0, 1, 2, 4, 5), 10)), saia2=(((0, 2, 3), 15), ((0, 3), 10)), avental=(((0, 1, 3, 4, 6), 9), ((0, 2, 4, 6), 3)),
                       tiras=dict(rabicho=(28, 8), bolsa=(56, 14), aba=(34, 8), ponteira=(12, 0))))
VILA_SEM = (("meias", "borda_pe"), ("meias", "borda_pe", "cadarco", "volta", "fivela", "vivo_d", "vivo_c"))      # pecas que nao vao: de perto, de longe
# regioes para tingir (SkinLook.armor em game.c): 1 botas, 2 avental, 3 saia, 4 cinto e couro, 5 camisa, 6 corpete, 7 metal
VILA_REG = dict(botas=1, cano=1, avental=2, saia=3, saia2=3, cinto=4, volta=4, cadarco=4, rabicho=4, bolsa=4, aba=4, camisa=5, manga=5, punho=5, gola=5, corpete=6, vivo_d=6, vivo_c=6, fivela=7, ponteira=7)


def grades_leves(q, zc, nome):
    """[(T, A) de perto, (T, A) de longe] de uma peca da saia em grade, com menos linhas e colunas"""
    G = q.P.reshape(*q.grade_, 3); cs = list(q.colunas_); nas = [cs.index(j) for j in nas_cadeias(G, zc, 4) if j in cs]; b, out = q.baixa, []; hero = np.zeros(len(q.P), bool); hero[b[0].ravel()] = True
    for lin, ncol in VILA[nome][q.name]:
        k = escolhe(G[4:][:, cs], ncol, 1, nas if ncol > len(nas) else ()); ar.baixa(q, [q.linhas_[i] for i in lin], [cs[i] for i in k], dobra=False); T, A = lado_certo(q, *q.baixa)
        if q.name == "saia" and nome == "campo":                 # embaixo do avental
            az = np.abs(np.arctan2(q.P[:, 0], q.P[:, 2] - zc)); f = ((q.P[:, 1] > 0.73) & (az < 0.62))[T].all(1); T, A = T[~f], A[~f]
        out.append((T, A))
    q.baixa = b; return out


def saia_leve(nome, sa, zc, nivel, gap):
    """pecas da saia para as vilas: [(peca, T, A, P)], cada camada por fora da de baixo"""
    por = {q.name: q for q in sa}; out = {}
    for n in ("saia2", "saia", "avental", "rabicho", "bolsa", "aba", "ponteira"):
        if n not in por:
            continue
        q = por[n]; P = q.P.copy(); al = VILA[nome]["tiras"].get(n, (0, 0))[nivel]
        if getattr(q, "leves", None):
            T, A = q.leves[nivel]
        elif al == 0:
            continue
        else:
            T, A = q.lod[:2]
            if al < len(T):
                T, A, _ = geo.decimate(q.P, T, A, al, seam_w=4.0 if nivel == 0 else 0.5)
        baixo = dict(saia=("saia2",), avental=("saia",), rabicho=("avental", "saia")).get(n, ())
        for m in baixo:
            if m in out:
                P, _ = separa(P, T, (out[m][3], out[m][1]), zc, gap * {"rabicho": 0.7, "avental": 1.8 if nivel else 1.0}.get(n, 1.0))
        out[n] = (q, T, A, P)
    if nivel:                                                    # de longe ela nao abre com o passo: a barra ja vai um pouco mais aberta
        for n, (q, T, A, P) in out.items():
            k = 1 + 0.07 * sst(0.25, 0.95, (CINTO - P[:, 1:2]) / 0.95); out[n] = (q, T, A, np.c_[P[:, :1] * k, P[:, 1:2], zc + (P[:, 2:] - zc) * k])
    return list(out.values())


def junta_pecas(lista, img, extra):
    """[(peca, T, A, P)] -> vertices unicos, triangulos, marcas e regioes; extra(peca, P, N, p) -> pos, nrm, ossos, pesos"""
    blur = np.clip(np.stack([cv2.GaussianBlur(np.asarray(img, np.float32)[..., k], (0, 0), 1.2) for k in range(3)], -1), 0, 255); G = {k: [] for k in ("pos", "nrm", "b", "w", "uv", "col", "tri", "flg", "reg")}; off = 0
    for q, T, A, P in sorted(lista, key=lambda v: (v[0].uv is None, v[0].flags & 32)):
        tex = q.uv is not None; u, iv = np.unique(np.c_[T.ravel(), A.ravel() if tex else np.zeros(T.size, int)], axis=0, return_inverse=True); p, a = u.T; pos, nrm, b, w = extra(q, P, q.lod[2], p); uv = q.auv[a] if tex else np.zeros((len(p), 2)); xy = np.clip((uv * 256).astype(int), 0, 255)
        for k, v in (("pos", pos), ("nrm", nrm), ("b", b), ("w", w), ("uv", uv), ("col", blur[xy[:, 1], xy[:, 0]] if tex else q.col[p]), ("tri", iv.reshape(-1, 3) + off), ("flg", np.full(len(T), (64 if tex else 0) | (q.flags & 32))), ("reg", np.full(len(T), VILA_REG[q.name]))):
            G[k].append(v)
        off += len(p)
    return {k: np.concatenate(v) for k, v in G.items()}


def no_corpo(c, S, zc):
    """extra de junta_pecas para a saia de longe: sem ossos proprios. De cima para baixo ela passa do cinto para a bacia e, perto da barra, metade
    acompanha a coxa do lado dela: o passo leva o pano sem conta nenhuma"""
    ix = c.B.idx

    def f(q, P, N, p):
        X, n = P[p], len(p); t = np.clip((CINTO - X[:, 1]) / 0.95, 0, 1); r = np.maximum(np.hypot(X[:, 0], X[:, 2] - zc), 1e-6); lado = np.clip(np.abs(X[:, 0]) / r / 0.62, 0, 1); w = 0.50 * sst(0.14, 0.85, t) * lado; cinto = 1 - sst(0.005, 0.10, t); b = np.full((n, 2), ix["pelvis"]); k = cinto > 0.02
        b[:, 1] = np.where(k, ix["spine_01"], np.where(X[:, 0] >= 0, ix["thigh_l"], ix["thigh_r"])); w1 = np.where(k, cinto, w); w0 = np.round((1 - w1) * 255); f_ = (w0 / 255)[:, None, None]; M = S[b[:, 0]] * f_ + S[b[:, 1]] * (1 - f_)
        return np.linalg.solve(M, np.c_[X, np.ones(n)][..., None])[:, :3, 0], nrmz(np.einsum("nji,nj->ni", S[ix["pelvis"]][None, :3, :3].repeat(n, 0), N[p])), b, w0
    return f


def pes_juntos(c, S, g):
    """de longe a saia nao abre atras para o pe que fica no fim do passo: os pes dao menos de meio passo, embaixo dela"""
    b, w = g["b"].astype(int), g["w"] / 255.0; M = S[b[:, 0]] * w[:, None, None] + S[b[:, 1]] * (1 - w)[:, None, None]; P = np.einsum("nij,nj->ni", M, np.c_[g["pos"], np.ones(len(b))]); b2 = np.c_[np.where(w >= 0.5, b[:, 0], b[:, 1]), np.full(len(b), c.B.idx["pelvis"])]; w2 = np.full(len(b), 110)
    f = (w2 / 255.0)[:, None, None]; M = S[b2[:, 0]] * f + S[b2[:, 1]] * (1 - f); return dict(g, pos=np.linalg.solve(M, P[..., None])[:, :3, 0], b=b2, w=w2)


def corpo_leve(nome, g, pecas_, img, log=print):
    """corpete, camisa, mangas, cinto e botas com menos triangulos, na ordem que menos muda a aparencia (tools/refaz_niveis.py)"""
    import niveis
    import refaz_niveis as rn
    r = rn.Roupa.__new__(rn.Roupa); r.nome = nome; r.P, r.N, r.C, r.B, r.w, r.uv = g["pos"].astype(float), g["nrm"].astype(float), g["col"].astype(float), g["b"].astype(int), g["w"] / 255.0, g["uv"].astype(float); r.tex = np.asarray(img, np.float32)
    _, r.um, iv = np.unique(np.round(r.P, 5), axis=0, return_index=True, return_inverse=True); r.solda = iv.ravel(); n = len(pecas_); T, F = g["tri"][:n].astype(int), g["flg"][:n].astype(int); R = np.array([VILA_REG.get(x, 0) for x in pecas_]); z = np.load(os.path.join(HERE, "poses_corpo.npz"))["f"]; Ps = [r.P] + [r.em_pose(M)[0] for M in z]; r.niv = {}
    nada = lambda r, T, F: np.zeros(len(T), bool); out = {}
    for l in (1, 2):                                             # um nivel por vez: de longe vao menos pecas
        k = ~np.isin(pecas_, VILA_SEM[l - 1]); t, f, q = T[k], F[k], R[k]; lam = 0.6 if l == 1 else 0.35; r.cont = [(len(r.P), len(t))]
        a = rn.reduz(r, t, f, q, VILA[nome]["corpo"][l - 1], Ps, np.ones((len(t), len(niveis.AM))), lam); r.niv = {0: [t, f, q], l: list(a)}; out[l] = rn.refaz(r, "f", voltas=(4, 5), diz=False, pele_do_pescoco=nada, mais=(0, 0))[l]
    return out


def maos_leves():
    """as maos das roupas que as mulheres das vilas ja usam: {nivel: T}, com os vertices da roupa de linho"""
    t = open(os.path.join(SRC, "outfit_data_f.c")).read(); le = lambda n: np.array([int(x) for x in re.findall(r"\d+", re.search(r" of_f_linen_%s\[\d+\][^=]*= \{(.*?)\};" % n, t, re.S).group(1))]); P = do_jogo()["P"]; out = {}
    for l in (1, 2):
        T, F = le("tri%d" % l).reshape(-1, 3), le("flg%d" % l); T = T[F == 8]; out[l] = T[np.abs(P[T][:, :, 0].mean(1)) > 0.45]
    return out


def vila(nome, c, S, g, pecas_, sa, rig, jogo, img, log=print):
    """-> corpo (perto e longe, a de longe ja com a saia) e a saia de perto, com os ossos das cadeias"""
    zc = rig.zc; niv = corpo_leve(nome, g, pecas_, img, log); perto, longe = saia_leve(nome, sa, zc, 0, 0.0085), saia_leve(nome, sa, zc, 1, 0.0190); maos = maos_leves()

    def cadeia(q, P, N, p):
        o, w = bc.top2(q.W); return P[p], N[p], o[p], w[p]
    s1, s2 = junta_pecas(perto, img, cadeia), junta_pecas(longe, img, no_corpo(c, S, zc)); G = {k: [] for k in ("pos", "nrm", "b", "w", "uv", "col")}; off = 0; tri, flg, reg = {1: [], 2: []}, {1: [], 2: []}, {1: [], 2: []}
    g = {k: g[k] for k in ("pos", "nrm", "b", "w", "uv", "col")}; pe = niv[2][2] == 1; pes = tuple(v[pe] for v in niv[2]); niv[2] = tuple(v[~pe] for v in niv[2])
    for fonte, listas in ((g, niv), (pes_juntos(c, S, g), {2: pes}), (dict(pos=jogo["P"], nrm=jogo["N"], b=jogo["b"], w=jogo["w"], uv=np.zeros((len(jogo["P"]), 2)), col=jogo["C"]), {l: (t, np.full(len(t), 8), np.zeros(len(t), int)) for l, t in maos.items()}), (s2, {2: (s2["tri"], s2["flg"], s2["reg"])})):
        u = np.unique(np.concatenate([v[0].ravel() for v in listas.values()])); rm = np.zeros(len(fonte["pos"]), int); rm[u] = np.arange(len(u)) + off; off += len(u)
        for k in G:
            G[k].append(fonte[k][u])
        for l, (t, f, q) in listas.items():
            tri[l].append(rm[t]); flg[l].append(f); reg[l].append(q)
    G = {k: np.concatenate(v) for k, v in G.items()}; j = lambda d: {l: np.concatenate(v) for l, v in d.items()}; G["tri"], G["flg"], G["reg"] = j(tri), j(flg), j(reg)
    log("%s nas vilas: perto %d triangulos + saia %d, longe %d (%d da saia), %d vertices" % (nome, len(G["tri"][1]), len(s1["tri"]), len(G["tri"][2]), len(s2["tri"]), len(G["pos"]))); return G, s1


def escreve(arq, res):
    carr = bc.carr
    ln = ["/* GERADO por tools/vestidos.py. Nao editar a mao.", "   Vestidos da heroina: pano simulado em cima do corpo, textura de 256x256 pintada a partir da simulacao. A saia e uma malha a parte, com ossos",
          "   proprios (saia.h). Maos e capuz vem da roupa de linho; botas: Modular Character Outfits - Fantasy, de Quaternius (CC0), repintadas. */", '#include "outfit.h"', '#include "saia.h"', ""]; st = lambda x: "static " + x

    def malha(n, g):
        ln.append(st(carr(n + "_pos", "float", g["pos"], 12, "%.5ff")))
        for f, ty, a in (("nrm", "signed char", np.clip(np.round(g["nrm"] * 127), -127, 127)), ("wb", "unsigned char", g["b"]), ("ww", "unsigned char", g["w"]), ("vcol", "unsigned char", np.clip(np.round(g["col"]), 0, 255)), ("uv", "unsigned short", np.clip(np.round(g["uv"] * 32768), 0, 32768)), ("tri", "unsigned short", g["tri"]), ("flg", "unsigned char", g.get("flg")), ("reg", "unsigned char", g.get("reg", np.zeros(len(g["pos"]) if g["tri"] is None else len(g["tri"]))))):
            if g["tri"] is None and f in ("tri", "flg", "reg"):
                continue
            ln.append(st(carr(n + "_" + f, ty, np.asarray(a).astype(int))))
    linha = lambda n, nv, nt, fim="": "{ %d, %d, %s_pos, %s_nrm, %s_wb, %s_ww, %s_tri, 0, %s_flg, %s_reg, 0, 0, 0, 0, 0, 0, 0, 0, 0, %s_vcol, %s_uv%s }" % (nv, nt, n, n, n, n, n, n, n, n, n, fim)
    for nome, r in res:
        n = "vs_" + nome; g, s, rig = r["corpo"], r["saia"], r["rig"]; malha(n, g); malha(n + "_saia", s); nv, nt = len(g["pos"]), len(g["tri"]); num = lambda a: ", ".join("%.5ff" % v for v in np.asarray(a).ravel())
        vg, vs = r["vila"]; m = n + "_v"; malha(m, dict(vg, tri=None)); nl = len(vg["pos"])
        for l in (1, 2):
            for f, ty in (("tri", "unsigned short"), ("flg", "unsigned char"), ("reg", "unsigned char")):
                ln.append(st(carr("%s_%s%d" % (m, f, l), ty, vg[f][l].astype(int), 24 if f == "tri" else 48)))
        malha(n + "_saia1", vs); leve = lambda l: "{ %d, %d, %s_pos, %s_nrm, %s_wb, %s_ww, %s_tri%d, 0, %s_flg%d, %s_reg%d, 0, 0, 0, 0, 0, 0, 0, 0, 0, %s_vcol, %s_uv }" % (nl, len(vg["tri"][l]), m, m, m, m, m, l, m, l, m, l, m, m)
        ln += ["const SkinMesh %s[4] = {      /* heroina, morador de perto, de longe (com a saia), heroina de capuz */" % n, "    %s," % linha(n, g["nv0"], g["nt0"]), "    %s," % leve(1), "    %s," % leve(2), "    %s," % linha(n, nv, nt), "};"]
        ln += ["static const SaiaRig %s_rig = {" % n, "    %.5ff," % rig.zc, "    { %s }," % num(rig.y), "    { " + ",\n      ".join("{ %s }" % num(q) for q in rig.r) + " },", "    { " + ",\n      ".join("{ %s }" % num(q) for q in folgas(s, rig)) + " },", "    { %s }," % num(r["base"][:3]), "    { %s }," % num(r["pel"]), "    { " + ",\n      ".join("{ { %s }, %.4ff, %d }" % (num(p), q, i) for i, p, _, q in r["es"]) + " },", "    { " + ",\n      ".join("{ %s }" % num(q) for q in soltas(rig, folgas(s, rig), r["es"])) + " },", "};"]
        ln.append("const SkinMesh %s_saia = %s;" % (n, linha(n + "_saia", len(s["pos"]), len(s["tri"]), ", .saia = &%s_rig" % n))); ln.append("const SkinMesh %s_saia1 = %s;" % (n, linha(n + "_saia1", len(vs["pos"]), len(vs["tri"]), ", .saia = &%s_rig" % n))); v = r["pal"].astype(int); v = v[:, 0] | (v[:, 1] << 8) | (v[:, 2] << 16) | (0x80 << 24); ln.append(st(carr(n + "_pal", "unsigned int", v, 8, "0x%08x")))
        o1 = bc.CAB * 2 + 65536; o2 = o1 + 16384 + bc.CAB; o3 = o2 + 4096 + bc.CAB; ln.append(carr(n + "_gs", "unsigned char", bc.bloco_gs(r["idx"].astype(np.uint8), r["pal"], r["img"]), 64).replace("const unsigned", "static unsigned", 1).replace("] = {", "] __attribute__((aligned(64))) = {", 1))
        ln.append("const TexImage %s_tex = { 256, 256, %s_gs + %d, %s_pal, { %s_gs + %d, %s_gs + %d, %s_gs + %d }, 141.0f, %s_gs };" % (n, n, bc.CAB, n, n, o1, n, o2, n, o3, n)); ln.append("")
    ln += ["const OutfitDef vestido_def[N_VESTIDOS] = { %s };" % ", ".join("{ vs_%s, &vs_%s_tex, &vs_%s_saia, &vs_%s_saia1 }" % (n, n, n, n) for n, _ in res)]
    open(arq, "w").write("\n".join(ln) + "\n")


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else SRC; escreve(os.path.join(out, "vestido_data.c"), [(n, constroi(n)) for n in NOMES])


if __name__ == "__main__":
    main()
