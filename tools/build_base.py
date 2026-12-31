#!/usr/bin/env python3
"""Roupa de baixo do heroi (homem: calcao de linho; mulher: calcao curto e corpete de linho) com o corpo a mostra -> src/base_data.c.

  corpo  : malha original de Quaternius (Universal Base Characters, CC0), so o que aparece, metade espelhada, pintada como a pele da cabeca
           (cabeca_pele.py): neutra, o jogo multiplica pelo tom de pele escolhido;
  calcao : molde costurado e simulado (meia peca: a outra metade e o espelho); cos, cordoes e lacos por cima;
  corpete: casca justa assentada no corpo e simulada, com alcas, abertura na frente e cordao cruzado.
Uma textura de 256x256 por corpo, uma malha so (perto). Usa as mesmas pecas de build_clothes.py.

Uso: python3 tools/build_base.py [dir_src]"""
import os
import sys

import cv2
import numpy as np
from scipy.ndimage import gaussian_filter, map_coordinates
from scipy.spatial import cKDTree

import armaduras as ar
import assar
import build_clothes as bc
import build_humans as bh
import cabeca_malha as cm
import cabeca_pele as cp
import garment as gm
import geo
import human
import materiais as mt
import musculos as ms
import pecas as pp
import simroupa as sr
from pecas import Piece, nrmz
from simroupa import Ring, cinch, hold, sst

HERE = os.path.dirname(os.path.abspath(__file__))
LINHO = np.array([202.0, 184.0, 165.0])
CORDAO = (214, 201, 176)
CALCAO = dict(m=dict(yw=1.030, yc=0.836, waist=0.262, hip=0.266, ext=0.058, xleg=0.114, yb=0.690, bend=4e-7, h=0.015, thick=0.0040,
                     prof=[(0.90, 0.335), (0.80, 0.338), (0.690, 0.334)]),
              f=dict(yw=1.030, yc=0.848, waist=0.262, hip=0.290, ext=0.072, xleg=0.114, yb=0.785, bend=4e-7, h=0.014, thick=0.0035,
                     prof=[(0.90, 0.350), (0.82, 0.350), (0.785, 0.352)]))


# ---------------------------------------------------------------- corpo

def posto(key):
    """corpo com os bracos soltos (pose das roupas); as pontas dos dedos, que o jogo nao anima, seguem o osso de tras"""
    B = gm.Posed(key); n = B.sk.names
    for i, a in enumerate(n):
        b = a.replace("_04_leaf_", "_03_").replace("ball_leaf_", "ball_")
        if b != a:
            B.wJ[B.wJ == i] = n.index(b)
    M = np.load(os.path.join(HERE, "poses_corpo.npz"))[key + "2"][0]
    S = np.concatenate([M, np.tile([[[0, 0, 0, 1.0]]], (len(M), 1, 1))], 1)
    Ln = B.neutral(S)
    return B, Ln, B.pose_body(B.skin(Ln))


class Pele:
    """a pele da cabeca do mesmo corpo: a textura do pescoco e do colo continua no tronco"""

    def __init__(s, key):
        import build_cabecas as b
        s.p = b.Pessoa(bh.FEMALE if key == "f" else bh.MALE); s.p.textura()
        cb = s.cb = s.p.cb
        k = np.isin(cb.ilha, ("pescoco", "colo")); F, il = cb.F[k], cb.ilha[k]
        s.uvc = cm.cantos(cb, s.p.mapa, F, il); s.F = F
        u = np.unique(F); r = np.zeros(len(cb.P), int); r[u] = np.arange(len(u))
        s.bvh = geo.BVH(cb.P[u], r[F]); s.tex = s.p.tex.astype(np.float32)

    def cor(s, P):
        """(cor / 128 na textura da cabeca, distancia, abaixo da base do pescoco) nos pontos P (pose de ligacao)"""
        tri, b, d = s.bvh.closest(P); uv = (s.uvc[tri] * b[:, :, None]).sum(1)
        a, q = cm.colo_lugar(P, s.cb.anel, s.cb.fem)
        return cp.amostra(s.tex, uv) / 128.0, d, a, q


def corpo_piece(B, bN, key, corte):
    """corte: funcao (pontos na pose de ligacao, nome da ilha) -> lista de funcoes; fica o que for <= 0 em alguma delas, com a beirada
    cortada em linha. Metade esquerda, cortada bem em x = 0"""
    P0, T0, UV = B.b["P"], B.b["T"], B.b["UV"]
    k = cm.ilhas_uv(T0, UV, P0); f = k[T0[:, 0]]
    _, ini, inv = np.unique(np.round(P0, 5), axis=0, return_index=True, return_inverse=True); inv = inv.ravel(); W0 = bc.body_weights(B)[inv]; N0 = bN[inv]
    c = P0[T0].mean(1)
    a3 = np.linalg.norm(np.cross(P0[T0[:, 1]] - P0[T0[:, 0]], P0[T0[:, 2]] - P0[T0[:, 0]]), axis=1)
    d1, d2 = UV[T0[:, 1]] - UV[T0[:, 0]], UV[T0[:, 2]] - UV[T0[:, 0]]; a2 = np.abs(d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0])
    fn = nrmz(np.cross(P0[T0[:, 1]] - P0[T0[:, 0]], P0[T0[:, 2]] - P0[T0[:, 0]]))
    nomes, PP, LL, WW, T, isl, uv, mu, off = [], [], [], [], [], [], [], [], 0
    for i in range(k.max() + 1):
        m = f == i; m0 = c[m].mean(0); lo, hi = P0[T0[m]].reshape(-1, 3).min(0), P0[T0[m]].reshape(-1, 3).max(0)
        if hi[0] < 0.004 or a3[m].sum() < 0.0004:
            continue
        if lo[1] > 1.40 and lo[0] < -0.05 and hi[1] - lo[1] > 0.10 and hi[1] < 1.70 and lo[2] < -0.05:
            nm = "ombros"
        elif hi[1] - lo[1] > 0.35 and lo[0] < -0.05:
            nm = "tronco"
        elif lo[1] > 1.70 or (lo[1] > 1.45 and hi[0] < 0.12):
            continue                                        # cabeca
        elif hi[1] < 0.2:
            nm = "sola" if hi[1] < 0.03 else "pe"
        elif lo[0] > 0.55 and m.sum() > 100:
            nm = "dorso" if (fn[m] * a3[m][:, None])[:, 1].sum() > 0 else "palma"
        elif lo[0] > 0.55:
            nm = "unha"
        elif hi[1] < 1.2:
            nm = "perna"
        else:
            nm = "braco"
        s = m & (P0[T0][:, :, 0].max(1) > 1e-6)
        esc = np.sqrt(a3[m].sum() / a2[m].sum())
        t = T0[s]; u = np.unique(t); r = np.zeros(len(P0), int); r[u] = np.arange(len(u)); t = r[t]
        x, L, w, g = N0[u], P0[u], W0[u], UV[u]
        if (L[:, 0] < -1e-6).any():
            h = np.where(np.abs(L[:, 0]) < 1e-6, 1e-9, -L[:, 0])
            L, t, (x, w, g) = pp.cut_mesh(L, t, [x, w, g], h); t = t[(L[t][:, :, 0].min(1) > -1e-6)]
        fs = corte(L, nm); vivo = np.zeros(0, int)
        if fs:                                                       # cada funcao deixa um pedaco
            peds = []
            for fc in fs:
                h = fc(L); h = np.where(np.abs(h) < 0.0012, np.where(h < 0, -0.0012, 0.0012), h)
                L, t, (x, w, g) = pp.cut_mesh(L, t, [x, w, g], h); hm = fc(L[t].mean(1)); peds.append(hm)
            ok = np.zeros(len(t), bool)
            for fc in fs:
                ok |= fc(L[t].mean(1)) <= 0
            t = t[ok]
        if not len(t):
            continue
        nomes.append(nm); PP.append(x); LL.append(L); WW.append(w); T.append(t + off); off += len(x); isl.append(np.full(len(t), len(nomes) - 1)); uv.append(g * esc * [1, -1]); mu.append(g)
    x, L, w, A = np.vstack(PP), np.vstack(LL), np.vstack(WW), np.vstack(T)
    fi, iv = pp.weld(L, 2e-5)
    q = Piece("corpo", x[fi], iv[A], A, np.vstack(uv), np.vstack(mu), "corpo", nomes, np.concatenate(isl))
    q.W = w[fi]; q.ligacao = L[fi]
    m = np.abs(q.ligacao[:, 0]) < 1e-5; q.P[m, 0] = 0.0
    ix = espelho_ossos(B); q.W[m] = 0.5 * (q.W[m] + q.W[m][:, ix])
    ok = pp.drop_small(q.P, q.T); q.T, q.A, q.isl = q.T[ok], q.A[ok], q.isl[ok]
    return q


def espelho_ossos(B):
    return [B.sk.names.index(n[:-2] + ("_r" if n.endswith("_l") else "_l")) if n.endswith(("_l", "_r")) else i for i, n in enumerate(B.sk.names)]


