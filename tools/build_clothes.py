#!/usr/bin/env python3
"""Roupas de tecido do heroi, dos moradores e dos bandidos (masculino e feminino), feitas como roupa de verdade:
  1. moldes 2D (frente, costas, mangas, pernas) costurados em volta do corpo e SIMULADOS (simroupa.py / geolib.c):
     o pano cai, embola em cima do cinto, franze no punho e na boca da bota;
  2. botas do pacote Modular Character Outfits de Quaternius (CC0), repintadas; cinto, fivelas, bolsa, bracadeiras,
     gola, cordoes e gorro montados por cima do pano simulado (pecas.py);
  3. textura de 256x256 por roupa (assar.py / materiais.py): trama do tecido, costuras, pespontos, couro gasto e a
     sombra das dobras tirada da malha de alta resolucao;
  4. tres malhas para o jogo com a mesma tabela de vertices, 2 ossos por vertice: heroi (~3800 triangulos),
     morador de perto (~2200) e morador de longe (~750). As cores de cada morador saem de uma tinta por parte.

Uso: python3 build_clothes.py [dir_src]      (precisa do gcc para geolib.c; as simulacoes ficam em CLOTH_CACHE)
"""
import os
import pickle
import sys
import tempfile

import numpy as np

import armaduras as ar
import assar
import build_bow as bb
import garment as gm
import geo
import materiais as mt
import pecas as pp
import simroupa as sr
from pecas import Piece, Ring, Surf, band, buckle_piece, grid, nrmz, sst

HERE = os.path.dirname(os.path.abspath(__file__))
CACHE = os.environ.get("CLOTH_CACHE", os.path.join(tempfile.gettempdir(), "lendas_roupas"))      # simulacoes prontas
OUTFITS = ("hunter", "linen", "wool", "couro", "malha", "aco")
BOOTS = dict(hunter="alta", linen="baixa", wool="mole", couro="alta", malha="mole", aco="alta", zumbi="nenhuma")

CFG = {
    "hunter": dict(punho_rolo=((0.027, 0.0175), (0.024, 0.0150)), shirt=(92, 90, 63), fabric="linen", pants=(72, 51, 40), pants_kind="twill", boot=(92, 69, 51), belt=(98, 66, 45),
                   metal=(214, 172, 96), vista=0.026, ilhoses=4,
                   boot_tone=dict(cano=1.05, pe=0.86, canhao=0.64, presilha=0.55, sola=0.38)),
    "linen": dict(punho_rolo=((0.017, 0.0105), (0.015, 0.0092)), shirt=(188, 173, 149), fabric="linen", pants=(72, 52, 39), pants_kind="suede", boot=(84, 60, 43), belt=(112, 66, 50),
                  metal=(176, 172, 164), vista=0.022, ilhoses=4, ponto=0.80,
                  boot_tone=dict(cano=0.95, pe=1.0, canhao=0.86, presilha=0.72, sola=0.42)),
    "wool": dict(shirt=(114, 90, 69), fabric="wool", pants=(122, 105, 83), pants_kind="patched", boot=(88, 65, 47), belt=(84, 57, 41),
                 metal=(168, 138, 92), poeira=0.8, rugas=True,
                 boot_tone=dict(cano=1.0, pe=0.95, canhao=0.9, presilha=0.72, sola=0.42)),
    "couro": dict(punho_rolo=((0.017, 0.0105), (0.015, 0.0092)), shirt=(142, 125, 100), fabric="linen", pants=(62, 49, 42), pants_kind="twill", boot=(84, 57, 42), belt=(60, 37, 27),
                  metal=(204, 160, 88), vista=0.022, ilhoses=3, ponto=0.80, cinto_pad=0.0135, recolhe=dict(folga=(0.010, 0.012), k=(0.15, 0.25), frente=(0.010, 0.25)),
                  boot_tone=dict(cano=1.0, pe=0.88, canhao=0.72, presilha=0.58, sola=0.38)),
    "malha": dict(shirt=(112, 92, 68), fabric="linen", weave=1.2, pants=(66, 55, 46), pants_kind="twill", boot=(92, 64, 45), belt=(98, 63, 41), cano=(74, 52, 37),
                  metal=(196, 154, 84), vista=0.018, ilhoses=0, cinto_pad=0.0045, calca_ate=1.02, recolhe=dict(folga=(0.012, 0.016), k=(0.20, 0.40), frente=(0.012, 0.35)),
                  boot_tone=dict(cano=1.0, pe=0.95, canhao=0.9, presilha=0.72, sola=0.42)),
    "aco": dict(shirt=(150, 126, 88), fabric="linen", weave=1.3, pants=(60, 51, 44), pants_kind="twill", boot=(86, 57, 38), belt=(94, 60, 38),
                metal=(196, 156, 88), vista=0.018, ilhoses=0, cinto_pad=0.0125, calca_ate=1.02, recolhe=dict(folga=(0.011, 0.014), k=(0.18, 0.35), frente=(0.011, 0.30)),
                boot_tone=dict(cano=1.0, pe=0.88, canhao=0.80, presilha=0.60, sola=0.38)),
    "zumbi": dict(punho_rolo=((0.022, 0.0125), (0.022, 0.0125)), shirt=(134, 115, 89), fabric="linen", weave=1.3, pants=(66, 52, 41), pants_kind="twill", boot=(60, 47, 37), belt=(50, 35, 27),
                  metal=(134, 118, 88), vista=0.020, ilhoses=0, recolhe=dict(folga=(0.012, 0.016), k=(0.20, 0.40)), pants_wear=0.8, por_dentro=True, calca_ate=1.2),
}


def clip_mats(key, clip, frame, src=None):
    src = src or os.path.join(HERE, "..", "src")
    txt = clip_mats.txt = getattr(clip_mats, "txt", None) or bb.read_arrays(src)
    import re
    fn, m, ents = bb.table_entries(txt, "hero_%s_clips" % key)
    q = bb.find_array(txt, re.findall(r"(\w+) \}", ents[clip])[0])
    M = bb.to_mats(q)
    return M[frame % len(M)]


def simulate(B, key, name, verbose=True):
    os.makedirs(CACHE, exist_ok=True)
    out = {}
    import hashlib
    import inspect
    code = BOOTS[name] + open(sr.__file__).read() + open(gm.__file__).read() + open(os.path.join(HERE, "geolib.c")).read()
    M = ar if name in ar.NOMES else sr
    for what in ("pants", "shirt"):
        sp = M.specs(key, name) if what == "shirt" else M.pants_specs(key, name)
        tag = repr(sorted(sp.items(), key=str)) + key + what + hashlib.md5(code.encode()).hexdigest()
        if what == "shirt":
            tag += repr(sorted(M.pants_specs(key, name).items(), key=str))
        h = hashlib.md5(tag.encode()).hexdigest()[:12]
        fn = os.path.join(CACHE, "%s_%s_%s_%s.pkl" % (key, ar.CALCA_DE.get(name, name) if what == "pants" else name, what, h))
        if os.path.exists(fn):
            out[what] = pickle.load(open(fn, "rb"))
            continue
        lg = print if verbose else (lambda *a: None)
        if what == "shirt":
            pc = out["pants"]["cl"]
            r = sr.build_shirt(B, clip_mats(key, sr.RIDLE, 0), sp, (pp.merge_seams(pc.x, pc.S), pc.T), lg)
        else:
            bt = None if BOOTS[name] == "nenhuma" else pp.boots_piece(B, key, BOOTS[name])
            r = sr.build_pants(B, sp, None if bt is None else (bt.P, bt.T), lg)
        r["cl"].names = [(a, b, None) for a, b, c in r["cl"].names]
        pickle.dump(r, open(fn, "wb"))
        out[what] = r
    return out


# ---------------------------------------------------------------- pesos

def body_weights(B):
    n = len(B.wP)
    W = np.zeros((n, len(B.sk.names)))
    np.add.at(W, (np.repeat(np.arange(n), 4), B.wJ.ravel()), B.wW.ravel())
    return W / W.sum(1, keepdims=True)


def near_w(P, SP, SW, k=6, p=2):
    from scipy.spatial import cKDTree
    d, i = cKDTree(SP).query(P, k=k)
    w = 1 / np.maximum(d, 1e-4) ** p
    w /= w.sum(1, keepdims=True)
    return (SW[i] * w[..., None]).sum(1)


PERNA = [0.88, 0.060]      # quanto a barra acompanha a coxa; meia largura do meio que fica com o quadril


def tors_barra(pc):
    return np.unique(pc.T[pc.isl < 2])


def dobra_larga(B, G, P, W, a, b, c, larg):
    """a dobra do pano (cotovelo, joelho) se espalha por +-larg em volta do centro, no lugar da faixa estreita da pele.
    G: matrizes globais dos ossos na pose; a, b, c: osso de cima, de baixo e o seguinte"""
    ia, ib = B.idx[a], B.idx[b]
    A, J, C = (G[B.idx[n]][:3, 3] for n in (a, b, c))
    n = nrmz((J - A)[None] / np.linalg.norm(J - A) + (C - J)[None] / np.linalg.norm(C - J))[0]
    s = W[:, ia] + W[:, ib]
    k = np.linalg.norm(P - J, axis=1) < 0.22                      # so em volta desta junta
    t = sst(-larg, larg, (P - J) @ n)
    W[:, ib] = np.where(k, s * t, W[:, ib]); W[:, ia] = np.where(k, s * (1 - t), W[:, ia])
    return W


def shirt_weights(B, bN, pc, sp, G):
    """manga segue o braco; tronco segue o tronco; a barra mistura quadril e coxas"""
    BW = body_weights(B)
    bN = bN[:len(B.wP)]
    n = len(pc.P)
    mu = np.zeros((n, 2)); mu[pc.T.ravel()] = pc.mu[pc.A.ravel()]
    x, y = mu[:, 0], mu[:, 1]
    cv = pc.cava(mu)
    arm = sst(-0.05, 0.055, np.where(cv < -0.9, -0.2, cv))
    W = np.zeros((n, BW.shape[1]))
    tors = B.vcls == 0
    Wt = near_w(pc.P, bN[tors], BW[tors], 8)
    out = Wt * (1 - arm)[:, None]
    for sg in (1, -1):
        m = (np.sign(x) == sg) & (arm > 0)
        sel = (B.vcls == 1) & (np.sign(B.wP[:, 0]) == sg) | ((B.vcls == 2) & (np.sign(B.wP[:, 0]) == sg) & (np.abs(B.wP[:, 0]) < np.abs(B.sk.J[B.idx["hand_l"]][0]) + 0.02))
        out[m] += near_w(pc.P[m], bN[sel], BW[sel], 8) * arm[m][:, None]
    # barra
    yb = sp["y_belt"]
    f = PERNA[0] * sst(yb - 0.01, pc.P[tors_barra(pc), 1].min() + 0.012, pc.P[:, 1]) * (arm < 0.5)
    side = sst(0.0, PERNA[1], np.abs(pc.P[:, 0]))
    SK = np.zeros_like(out)
    SK[:, B.idx["pelvis"]] = 1 - f * side
    SK[np.arange(n), np.where(pc.P[:, 0] > 0, B.idx["thigh_l"], B.idx["thigh_r"])] = f * side
    k = sst(yb + 0.02, yb - 0.05, pc.P[:, 1]) * (arm < 0.5)
    out = out * (1 - k)[:, None] + SK * k[:, None]
    out = assar.smooth_v(out, pc.T, 14, n)
    for sd in "lr":
        out = dobra_larga(B, G, pc.P, out, "upperarm_" + sd, "lowerarm_" + sd, "hand_" + sd, 0.070)
    return out / out.sum(1, keepdims=True)


def pants_weights(B, bN, pc, camisa, hem, G):
    BW = body_weights(B)
    tors = B.vcls == 0
    W = near_w(pc.P, bN[:len(B.wP)][tors], BW[tors], 8)
    W = assar.smooth_v(W, pc.T, 6, len(pc.P))
    for sd in "lr":
        W = dobra_larga(B, G, pc.P, W, "thigh_" + sd, "calf_" + sd, "foot_" + sd, 0.075)
    # debaixo da barra: igual a barra, para nao atravessar
    u = np.unique(camisa.T[camisa.isl < 2])
    k = sst(hem - 0.17, hem - 0.025, pc.P[:, 1])
    W = W * (1 - k)[:, None] + near_w(pc.P, camisa.P[u], camisa.W[u], 6) * k[:, None]
    return W / W.sum(1, keepdims=True)


def top2(W):
    """2 maiores ossos, peso do 1o em 8 bits"""
    o = np.argsort(-W, axis=1)[:, :2]
    w = np.take_along_axis(W, o, 1)
    a = w[:, 0] / np.maximum(w.sum(1), 1e-9)
    w0 = np.clip(np.round(a * 255), 0, 255).astype(int)
    solo = w0 >= 253
    w0[solo] = 255
    o = o.copy(); o[solo, 1] = o[solo, 0]
    return o, w0


# ---------------------------------------------------------------- montagem

def rigid(B, n, **k):
    W = np.zeros((n, len(B.sk.names)))
    for b, w in k.items():
        W[:, B.idx[b]] = w
    return W


def strap_path(surf, top, hf, hb, n=40, off=0.0035):
    """alca esticada do ombro (top) ate os ganchos da bolsa (frente e costas): cada lado e o contorno convexo do corte da roupa
    pelo plano vertical que passa no ombro e no gancho"""
    from scipy.spatial import ConvexHull, cKDTree
    top = np.asarray(top, float)
    lados = []
    for H, sg in ((np.asarray(hf, float), 1), (np.asarray(hb, float), -1)):
        d = top - H; d[2] = 0; L = np.linalg.norm(d); d /= L
        nn = np.array([-d[1], d[0], 0.0])
        q = sr.section(surf.P, surf.T, H, nn)
        u, v = (q - H) @ d, q[:, 2]
        k = (u > 0.01) & (u < L + 0.10)
        p = np.r_[np.c_[u[k], v[k]], [[0.0, H[2]]]]
        # contorno: maior v (frente) ou menor v (costas) entre o gancho e o alto do ombro
        h = p[ConvexHull(p).vertices]
        g = np.linspace(0, p[:, 0].max(), 160)
        a_, b_ = h, np.roll(h, -1, 0)
        best = np.full(160, -1e9)
        for (x0, y0), (x1, y1) in zip(a_, b_):
            lo, hi = min(x0, x1), max(x0, x1)
            m = (g >= lo - 1e-9) & (g <= hi + 1e-9)
            t = np.where(abs(x1 - x0) < 1e-9, 0, (g - x0) / (x1 - x0 if abs(x1 - x0) > 1e-9 else 1))
            y = (y0 + (y1 - y0) * t) * sg
            best = np.where(m & (y > best), y, best)
        lados.append(H + np.outer(g, d) + np.array([0, 0, 1.0]) * (best * sg - H[2])[:, None])
    a, c = lados
    # junta no alto do ombro
    i = np.argmax(a[:, 1]); j = np.argmax(c[:, 1])
    p = np.vstack([a[:i + 1], c[:j + 1][::-1]])
    p = p[np.r_[True, np.linalg.norm(np.diff(p, axis=0), axis=1) > 1e-5]]
    p, L = pp.resample3(p, 200)
    p = pp.smooth_loop(p, 60, closed=False)
    Ns = nrmz(assar.smooth_v(surf.N, surf.T, 25, len(surf.P)))
    _, i = cKDTree(surf.P).query(p, k=10)
    N = nrmz(Ns[i].mean(1))
    N = nrmz(pp.smooth_loop(N, 40, closed=False))
    p = p + N * off
    p[0], p[-1] = hf, hb
    p = pp.smooth_loop(p, 6, closed=False)
    s = np.linspace(0, 199, n)
    k = np.arange(200)
    return np.stack([np.interp(s, k, p[:, q]) for q in range(3)], -1), nrmz(np.stack([np.interp(s, k, N[:, q]) for q in range(3)], -1))


def prende_no_cinto(pc, Rb, hb, sp, h=0.007):
    """a beirada do corte (o pano debaixo do cinto saiu) fica toda na mesma altura, por dentro do cinto: na malha reduzida
    ela virava uma serra de triangulos que deixava o forro aparecer por cima do couro"""
    e = np.sort(np.vstack([pc.T[:, [0, 1]], pc.T[:, [1, 2]], pc.T[:, [2, 0]]]), axis=1)
    u, c = np.unique(e, axis=0, return_counts=True)
    q = np.unique(u[c == 1])
    mu = np.zeros((len(pc.P), 2)); mu[pc.T.ravel()] = pc.mu[pc.A.ravel()]
    ym = sp["y_belt"] - sp["blouse"]
    q = q[(np.abs(mu[q, 0]) < sp["W"] + 0.02) & (np.abs(mu[q, 1] - ym) < hb * 0.5 + 0.004)]
    a, r, t = Rb.coords(pc.P[q])
    alvo = np.where(mu[q, 1] > ym, hb * 0.5 - h, -hb * 0.5 + h)
    pc.P[q] = Rb.point(alvo, np.minimum(r, Rb.rad(t) + 0.0015), t)
    pc.N = geo.vnormals(pc.P, pc.T)
    pc.presos = q