def espelho(B, q):
    """copia da direita com a mesma textura"""
    ix = espelho_ossos(B); n = len(q.P); o = q.copy(); sx = np.array([-1.0, 1, 1])
    o.P = np.vstack([q.P, q.P * sx]); o.N = np.vstack([q.N, q.N * sx]); o.W = np.vstack([q.W, q.W[:, ix]])
    o.T = np.vstack([q.T, q.T[:, [0, 2, 1]] + n]); o.A = np.vstack([q.A, q.A[:, [0, 2, 1]]]); o.isl = np.r_[q.isl, q.isl]
    if getattr(q, "ligacao", None) is not None:
        o.ligacao = np.vstack([q.ligacao, q.ligacao * sx])
    if q.col is not None:
        o.col = np.vstack([q.col, q.col])
    o.side = np.r_[np.ones(len(q.T), int), -np.ones(len(q.T), int)]; o.mirror = True
    if q.target:
        o.target = 2 * q.target
    # solda o meio
    P = o.P.copy(); P[np.abs(P[:, 0]) < 0.0006, 0] = 0.0
    fi, iv = pp.weld(P, 1e-5)
    o.T = iv[o.T]; o.P = P[fi]; o.W = o.W[fi]
    if getattr(o, "ligacao", None) is not None:
        o.ligacao = o.ligacao[fi]
    if o.col is not None:
        o.col = o.col[fi]
    ok = pp.drop_small(o.P, o.T); o.T, o.A, o.isl, o.side = o.T[ok], o.A[ok], o.isl[ok], o.side[ok]
    o.N = geo.vnormals(o.P, o.T)
    return o


def pele_mat(pele, fem, relevo, marca):
    """pele neutra (128 = o tom escolhido): relevo e cor das texturas do corpo original, sombra das dobras, rubor nas juntas; o pescoco
    e o colo saem da textura da cabeca. marca[0]: quanto os musculos aparecem (0 = pele lisa, 1 = bem marcados)"""
    cor = human.tex(human.TEX + ("T_Superhero_Female_Light_BaseColor.png" if fem else "T_Superhero_Male_Ligh.png")).astype(np.float32)
    ref = np.array([186.0, 134.0, 90.0]) if fem else np.array([180.0, 128.0, 84.0])
    mx, mn = cor.max(2), cor.min(2); pano = cv2.dilate(((mx - mn) / np.maximum(mx, 1) < 0.22).astype(np.uint8), np.ones((15, 15), np.uint8)).astype(np.float32)
    pano = cv2.GaussianBlur(pano, (0, 0), 4.0)[..., None]                    # a roupa pintada na textura original sai
    R = np.clip(cv2.GaussianBlur(cor, (0, 0), 1.5) / ref, 0.2, 1.6) * (1 - pano) + pano
    nrm = human.tex(human.TEX + ("T_Superhero_Female_Normal.png" if fem else "T_Superhero_Male_Normal.png")).astype(np.float32) / 127.5 - 1
    nrm = cv2.GaussianBlur(nrm, (0, 0), 1.5)

    def f(c):
        pc = c.pc; q, m = pc.P[pc.T], pc.mu[pc.A]
        e1, e2 = q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]; d1, d2 = m[:, 1] - m[:, 0], m[:, 2] - m[:, 0]
        det = d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0]; det = np.where(np.abs(det) < 1e-14, 1e-14, det)
        tu = nrmz((e1 * d2[:, 1:2] - e2 * d1[:, 1:2]) / det[:, None]); tv = nrmz((e2 * d1[:, 0:1] - e1 * d2[:, 0:1]) / det[:, None])
        n3 = cp.amostra(nrm, c.mu); mk = marca[0]; k = (0.60 + 0.80 * mk) if fem else 0.35 + 0.75 * mk
        Nd = nrmz(tu[c.face] * n3[:, 0:1] * k - tv[c.face] * n3[:, 1:2] * k + c.N * np.maximum(n3[:, 2:3], 0.3))
        hemi = lambda N: 0.60 + 0.40 * (0.5 + 0.5 * N[:, 1]) + 0.05 * np.abs(N[:, 2])
        luz = np.clip((hemi(Nd) / hemi(c.Nl)) ** 1.9, 0.62, 1.30)
        nm = np.array(pc.islands)[c.isl]; corpo_ = ~np.isin(nm, ("palma", "sola", "dorso", "pe"))
        if mk > 0:                                                                 # vale escuro, crista clara, e a luz que vem de cima
            h, lz = relevo.ve(c.lig); f_ = mk * corpo_ * (0.12 + 0.88 * sst(0.003, 0.026, relevo.costura.query(c.lig)[0]))      # some na emenda das ilhas, senao ela aparece
            if fem:                                                                # junto com o relevo dela mesma; a barriga e desenhada aqui (a do homem, encolhida, virava manchas)
                x_, y_ = np.abs(c.lig[:, 0]), c.lig[:, 1]; xl = 0.055 + 0.16 * (y_ - 1.10); g_ = lambda a, l: np.exp(-(a / l) ** 2)
                b_ = -3.4 * g_(x_, 0.0060) - 2.9 * g_(x_ - xl, 0.0105) - 1.9 * g_(y_ - 1.128, 0.0070) * sst(xl, xl - 0.012, x_) + 1.5 * g_(x_ - 0.030, 0.014) * (1 - g_(y_ - 1.128, 0.014)) + 1.0 * g_(x_ - 0.088, 0.018)
                q_ = sst(-0.01, 0.03, c.lig[:, 2]) * sst(0.125, 0.105, x_) * sst(1.22, 1.17, y_) * (nm == "tronco"); h = h * (1 - q_) + b_ * q_; lz = 1 + (lz - 1) * (1 - q_)
                h = 0.88 * h + 1.0 * cp.amostra(ms.altura(True)[0][..., None], c.mu)[:, 0]
            marcado = np.exp(np.clip(h, -6.0, 3.5) * 0.112) * np.clip(lz, 0.5, 1.6) ** 1.5; marcado = np.where(marcado > 1, 1 + (marcado - 1) * 0.40, marcado)      # brilho fraco: pele, nao metal
            luz = luz * np.clip(marcado, 0.48, 1.20) ** f_
        r = cp.amostra(R, c.mu); l = r.mean(1)
        S = np.ones((len(c.P), 3)) * (np.clip(l, 0.6, 1.15) ** (0.42 if fem else 0.50))[:, None]
        amb = (0.52 + 0.48 * np.clip(c.ao, 0, 1)) * (0.90 + 0.10 * c.sky) * np.clip(1 + 0.9 * c.cur, 0.80, 1.12)
        sh = amb * luz
        S *= np.stack([sh ** 0.80, sh ** 0.97, sh ** 1.03], -1)                    # a sombra da pele puxa para o vermelho
        J = pc.juntas; P = c.P
        quente = np.zeros(len(P))
        for a, raio, forca in (("lowerarm_l", 0.055, 0.8), ("calf_l", 0.070, 0.8), ("hand_l", 0.030, 0.25), ("ball_l", 0.050, 0.8), ("foot_l", 0.050, 0.35)):
            quente = np.maximum(quente, forca * np.exp(-(np.linalg.norm(P - J[a], axis=1) / raio) ** 2))
        for a in ("index", "middle", "ring", "pinky", "thumb"):
            for i in "123":
                quente = np.maximum(quente, 0.7 * np.exp(-(np.linalg.norm(P - J["%s_0%s_l" % (a, i)], axis=1) / 0.013) ** 2))
        quente = np.maximum(quente, np.isin(nm, ("palma", "sola")) * 0.9)
        S *= 1 + quente[:, None] * np.array([0.035, -0.075, -0.070])
        S *= 1 + (np.isin(nm, ("palma", "sola")) * 0.05)[:, None]
        m1, m2, m3 = cp.ruido(P, 1, 0.060), cp.ruido(P, 2, 0.022), cp.ruido(P, 3, 0.008)
        S *= (1 + 0.020 * m1 + 0.018 * m2 + 0.022 * m3)[:, None] * (1 + m1[:, None] * np.array([0.010, -0.014, -0.012]))
        if not fem:                                                                # pelos claros no antebraco, na canela e no peito
            pl = np.maximum(sst(0.30, 0.65, (P - J["lowerarm_l"]) @ nrmz((J["hand_l"] - J["lowerarm_l"])[None])[0] / 0.25) * (nm == "braco"),
                            (nm == "perna") * sst(0.62, 0.40, P[:, 1]) * sst(0.10, 0.18, P[:, 1]))
            pl = np.maximum(pl, (nm == "tronco") * 0.8 * np.exp(-(P[:, 0] / 0.055) ** 2 - ((P[:, 1] - 1.375) / 0.055) ** 2) * (P[:, 2] > 0))
            S *= 1 - (pl * (0.055 + 0.075 * cp.ruido(P * [1, 0.35, 1], 5, 0.0042)))[:, None] * np.array([0.8, 1.0, 1.0])
        yu = 1.090 if fem else 1.086; dx, dy = P[:, 0] / 0.0052, (P[:, 1] - yu) / 0.0085; fr = (P[:, 2] > 0.02)          # umbigo
        S *= 1 - (np.exp(-(dx ** 2 + dy ** 2) ** 1.4) * 0.62 * fr)[:, None] * np.array([0.75, 1.0, 1.0]); S *= 1 + (np.exp(-((P[:, 0] / 0.010) ** 2 + ((P[:, 1] - yu + 0.0115) / 0.0045) ** 2)) * 0.09 * fr)[:, None]
        S *= 1 - (np.exp(-((P[:, 0] / 0.013) ** 2 + ((P[:, 1] - yu - 0.0100) / 0.0060) ** 2)) * 0.10 * fr)[:, None]
        t, d, a, q = pele.cor(c.lig); fim = np.interp(a, cm.COLO_ANG, cm.COLO_FIM[fem])
        w = sst(0.95, 0.30, q / fim) * sst(0.030, 0.012, d); S += (t - S) * w[:, None]
        return S * 128.0
    return f