def prende_no_punho(pc, R, ilha, sp, hw):
    """a ponta cortada da manga fica toda por dentro do rolo do punho: na malha reduzida sobrava uma fresta escura acima dele"""
    T = pc.T[pc.isl == ilha]
    e = np.sort(np.vstack([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), axis=1)
    u, c = np.unique(e, axis=0, return_counts=True)
    q = np.unique(u[c == 1])
    mu = np.zeros(len(pc.P)); mu[pc.T.ravel()] = np.abs(pc.mu[pc.A.ravel(), 0])
    q = q[mu[q] > sp["xe"] - sp["cuff_h"] * 0.5 - 0.010]
    a, r, t = R.coords(pc.P[q])
    pc.P[q] = R.point(np.full(len(q), hw * 0.25), R.rad(t) + 0.0012, t)
    pc.N = geo.vnormals(pc.P, pc.T)


def extra_calca(name):
    if name == "linen":
        return mt.ilhoses_calca()
    if name == "wool":
        return mt.remendos([("perna_r", 0.120, 0.540, 0.058, 0.070, (110, 90, 67), 0.06), ("perna_l", 0.108, 0.605, 0.036, 0.032, (78, 68, 57), -0.05),
                            ("perna_l", 0.094, 0.480, 0.032, 0.036, (74, 64, 54), 0.08), ("perna_l", -0.110, 0.520, 0.050, 0.058, (112, 94, 71), -0.05),
                            ("perna_r", -0.120, 0.590, 0.042, 0.040, (84, 72, 58), 0.04)])
    return None


def assemble(B, key, name, verbose=True, src=None, capuz=False):
    src = src or os.path.join(HERE, "..", "src")
    cfg = dict(CFG[name])
    BOOTS_ATUAL[0] = BOOTS[name]
    sim = simulate(B, key, name, verbose)
    sh, pt = sim["shirt"], sim["pants"]
    sp = sh["sp"]
    bN = sh["body0"][:len(B.wP)]
    S = B.skin(sh["Ln"])
    ps = []
    mats = {}
    camisa = pp.shirt_piece(sh)
    pp.recolhe(B, bN, camisa, sp, **cfg.get("recolhe", {}))
    pp.desdobra(B, bN, camisa, sp)
    inteira = ar.clona(camisa, "inteira", "") if name in ar.NOMES or capuz else None
    Rb = sh["rings"][0][0]
    hb = sp["belt_h"]
    # o pano escondido debaixo do cinto e dentro do punho sai: nada atravessa a fivela nem sobra no pulso
    def esconde(x, mu, lab):
        # a faixa do molde que ficou presa debaixo do cinto (corte limpo, segue o pano e nao a altura)
        f = hb * 0.5 - 0.006 - np.abs(mu[:, 1] - (sp["y_belt"] - sp["blouse"]))
        f = np.where(lab < 1.5, f, -1.0)
        if sp.get("cuff_t") and cfg.get("punho_rolo"):
            g = np.abs(mu[:, 0]) - (sp["xe"] - sp["cuff_h"] * 0.5 + 0.002)
            f = np.where(lab > 1.5, g, f)
        return f
    # o que embola por cima do cinto apoia na borda dele; a barra comeca logo abaixo: o couro aparece inteiro
    mu_ = np.zeros(len(camisa.P)); mu_[camisa.T.ravel()] = camisa.mu[camisa.A.ravel(), 1]
    tq = np.zeros(len(camisa.P), bool); tq[camisa.T[camisa.isl < 2]] = True
    a, r, t = Rb.coords(camisa.P)
    fora = sst(Rb.rad(t) + 0.004, Rb.rad(t) + 0.009, r) * tq * (np.abs(a) < 0.12)
    ym = sp["y_belt"] - sp["blouse"]
    e0 = hb * 0.5 + 0.001
    cima = np.where(a < e0, e0 - (e0 - a) * 0.12, a); baixo = np.where(a > -e0, -e0 + (a + e0) * 0.12, a)
    # a faixa logo ao lado da borda e comprimida junto, para nao virar um vinco so
    f_ = 0.030
    cima = np.where((a >= -f_) & (a < e0 + f_), np.maximum(cima, e0 + (np.clip(a, -f_, None) + f_) / (e0 + 2 * f_) * f_), cima)
    alvo = np.where(mu_ > ym, cima, baixo)
    camisa.P = np.where(fora[:, None] > 0, Rb.point(a + (alvo - a) * fora, r, t), camisa.P)
    camisa.N = geo.vnormals(camisa.P, camisa.T)
    camisa = pp.cut_piece(camisa, esconde)
    prende_no_cinto(camisa, Rb, hb, sp)
    if sp.get("cuff_t") and cfg.get("punho_rolo"):
        hw, alto = cfg["punho_rolo"][0 if key == "m" else 1]
        for i, k_ in ((1, 2), (2, 3)):
            q_ = np.unique(camisa.T[camisa.isl == k_])
            pp.press_ring(camisa, q_, sh["rings"][i][0], hw, alto)
            prende_no_punho(camisa, sh["rings"][i][0], k_, sp, hw)
            pp.desdobra_punho(B, bN, camisa, sp, k_, sh["rings"][i][0])
    camisa.target = 1080
    G = B.globals(sh["Ln"])
    camisa.W = shirt_weights(B, bN, camisa, sp, G)
    ps.append(camisa); mats["camisa"] = mt.shirt_mat(cfg)
    botas = pp.boots_piece(B, key, "alta" if BOOTS[name] == "nenhuma" else BOOTS[name])
    botas.target = 520
    botas.flags |= 2                                           # joelho muito dobrado: aparece o couro de dentro, e nao um buraco
    botas.dens = {nm: (0.30 if nm.startswith("sola") else 0.45 if nm in ("canhao_",) else 0.72 if nm == "cano" else 0.80 if nm in ("pe", "canhao") else 0.40) for nm in botas.islands}
    if BOOTS[name] != "nenhuma":
        ps.append(botas); mats["botas"] = mt.boots_mat(cfg)
    calca = pp.pants_piece(pt, mirror=name != "wool")
    calca.mirror = name != "wool"
    calca.target = 430
    calca.dens = 0.80
    # tira o que fica bem dentro da barra da camisa e encosta o resto por dentro dela
    ct = camisa.T[camisa.isl < 2]
    hem = camisa.P[np.unique(ct), 1].min()
    cy = calca.P[calca.T][:, :, 1].mean(1)
    k = cy < cfg.get("calca_ate", hem + 0.055)        # (barra com fenda: a calca vai ate o cinto)
    if pt["sp"].get("boca"):                         # a ponta franzida desce para dentro do cano (fecha a fresta)
        v = np.zeros(len(calca.P)); v[calca.T.ravel()] = calca.mu[calca.A.ravel(), 1] - pt["sp"]["yb"]
        q = sst(0.018, 0.0, v)
        for sg in (1, -1):
            m_ = (np.sign(calca.P[:, 0]) == sg) & (v < 0.05)
            c_ = calca.P[m_ & (v < 0.02)].mean(0)
            d_ = calca.P[m_] - c_; d_[:, 1] = 0
            r_ = np.linalg.norm(d_, axis=1)
            calca.P[m_] -= d_ * (np.maximum(r_ - 0.050, 0) / np.maximum(r_, 1e-6) * q[m_])[:, None]
            calca.P[m_, 1] -= 0.045 * q[m_]
        pp.tuck_in_boot(calca, botas, v)
    calca.T, calca.A, calca.isl, calca.side = calca.T[k], calca.A[k], calca.isl[k], calca.side[k]
    bc_ = geo.BVH(camisa.P, ct)
    m = np.nonzero(calca.P[:, 1] > hem - 0.045)[0]
    folga = 0.004 + 0.011 * sst(hem - 0.045, hem + 0.005, calca.P[m, 1])      # some por baixo da barra com folga
    Nc = nrmz(assar.smooth_v(geo.vnormals(calca.P, calca.T), calca.T, 6, len(calca.P)))
    for _ in range(0 if cfg.get("por_dentro") else 3):         # (camisa por dentro da calca: nada a esconder)
        d, tri, bcc = bc_.signed(calca.P[m], 0.06)
        s_ = np.zeros(len(calca.P))
        lado = (bc_.fn[tri] * Nc[m]).sum(1) > 0.3                 # so o pano da mesma face (nao o do outro lado)
        s_[m] = np.where(lado & (d < 0.05), np.clip(d + folga, 0, 0.02), 0)
        s_ = np.maximum(s_ * 0.6, assar.smooth_v(s_, calca.T, 8, len(s_)) * 1.5)
        calca.P = calca.P - Nc * np.minimum(s_, 0.02)[:, None]
    calca.N = geo.vnormals(calca.P, calca.T)
    calca.W = pants_weights(B, bN, calca, camisa, hem, G)
    ps.append(calca); mats["calca"] = mt.pants_mat(dict(cfg, pants_extra=extra_calca(name)))
    # cinto
    tron = np.unique(camisa.T[camisa.isl < 2])
    q = camisa.P[tron]
    a, r, t = Rb.coords(q)
    near = np.abs(a) < hb * 0.5 + 0.006
    tb = np.linspace(-np.pi, np.pi, 73)[:-1]
    rm = np.array([r[near][np.abs((t[near] - x + np.pi) % (2 * np.pi) - np.pi) < 0.12].max() for x in tb])
    rm = pp.smooth_loop(np.maximum(np.minimum(rm, Rb.rad(tb) + 0.004), Rb.rad(tb))[:, None], 4)[:, 0]
    rm = rm + cfg.get("cinto_pad", 0.0)
    rb = lambda x: np.interp(x, tb, rm, period=2 * np.pi) + 0.0005
    cinto = band("cinto", Rb, rb, -hb / 2, hb / 2, 0.005, 24, "cinto", dens=1.10, fundo=0.016)
    cinto.a0, cinto.a1 = -hb / 2, hb / 2
    cP, cWt = camisa.P[tron].copy(), camisa.W[tron].copy()
    cw = lambda P: near_w(P, cP, cWt, 6)
    cinto.W = cw(cinto.P)
    ps.append(cinto); mats["cinto"] = mt.belt_mat(cfg)
    # forro escuro por tras do cinto: fecha as frestas entre as pregas
    tf = np.arange(16) / 16 * 2 * np.pi - np.pi
    Pf = np.vstack([Rb.point(np.full(16, a_), rb(tf) - d_, tf) for a_, d_ in ((-hb / 2 - 0.018, 0.013), (0.0, 0.006), (hb / 2 + 0.026, 0.013))])
    Tf = np.array([[i * 16 + j, i * 16 + (j + 1) % 16, (i + 1) * 16 + (j + 1) % 16] for i in range(2) for j in range(16)] +
                  [[i * 16 + j, (i + 1) * 16 + (j + 1) % 16, (i + 1) * 16 + j] for i in range(2) for j in range(16)])
    Nf = np.tile(np.outer(np.cos(tf), Rb.u) + np.outer(np.sin(tf), Rb.v), (3, 1))
    ruim = (np.cross(Pf[Tf[:, 1]] - Pf[Tf[:, 0]], Pf[Tf[:, 2]] - Pf[Tf[:, 0]]) * Nf[Tf].mean(1)).sum(1) < 0
    Tf[ruim] = Tf[ruim][:, [0, 2, 1]]
    forro = Piece("forro", Pf, Tf, mat="forro", col=np.tile(np.array(cfg["shirt"], float) * 0.55, (48, 1)), N=Nf)
    forro.W = cw(forro.P)
    ps.append(forro)
    # angulo do aro -> azimute (0 = frente)
    def ring_at(phi, a=0.0, dr=0.0):
        d = np.array([np.sin(phi), 0, np.cos(phi)])
        t = np.arctan2(d @ Rb.v, d @ Rb.u)
        return Rb.point(np.array([a]), np.array([rb(t) + dr]), np.array([t]))[0], d, t
    surf = Surf([(camisa.P, camisa.T[camisa.isl < 2]), (calca.P, calca.T)])
    ctx = dict(B=B, key=key, name=name, cfg=cfg, sim=sim, sp=sp, bN=bN, S=S, ps=ps, mats=mats, camisa=camisa, calca=calca, botas=botas,
               cinto=cinto, Rb=Rb, rb=rb, ring_at=ring_at, surf=surf, cw=cw, hem=hem, src=src, tron=tron)
    if name in ar.NOMES or capuz:
        BW = body_weights(B); tb_ = B.vcls == 0
        su = np.vstack([camisa.P[tron], calca.P]); sw = np.vstack([camisa.W[tron], calca.W])
        ctx.update(bc=sys.modules[__name__], inteira=inteira, corpo=ar.Corpo(B, bN), juntas=juntas(B, sh["Ln"]),
                   wtronco=lambda P: near_w(P, bN[tb_], BW[tb_], 10), wsaia=lambda P: near_w(P, su, sw, 8))
    if name in ar.NOMES:
        getattr(ar, "add_" + name)(ctx)
    else:
        globals()["add_" + name](ctx)
    if capuz:
        for q in ps:                                           # saem quando o heroi poe o capuz (regiao FIT_CAP)
            q.sem_capuz = q.name == "gorro" or (name == "hunter" and q.name in ("gola", "cordao"))
        ar.add_capuz(ctx)
    for q in pp.skin_pieces(B, key, S, sh, src, arm_t={"hunter": 0.76, "linen": 0.80, "wool": 0.78, "couro": 0.80, "malha": 0.78, "aco": 0.80, "zumbi": 0.80}[name]):
        if name == "zumbi":                                    # as maos ja vieram com textura; o peito entra com ela
            if q.name == "maos":
                continue
            ar.peito_zumbi(ctx, q)
        if q.name == "pescoco":
            q.target = 150
        if q.name in ctx:                                      # luvas
            ctx[q.name](q)
        ps.append(q)
    return ps, mats, cfg, sim


def add_hunter(c):
    B, sp, cfg, ps, mats, cw = c["B"], c["sp"], c["cfg"], c["ps"], c["mats"], c["cw"]
    sh, bN, key, camisa = c["sim"]["shirt"], c["bN"], c["key"], c["camisa"]
    # fivela e a ponta do cinto passando por ela
    pb = -0.10
    o, d, t = c["ring_at"](pb, 0.0, 0.0056)
    tan = np.cross([0, 1.0, 0], d)
    f = buckle_piece("fivela", o, tan, (0, 1, 0), d, 0.050, sp["belt_h"] + 0.012, 0.0075, 0.0045, cfg["metal"])
    f.W = cw(f.P); ps.append(f)
    t2 = c["ring_at"](pb + 0.62)[2]
    if t2 < t:
        t0_, t1_ = t2, t
    else:
        t0_, t1_ = t, t2
    pon = band("ponta", c["Rb"], lambda x: c["rb"](x) + 0.0048, -sp["belt_h"] * 0.42, sp["belt_h"] * 0.42, 0.003, 6, "cinto", t0=t0_, t1=t1_, dens=1.10)
    pon.a0, pon.a1 = -sp["belt_h"] * 0.42, sp["belt_h"] * 0.42
    L = pon.uv[:, 0].max()
    pon.holes = [L * q for q in (0.22, 0.40, 0.58)] if t2 > t else [L * (1 - q) for q in (0.22, 0.40, 0.58)]
    pon.W = cw(pon.P); ps.append(pon)
    # cordao
    lc = pp.laces(sh, (0.12, 0.40, 0.66, 0.90), sp["slitw"], 0.0095, sp["slit"], sp["nf"], (58, 40, 29))
    pcs = []
    for q in lc:
        if isinstance(q, tuple):
            pcs.append(pp.tube("p", pp.drop_path(c["surf"], q[1], 0.004), 0.0021, (58, 40, 29)))
        else:
            pcs.append(q)
    k = pp.join("cordao", pcs); k.W = cw(k.P); ps.append(k)
    # punhos dobrados
    mats["punho"] = mt.cuff_mat(cfg)
    for i, sg in ((1, 1), (2, -1)):
        R = sh["rings"][i][0]
        p = pp.roll_cuff("punho_" + "lr"[i - 1], R, seed=i, bulge=0.0175 if key == "m" else 0.0150, w=0.027 if key == "m" else 0.024)
        m = np.unique(camisa.T[camisa.isl == (2 if sg > 0 else 3)])
        p.W = near_w(p.P, camisa.P[m], camisa.W[m], 6)
        ps.append(p)
    # bolsa a tiracolo
    m = key == "m"
    phi = 0.82
    w, h, D = (0.168, 0.138, 0.052) if m else (0.156, 0.130, 0.048)
    ytop = sp["y_belt"] - (0.040 if m else 0.045)
    Z = np.array([np.sin(phi), 0, np.cos(phi)]); X = np.cross([0, 1.0, 0], Z)
    ys = np.linspace(ytop - h, ytop, 7); xs = np.linspace(-w / 2, w / 2, 9)
    O = np.array([X * a + np.array([0, y, 0]) + np.array([0, 0, -0.02]) + Z * 0.5 for a in xs for y in ys])
    hit, p, nn = c["surf"].cast(O, -Z, 0.6)
    dep = np.percentile((p[hit] - np.array([0, 0, -0.02])) @ Z, 86)
    o = np.array([0, ytop - h / 2, -0.02]) + Z * (dep + 0.001)
    bag, flap = pp.satchel(o, X, (0, 1.0, 0), Z, w, h, D)
    bag.target, flap.target = 120, 78
    WR = dict(pelvis=0.78, thigh_l=0.22)
    bag.W, flap.W = rigid(B, len(bag.P), **WR), rigid(B, len(flap.P), **WR)
    mats["bolsa"] = mt.bag_mat((92, 62, 44)); mats["aba"] = mt.flap_mat((86, 57, 40))
    ps += [bag, flap]
    # fecho da aba: tirinha e fivela
    zf = D + 0.0140
    pth = np.array([o + np.array([0, 1.0, 0]) * y + Z * z for y, z in ((h / 2 - h * 0.62 + 0.032, zf - 0.0045), (h / 2 - h * 0.62 + 0.010, zf - 0.002), (h / 2 - h * 0.62 - 0.012, zf - 0.0035), (h / 2 - h * 0.62 - 0.030, zf - 0.007))])
    fe = pp.ribbon_piece("fecho", pth, np.tile(Z, (4, 1)), 0.020, "tira", th=0.003, dens=1.0, taper=np.array([0.95, 1, 1, 0.75]))
    fe.W = rigid(B, len(fe.P), **WR); ps.append(fe); mats["tira"] = mt.strap_mat((78, 51, 36))
    fb = buckle_piece("fivelinha", pth[2] + Z * 0.0036 + np.array([0, 0.004, 0]), X, (0, 1, 0), Z, 0.028, 0.022, 0.0045, 0.003, cfg["metal"], prong=False)
    fb.W = rigid(B, len(fb.P), **WR); ps.append(fb)
    # alca
    tro = Surf([(camisa.P, camisa.T[camisa.isl < 2]), (c["cinto"].P, c["cinto"].T)])
    hf = o + np.array([0, h / 2 - 0.004, 0]) + X * (-w / 2 + 0.004) * np.sign(X[2] * -1 or 1) + Z * D * 0.55
    hb_ = o + np.array([0, h / 2 - 0.004, 0]) - X * (-w / 2 + 0.004) * np.sign(X[2] * -1 or 1) + Z * D * 0.40
    if hf[2] < hb_[2]:
        hf, hb_ = hb_, hf
    p, nn = strap_path(tro, sp["alca"]["ombro"], hf, hb_, n=23)
    al = pp.ribbon_piece("alca", p, nn, 0.030 if m else 0.027, "tira", th=0.0032, dens=0.70)
    s = al.s
    k = np.maximum(sst(0.16, 0.03, s), sst(0.16, 0.03, s[-1] - s))
    k = np.tile(k, 5)[:, None]
    al.W = cw(al.P) * (1 - k) + rigid(B, len(al.P), **WR) * k
    ps.append(al)
    # gola virada
    g = pp.collar(sh, bN, B.wT, extra=[al], H=0.030 if key == "m" else 0.027, fall=0.050 if key == "m" else 0.044)
    g.target = 130; g.W = cw(g.P); ps.append(g); mats["gola"] = mt.collar_mat(cfg)


def rabicho(c, phi, comp, w, off=0.0062, drift=0.0, nome="rabicho", dens=0.95, extra=0.0):
    """ponta comprida do cinto: passa por cima dele e cai solta na frente da roupa"""
    hb = c["sp"]["belt_h"]
    pts = [c["ring_at"](phi, hb * 0.5 + 0.0015, 0.0012)[0], c["ring_at"](phi, hb * 0.5 - 0.004, 0.0088)[0], c["ring_at"](phi, 0.0, 0.0105)[0],
           c["ring_at"](phi, -hb * 0.5 - 0.004, 0.0092)[0]]
    d = np.array([np.sin(phi), 0, np.cos(phi)])
    y, x0, z = pts[-1][1], pts[-1][0], pts[-1][2]
    y1 = pts[2][1] - comp
    n = max(6, int(round((y - y1) / 0.045)))
    zs = []
    for k in range(1, n + 1):
        yy = y + (y1 - y) * k / n
        xx = x0 + drift * k / n
        best = -9
        for dx in (-w * 0.5, 0.0, w * 0.5):
            hit, p, _ = c["surf"].cast(np.array([[xx + dx, yy, 0.6]]), (0, 0, -1.0), 1.2)
            if hit[0]:
                best = max(best, p[0, 2])
        zs.append((xx, yy, best + off + extra))
    zs = np.array(zs)
    for i in range(1, len(zs)):                      # pendurado: nao volta para dentro mais que um pouco
        zs[i, 2] = max(zs[i, 2], zs[i - 1, 2] - 0.010)
    path = np.vstack([pts, zs])
    path[4:] = pp.smooth_loop(path, 2, closed=False)[4:]
    N = np.tile(d * 0.35 + np.array([0, 0, 0.65]), (len(path), 1))
    N[0] = d + np.array([0, 0.8, 0])
    tp = np.ones(len(path)); tp[-1] = 0.30; tp[-2] = 0.92
    r = pp.ribbon_piece(nome, path, N, w, "tira", th=0.0030, dens=dens, taper=tp)
    su = c["surf"]
    SW = np.vstack([c["camisa"].W, c["calca"].W])
    from scipy.spatial import cKDTree
    use = np.unique(su.T)
    r.W = near_w(r.P, su.P[use], SW[use], 6)
    # a fita inteira anda junto (media por fileira), para nao torcer
    m = len(path)
    q = r.W.reshape(5, m, -1).mean(0)
    r.W = np.tile(q, (5, 1))
    top = np.tile(np.arange(m) < 4, 5)
    r.W[top] = c["cw"](r.P[top])
    return r


def juntas(B, Ln):
    G = B.globals(Ln)
    return lambda n: G[B.idx[n]][:3, 3]


def gola_punhos(c, cor=(74, 48, 36), sub=None, seed=4, laco=(0.04, 0.28, 0.52, 0.76, 0.98)):
    """camisa de linho: gola padre, cordao cruzado na fenda e o rolinho da manga arregacada"""
    B, sp, cfg, ps, mats, cw = c["B"], c["sp"], c["cfg"], c["ps"], c["mats"], c["cw"]
    sh, camisa = c["sim"]["shirt"], c["camisa"]
    m = c["key"] == "m"
    g = pp.band_collar(sh, H=0.030 if m else 0.026)
    g.target = 130; g.W = cw(g.P); ps.append(g); mats["gola"] = mt.collar_mat(dict(cfg, gola_faixa=True))
    lc = pp.laces(sh, laco, sp["slitw"], 0.0105, sp["slit"], sp["nf"], cor, hang=(0.060, 0.052))
    pcs = [pp.tube("p", pp.drop_path(c["surf"], q[1], 0.004), 0.0021, cor) if isinstance(q, tuple) else q for q in lc]
    k = pp.join("cordao", pcs); k.W = cw(k.P); ps.append(k)
    mats["punho"] = mt.cuff_mat(cfg)
    c["ps_punho"] = {}
    for i, sg in ((1, 1), (2, -1)):
        R = sh["rings"][i][0]
        p = c["ps_punho"][sg] = pp.roll_cuff("punho_" + "lr"[i - 1], R, seed=i + seed, bulge=0.0105 if m else 0.0092, w=0.017 if m else 0.015)
        q = np.unique(camisa.T[camisa.isl == (2 if sg > 0 else 3)])
        p.W = near_w(p.P, camisa.P[q], camisa.W[q], 6)
        ps.append(p)


def bracadeiras(c, cor=(66, 49, 41), cor_tira=(56, 39, 32), tt=(0.525, 0.685, 0.845), mat=None, cor_fiv=(132, 120, 102), pad=0.0060, larg=0.0085, fiv=(0.021, 0.024), t0=0.43, t1=0.945):
    """bracadeiras de couro com tiras e fivelas"""
    B, sp, cfg, ps, mats = c["B"], c["sp"], c["cfg"], c["ps"], c["mats"]
    sh, bN, camisa, ps_punho = c["sim"]["shirt"], c["bN"], c["camisa"], c.get("ps_punho")
    J = juntas(B, sh["Ln"])
    mats["bracadeira"] = mat or mt.bracer_mat(cor, cfg); mats["tirinha"] = mt.belt_mat(dict(cfg, belt=cor_tira, belt_stitch=0.0))
    BW = body_weights(B)
    out = []
    for sd, sg in (("l", 1), ("r", -1)):
        e, w = J("lowerarm_" + sd), J("hand_" + sd)
        ax = w - e; L = np.linalg.norm(ax); ax = ax / L
        br = pp.bracer("bracadeira_" + sd, bN, B.arm[sg], e, ax, L, t0, t1, pad=pad, n=14, rows=4)
        C, r, ts, ang, u, v, _ = br.fr
        fd = np.array([sg * 0.55, 0.15, 0.82])
        af = np.arctan2(fd @ v, fd @ u)                    # lado das fivelas: para a frente e para fora
        br.sf = np.interp((af + np.pi) % (2 * np.pi), np.r_[ang + np.pi, 2 * np.pi], br.per_s)
        br.gap = 0.016
        br.vs = [(t - t0) * L for t in tt]
        sel = np.nonzero((B.vcls >= 1) & (np.sign(B.wP[:, 0]) == sg))[0]
        w_ = lambda P: near_w(P, bN[sel], BW[sel], 8)
        br.W = w_(br.P)
        br.dens = 0.90
        ps.append(br); out.append(br)
        q_ = np.unique(camisa.T[camisa.isl == (2 if sg > 0 else 3)])
        for q_ in ((q_, None) if ps_punho else (q_,)):
            X = camisa.P[q_] if q_ is not None else ps_punho[sg].P
            tt_ = ((X - e) @ ax) / L
            lim = t0 + 0.012 / L
            ov = np.maximum(tt_ - lim, 0)
            X = X - ax * (ov * L * 0.92)[:, None]
            if q_ is not None:
                camisa.P[q_] = X
            else:
                ps_punho[sg].P = X
        for q, t in enumerate(tt):
            hh = larg
            n = 14
            aa = np.arange(n) / n * 2 * np.pi - np.pi
            rows = []
            for dy, off in ((-hh, 0.0026), (hh, 0.0026)):
                p_, rad = br.at(t + dy / L, aa, off)
                rows.append(p_)
            O = np.array([rad - ax * 0.5, rad + ax * 0.5])
            P = np.array(rows)
            per = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.vstack([P[1], P[1][:1]]), axis=0), axis=1))]
            vv = np.array([-hh, hh])
            s_ = pp.grid("tirinha_%s%d" % (sd, q), P, np.stack([np.tile(per, (2, 1)), np.tile(vv[:, None], (1, n + 1))], -1), O, "tirinha", closed=True, dens=0.70)
            s_.N = nrmz(O).reshape(-1, 3); s_.a0, s_.a1 = -hh, hh
            s_.W = w_(s_.P); ps.append(s_)
            o, rd = br.at(t, af, 0.0036)
            o, rd = o[0], rd[0]
            f = pp.buckle_low("fiv_%s%d" % (sd, q), o, np.cross(ax, rd), ax, rd, fiv[0], fiv[1], 0.0045, 0.0036, cor_fiv)
            f.W = w_(f.P); ps.append(f)
    return out