# ---------------------------------------------------------------- calcao

def simula_calcao(B, sp, log=lambda *a: None):
    """meia peca costurada em volta do quadril e da coxa esquerda; o meio fica preso no plano x = 0"""
    bN = B.pose_body(B.skin(B.local0)); bT = B.noHand; h = sp["h"]; cl = gm.Cloth(); off = {}; pans = {}
    lisa = pp.corpo_radial(bN[:len(B.wP)], B.torso, sp["yc"] - 0.02, sp["yw"] + 0.03, -0.020, dy=0.015)
    for bk in (False, True):
        cnt = {k: len(v) - 1 for k, v in pans["f"].seg.items()} if pans else None
        pn, (ys, inn, out) = sr.pants_panel(sp, h, bk, cnt); xm, y = pn.P[:, 0], pn.P[:, 1]
        i0 = np.interp(-y, -ys, inn, left=0.0); o0 = np.interp(-y, -ys, out); k = sst(sp["yc"] + 0.02, sp["yc"] - 0.05, y)
        # comeca ja em volta do corpo: elipse do quadril em cima, um tubo por perna embaixo
        sg = -1.0 if bk else 1.0; zc = -0.035
        a = np.clip(np.maximum(xm, 0) / np.maximum(o0, 1e-6), 0, 1) * np.pi / 2
        az = np.pi - a if bk else a; r = lisa(np.maximum(y, sp["yc"]), az) + 0.007
        xh, zh = r * np.sin(az), -0.020 + r * np.cos(az)
        g = np.pi * (1 - np.clip((xm - i0) / np.maximum(o0 - i0, 1e-6), 0, 1)); xl, zl = 0.116 + 0.112 * np.cos(g), zc + sg * 0.135 * np.sin(g)
        x = np.maximum(xh * (1 - k) + xl * k, 0.002); z = zh * (1 - k) + zl * k + sg * np.minimum(xm, 0) * (1 - k) * 0.9
        n = "k" if bk else "f"
        off[n] = cl.add(pn, np.c_[x, y, z], "l" + n, flip=bk); pans[n] = pn
    for s in ("fora", "dentro"):
        cl.sew(pans["f"].seg[s] + off["f"], pans["k"].seg[s] + off["k"])
    m = np.zeros(len(cl.x))
    for q in "fk":
        m[pans[q].seg["centro"] + off[q]] = 1
    cl.attr["meio"] = m; cl.x[m > 0.5, 0] = 0
    cl.finish(bend_c=sp["bend"] * 40)
    still = lambda n: np.repeat(bN[None], n + 1, 0); th = sp["thick"]; g0 = cl.seam_gap()
    R = Ring(bN, B.torso, (0, sp["yw"] - 0.012, -0.02), (0, 1, 0), rmax=0.30, pad=0.004)

    def aro():
        i = np.nonzero(cl.uv[:, 1] > sp["yw"] - 0.026)[0]
        return [(R, i, cl.uv[i, 1] - (sp["yw"] - 0.012), 0.0, None)]
    cl.run(still(60), bT, sl0=g0, sl1=0.0, gravity=0.0, damp=8.0, thick=th, fric=0.1)
    cinch(cl, aro(), bN, bT, steps=14, frames=4, gravity=3.0, damp=5.0, thick=th, selfd=0.009, fric=0.15)
    tg, tk = hold(cl, aro())
    cl.run(still(70), bT, gravity=9.8, damp=3.0, thick=th, selfd=0.009, fric=0.12, tgt0=tg, tgt1=tg, tk=tk)
    cl.refine(bend_c=sp["bend"] * 10); tg, tk = hold(cl, aro())
    cl.run(still(12), bT, gravity=9.8, damp=6.0, thick=th - 0.0008, selfd=0.0055, fric=0.25, tgt0=tg, tgt1=tg, tk=tk, sub=20)
    tg, tk = hold(cl, aro())
    cl.run(still(60), bT, gravity=9.8, damp=2.5, thick=th - 0.0008, selfd=0.0055, fric=0.35, tgt0=tg, tgt1=tg, tk=tk, sub=20)
    log("  calcao: %d vertices, costura %.1f mm" % (len(cl.x), 1000 * cl.seam_gap().max()))
    return dict(cl=cl, body=bN, sp=sp, R=R)


# ---------------------------------------------------------------- corpete

CORP = dict(barra=1.158, frente=1.362, costas=1.352, axila=1.318, alca=(0.071, 0.101), alca_y=1.408, alca_yk=1.356, folga=0.0042)


def decote(P, c=CORP):
    """> 0 fora do corpete: acima do decote (redondo na frente, reto nas costas), da cava e abaixo da barra. P na pose das roupas"""
    x, y, z = np.abs(P[:, 0]), P[:, 1], P[:, 2]
    a0, a1 = c["alca"]
    f = z > -0.030
    # frente: do meio ate a alca em curva; costas: reto com os cantos arredondados
    t = np.clip(x / a0, 0, 1.2)
    top_f = c["frente"] + (c["alca_y"] - c["frente"]) * np.clip(t, 0, 1) ** 2.6
    top_k = c["costas"] + 0.004 * np.clip(t, 0, 1) ** 4
    # cava: da alca ate debaixo do braco
    u = np.clip((x - a1) / 0.045, 0, 1.6)
    cava_f = c["alca_y"] - (c["alca_y"] - c["axila"]) * np.clip(u, 0, 1) ** 0.55
    cava_k = c["alca_yk"] - (c["alca_yk"] - c["axila"]) * np.clip(u, 0, 1) ** 0.70
    lim = np.where(f, np.where(x < a0, top_f, np.where(x < a1, c["alca_y"], cava_f)), np.where(x < a0, top_k, np.where(x < a1, c["alca_yk"], cava_k)))
    return np.maximum(y - lim, c["barra"] - y)


def simula_corpete(B, bN, c=CORP, log=lambda *a: None):
    """meia casca em volta do tronco, um pouco menor que ele: a simulacao estica o pano por cima do busto e das costelas"""
    zc = -0.020; P = bN[:len(B.wP)]
    corpo = pp.Surf([(P, B.torso)]); lisa = pp.corpo_radial(P, B.torso, 1.10, 1.46, zc, dy=0.012, n=90, it=1)
    ys = np.arange(c["barra"] - 0.004, c["alca_y"] + 0.010, 0.0085); az = np.linspace(0, np.pi, 58)
    Y, A = np.meshgrid(ys, az, indexing="ij"); D = np.stack([np.sin(A), 0 * A, np.cos(A)], -1); O = np.stack([0 * A, Y, 0 * A + zc], -1)
    hit, p, n = corpo.cast((O + D * 0.5).reshape(-1, 3), (-D).reshape(-1, 3), 0.6)
    r = np.where(hit, np.hypot(p[:, 0], p[:, 2] - zc), np.nan).reshape(Y.shape); r = ar.preenche(r)
    h = lisa(Y, A); r = np.maximum(r + (h - r) * 0.62, r) + c["folga"]
    r = ar.alisa_grade(r, 2)
    G = O + D * r[..., None]; G[:, 0, 0] = 0; G[:, -1, 0] = 0
    s = np.c_[np.zeros(len(ys)), np.cumsum(np.linalg.norm(np.diff(G, axis=1), axis=2), 1)]; s = np.tile(s.mean(0), (len(ys), 1))
    q = pp.grid("corpete", G, np.stack([s, Y], -1), D, "corpete", mu=np.stack([s, Y], -1))
    pp.cut_piece(q, lambda x, mu, lab: decote(x, c))
    # molde = a propria casca, 3 % menor em volta
    cl = gm.Cloth(); cl.x = q.P.copy(); cl.uv = np.zeros((len(q.P), 2)); cl.T = q.T.copy(); cl.pan = np.zeros(len(q.P), int); cl.l0s = np.ones((len(q.P), 2)); cl.names = []
    cl.attr["meio"] = (np.abs(q.P[:, 0]) < 1e-6).astype(float)
    cl.finish(bend_c=3e-6)
    for E, l, sh in ((cl.E, "l0", 0.965), (cl.B, "b0", 0.965)):
        d = q.P[E[:, 0]] - q.P[E[:, 1]]; L = np.linalg.norm(d, axis=1); v = np.abs(d[:, 1]) / np.maximum(L, 1e-9); setattr(cl, l, L * (sh + (1.004 - sh) * v ** 2))
    cl.rest = q.P * 1.0
    pres = (q.P[:, 1] > c["alca_y"] - 0.012) & (q.P[:, 2] > -0.03); prek = (q.P[:, 1] > c["alca_yk"] - 0.010) & (q.P[:, 2] <= -0.03) & (np.abs(q.P[:, 0]) > c["alca"][0])
    tk = np.where(pres | prek, 0.25, 0.0); tg = cl.x.copy()
    bT = B.torso
    cl.run(np.repeat(P[None], 91, 0), bT, gravity=2.5, damp=5.0, thick=0.0034, fric=0.25, tgt0=tg, tgt1=tg, tk=tk, sub=20)
    log("  corpete: %d vertices" % len(cl.x))
    q.P = cl.x.copy(); q.N = geo.vnormals(q.P, q.T)
    U = ar.planifica(q.P, q.T)
    # os atributos da grade viram: uv = molde aberto, mu = (volta, altura) da casca antes de simular
    mu = np.zeros((len(q.P), 2)); mu[q.T.ravel()] = q.mu[q.A.ravel()]
    q.A = q.T.copy(); q.uv = U; q.mu = mu; q.islands = ["corpete"]; q.isl = np.zeros(len(q.T), int)
    return q