def add_linen(c):
    B, sp, cfg, ps, mats, cw = c["B"], c["sp"], c["cfg"], c["ps"], c["mats"], c["cw"]
    m = c["key"] == "m"
    gola_punhos(c)
    bracadeiras(c)
    # cinto: fivela de argola e a ponta comprida caindo na frente
    pb = 0.06
    o, d, t = c["ring_at"](pb, 0.0, 0.0056)
    f = buckle_piece("fivela", o, np.cross([0, 1.0, 0], d), (0, 1, 0), d, 0.044, sp["belt_h"] + 0.010, 0.0065, 0.0042, (150, 118, 78))
    f.W = cw(f.P); ps.append(f)
    r = rabicho(c, -0.20, 0.42 if m else 0.40, 0.037 if m else 0.034, drift=-0.012)
    ps.append(r); mats["tira"] = mt.strap_mat((116, 68, 52))


def borda(c, y, cor):
    B, ps, mats = c["B"], c["ps"], c["mats"]
    for g in pp.boot_rim(c["botas"], B, y, h=0.010, th=0.0035, n=12):
        sg = 1 if g.name.endswith("l") else -1
        s = np.sign(c["botas"].P[c["botas"].T][:, :, 0].mean(1)) == sg
        q = np.unique(c["botas"].T[s])
        g.W = near_w(g.P, c["botas"].P[q], c["botas"].W[q], 6)
        ps.append(g)
    mats["borda"] = mt.rim_mat(cor)