def alca(B, bN, c=CORP, n=12, alto=0.0030):
    """alca esquerda por cima do ombro: tres fileiras de pontos encostadas na pele. Devolve (grade, normais, u, v)"""
    P = bN[:len(B.wP)]; corpo = pp.Surf([(P, B.wT[P[B.wT][:, :, 1].mean(1) < 1.515])]); a0, a1 = c["alca"]; o = np.array([0.5 * (a0 + a1), 1.355, -0.035])
    yf, yk = c["alca_y"] - 0.010, c["alca_yk"] - 0.012; cols = []
    th = np.radians(np.linspace(0, 180, 181)); d = np.stack([0 * th, np.sin(th), np.cos(th)], 1)
    for lado in (-1, 0, 1):
        larg = np.interp(th, np.radians([0, 40, 140, 180]), [0.0145, 0.0155, 0.0155, 0.0170])
        O = np.c_[o[0] + 0.006 * np.sin(th) + lado * larg, np.full(len(th), o[1]), np.full(len(th), o[2])]
        hit, p, m = corpo.cast(O + d * 0.45, -d, 0.6); r = ((p - O) * d).sum(1); r[~hit] = np.nan; r = ar.preenche(r[None])[0]
        # por cima dos altos da pele, sem descer nos vales
        w = np.convolve(np.pad(r, 9, mode="edge"), np.ones(19) / 19, "valid"); r = np.maximum(r, w)
        cols.append(O + d * (r + alto + (0.0008 if lado == 0 else 0.0))[:, None])
    G = np.stack(cols, 1); m = G[:, 1]; f = m[:, 2] > -0.03; k = np.nonzero(np.where(f, m[:, 1] > yf, m[:, 1] > yk))[0]; G = G[k[0]:k[-1] + 1]
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(G[:, 1], axis=0), axis=1))]; t = np.linspace(0, s[-1], n)
    G = np.stack([np.stack([np.interp(t, s, G[:, j, i]) for i in range(3)], 1) for j in range(3)], 1)
    dv = np.gradient(G[:, 1], axis=0); N = nrmz(np.cross(dv, G[:, 2] - G[:, 0])); N *= np.sign((N * (G[:, 1] - o)).sum(1))[:, None]
    return G, N, t


# ---------------------------------------------------------------- pano pintado

def amassado(q, forca, seed, esc=(0.055, 0.030)):
    """rugas miudas de linho amassado na malha de alta: vao para a textura, nao para a malha do jogo"""
    P = q.P; h = np.zeros(len(P))
    for e, a, k in ((esc[0], 1.0, 0), (esc[1], 0.55, 1), (esc[1] * 0.55, 0.28, 2)):
        w = np.stack([cp.ruido(P, seed + 10 + k + j * 7, e * 1.7) for j in range(3)], -1)
        n = 1 - np.abs(cp.ruido(P * [1.0, 1.35, 1.0] + w * e * 0.45, seed + k, e)) * 2.2
        h += a * np.clip(n, -0.4, 1) ** 2 * np.sign(np.clip(n, -0.4, 1))
    bd = np.zeros(len(P), bool); e = gm.edges(q.T); T = np.sort(np.vstack([q.T[:, [0, 1]], q.T[:, [1, 2]], q.T[:, [2, 0]]]), 1)
    u, c = np.unique(T, axis=0, return_counts=True); bd[u[c == 1].ravel()] = True
    d = cKDTree(P[bd]).query(P)[0] if bd.any() else np.full(len(P), 1.0)
    q.P = P + q.N * (forca * (h - h.mean()) * sst(0.0, 0.012, d))[:, None]
    q.N = geo.vnormals(q.P, q.T)


def frente_lisa(q, sp, x0=0.045, x1=0.105):
    """a frente do calcao cai reta do cos ate o gancho: sem volume nem dobra no meio"""
    S = pp.Surf([(q.P, q.T)]); X = np.linspace(-0.15, 0.15, 101); Y = np.linspace(sp["yc"] - 0.055, sp["yw"] - 0.022, 90); G, H = np.meshgrid(X, Y)
    h, p, _ = S.cast(np.c_[G.ravel(), H.ravel(), np.full(G.size, 0.6)], (0, 0, -1.0), 1.2); Z = np.where(h, p[:, 2], np.nan).reshape(G.shape)
    for k in range(len(X)):                                                     # entre as pernas nao ha pano na frente
        c = Z[:, k]; fim = np.nanargmin(np.where(c > -0.01, Y, np.inf)); c[:fim] = np.nan
    N = Z.copy(); a, b = np.argmin(np.abs(X + 0.085)), np.argmin(np.abs(X - 0.085))
    for j in range(len(Y)):                                                     # de lado a lado: nada passa da linha das coxas
        if np.isfinite(N[j, a]) and np.isfinite(N[j, b]):
            t = np.clip((X - X[a]) / (X[b] - X[a]), 0, 1); corda = N[j, a] * (1 - t) + N[j, b] * t - 0.016 * np.sin(np.pi * t) * sst(Y[-1] - 0.01, Y[-1] - 0.06, Y[j]); m = (X > X[a]) & (X < X[b]); N[j, m] = np.fmin(N[j, m], corda[m])
    for k in range(len(X)):                                                     # de cima para baixo: o pano cai, nao volta para dentro
        i = np.nonzero(np.isfinite(N[:, k]))[0]
        if len(i) < 4:
            continue
        pt = []
        for j in i:
            while len(pt) > 1 and (Y[pt[-1]] - Y[pt[-2]]) * (N[j, k] - N[pt[-2], k]) - (N[pt[-1], k] - N[pt[-2], k]) * (Y[j] - Y[pt[-2]]) >= 0:
                pt.pop()
            pt.append(j)
        N[i, k] = np.interp(Y[i], Y[pt], N[pt, k])
    D = np.nan_to_num(N - Z) * sst(x1, x0, np.abs(X))[None]; D = gaussian_filter(D, (2.0, 2.5))
    P = q.P; D = map_coordinates(D, [(P[:, 1] - Y[0]) / (Y[1] - Y[0]), (P[:, 0] - X[0]) / (X[1] - X[0])], order=1, mode="nearest")
    f = np.interp(P[:, 2], [-0.030, 0.010], [0, 1]) * sst(Y[-1] + 0.012, Y[-1] - 0.012, P[:, 1])
    q.P = P + np.c_[np.zeros((len(P), 2)), D * f]; q.N = geo.vnormals(q.P, q.T)


def fios(c, x, y, seed):
    """cor do linho: trama aberta, com nos e fios mais grossos, manchas suaves"""
    col = LINHO * mt.linen(x, y, 1.45, seed)[:, None]
    g = mt.noise2(x, y, 0.0030, 0.055, seed + 21); h = mt.noise2(x, y, 0.055, 0.0030, seed + 22)
    col = col * (1 + 0.050 * np.clip(np.abs(g) - 0.45, 0, 1) * 2 - 0.045 * np.clip(np.abs(h) - 0.45, 0, 1) * 2)[:, None]
    big = mt.fbm3(c.P, 0.16, seed + 3)
    return col * (1 + 0.030 * big[:, None] * np.array([1.0, 0.4, -0.7]))


def pano(c, col, seam, st, fundo=None, clareia=None):
    sh = mt.shade_factor(c, k_side=0.34, k_cur=1.25)
    if clareia is not None:                                    # dobra funda demais: a sombra fica so sugerida
        sh = sh + (np.maximum(sh, 0.86) - sh) * clareia
    sh = sh * (1 - np.clip(seam, 0, 0.75))
    out = mt.wear(col, c.cur, 0.35) * sh[:, None]
    out = mt.mix(out, LINHO * 1.10 * sh[:, None], np.clip(st, 0, 1) * 0.70)
    # a sombra do linho e quente, nao cinza
    l = np.clip(sh, 0.3, 1.0)[:, None]
    out = out * np.concatenate([l ** -0.05, l ** 0.02, l ** 0.10], 1)
    if fundo is not None:
        out = mt.mix(out, np.array([62.0, 48.0, 37.0]) * (0.75 + 0.25 * np.clip(c.ao, 0, 1))[:, None], fundo)
    return out