def add_wool(c):
    B, sp, cfg, ps, mats, cw = c["B"], c["sp"], c["cfg"], c["ps"], c["mats"], c["cw"]
    sh, bN, key, camisa = c["sim"]["shirt"], c["bN"], c["key"], c["camisa"]
    m = key == "m"
    # camisa de baixo: gola padre de linho por dentro do decote
    sub = dict(cfg, shirt=(144, 122, 96), fabric="linen", weave=1.2)
    g = pp.band_collar(sh, H=0.034 if m else 0.030, inset=0.0075, up_=-0.004, name="golinha", open_=0.030)
    g.target = 110; g.W = cw(g.P); ps.append(g); mats["golinha"] = mt.collar_mat(dict(sub, gola_faixa=True))
    lc = pp.laces(sh, (0.10, 0.62), sp["slitw"], 0.0085, sp["slit"], sp["nf"], (86, 58, 40), hang=(0.050, 0.042))
    pcs = [pp.tube("p", pp.drop_path(c["surf"], q[1], 0.004), 0.0020, (86, 58, 40)) if isinstance(q, tuple) else q for q in lc]
    k = pp.join("cordao", pcs); k.W = cw(k.P); ps.append(k)
    # cinto fino: fivela e ponta comprida
    pb = 0.30
    o, d, t = c["ring_at"](pb, 0.0, 0.0056)
    f = buckle_piece("fivela", o, np.cross([0, 1.0, 0], d), (0, 1, 0), d, 0.040, sp["belt_h"] + 0.010, 0.0060, 0.0040, cfg["metal"])
    f.W = cw(f.P); ps.append(f)
    r = rabicho(c, 0.42, 0.40 if m else 0.38, 0.027 if m else 0.025, drift=0.004)
    ps.append(r); mats["tira"] = mt.strap_mat((84, 57, 41))
    # bolsinha do cinto, na frente a direita
    phi = -0.72
    w, h, D = (0.140, 0.122, 0.044) if m else (0.130, 0.114, 0.041)
    ytop = sp["y_belt"] + 0.004
    Z = np.array([np.sin(phi), 0, np.cos(phi)]); X = np.cross([0, 1.0, 0], Z)
    ys = np.linspace(ytop - h, ytop, 7); xs = np.linspace(-w / 2, w / 2, 9)
    O = np.array([X * a + np.array([0, y, 0]) + np.array([0, 0, -0.02]) + Z * 0.5 for a in xs for y in ys])
    hit, p, nn = c["surf"].cast(O, -Z, 0.6)
    dep = np.percentile((p[hit] - np.array([0, 0, -0.02])) @ Z, 84)
    o = np.array([0, ytop - h / 2, -0.02]) + Z * (dep + 0.001)
    bag, flap = pp.satchel(o, X, (0, 1.0, 0), Z, w, h, D, flap=0.60)
    bag.target, flap.target = 116, 76
    WR = dict(pelvis=0.80, thigh_r=0.20)
    bag.W, flap.W = rigid(B, len(bag.P), **WR), rigid(B, len(flap.P), **WR)
    mats["bolsa"] = mt.bag_mat((98, 68, 48)); mats["aba"] = mt.flap_mat((90, 61, 43))
    ps += [bag, flap]
    zf = D + 0.0140
    pth = np.array([o + np.array([0, 1.0, 0]) * y + Z * z for y, z in ((h / 2 - h * 0.60 + 0.028, zf - 0.0045), (h / 2 - h * 0.60 + 0.008, zf - 0.002), (h / 2 - h * 0.60 - 0.012, zf - 0.0035), (h / 2 - h * 0.60 - 0.034, zf - 0.007))])
    fe = pp.ribbon_piece("fecho", pth, np.tile(Z, (4, 1)), 0.018, "tira", th=0.003, dens=1.0, taper=np.array([0.95, 1, 1, 0.55]))
    fe.W = rigid(B, len(fe.P), **WR); ps.append(fe)
    # borda do cano e gorro
    borda(c, c["botas"].cut, (78, 56, 40))
    ps.append(gorro(c)); mats["gorro"] = mt.knit_mat((140, 121, 98))