def calcao_mat(sp, fem, ab, linhas):
    """ab: (altura de baixo, altura de cima) da abertura do lado; linhas: alturas dos ilhoses"""
    def f(c):
        u, y = c.mu[:, 0], c.mu[:, 1]; x, z = np.abs(c.P[:, 0]), c.P[:, 2]; au = np.abs(u)
        col = fios(c, u, y, 3); seam = np.zeros(len(u)); st = np.zeros(len(u))
        dh = y - sp["yb"]
        seam = np.maximum(seam, 0.34 * mt.line(dh - 0.0205, 0.0040)); st = np.maximum(st, mt.stitches(dh - 0.0165, u, 0.0026, 0.009))
        # franzido embaixo do cos
        fr = mt.noise2(u, y, 0.0105, 0.09, 8); w = np.exp(-np.clip(sp["yw"] - 0.026 - y, 0, 1) / (0.022 if fem else 0.034))
        col = col * (1 + 0.20 * fr * w)[:, None]; seam = np.maximum(seam, 0.40 * sst(0.012, 0.0, sp["yw"] - 0.026 - y))
        # costura do meio; na frente do homem, a vista com um botao
        meio = mt.line(x, 0.0040) * (y > sp["yc"] - 0.02); seam = np.maximum(seam, 0.42 * meio)
        if not fem:
            bx = np.maximum(x - 0.0165, 0.918 - y); st = np.maximum(st, mt.stitches(bx, y + x, 0.0026, 0.009) * (z > 0) * (y > 0.911)); seam = np.maximum(seam, 0.22 * mt.line(bx - 0.0035, 0.0040) * (z > 0) * (y > 0.905))
            r = np.hypot(x, y - 0.944) + (z < 0); bot = sst(0.0068, 0.0054, r)
        else:                                                                       # pences da frente e de tras
            for xp, y1 in ((0.075, 0.955), (0.120, 0.965)):
                seam = np.maximum(seam, 0.30 * mt.line(x - xp - (sp["yw"] - y) * 0.06, 0.0035) * sst(y1 - 0.01, y1 + 0.02, y))
        # abertura do lado, com ilhoses
        y0, y1 = ab; dentro = sst(y0 - 0.004, y0 + 0.004, y) * sst(y1 + 0.004, y1 - 0.004, y)
        meia = 0.0050 * np.sin(np.pi * np.clip((y - y0) / (y1 - y0), 0, 1)) ** 0.35 + 0.0004
        fundo = sst(meia + 0.0016, meia - 0.0012, au) * dentro
        seam = np.maximum(seam, 0.35 * mt.line(au - meia - 0.0022, 0.0030) * dentro); st = np.maximum(st, mt.stitches(au - 0.0185, y, 0.0026, 0.009) * dentro); seam = np.maximum(seam, 0.20 * mt.line(au - 0.0220, 0.0035) * dentro)
        seam = np.maximum(seam, 0.40 * mt.line(au, 0.0038) * (1 - dentro))
        for yy in linhas:
            fundo = np.maximum(fundo, sst(0.0044, 0.0026, np.hypot(au - 0.0115, y - yy)) * 0.85)
        out = pano(c, col, seam, st, fundo, 0.72 * np.exp(-(x / 0.060) ** 2) * (z > 0) * sst(0.80, 0.87, y))
        if not fem:
            out = mt.mix(out, np.array([104.0, 78.0, 54.0]) * (1 + 0.35 * sst(0.0030, 0.0050, r))[:, None], bot * (z > 0)); out = mt.mix(out, np.array([48.0, 34.0, 24.0]), sst(0.0014, 0.0008, np.abs(x - 0.0016) + 0.5 * np.abs(y - 0.944)) * (z > 0))
        return out
    return f


def cos_mat():
    def f(c):
        s, v = c.mu[:, 0], c.mu[:, 1]
        col = fios(c, s, v, 5); col = col * (1 + 0.13 * mt.noise2(s, v, 0.0085, 0.05, 12) + 0.05 * mt.noise2(s, v, 0.0045, 0.03, 13))[:, None]
        st = np.maximum(mt.stitches(v - 0.0088, s, 0.0024, 0.008), mt.stitches(v + 0.0088, s, 0.0024, 0.008)); seam = 0.26 * np.maximum(mt.line(v - 0.0060, 0.0036), mt.line(v + 0.0060, 0.0036))
        return pano(c, col, seam, st)
    return f


def corpete_mat(corte, linhas):
    def f(c):
        s, y = c.mu[:, 0], c.mu[:, 1]; x, z = np.abs(c.P[:, 0]), c.P[:, 2]
        col = fios(c, s, y, 7); seam = np.zeros(len(s)); st = np.zeros(len(s))
        dh = y - corte["barra"]; seam = np.maximum(seam, 0.34 * mt.line(dh - 0.0190, 0.0040)); st = np.maximum(st, mt.stitches(dh - 0.0150, s, 0.0026, 0.009))
        # debrum do decote e da cava: rolinho claro e a costura por fora
        d = c.borda; seam = np.maximum(seam, 0.42 * mt.line(d - 0.0075, 0.0034)); col = col * (1 + 0.10 * sst(0.0072, 0.0050, d) * sst(0.0, 0.0022, d))[:, None]
        st = np.maximum(st, mt.stitches(d - 0.0120, s + y, 0.0024, 0.009))
        az = np.degrees(np.arctan2(x, z + 0.020))
        # recortes: do ombro ao busto e dali ate a barra; lado; costas
        sr_ = np.interp(y, [1.158, 1.215, 1.270, 1.325, 1.365, 1.410], [0.058, 0.064, 0.082, 0.101, 0.100, 0.092])
        for q, k in ((s - sr_, 0.34), ((az - 96) * 0.0021, 0.36), ((az - 150 - (y - 1.25) * 40) * 0.0022, 0.30)):
            frente = 1.0
            seam = np.maximum(seam, k * mt.line(q, 0.0036) * frente); st = np.maximum(st, mt.stitches(np.abs(q) - 0.0052, y, 0.0022, 0.009) * 0.8)
        seam = np.maximum(seam, 0.36 * mt.line(x, 0.0036) * (z < 0))
        # abertura da frente: forro escuro no fundo, beirada dobrada, ilhoses
        fz = z > 0; meia = np.interp(y, [1.158, 1.25, 1.362], [0.0032, 0.0040, 0.0062])
        fundo = sst(meia + 0.0016, meia - 0.0012, x) * fz; seam = np.maximum(seam, 0.36 * mt.line(x - meia - 0.0024, 0.0032) * fz)
        st = np.maximum(st, mt.stitches(x - 0.0200, y, 0.0026, 0.009) * fz); seam = np.maximum(seam, 0.24 * mt.line(x - 0.0235, 0.0038) * fz)
        for yy in linhas:
            fundo = np.maximum(fundo, sst(0.0044, 0.0026, np.hypot(x - 0.0125, y - yy)) * 0.85 * fz)
        return pano(c, col, seam, st, fundo)
    return f


def alca_mat():
    def f(c):
        s, v = c.mu[:, 0], c.mu[:, 1]; col = fios(c, v, s, 9)
        st = mt.stitches(np.abs(v) - 0.0105, s, 0.0024, 0.009); seam = np.maximum(0.26 * mt.line(np.abs(v) - 0.0130, 0.0030), 0.16 * mt.line(v, 0.0030))
        return pano(c, col, seam, st)
    return f


# ---------------------------------------------------------------- cordoes

def cruz(A, nA, C, nC, rad=0.0021, alto=0.0032):
    """cordao cruzado entre duas fileiras de ilhoses"""
    out = []
    for k in range(len(A) - 1):
        for a, na, b, nb, z in ((A[k], nA[k], C[k + 1], nC[k + 1], 0.0), (C[k], nC[k], A[k + 1], nA[k + 1], 0.0014)):
            out.append(pp.tube("c", np.array([a + na * (alto + z), b + nb * (alto + z)]), rad, CORDAO, nrm0=nrmz((na + nb)[None])[0]))
    return out


def laco(o, X, Z, w, h, t1, t2, rad=0.0022, abre=0.25, cai=None, surf=None, larg=1.0):
    """laco de cordao: no em o, alcas para +-X que caem, duas pontas. Z = para fora; cai(p) encosta os pontos no que esta atras"""
    Y = np.array([0, 1.0, 0]); X = nrmz(np.asarray(X, float)[None])[0]; Z = nrmz(np.asarray(Z, float)[None])[0]; out = []
    enc = (lambda p, off: p) if cai is None else cai
    for sg, k in ((1, 1.0), (-1, 0.92)):
        q = np.array([(0, 0, 0.002), (0.45, 0.10, 0.007), (0.95, -0.12, 0.008), (1.02, -0.55, 0.005), (0.72, -1.0, 0.004), (0.35, -0.62, 0.005), (0.02, -0.05, 0.003)])
        P = o + np.outer(q[:, 0] * w * sg * k, X) + np.outer(q[:, 1] * h * k, Y) + np.outer(q[:, 2], Z)
        out.append(pp.tube("c", enc(P, q[:, 2] * 0.6 + 0.002), rad, CORDAO, nrm0=Z))
    for sg, L in ((1, t1), (-1, t2)):
        t = np.array([0, 0.30, 0.65, 1.0]); P = o + np.outer(sg * abre * L * t * (1.15 - 0.35 * t) * larg, X) - np.outer(L * t, Y) + np.outer(0.003 + 0.002 * t, Z)
        out.append(pp.tube("c", enc(P, np.full(4, 0.0030)), np.array([rad, rad * 0.95, rad * 0.95, rad * 1.25]), CORDAO, nrm0=Z))
    no = pp.tube("c", np.array([o - X * 0.0036 + Z * 0.004, o + X * 0.0036 + Z * 0.004]), 0.0040, tuple(0.94 * np.array(CORDAO)), sides=4, nrm0=Z)
    return out + [no]


def encosta(surf, D):
    """leva os pontos para cima da superficie, olhando na direcao -D"""
    D = nrmz(np.asarray(D, float)[None])[0]

    def f(P, off):
        hit, p, n = surf.cast(P + D * 0.25, -D, 0.45); q = P.copy()
        a = ((p - P) @ D) + off; k = hit & (np.abs(a) < 0.06); q[k] = P[k] + D * a[k][:, None]
        return q
    return f


# ---------------------------------------------------------------- montagem

bc.REGIAO.update(corpo=1, calcao=5, cos=5, corpete=5, alcinha=5, amarra=6)
ALVO = dict(m=dict(tronco=330, ombros=84, braco=250, dorso=120, palma=70, perna=180, pe=100, sola=20, calcao=330, corpete=0),
            f=dict(tronco=220, ombros=70, braco=200, dorso=116, palma=66, perna=186, pe=100, sola=20, calcao=300, corpete=300))


def acima_da_base(cb, P):
    """distancia da base do pescoco, positiva acima dela"""
    d, i = cKDTree(cb.anel).query(P)
    return np.where(P[:, 1] > cb.anel[i, 1], d, -d)


def monta(key, log=print):
    fem = key == "f"; B, Ln, bN = posto(key); S = B.skin(Ln); pele = Pele(key); cb = pele.cb; sp = dict(CALCAO[key]); nb = len(B.wP); P0 = bN[:nb]
    BW = bc.body_weights(B); tors = B.vcls == 0; esq = tors & (P0[:, 0] > -0.012); J = {n: (S[B.idx[n]] @ np.r_[B.sk.J[B.idx[n]], 1.0])[:3] for n in B.sk.names}

    # ---- o que aparece do corpo
    ycos = sp["yw"] - 0.022

    def corte(c, nm):
        if nm == "ombros":
            return [lambda p: acima_da_base(cb, p) - 0.026]
        if nm == "perna":
            return [lambda p: p[:, 1] - (sp["yb"] + 0.065), lambda p: ycos - p[:, 1]]
        if nm == "tronco":
            return [lambda p: ycos - p[:, 1]] if not fem else [lambda p: np.maximum(-decote(p) - 0.022, ycos - p[:, 1])]
        return []
    q = corpo_piece(B, P0, key, corte); q.N = geo.vnormals(q.P, q.T)
    # a unha usa um ponto da pele do dorso da mao
    un = [i for i, n in enumerate(q.islands) if n == "unha"]; dorso = q.islands.index("dorso")
    if un:
        k = np.isin(q.isl, un); al = J["middle_01_l"]; kd = q.isl == dorso; i = np.argmin(np.linalg.norm(q.P[q.T[kd]].mean(1) - al, axis=1)); q.A[k] = q.A[kd][i][0]; q.isl[k] = dorso
        fica = [i for i in range(len(q.islands)) if i not in un]; r = np.zeros(len(q.islands), int); r[fica] = np.arange(len(fica)); q.isl = r[q.isl]; q.islands = [q.islands[i] for i in fica]
    q.dens = dict(tronco=1.0, ombros=1.0, braco=0.86, dorso=0.95, palma=0.62, perna=0.80, pe=0.80, sola=0.35)
    corpo = espelho(B, q)
    # junto do pescoco: a beirada de cima mergulha na pele do pescoco
    sd = acima_da_base(cb, corpo.ligacao); _, d, a, _ = pele.cor(corpo.ligacao)
    off = np.interp(sd, [-0.03, 0.0, 0.010, 0.024], [0.0, 0.0006, 0.0002, -0.0030]) * (d < 0.03)      # (o colo da cabeca nao aparece junto: REG_COLO)
    corpo.P = corpo.P + corpo.N * off[:, None]; corpo.N = geo.vnormals(corpo.P, corpo.T); corpo.mat = "corpo"; corpo.juntas = J
    BM = gm.Posed("m") if fem else None; relevo = ms.Relevo(B, BW, BM); marca = [0.0]
    usa = np.zeros((len(corpo.ligacao), len(corpo.islands)), bool); usa[corpo.T.ravel(), np.repeat(corpo.isl, 3)] = True; relevo.costura = cKDTree(corpo.ligacao[usa.sum(1) > 1])
    ps = [corpo]; mats = dict(corpo=pele_mat(pele, fem, relevo, marca)); mats["marca"] = marca

    # ---- calcao
    r = simula_calcao(B, sp, log); cal = pp.pants_piece(r, junta=1e-5); cal.name = cal.mat = "calcao"; cal.islands = ["calcao"]; cal.isl = np.zeros(len(cal.T), int)
    e = cal.side > 0
    ab = (0.768, 0.940) if not fem else (0.822, 0.985); linhas = np.linspace(ab[0] + 0.012, ab[1] - 0.012, 6)
    hb = 0.029 if not fem else 0.026; topo = r["R"].c[1] - hb * 0.5 + 0.010; al_ = r["R"].coords(cal.P); per = np.abs(al_[0]) < hb * 0.5 + 0.004; polar = (al_[1][per], al_[2][per])
    cal = pp.cut_piece(cal, lambda x, mu, lab: x[:, 1] - topo); cal.side = np.where(cal.P[cal.T][:, :, 0].mean(1) > 0, 1, -1); e = cal.side > 0      # debaixo do cos nao ha pano
    if not fem:
        frente_lisa(cal, sp)
    amassado(cal, 0.0016 if fem else 0.0021, 40 if fem else 31)
    so = np.unique(cal.T[e]); W = np.zeros((len(cal.P), BW.shape[1])); W[so] = bc.near_w(cal.P[so], P0[esq], BW[esq], 10)
    ix = espelho_ossos(B); kd = cKDTree(cal.P[so] * [-1, 1, 1]); ou = np.setdiff1d(np.unique(cal.T), so); W[ou] = W[so[kd.query(cal.P[ou])[1]]][:, ix]
    meio = np.abs(cal.P[:, 0]) < 1e-6; W[meio] = 0.5 * (W[meio] + W[meio][:, ix]); W = assar.smooth_v(W, cal.T, 8, len(cal.P)); cal.W = W / np.maximum(W.sum(1, keepdims=True), 1e-9)
    cal.flags |= 2; cal.dens = 0.98; ps.append(cal); mats["calcao"] = calcao_mat(sp, fem, ab, linhas)
    # cos: faixa por cima do franzido
    R = r["R"]; tb = np.linspace(-np.pi, np.pi, 49)[:-1]
    rm = np.array([polar[0][np.abs((polar[1] - x + np.pi) % (2 * np.pi) - np.pi) < 0.14].max() for x in tb]); rm = pp.smooth_loop(np.maximum(np.minimum(rm, R.rad(tb) + 0.004), R.rad(tb))[:, None], 3)[:, 0]
    rb = lambda x: np.interp(x, tb, rm, period=2 * np.pi) + 0.0004
    a_, r_, t_ = R.coords(cal.P); k = sst(-hb * 0.5 - 0.004, -hb * 0.5 + 0.001, a_); cal.P = R.point(a_, r_ * (1 - k) + np.minimum(r_, rb(t_) - 0.0010 - 1.1 * np.clip(a_ + hb * 0.5, 0, 0.012)) * k, t_); cal.N = geo.vnormals(cal.P, cal.T)      # o pano nao fura o cos
    pl_ = pp.Surf([(P0, B.torso)]); nt = 28; t = np.arange(nt) / nt * 2 * np.pi; rad = np.outer(np.cos(t), R.u) + np.outer(np.sin(t), R.v); fil = []
    for a_, dr in ((-hb / 2, 0.0026), (0.0, 0.0040), (hb / 2, 0.0026), (hb / 2 - 0.003, -0.0040)):
        O = R.c + R.n * a_; h_, p_, _ = pl_.cast(O + rad * 0.45, -rad, 0.45); rs = np.where(h_, ((p_ - O) * rad).sum(1), np.nan); rs = ar.preenche(rs[None])[0]
        rs = np.maximum(rs, pp.smooth_loop(rs[:, None], 3)[:, 0]) + 0.0016; mist = 0.0 if a_ > 0.004 else 0.55 if a_ == 0 else 1.0
        fil.append(np.maximum(rs, rb(t) * mist + rs * (1 - mist)) + dr)
    Gc = np.array([R.point(np.full(nt, a_), r_, t) for a_, r_ in zip((-hb / 2, 0.0, hb / 2, hb / 2 - 0.003), fil)]); per_ = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.vstack([Gc[1], Gc[1][:1]]), axis=0), axis=1))]
    UVc = np.stack([np.tile(per_, (4, 1)), np.tile(np.array([-hb / 2, 0.0, hb / 2, hb / 2 + 0.003])[:, None], (1, nt + 1))], -1); Oc = np.stack([nrmz(rad + R.n * k_) for k_ in (-0.35, 0.0, 0.45, 1.6)])
    cos_ = pp.grid("cos", Gc, UVc, Oc, "cos", closed=True, dens=0.98); cos_.N = Oc.reshape(-1, 3); cos_.W = bc.near_w(cos_.P, P0[tors], BW[tors], 8); ps.append(cos_); mats["cos"] = cos_mat()
    pano_ = [cal, cos_]; cord = []
    surf = pp.Surf([(p.P, p.T) for p in pano_])
    # cordao cruzado dos lados: ilhoses na frente e atras da abertura
    xo = lambda n: (lambda uv: lambda y: np.interp(y, uv[np.argsort(uv[:, 1]), 1], uv[np.argsort(uv[:, 1]), 0]))(r["cl"].uv[r["cl"].lines[n + ":fora"]])
    pf, nf = pp.pat2xyz(r, [(xo("lf")(y) - 0.0115, y) for y in linhas], 0); pk, nk = pp.pat2xyz(r, [(xo("lk")(y) - 0.0115, y) for y in linhas], 1)
    lado = cruz(pf[::-1], nf[::-1], pk[::-1], nk[::-1])
    o = 0.5 * (pf[0] + pk[0]) + np.array([0.0045, -0.010, 0]); lat = encosta(surf, (1.0, 0.0, 0.0))
    if fem:                                                                     # laco em cima, pontas compridas embaixo
        oc = 0.5 * (pf[-1] + pk[-1]) + np.array([0.005, 0.012, 0]); lado += laco(oc, (0, 0, 1.0), (1.0, 0.15, 0), 0.030, 0.034, 0.075, 0.062, cai=lat)
        lado += laco(o, (0, 0, 1.0), (1.0, 0, 0), 0.020, 0.024, 0.085, 0.072, cai=lat)
    else:
        lado += laco(o, (0, 0, 1.0), (1.0, 0, 0), 0.036, 0.042, 0.100, 0.086, cai=lat)
    lado = pp.join("amarra_l", lado); cord.append(lado)
    if not fem:                                                                 # cordao do cos
        fr = encosta(surf, (0, 0, 1.0)); zf = surf.cast([(0, sp["yw"] - 0.014, 0.5)], (0, 0, -1.0), 0.8)[1][0]
        cord.append(pp.join("amarra_f", laco(zf + [0, 0, 0.0025], (1.0, 0, 0), (0, 0, 1.0), 0.048, 0.046, 0.098, 0.112, rad=0.0025, cai=fr, abre=0.10)))
    # ---- corpete
    if fem:
        t = simula_corpete(B, bN, log=log); Wt = bc.near_w(t.P, P0[esq], BW[esq], 10); t.W = assar.smooth_v(Wt, t.T, 6, len(t.P)); t.W /= t.W.sum(1, keepdims=True); t.target = ALVO[key]["corpete"]
        ar_ = [a for a in np.unique(t.T)]; q3 = np.sort(np.vstack([t.T[:, [0, 1]], t.T[:, [1, 2]], t.T[:, [2, 0]]]), 1); u, n_ = np.unique(q3, axis=0, return_counts=True); u = u[n_ == 1]
        m = 0.5 * (t.P[u[:, 0]] + t.P[u[:, 1]]); u = u[(np.abs(m[:, 0]) > 0.0015) & (t.mu[u].mean(1)[:, 1] > CORP["barra"] + 0.006)]; bo = np.vstack([t.P[u[:, 0]] + (t.P[u[:, 1]] - t.P[u[:, 0]]) * k for k in np.linspace(0, 1, 6)])
        amassado(t, 0.0010, 55, (0.050, 0.026)); mu, uv = t.mu, t.uv; t = espelho(B, t); t.name = t.mat = "corpete"; t.dens = 1.05; t.flags |= 2; t.kd = cKDTree(np.vstack([bo, bo * [-1, 1, 1]])); ps.append(t)
        il = np.linspace(CORP["frente"] - 0.012, CORP["barra"] + 0.022, 8); base = corpete_mat(CORP, il)

        def corp(c):
            c.borda = c.pc.kd.query(c.P)[0]
            return base(c)
        mats["corpete"] = corp
        su = pp.Surf([(t.P, t.T)]); pt = np.array([(0.0125, y, 0.5) for y in il]); h, p, n = su.cast(pt, (0, 0, -1.0), 0.8); sx = np.array([-1.0, 1, 1])
        fcord = cruz(p, n, p * sx, n * sx); fim = 0.5 * (p[-1] + p[-1] * sx) + [0, -0.012, 0.004]
        tudo = pp.Surf([(t.P, t.T), (cos_.P, cos_.T), (cal.P, cal.T), (corpo.P, corpo.T)]); ff = encosta(tudo, (0, 0, 1.0))
        fcord += laco(fim, (1.0, 0, 0), (0, 0, 1.0), 0.034, 0.046, 0.165, 0.180, rad=0.0023, cai=ff, abre=0.07); cord.append(pp.join("amarra_f", fcord))
        Ga, na, sa = alca(B, bN); pa = Ga[:, 1]; UVa = np.stack([np.tile(sa[:, None], (1, 3)), np.tile([[-0.0155, 0.0, 0.0155]], (len(sa), 1))], -1)
        al = pp.grid("alcinha", Ga, UVa, np.tile(na[:, None], (1, 3, 1)), "alcinha", two=True); al.N = nrmz(np.tile(na[:, None], (1, 3, 1)) + nrmz((Ga - Ga[:, 1:2]).reshape(-1, 3)).reshape(Ga.shape) * [[[0.45], [0], [0.45]]]).reshape(-1, 3); al.W = bc.near_w(al.P, P0[esq | (B.vcls == 1) & (P0[:, 0] > 0)], BW[esq | (B.vcls == 1) & (P0[:, 0] > 0)], 8)
        al.dens = 0.95; al = espelho(B, al); ps.append(al); mats["alcinha"] = alca_mat()
        k = 1; fa = encosta(pp.Surf([(t.P, t.T), (al.P, al.T), (corpo.P, corpo.T)]), na[k] + [0, 0, 0.6])
        cord.append(pp.join("amarra_a", laco(pa[0] + na[0] * 0.004 + [0, 0.006, 0], (1.0, 0, -0.25), na[1] + [0, 0, 0.5], 0.019, 0.020, 0.036, 0.030, rad=0.0020, cai=fa)))
    # a pele debaixo do pano fica um pouco para dentro
    pp.hide_under(corpo, [p for p in ps if p.name in ("calcao", "corpete", "cos")], 0.0065, reach=0.03, it=1); pp.hide_under(corpo, [p for p in ps if p.name == "alcinha"] or [cos_], 0.0050, reach=0.02, it=0); corpo.N = geo.vnormals(corpo.P, corpo.T)
    # pesos dos cordoes: os da pele ou do pano embaixo
    sup = np.vstack([p.P for p in ps[1:]] + [P0[tors]]); sw = np.vstack([p.W for p in ps[1:]] + [BW[tors]])
    for k in cord:
        k.W = bc.near_w(k.P, sup, sw, 8)
        if k.name != "amarra_f":
            k = espelho(B, k); k.name = "amarra"
        else:
            k.name = "amarra"
        k.flags = 0; ps.append(k)
    for i, k in enumerate([p for p in ps if p.name == "amarra"]):
        k.name = "amarra_%d" % i
    return B, Ln, bN, ps, mats