def gorro(c):
    """gorro na cabeca do heroi: cobre os cabelos que ele pode ter"""
    key, B, S = c["key"], c["B"], c["S"]
    P = []
    for q in ("e19", "p1", "p2", "p3", "p4"):
        if key == "f" and q == "p2":                       # cabelo volumoso: o jogo troca por outro debaixo do gorro
            continue
        if key == "m" and q == "p4":                       # barba
            continue
        P.append(pp.game_mesh("hero_%s_%s_l0" % (key, q), c["src"])["pos"])
    P = np.vstack(P)
    yb = 1.722 if key == "m" else 1.683
    g = pp.beanie(P, yb, 0.001 if key == "m" else -0.011)
    M = S[B.idx["Head"]]
    g.P = g.P @ M[:3, :3].T + M[:3, 3]
    g.N = g.N @ M[:3, :3].T
    g.W = rigid(B, len(g.P), Head=1.0)
    return g


BOOTS_ATUAL = ["alta"]


# versoes para moradores e bandidos: tiradas da malha do heroi (mesmos vertices, so a lista de triangulos muda).
# triangulos por peca: (perto, longe); 0 = a peca some de longe (a textura ja mostra o resto)
NPC_ALVO = dict(camisa=(560, 220), botas=(280, 176), calca=(240, 126), cinto=(84, 24), ponta=(14, 0), punho=(52, 14), bolsa=(56, 18), aba=(36, 12),
                fecho=(10, 0), alca=(70, 24), gola=(104, 20), golinha=(80, 16), forro=(40, 0), cordao=(52, 0), maos=(260, 76), pescoco=(92, 24),
                fivela=(22, 0), fivelinha=(16, 0), bracadeira=(112, 20), tirinha=(28, 0), fiv=(12, 0), rabicho=(44, 14), borda=(52, 0), gorro=(210, 64))
NPC_ALVO_DE = {
    "malha": dict(camisa=(540, 200), manga=(200, 70), gorjal=(96, 24), ombro=(130, 44), bracadeira=(200, 36), tirinha=(56, 0), fiv=(24, 0), rebites=(40, 0)),
    "aco": dict(camisa=(380, 130), cota=(400, 150), gorjal=(100, 20), vivo=(36, 0), faixa=(110, 34), domo=(180, 64), lame=(76, 24), bracadeira=(160, 30), chapa=(110, 32),
                luva=(100, 28), rebites=(100, 0)),
    "zumbi": dict(camisa=(440, 150), calca=(250, 100), cinto=(60, 16), barra=(72, 24), fivela=(20, 0), ponta=(0, 0), passador=(24, 0), suspensorio=(72, 20), gola=(84, 16),
                  punho=(96, 24), cruz=(32, 10), cabeca=(430, 110), olho=(8, 4), boca=(4, 0), cabelo=(150, 50), mechas=(80, 0), maos=(300, 80), pes=(170, 48), pescoco=(50, 12)),
}
# regioes para tingir (SkinMesh.reg): 1 botas, 2 gorro, 3 calca, 4 couro (cinto, bolsa, bracadeiras), 5 camisa, 6 camisa de baixo e cordao, 7 metal
REGIAO = dict(botas=1, borda=1, gorro=2, calca=3, cinto=4, ponta=4, rabicho=4, alca=4, bolsa=4, aba=4, fecho=4, bracadeira=4, tirinha=4,
              camisa=5, punho=5, gola=5, forro=5, golinha=6, cordao=6, fivela=7, fivelinha=7, fiv=7, maos=0, pescoco=0,
              # armaduras: 2 faixa da cintura, 4 couro, 5 pano ou cota, 6 manga de baixo, 7 metal
              manga=6, gorjal=4, ombro=4, rebites=7, cota=7, vivo=7, faixa=2, domo=7, lame=7, chapa=7, luva=4,
              peitoral=4, placa=4, correia=4, cinturao=4, tiras=4, abas=4, tasset=4,
              capuz=0, forro_capuz=0, manto=0, tira_c=0, fivela_c=0)
# mortos-vivos: 1 pele, 2 cabelo, 3 calca, 4 couro, 5 camisa, 6 cruz, 7 metal
REGIAO_DE = {"hunter": dict(gola=2, cordao=2),  # a gola virada e o cordao saem debaixo do capuz (tinta igual a da camisa: game.c)
             "zumbi": dict(cabeca=1, maos=1, pes=1, pescoco=1, boca=0, olho=0, cabelo=2, mechas=2, barra=3, passador=3, suspensorio=4, cruz=6),
             "aco": dict(maos=4)}


def familia(nm):
    """punho_l -> punho, tirinha_r2 -> tirinha, bordal -> borda"""
    if nm in REGIAO:
        return nm
    f = nm.split("_")[0]
    return "borda" if f.startswith("borda") else f


def niveis(key, name):
    """malhas que a roupa tem: 0 heroi, 1 morador perto, 2 morador longe"""
    if name == "zumbi":
        return (1, 2)
    return (0,) if name == "couro" or (key == "f" and name in ("malha", "aco")) else (0, 1, 2)


def npc_lods(ps, nv=(0, 1, 2), name=""):
    """pc.lods[nivel] = (T, A) ou None"""
    alvos = dict(NPC_ALVO, **NPC_ALVO_DE.get(name, {}))
    for pc in ps:
        T, A, N, al = pc.lod
        pc.lods = [(T, A) if 0 in nv else None, None, None]
        if getattr(pc, "capuz", False) or 1 not in nv:
            continue
        W = pc.W[:, np.nonzero(pc.W.max(0) > 0.02)[0]]
        g = pc.isl[al] if getattr(pc, "isl", None) is not None else None
        for l, alvo in zip((1, 2), alvos[familia(pc.name)]):
            if alvo == 0:
                pc.lods[l] = (T[:0], A[:0]); continue
            if alvo < len(T):
                T, A, k = geo.decimate(pc.P, T, A, alvo, grp=g, bone=W, bone_w=0.4, seam_w=6.0)
                if g is not None:
                    g = g[k]
            pc.lods[l] = (T, A)


def bake(ps, mats, B, body, verbose=True, nv=(0, 1, 2), name=""):
    P_ = {pc.name: pc for pc in ps}
    cobre = [q for q in ps if q.name in ("cinto", "alca", "gola", "bolsa", "punho_l", "punho_r", "bolsinha") or getattr(q, "cobre", False)]
    if cobre:
        pp.hide_under(P_["camisa"], cobre, 0.0055)
    if BOOTS_ATUAL[0] == "baixa":
        pp.hide_under(P_["botas"], [P_["calca"]], 0.0130, reach=0.03, it=1, sel=P_["botas"].P[:, 1] > 0.085)
    if "pescoco" in P_:
        pp.hide_under(P_["pescoco"], [P_["camisa"]] + [q for q in ps if q.name in ("gola", "golinha")], 0.0140)
    pp.hide_under(P_["maos"], [P_["camisa"]] + [q for q in ps if q.name.startswith(("punho", "bracadeira"))], 0.0100, it=1)
    ym = body[B.torso][:, :, 1].min(1)
    bvh = assar.prepare(ps, body, B.torso[ym > P_["pescoco"].P[:, 1].min() + 0.04])
    for pc in ps:
        if pc.uv is not None and pc.name in ("camisa", "calca", "botas"):
            pp.cull_hidden(pc, [q for q in ps if q is not pc and not getattr(q, "capuz", False)])
        if getattr(pc, "solta", False):
            ar.separa_ilhas(pc)
    lows = {}
    for pc in ps:
        T, A, N, al = assar.reduce_piece(pc, pc.target)
        pc.lod = (T, A, N, al)
        lows[pc.name] = (T, A, N)
    # pele por baixo da malha JA reduzida (os triangulos grandes cortam caminho)
    class Leve:
        pass
    leves = {}
    for nm in ("camisa", "gola", "golinha", "punho_l", "punho_r", "bracadeira_l", "bracadeira_r"):
        if nm in P_:
            q = leves[nm] = Leve(); q.P, q.T = P_[nm].P, P_[nm].lod[0]
    for nm, gap in (("pescoco", 0.012), ("maos", 0.009)):
        pc = P_[nm]
        for _ in range(2):
            pp.hide_under(pc, list(leves.values()), gap, reach=0.035, it=0)
    npc_lods(ps, (0,) if nv == 1 else nv, name)
    at = assar.Atlas(ps, verbose=verbose)
    img, cov = assar.paint(ps, at, lows, bvh, mats)
    if verbose:
        print("  triangulos:", {pc.name: len(pc.lod[0]) for pc in ps}, sum(len(pc.lod[0]) for pc in ps))
    return at, img, cov


# ---------------------------------------------------------------- saida em C

def carr(name, ty, a, per=24, fmt="%d"):
    a = np.asarray(a).ravel()
    ln = ["const %s %s[%d] = {" % (ty, name, len(a))]
    for i in range(0, len(a), per):
        ln.append(" " + ",".join(fmt % v for v in a[i:i + per]) + ",")
    ln.append("};")
    return "\n".join(ln)


# ossos de junta: giram metade do que a dobra gira e ficam no centro dela. Sem eles o pano folgado murcha no cotovelo e no
# joelho quando o braco cruza (a media de duas posicoes muito giradas cai para dentro). Usam vagas de pontas de dedo, que
# nenhuma malha do jogo usa mais (tools/patch_roupas.py); o jogo calcula a pose deles em skin.c (pose_joints)
JUNTAS = (("index_04_leaf_l", "upperarm_l", "lowerarm_l"), ("index_04_leaf_r", "upperarm_r", "lowerarm_r"),
          ("middle_04_leaf_l", "thigh_l", "calf_l"), ("middle_04_leaf_r", "thigh_r", "calf_r"))


def quat(R):
    w = np.sqrt(np.maximum(0, 1 + R[0, 0] + R[1, 1] + R[2, 2])) / 2
    x = np.sqrt(np.maximum(0, 1 + R[0, 0] - R[1, 1] - R[2, 2])) / 2
    y = np.sqrt(np.maximum(0, 1 - R[0, 0] + R[1, 1] - R[2, 2])) / 2
    z = np.sqrt(np.maximum(0, 1 - R[0, 0] - R[1, 1] + R[2, 2])) / 2
    return np.array([w, np.copysign(x, R[2, 1] - R[1, 2]), np.copysign(y, R[0, 2] - R[2, 0]), np.copysign(z, R[1, 0] - R[0, 1])])


def quat_mat(q):
    w, x, y, z = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)],
                     [2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)],
                     [2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)]])


def com_juntas(S, sk):
    """matrizes de pele da pose com os ossos de junta no lugar (mesma conta de pose_joints em skin.c)"""
    S = S.copy()
    for j, a, b in JUNTAS:
        i, a, b = sk.idx[j], sk.idx[a], sk.idx[b]
        qa, qb = quat(S[a][:3, :3]), quat(S[b][:3, :3])
        q = qa + qb * (1 if qa @ qb >= 0 else -1)
        R = quat_mat(q / np.linalg.norm(q))
        J = np.asarray(sk.J[b])
        S[i] = np.eye(4)
        S[i][:3, :3] = R
        S[i][:3, 3] = (S[a] @ np.r_[J, 1.0])[:3] - R @ J
    return S


def pesos_juntas(W):
    """pontas de dedo e do pe passam para o osso de tras; dobra (a, b) vira (a, junta) ou (junta, b)"""
    W = W.copy()
    ix = NOMES.index
    for sd in "lr":
        for f in ("index", "middle", "ring", "pinky", "thumb"):
            W[:, ix("%s_03_%s" % (f, sd))] += W[:, ix("%s_04_leaf_%s" % (f, sd))]
            W[:, ix("%s_04_leaf_%s" % (f, sd))] = 0
        W[:, ix("ball_" + sd)] += W[:, ix("ball_leaf_" + sd)]
        W[:, ix("ball_leaf_" + sd)] = 0
    for j, a, b in JUNTAS:
        j, a, b = ix(j), ix(a), ix(b)
        s = W[:, a] + W[:, b]
        t = W[:, b] / np.maximum(s, 1e-9)
        W[:, j] = s * (1 - np.abs(2 * t - 1))
        W[:, a] = s * np.maximum(1 - 2 * t, 0)
        W[:, b] = s * np.maximum(2 * t - 1, 0)
    return W