def reduz(ps, key):
    """malha do jogo: o corpo com um alvo por parte"""
    lows = {}
    for pc in ps:
        if pc.name == "corpo":
            # reduz o lado esquerdo e espelha: as duas metades ficam iguais e a linha do meio nao abre
            e = pc.side > 0; T, A, g = pc.T[e], pc.A[e], pc.isl[e]; meio = np.abs(pc.P[:, 0]) < 1e-7
            tot = sum(ALVO[key][n] for n in pc.islands); a = np.linalg.norm(np.cross(pc.P[T[:, 1]] - pc.P[T[:, 0]], pc.P[T[:, 2]] - pc.P[T[:, 0]]), axis=1); w = np.ones(len(pc.P))
            for i, n in enumerate(pc.islands):
                v = np.unique(T[g == i]); w[v] = np.maximum(w[v] * 0, (ALVO[key][n] / max(a[g == i].sum(), 1e-9)))
            w = w / np.median(w[np.unique(T)]); w = assar.smooth_v(w, pc.T, 3, len(w)) ** 1.6
            W = pc.W[:, np.nonzero(pc.W.max(0) > 0.02)[0]]
            T, A, k = geo.decimate(pc.P, T, A, tot, grp=g, bone=W, bone_w=0.5, seam_w=10.0, wgt=w, lock=None)
            N = assar.smooth_v(pc.N, pc.T, 3, len(pc.P)); N = nrmz(N)
            # a metade direita: vertice espelhado mais perto
            kd = cKDTree(pc.P); _, m = kd.query(pc.P * [-1, 1, 1]); T = np.vstack([T, m[T][:, [0, 2, 1]]]); A = np.vstack([A, A[:, [0, 2, 1]]]); pc.lod = (T, A, N, np.r_[np.nonzero(e)[0][k], np.nonzero(~e)[0][:len(k)]])
        elif pc.uv is not None and pc.name in ("calcao", "corpete"):
            e = pc.side > 0; T, A, g = pc.T[e], pc.A[e], pc.isl[e]; W = pc.W[:, np.nonzero(pc.W.max(0) > 0.02)[0]]
            T, A, k = geo.decimate(pc.P, T, A, ALVO[key][pc.name], grp=g, bone=W, bone_w=0.5, seam_w=10.0); N = nrmz(assar.smooth_v(pc.N, pc.T, 4, len(pc.P)))
            _, m = cKDTree(pc.P).query(pc.P * [-1, 1, 1]); T = np.vstack([T, m[T][:, [0, 2, 1]]]); A = np.vstack([A, A[:, [0, 2, 1]]]); pc.lod = (T, A, N, np.zeros(len(T), int))
        else:
            pc.lod = assar.reduce_piece(pc, pc.target)
        lows[pc.name] = pc.lod[:3]; pc.lods = [pc.lod[:2], None, None]
    return lows


def assa(ps, mats, key, log=print):
    """textura com a pele lisa e com os musculos marcados, no mesmo lugar"""
    vazio = np.zeros((3, 3)); assar.prepare(ps, vazio, np.zeros((0, 3), int)); marca = mats.pop("marca")
    lows = reduz(ps, key); at = assar.Atlas(ps, verbose=log is print); marca[0] = 0.0; img, cov = assar.paint(ps, at, lows, None, mats); marca[0] = 1.0; forte, _ = assar.paint(ps, at, lows, None, mats)
    log("  triangulos:", {pc.name: len(pc.lod[0]) for pc in ps}, sum(len(pc.lod[0]) for pc in ps))
    return at, img, forte, cov


TOM = np.array([170.0, 118.0, 82.0])


def tinge(img, ps, at, pele=(1.26, 1.42, 1.71)):
    """previa: a parte da pele com o tom aplicado"""
    m = np.zeros(img.shape[:2], bool)
    for (pc, k, a, b, d), (w, h), (x, y, rot) in zip(at.items, at.rects, at.pos):
        if pc.name == "corpo":
            m[y:y + (w if rot else h), x:x + (h if rot else w)] = True
    return np.where(m[..., None], img / 128.0 * TOM * np.array(pele), img), m