def game_arrays(ps, img, S, name="", S2=None):
    """junta as pecas numa malha so (vertices unicos), de volta a pose de bind. Os niveis (heroi, morador perto, morador longe)
    usam os mesmos vertices; o capuz fica no fim, para o heroi poder usar a roupa sem ele.
    S2: matrizes da metade direita (x < 0), quando ela e o espelho da esquerda e a pose nao e igual dos dois lados"""
    reg = dict(REGIAO, **REGIAO_DE.get(name, {}))
    PV, NV, BV, WV, UV, CV, QN, QT = [], [], [], [], [], [], [], []
    TT = [[], [], []]; FF = [[], [], []]; RR = [[], [], []]
    off = nv0 = nt0 = 0
    blur = np.clip(np.stack([assar.cv2.GaussianBlur(np.asarray(img, np.float32)[..., k], (0, 0), 1.2) for k in range(3)], -1), 0, 255)
    err = 0.0
    tem = lambda q: getattr(q, "capuz", False)
    for pc in sorted(ps, key=lambda q: (tem(q), q.uv is None, q.flags & 32)):
        N = pc.lod[2]
        tex = pc.uv is not None
        par = lambda T, A: np.c_[T.ravel(), A.ravel() if tex else np.zeros(T.size, int)]
        ls = [l for l in range(3) if pc.lods[l] is not None]
        ks = [par(*pc.lods[l]) for l in ls]
        if sum(len(k) for k in ks) == 0:
            continue
        u, inv = np.unique(np.vstack(ks), axis=0, return_inverse=True)
        inv = inv.ravel()
        p, a = u[:, 0], u[:, 1]
        # (no jogo o osso da ponta do pe esquerdo virou a mandibula: so o pescoco usa)
        o, w0 = top2(pc.W if pc.name == "pescoco" and name != "zumbi" else pesos_juntas(pc.W))
        o, w0 = o[p], w0[p]
        w = (w0 / 255.0)[:, None, None]
        Pn = pc.P[p]

        def volta(S):
            M = S[o[:, 0]] * w + S[o[:, 1]] * (1 - w); X = np.linalg.solve(M, np.c_[Pn, np.ones(len(Pn))][..., None])[:, :3, 0]
            return X, nrmz(np.einsum("nji,nj->ni", S[o[:, 0]][:, :3, :3], N[p])), np.abs(np.einsum("nij,nj->ni", M, np.c_[X, np.ones(len(X))])[:, :3] - Pn).max()
        Pb, Nb, e = volta(S); err = max(err, e)
        if S2 is not None:
            Pd, Nd, e = volta(S2); err = max(err, e); k = np.where(np.abs(Pn[:, 0]) < 1e-6, 0.5, (Pn[:, 0] < 0) * 1.0)[:, None]
            Pb = Pb * (1 - k) + Pd * k; Nb = nrmz(Nb * (1 - k) + Nd * k)
        if tex:
            uv = pc.auv[a]
            xy = np.clip((uv * img.shape[0]).astype(int), 0, img.shape[0] - 1)
            c = blur[xy[:, 1], xy[:, 0]]
        else:
            uv = np.zeros((len(p), 2)); c = pc.col[p]
        PV.append(Pb); NV.append(Nb); BV.append(o); WV.append(w0); UV.append(uv); CV.append(c)
        fl = (pc.flags & ~2) | (64 if tex else 0) | (2 if (pc.flags & 2 or pc.name in ("camisa", "calca")) else 0)
        i = 0
        for l, k in zip(ls, ks):
            t = inv[i:i + len(k)].reshape(-1, 3); i += len(k)
            TT[l].append(t + off)
            FF[l].append(np.full(len(t), fl)); RR[l].append(np.full(len(t), reg[familia(pc.name)]))
        off += len(p)
        if not tem(pc):
            nv0 = off; nt0 = sum(len(t) for t in TT[0])
        QN.append(pc.name); QT.append([len(k) // 3 for k in ks])
    game_arrays.pecas = (QN, QT)
    junta = lambda q: np.concatenate(q) if q else np.zeros(0, int)
    return dict(pos=np.vstack(PV), nrm=np.vstack(NV), b=np.vstack(BV), w=np.concatenate(WV), uv=np.vstack(UV), col=np.vstack(CV),
                tri=[np.vstack(t) if t else np.zeros((0, 3), int) for t in TT], flg=[junta(f) for f in FF], reg=[junta(r) for r in RR], nv0=nv0, nt0=nt0), err


# bloco pronto para o GS (envio pela VIF1 no meio do quadro): 6 qwords de tags e registradores antes de cada imagem.
# [256x256] | [128x128] [64x64] [32x32] [paleta 16x16] [TEXFLUSH]; a parte depois da barra basta para quem esta longe.
# As tags ficam zeradas aqui e sao escritas pelo jogo (dependem do lugar na memoria de video)
CAB = 96


def bloco_gs(idx, pal, img):
    m = assar.mips(img, pal)
    k = np.arange(256)
    c = np.zeros((256, 4), np.uint8)
    c[(k & ~0x18) | ((k & 0x08) << 1) | ((k & 0x10) >> 1)] = np.c_[pal.astype(np.uint8), np.full(256, 0x80, np.uint8)]
    z = np.zeros(CAB, np.uint8)
    return np.concatenate([z, idx.ravel(), z, m[0].ravel(), z, m[1].ravel(), z, m[2].ravel(), z, c.ravel(), np.zeros(32, np.uint8)])


def write_c(out, res):
    """outfit_data.c (homem e a tabela), outfit_data_f.c (mulher) e outfit_data_z.c (mortos-vivos)"""
    cab = ["/* GERADO por tools/build_clothes.py. Nao editar a mao.",
           "   Roupas de tecido, armaduras e mortos-vivos: pano simulado em cima do corpo, textura de 256x256 pintada a partir da simulacao.",
           "   Malhas: heroi, morador perto, morador longe e heroi de capuz (mesmos vertices, listas de triangulos diferentes).",
           "   Botas: Modular Character Outfits - Fantasy, de Quaternius (CC0), repintadas. */", '#include "outfit.h"', ""]
    st = lambda x: "static " + x

    def malha(ln, key, nm):
        g, gs, pal, idx = res[key, nm]
        n = "of_%s_%s" % (key, nm)
        nv = len(g["pos"])
        ln.append(st(carr(n + "_pos", "float", g["pos"], 12, "%.5ff")))
        for f, ty, a in (("nrm", "signed char", np.clip(np.round(g["nrm"] * 127), -127, 127)), ("wb", "unsigned char", g["b"]), ("ww", "unsigned char", g["w"]),
                         ("vcol", "unsigned char", np.clip(np.round(g["col"]), 0, 255)),
                         ("uv", "unsigned short", np.clip(np.round(g["uv"] * 32768), 0, 32768))):
            ln.append(st(carr(n + "_" + f, ty, a.astype(int))))
        for l in range(3):
            if len(g["tri"][l]):
                ln.append(st(carr("%s_tri%d" % (n, l), "unsigned short", g["tri"][l].astype(int))))
                ln.append(st(carr("%s_flg%d" % (n, l), "unsigned char", g["flg"][l].astype(int), 48)))
                ln.append(st(carr("%s_reg%d" % (n, l), "unsigned char", g["reg"][l].astype(int), 48)))
        ln.append("const SkinMesh %s[4] = {" % n)
        for l, nv_, nt_ in ((0, g["nv0"], g["nt0"]), (1, nv, len(g["tri"][1])), (2, nv, len(g["tri"][2])), (0, nv, len(g["tri"][0]))):
            if nt_ == 0:
                ln.append("    { 0 },"); continue
            ln.append("    { %d, %d, %s_pos, %s_nrm, %s_wb, %s_ww, %s_tri%d, 0, %s_flg%d, %s_reg%d, 0, 0, 0, 0, 0, 0, 0, 0, 0, %s_vcol, %s_uv }," %
                      (nv_, nt_, n, n, n, n, n, l, n, l, n, l, n, n))
        ln.append("};")
        v = pal.astype(int)
        v = v[:, 0] | (v[:, 1] << 8) | (v[:, 2] << 16) | (0x80 << 24)
        ln.append(st(carr(n + "_pal", "unsigned int", v, 8, "0x%08x")))
        if gs is not None:
            ln.append(carr(n + "_gs", "unsigned char", gs, 64).replace("const unsigned", "static unsigned", 1).replace("] = {", "] __attribute__((aligned(64))) = {", 1))
            o1 = CAB + 65536 + CAB; o2 = o1 + 16384 + CAB; o3 = o2 + 4096 + CAB
            ln.append("const TexImage %s_tex = { 256, 256, %s_gs + %d, %s_pal, { %s_gs + %d, %s_gs + %d, %s_gs + %d }, 141.0f, %s_gs };" % (n, n, CAB, n, n, o1, n, o2, n, o3, n))
        else:                                          # so o heroi veste: a imagem basta
            ln.append(carr(n + "_img", "unsigned char", idx, 64).replace("const unsigned", "static const unsigned", 1).replace("] = {", "] __attribute__((aligned(64))) = {", 1))
            ln.append("const TexImage %s_tex = { 256, 256, %s_img, %s_pal, { 0, 0, 0 }, 141.0f, 0 };" % (n, n, n))
        ln.append("")
        return n

    tab = []
    fim = {}
    for key in "mf":
        ln = list(cab)
        row = []
        for nm in OUTFITS:
            n = malha(ln, key, nm)
            row.append("{ %s, &%s_tex }" % (n, n))
        tab.append("    { " + ",\n      ".join(row) + " }")
        ln.append("/* juntas (cotovelos e joelhos): osso, osso de cima, osso de baixo, centro da dobra na pose de ligacao */")
        ln.append(carr("outfit_joints_" + key, "float", res[key, OUTFITS[0]][0]["juntas"], 6, "%.5ff"))
        ln.append("")
        fim[key] = ln
    mas = fim["m"]
    mas.append("".join("extern const SkinMesh of_f_%s[4];\nextern const TexImage of_f_%s_tex;\n" % (n, n) for n in OUTFITS))
    mas.append("const OutfitDef outfit_def[2][OUTFIT_COUNT] = {   /* [homem, mulher][cacador, linho, la, couro, malha, aco] */")
    mas.append(",\n".join(tab))
    mas.append("};")
    z = list(cab)
    n = malha(z, "m", "zumbi")
    z.append("const OutfitDef outfit_zombie = { %s, &%s_tex };" % (n, n))
    for ln, arq in ((mas, "outfit_data.c"), (fim["f"], "outfit_data_f.c"), (z, "outfit_data_z.c")):
        open(os.path.join(out, arq), "w").write("\n".join(ln) + "\n")


NOMES = []


def build_one(job):
    key, nm = job
    B = gm.Posed(key)
    NOMES[:] = list(B.sk.names)
    nv = niveis(key, nm)
    ps, mats, cfg, sim = assemble(B, key, nm, verbose=False, capuz=0 in nv)
    at, img, cov = bake(ps, mats, B, sim["shirt"]["body0"][:len(B.wP)], verbose=False, nv=nv, name=nm)
    idx, pal = assar.palette(np.clip(img, 0, 255), cov)
    qimg = pal[idx]
    g, err = game_arrays(ps, qimg, com_juntas(B.skin(sim["shirt"]["Ln"]), B.sk), nm)
    g["juntas"] = np.array([[B.sk.idx[j], B.sk.idx[a], B.sk.idx[b], *B.sk.J[B.sk.idx[b]]] for j, a, b in JUNTAS], float)
    if os.environ.get("CLOTH_DEBUG"):
        pickle.dump((g, game_arrays.pecas, idx, pal), open(os.path.join(CACHE, "jogo_%s_%s.pkl" % (key, nm)), "wb"))
    gs = bloco_gs(idx.astype(np.uint8), pal, qimg) if 1 in nv else None
    nt = [len(t) for t in g["tri"]]
    by = len(g["pos"]) * (12 + 3 + 2 + 1 + 3 + 4) + sum(nt) * 8 + (len(gs) if gs is not None else 65536) + 1024
    print("%s %-7s %4d vertices  triangulos: heroi %4d (+%d do capuz), morador perto %4d, longe %3d  %3.0f texels/m  %3.0f KB  (volta ao bind: erro %.2g mm)" %
          (key, nm, len(g["pos"]), g["nt0"], nt[0] - g["nt0"], nt[1], nt[2], at.D, by / 1024.0, err * 1000), flush=True)
    return job, (g, gs, pal, idx)


def main():
    from multiprocessing import Pool
    a = [x for x in sys.argv[1:] if not x.startswith("--")]
    out = a[0] if a else os.path.join(HERE, "..", "src")
    geo.L                                              # compila a biblioteca antes de dividir
    jobs = [(k, n) for k in "mf" for n in OUTFITS] + [("m", "zumbi")]
    with Pool(2) as p:
        res = dict(p.imap(build_one, jobs))
    write_c(out, res)


def view_meshes(ps, img, body=None, bodyT=None, hi=False):
    ms = []
    if body is not None:
        ms.append(dict(P=body, T=bodyT, col=np.array([196, 150, 118.])))
    for pc in ps:
        T, A, N = (pc.T, pc.A, pc.N) if hi else pc.lod[:3]
        two = np.ones(len(T)) if (pc.flags & 2) else None
        if pc.uv is not None:
            ms.append(dict(P=pc.P, T=T, uv=pc.auv, uvT=A, tex=np.clip(img, 0, 255), nrm=N, two=two))
        else:
            ms.append(dict(P=pc.P, T=T, col=pc.col, nrm=N, two=two))
    return ms


if __name__ == "__main__":
    main()