# ---------------------------------------------------------------- saida em C

def malha_c(ln, key, g, pal, idx, idx2, lut):
    n = "ob_" + key; st = lambda x: "static " + x
    ln.append(st(bc.carr(n + "_pos", "float", g["pos"], 12, "%.5ff")))
    for f, ty, a in (("nrm", "signed char", np.clip(np.round(g["nrm"] * 127), -127, 127)), ("wb", "unsigned char", g["b"]), ("ww", "unsigned char", g["w"]),
                     ("vcol", "unsigned char", np.clip(np.round(g["col"]), 0, 255)), ("uv", "unsigned short", np.clip(np.round(g["uv"] * 32768), 0, 32768)),
                     ("tri", "unsigned short", g["tri"][0]), ("mus", "signed char", g["mus"])):
        ln.append(st(bc.carr(n + "_" + f, ty, a.astype(int))))
    for f, a in (("flg", g["flg"][0]), ("reg", g["reg"][0])):
        ln.append(st(bc.carr(n + "_" + f, "unsigned char", a.astype(int), 48)))
    ln.append("static const SkinMesh %s = { %d, %d, %s_pos, %s_nrm, %s_wb, %s_ww, %s_tri, 0, %s_flg, %s_reg, 0, 0, 0, 0, 0, 0, 0, 0, 0, %s_vcol, %s_uv, 0, 0, 0, %s_mus };" % ((n, len(g["pos"]), len(g["tri"][0])) + (n,) * 10))
    v = pal.astype(int); v = v[:, 0] | (v[:, 1] << 8) | (v[:, 2] << 16) | (0x80 << 24)
    ln.append(st(bc.carr(n + "_pal", "unsigned int", v, 8, "0x%08x")))
    for f, a in (("img", idx), ("forte", idx2), ("lut", lut)):
        ln.append(bc.carr(n + "_" + f, "unsigned char", a, 64).replace("const unsigned", "static const unsigned", 1).replace("] = {", "] __attribute__((aligned(64))) = {", 1))
    ln.append("static const TexImage %s_tex = { 256, 256, %s_img, %s_pal, { 0, 0, 0 }, 141.0f, 0 };\n" % (n, n, n))


UN_MUS = 0.000125                                    # m por unidade de SkinMesh.mus


def musculos(g, B, fem, borda):
    """quanto cada vertice anda (e a normal muda) com o ajuste MUSCULOS no maximo; o pano vai com a pele de baixo dele"""
    J = {n: B.sk.J[i] for n, i in B.idx.items()}; Nc = geo.vnormals(B.wP, B.wT); Dc = ms.bojo(B.wP, Nc, J, fem); pos, T = g["pos"], g["tri"][0]; pele = np.zeros(len(pos), bool); pele[T[g["reg"][0] == 1].ravel()] = True
    d, i = cKDTree(B.wP).query(pos, k=8); w = 1 / np.maximum(d, 2e-3) ** 2; w /= w.sum(1, keepdims=True); D = (Dc[i] * w[..., None]).sum(1)
    d, _ = cKDTree(borda).query(pos); D *= sst(0.004, 0.070, d)[:, None]                  # a emenda com o pescoco da cabeca nao se mexe
    _, iv = np.unique(np.round(pos, 5), axis=0, return_inverse=True); iv = iv.ravel(); n = iv.max() + 1

    def normais(P):
        Q = np.zeros((n, 3)); Q[iv] = P; return geo.vnormals(Q, iv[T])[iv]
    dN = normais(pos + D) - normais(pos); print("  musculos: anda ate %.1f mm; media na pele %.1f mm" % (np.linalg.norm(D, axis=1).max() * 1000, np.linalg.norm(D[pele], axis=1).mean() * 1000), flush=True)
    return np.c_[np.clip(np.round(D / UN_MUS), -127, 127), np.clip(np.round(dN * 127), -127, 127)]


def tabela_cores(pal):
    """cor de 5 bits por canal -> cor mais perto da paleta (o jogo mistura as duas texturas e volta para a paleta por aqui)"""
    v = np.arange(32) * 8 + 4.0; b, g_, r = np.meshgrid(v, v, v, indexing="ij"); return cKDTree(pal).query(np.stack([r, g_, b], -1).reshape(-1, 3))[1].astype(np.uint8)


def cola_pescoco(g, key, fundo=0.0022):
    """a beirada de cima do corpo entra na pele do pescoco da cabeca de perto e anda com ela (mesmos ossos): nenhuma fresta, em pose nenhuma"""
    import re
    t = open(os.path.join(HERE, "..", "src", "cabeca_data.c")).read()

    def le(n, k):
        m = re.search(r" cab_%s0_%s\[\d+\] = \{(.*?)\n\};" % (key, n), t, re.S)
        return np.array([float(x) for x in re.findall(r"-?\d+(?:\.\d+)?", re.sub(r"f\b", "", m.group(1)))]).reshape(-1, k)
    P, T, wb, ww, fl = le("pos", 3), le("tri", 3).astype(int), le("wb", 2).astype(int), le("ww", 1).astype(int).ravel(), le("flg", 1).astype(int).ravel()
    T = T[(fl & 8) > 0]; T = T[P[T][:, :, 1].mean(1) < (1.60 if key == "f" else 1.66)]
    _, iv = np.unique(np.round(P, 5), axis=0, return_inverse=True); iv = iv.ravel(); fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); N = np.zeros((iv.max() + 1, 3))
    for k in range(3):
        np.add.at(N, iv[T[:, k]], fn)
    N = nrmz(N)[iv]
    b = geo.BVH(P, T); t0 = g["tri"][0][g["reg"][0] == 1]; pos = g["pos"]
    _, jv = np.unique(np.round(pos, 5), axis=0, return_inverse=True); jv = jv.ravel(); w = jv[t0]
    e = np.vstack([w[:, [0, 1]], w[:, [1, 2]], w[:, [2, 0]]]); s = {tuple(x) for x in e}; bo = {a for a, c in s if (c, a) not in s} | {c for a, c in s if (c, a) not in s}
    v = np.nonzero(np.isin(jv, list(bo)) & np.isin(np.arange(len(pos)), t0))[0]
    tri, bc_, d = b.closest(pos[v]); k = (d < 0.03) & (pos[v, 1] > (1.44 if key == "f" else 1.50)); v, tri, bc_, d = v[k], tri[k], bc_[k], d[k]
    p = (P[T[tri]] * bc_[:, :, None]).sum(1); n = nrmz((N[T[tri]] * bc_[:, :, None]).sum(1)); q = T[tri, np.argmax(bc_, 1)]
    fora = ((pos[v] - p) * n).sum(1)
    print("  pescoco %s: %d pontos na beirada, estavam de %.1f a %.1f mm da pele da cabeca" % (key, len(v), fora.min() * 1000, fora.max() * 1000), flush=True)
    g["pos"][v] = p - n * fundo; g["nrm"][v] = n; g["b"][v] = wb[q]; g["w"][v] = ww[q]
    return g["pos"][v]


def um(key):
    B, Ln, bN, ps, mats = monta(key, lambda *a: None); at, img, forte, cov = assa(ps, mats, key, lambda *a: None)
    idx, pal = assar.palette(np.clip(np.vstack([img, forte]), 0, 255), np.vstack([cov, cov])); idx, idx2 = idx[:256], idx[256:]; igual = np.abs(img - forte).max(2) < 0.75; idx2[igual] = idx[igual]; bc.NOMES[:] = list(B.sk.names)
    S = bc.com_juntas(B.skin(Ln), B.sk); X = np.diag([-1.0, 1, 1, 1])      # os bracos da pose nao sao iguais: a direita, espelhada, volta com as matrizes da esquerda
    g, err = bc.game_arrays(ps, pal[idx], S, "base", X @ S[espelho_ossos(B)] @ X)
    g["mus"] = musculos(g, B, key == "f", cola_pescoco(g, key))
    print("%s: %d vertices, %d triangulos %s, %.0f texels/m (volta ao bind: %.2g mm)" % (key, len(g["pos"]), len(g["tri"][0]), {p.name: len(p.lod[0]) for p in ps}, at.D, err * 1000), flush=True)
    return key, (g, pal, idx, idx2, tabela_cores(pal))


def main():
    from multiprocessing import Pool
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "src")
    geo.L; cp.raios()
    with Pool(2) as p:
        res = dict(p.imap(um, "mf"))
    ln = ["/* GERADO por tools/build_base.py. Nao editar a mao.",
          "   Roupa de baixo (linho) e o corpo a mostra: corpo de Quaternius (Universal Base Characters, CC0) repintado; pano simulado.",
          "   A pele e neutra (128): regiao 1 = tom de pele vezes a cor da malha; 5 = linho; 6 = cordoes. */", '#include "outfit.h"', ""]
    for key in "mf":
        malha_c(ln, key, *res[key])
    ln.append("const OutfitDef outfit_base[2] = { { &ob_m, &ob_m_tex }, { &ob_f, &ob_f_tex } };")
    ln.append("const unsigned char *const outfit_base_forte[2] = { ob_m_forte, ob_f_forte }, *const outfit_base_lut[2] = { ob_m_lut, ob_f_lut };")
    open(os.path.join(out, "base_data.c"), "w").write("\n".join(ln) + "\n")


if __name__ == "__main__":
    main()
