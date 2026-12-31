"""Natureza do mapa novo: pinheiros, formacoes de pedra, trigo e flores do campo de altitude (src/natureza_data.c), e as folhas de textura do
trigo, dos conjuntos de arvores de longe e do pinheiro visto de lado (troca as vagas TX_TRIGO, TX_CONJ e um quadro de TX_TREEIMP em
src/tex_data.c).

uso: python3 tools/build_natureza.py [pasta das previas]
"""
import os
import re
import sys
import numpy as np
from PIL import Image
from scipy.spatial import ConvexHull

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "src")
TX_ROCK, TX_BARK, TX_TRIGO, TX_CONJ, TX_LEAVES, TX_PINEBR, TX_TUFT, TX_FLOWERS, TX_TREEIMP = 3, 6, 7, 9, 19, 20, 21, 22, 26
TX_CLOUDS = 25
SOMBRA = 92                                                       # cor do vertice (tex_imp_shade) com que as folhas de longe voltam ao normal
SUN = np.array([-0.5206, 0.6608, 0.5407])              # SOL_* do render.h


# ---------------------------------------------------------------- texturas do jogo (para as previas e os impostores)
class Tex:
    def __init__(self):
        self.src = open(os.path.join(SRC, "tex_data.c")).read()
        self.tab = re.findall(r"^    \{ (\d+), (\d+), (\w+), (\w+),", self.src[self.src.index("tex_images[TX_COUNT]"):], re.M)
        self.cache = {}

    def arr(self, nome):
        m = re.search(r"%s\[\d+\][^=]*= \{(.*?)\};" % nome, self.src, re.S)
        return np.array([int(v, 0) for v in m.group(1).replace("\n", " ").split(",") if v.strip()], np.int64)

    def rgba(self, t):
        if t not in self.cache:
            w, h, i, p = self.tab[t]
            idx = self.arr(i); pal = self.arr(p)
            c = pal[idx].reshape(int(h), int(w))
            self.cache[t] = np.stack([c & 255, c >> 8 & 255, c >> 16 & 255, c >> 24 & 255], -1).astype(float)
        return self.cache[t]

    def gain(self, t):
        """valor do vertice que da a textura como ela e (128 = 1) ja com um pouco de folga"""
        return 128.0


# ---------------------------------------------------------------- malha: faces de 3 ou 4 vertices
class Malha:
    def __init__(self):
        self.f = []                                    # (tex, [(p, cor, uv), ...])

    def face(self, tex, ps, cs, uvs):
        self.f.append((tex, [(np.array(p, float), np.array(c, float), np.array(u, float)) for p, c, u in zip(ps, cs, uvs)]))

    def tris(self):
        n = 0
        for _, v in self.f: n += len(v) - 2
        return n

    def altura(self): return max(q[0][1] for _, v in self.f for q in v)
    def raio(self): return max(np.hypot(q[0][0], q[0][2]) for _, v in self.f for q in v)

    def junta(self, o, pos=(0, 0, 0), giro=0.0, esc=1.0):
        c, s = np.cos(giro), np.sin(giro)
        for t, v in o.f:
            self.f.append((t, [(np.array([p[0] * c + p[2] * s, p[1], -p[0] * s + p[2] * c]) * esc + pos, k, u) for p, k, u in v]))
        return self


# ---------------------------------------------------------------- pinheiro
def cartao(m, tex, raiz, ponta, lado, u, cores):
    """folha de galho: raiz -> ponta, com a largura para os dois lados. u: (raiz, ponta) na folha"""
    r, p, l = np.array(raiz, float), np.array(ponta, float), np.array(lado, float)
    m.face(tex, [r - l * 0.55, p - l, p + l, r + l * 0.55], [cores[0], cores[1], cores[1], cores[0]], [(u[0], 0), (u[1], 0), (u[1], 1), (u[0], 1)])


def tronco_reto(m, r0, r1, y1, lados, cor, pe=(0.0, 0.0), topo=(0.0, 0.0), y0=-0.25, rep=0.7):
    lad = [(np.cos(2 * np.pi * i / lados), np.sin(2 * np.pi * i / lados)) for i in range(lados)]
    for i in range(lados):
        a, b = lad[i], lad[(i + 1) % lados]; ps, cs, uv = [], [], []
        for (q, r, y, o, v) in ((a, r0, y0, pe, 0), (b, r0, y0, pe, 0), (b, r1, y1, topo, 1), (a, r1, y1, topo, 1)):
            ps.append((o[0] + q[0] * r, y, o[1] + q[1] * r)); kl = 0.62 + 0.42 * max(0, q[0] * SUN[0] + q[1] * SUN[2]) / 0.58
            cs.append(np.array(cor) * kl * (1.0 if v == 0 else 0.86)); uv.append((((i + (q is b)) / lados) * 2.0, v * (y1 - y0) * rep))
        m.face(TX_BARK, ps, cs, uv)


def pinheiro(seed, H, R, n, larg, tronco=6):
    """abeto: galhos em espiral do pe a ponta, sem andares; os de baixo caem mais, e a ponta de cada um pega o sol"""
    rng = np.random.RandomState(seed); m = Malha(); ga = np.pi * (3 - np.sqrt(5)); base = 0.05 * H
    tronco_reto(m, 0.020 * H, 0.003 * H, H * 0.92, tronco, (104, 88, 74))
    t = np.linspace(0, 1, 400); d = 0.46 + (1 - t) ** 0.8; q = np.cumsum(d); q = (q - q[0]) / (q[-1] - q[0])
    for i in range(n):
        k = np.interp((i + 0.5) / n, q, t); y = base + (0.94 * H - base) * k + rng.uniform(-0.10, 0.10)
        ang = i * ga + rng.uniform(-0.25, 0.25); r = (R * (1 - k) ** 0.80 + 0.22) * rng.uniform(0.80, 1.14) * (0.90 if k < 0.06 else 1.0)
        d = np.array([np.cos(ang), 0, np.sin(ang)]); s = np.array([-d[2], 0, d[0]]); cai = r * (0.56 - 0.20 * k) * rng.uniform(0.85, 1.15) + 0.12
        raiz = np.array([0, y + 0.10 * r + 0.10, 0]); ponta = np.array([0, y - cai, 0]) + d * r
        luz = (0.78 + 0.42 * max(0, d @ SUN / 0.75) + 0.26 * k) * rng.uniform(0.88, 1.12)
        c0 = np.array([62, 40, 36.]) * luz; c1 = np.array([148, 100, 80.]) * luz
        cartao(m, TX_PINEBR, raiz, ponta, s * r * larg, (0.03, 0.97), (c0, c1))
    for ang in (0.4, 0.4 + np.pi / 2):                    # ponteira
        d = np.array([np.cos(ang), 0, np.sin(ang)]); h = 0.12 * H
        cartao(m, TX_PINEBR, (0, H - h, 0), (0, H, 0), d * h * 0.20, (0.03, 0.97), ((108, 72, 58), (158, 106, 84)))
    return m


def frondosa(seed, H, R, nf, tam, longe=False):
    """arvore de campo: tres hastes que se abrem perto do chao e a copa em tufos irregulares de altura diferente, clara do lado do sol e
    por cima, escura por baixo e por dentro"""
    rng = np.random.RandomState(seed); m = Malha(); garfo = H * 0.16; tufos = []; casca = (112, 92, 74); a0 = rng.uniform(0, 6.28)
    tronco_reto(m, 0.036 * H, 0.027 * H, garfo, 5 if longe else 7, casca)
    hastes = [(a0, 0.40, 0.70), (a0 + 2.2, 0.46, 0.62), (a0 + 4.1, 0.30, 0.80)]
    for k, (a, ab, alt) in enumerate(hastes):
        d = np.array([np.cos(a), np.sin(a)]); meio = d * R * ab * 0.42; topo = d * R * ab; hm = garfo + (alt * H - garfo) * 0.46; g = Malha()
        tronco_reto(g, 0.022 * H, 0.015 * H, hm, 3 if longe else 5, (104, 85, 68), pe=(d[0] * 0.012 * H, d[1] * 0.012 * H), topo=tuple(meio), y0=garfo - 0.03 * H)
        if not longe: tronco_reto(g, 0.015 * H, 0.006 * H, alt * H, 4, (96, 78, 62), pe=tuple(meio), topo=tuple(topo), y0=hm - 0.02 * H)
        m.junta(g)
        # tufos da haste: um embaixo, aberto para fora, um no meio e um na ponta
        for (kr, kh, tr, th) in ((ab + 0.30, 0.40, 0.42, 0.115), (ab + 0.16, alt - 0.10, 0.47, 0.135), (ab - 0.10, alt + 0.10, 0.40, 0.120)):
            e = rng.uniform(0.88, 1.14); g2 = a + rng.uniform(-0.35, 0.35)
            tufos.append((np.array([np.cos(g2) * R * kr, H * (kh + rng.uniform(-0.03, 0.03)), np.sin(g2) * R * kr]), R * tr * e, H * th * e))
    for k in range(3):                                     # e tres soltos, entre uma haste e outra
        a = a0 + 1.1 + 2.1 * k + rng.uniform(-0.3, 0.3); e = rng.uniform(0.85, 1.1)
        tufos.append((np.array([np.cos(a) * R * 0.56, H * (0.52 + 0.10 * k + rng.uniform(-0.04, 0.04)), np.sin(a) * R * 0.56]), R * 0.40 * e, H * 0.115 * e))
    topo, pe = max(c[1] + h for c, _, h in tufos), min(c[1] - h for c, _, h in tufos); ga = np.pi * (3 - np.sqrt(5)); k = 0; i = 0; nt = len(tufos)
    cen = np.array([0, H * 0.56, 0.0]); ordem = np.argsort([-r * h for _, r, h in tufos])
    def luz_em(z, c, r, h):
        w = (z - cen) / np.array([R, H * 0.34, R]); fora = min(np.linalg.norm(w), 1.15); w /= np.linalg.norm(w) + 1e-6; l = (z - c) / np.array([r, h, r]); l /= np.linalg.norm(l) + 1e-6
        hz = np.clip((z[1] - pe) / (topo - pe), 0, 1); hl = np.clip(0.5 + 0.5 * l[1], 0, 1)
        return (0.34 + 0.24 * hz + 0.26 * hl + 0.52 * max(0, (0.5 * w + 0.6 * l) @ SUN)) * (0.72 + 0.28 * fora)
    if longe:                    # de longe: cada tufo sao duas folhas em cruz pelo meio dele; de qualquer lado ha uma de frente, e nenhuma aparece de perfil fora da copa
        for j, (c, r, h) in enumerate(tufos):
            g = rng.uniform(0, np.pi)
            for q in range(2):
                a = g + q * np.pi / 2; u = np.array([np.cos(a), 0, np.sin(a)]) * r * 1.20; v = np.array([0, h * 1.32, 0]); cant = [c - u - v, c + u - v, c + u + v, c - u + v]; f = rng.rand() < 0.5
                m.face(TX_LEAVES, cant, [np.array([126, 120, 112.]) * luz_em(z, c, r, h) * rng.uniform(0.95, 1.06) for z in cant], [(f, 1), (1 - f, 1), (1 - f, 0), (f, 0)])
        return m
    while k < nf and i < nf * 8:
        c, r, h = tufos[ordem[i % nt]]; j = i // nt; i += 1
        y = 1 - 2 * ((j * 0.618 + 0.37 * (i % nt)) % 1.0); y = y * 0.86 + 0.10; a = i * ga; q = np.sqrt(max(1 - y * y, 0)); n = np.array([np.cos(a) * q, y, np.sin(a) * q])
        p = c + n * np.array([r, h, r]) * 0.80
        if any(o is not c and (((p - o) / np.array([rr, hh, rr])) ** 2).sum() < 0.42 for o, rr, hh in tufos): continue      # por dentro da copa
        k += 1
        nn = n * np.array([1, 0.8, 1]) + np.array([0, 0.30, 0]); nn /= np.linalg.norm(nn)
        t1 = np.cross(nn, [0, 1, 0] if abs(nn[1]) < 0.9 else [1, 0, 0]); t1 /= np.linalg.norm(t1); t2 = np.cross(nn, t1); g = rng.uniform(0, np.pi)
        u, v = t1 * np.cos(g) + t2 * np.sin(g), t2 * np.cos(g) - t1 * np.sin(g); e = tam * rng.uniform(0.82, 1.16); cs = []
        cant = [p - u * e - v * e, p + u * e - v * e, p + u * e + v * e, p - u * e + v * e]
        for q_ in range(4):                                              # nenhum canto muito para fora da copa: de perfil a folha espetava no ar, como uma lanca
            for _ in range(14):
                if min(np.linalg.norm((cant[q_] - o) / np.array([rr, hh, rr])) for o, rr, hh in tufos) <= 1.27: break
                cant[q_] = p + (cant[q_] - p) * 0.91
        for z in cant: z[1] = max(z[1], pe - 0.10)                       # nada pendurado abaixo da copa: de perfil virava um fio solto no ar
        for z in cant: cs.append(np.array([126, 120, 112.]) * luz_em(z, c, r, h) * rng.uniform(0.95, 1.06))
        f = rng.rand() < 0.5
        m.face(TX_LEAVES, cant, cs, [(f, 0), (1 - f, 0), (1 - f, 1), (f, 1)])
    return m


# ---------------------------------------------------------------- pedras
def bloco(rng, tam, n=16, corte=0.35, plano=None):
    """bloco facetado: casca convexa de pontos numa caixa de cantos quebrados"""
    p = rng.uniform(-1, 1, (n * 3, 3)); s = np.abs(p).max(1, keepdims=True); p = p / np.maximum(s, 1e-6) * rng.uniform(0.80, 1.0, (len(p), 1))
    l1 = np.abs(p).sum(1); p = p[l1 < 3.0 - corte * 2.2][:n * 2]
    lo, hi = p.min(0), p.max(0)
    return ((p - lo) / (hi - lo) - 0.5) * np.array(tam)          # enche a caixa: o bloco encosta mesmo no que esta embaixo


def enxuga(p, alvo):
    """a mesma casca com menos cantos: tira um a um os que menos volume levam, e devolve o volume perdido engordando um tico o bloco"""
    p = p[ConvexHull(p).vertices]; v0 = ConvexHull(p).volume
    while len(p) > alvo:
        v = [ConvexHull(np.delete(p, i, 0)).volume for i in range(len(p))]; p = np.delete(p, int(np.argmax(v)), 0)
    c = p.mean(0); e = min((v0 / ConvexHull(p).volume) ** (1 / 3), 1.10); return c + (p - c) * e


def pedra(lista, tons, n_alvo, musgo=0.0, esc_uv=0.36, seed=1, claro=0.0, longe=False):
    """lista: (centro da base, tamanho, giro (y, inclinacao x, inclinacao z), semente, tom); cada bloco vira a casca convexa dele"""
    m = Malha(); rng = np.random.RandomState(seed); topo = 0.0; caixas = []
    for (c, tam, (gy, gx, gz), sd, tom) in lista:
        r = np.random.RandomState(sd); p = bloco(r, tam, n=max(5, int(n_alvo / len(lista) / 3.2)))
        p[:, 1] += tam[1] * 0.5
        cx, sx, cz, sz, cy, sy = np.cos(gx), np.sin(gx), np.cos(gz), np.sin(gz), np.cos(gy), np.sin(gy)
        p = p @ np.array([[1, 0, 0], [0, cx, sx], [0, -sx, cx]]) @ np.array([[cz, sz, 0], [-sz, cz, 0], [0, 0, 1]]) @ np.array([[cy, 0, -sy], [0, 1, 0], [sy, 0, cy]])
        p += np.array(c, float); caixas.append((p, tom)); topo = max(topo, p[:, 1].max())
    if longe:                    # de longe: os mesmos blocos com menos cantos, para a pedra nao mudar de forma quando o jogador chega perto
        vol = [ConvexHull(p).volume for p, _ in caixas]; ordem = np.argsort(vol)[::-1]; caixas = [(enxuga(caixas[i][0], 8 if k == 0 else 7 if k == 1 else 6), caixas[i][1]) for k, i in enumerate(ordem) if k < 4 and vol[i] > vol[ordem[0]] * .05]
    for p, tom in caixas:
        hull = ConvexHull(p); cen = p.mean(0)
        # junta triangulos coplanares vizinhos em quadrilateros nao vale a pena: o proprio jogo casa os pares
        for sm, eq in zip(hull.simplices, hull.equations):
            nrm = eq[:3]; a, b, c = p[sm]
            if max(a[1], b[1], c[1]) < -0.35: continue
            if np.cross(b - a, c - a) @ nrm < 0: b, c = c, b
            ax = int(np.argmax(np.abs(nrm))); eixos = {0: (2, 1), 1: (0, 2), 2: (0, 1)}[ax]
            tri = [a, b, c]; cs = []
            f = rng.uniform(0.92, 1.08)
            for q in tri:
                luz = 0.66 + 0.36 * max(0, nrm @ SUN) + 0.16 * max(0, nrm[1]); ao = 0.66 + 0.38 * np.clip(q[1] / max(topo * 0.45, 0.1), 0, 1)
                cor = np.array(TONS[tom]) * luz * ao * f * (1 + claro)
                if musgo > 0:
                    g = np.clip(nrm[1] * 1.3 + 0.12, 0, 1) * musgo + 0.35 * musgo * np.clip(1 - q[1] / 0.7, 0, 1)
                    cor = cor * (1 - min(g, 0.85)) + np.array([82, 104, 46]) * luz * ao * 1.05 * min(g, 0.85)
                cs.append(cor)
            m.face(TX_ROCK, tri, cs, [(q[eixos[0]] * esc_uv, -q[eixos[1]] * esc_uv) for q in tri])
    return m


TONS = {"cinza": (150, 150, 148), "escuro": (112, 114, 116), "azul": (128, 136, 144), "marrom": (150, 124, 104), "laranja": (190, 134, 86), "areia": (186, 158, 116),
        "claro": (196, 190, 174)}


def formacoes(lod):
    """as oito formacoes da folha de referencia. lod 0 perto, 1 longe"""
    n = 150; q = True; lg = lod == 1
    F = []
    # 1 laje inclinada com blocos ao pe
    l = [((-0.4, -0.3, 0), (1.7, 3.6, 1.5), (0.2, 0.10, 0.34), 11, "escuro"), ((0.85, -0.3, 0.2), (1.8, 1.7, 1.6), (0.7, 0, -0.2), 12, "escuro")]
    if q: l += [((1.75, -0.2, -0.3), (1.1, 0.8, 1.0), (0.2, 0, 0), 13, "escuro"), ((0.5, -0.1, 1.0), (0.9, 0.7, 0.8), (1.1, 0, 0), 14, "cinza")]
    F.append(pedra(l, TONS, n, musgo=0.35, seed=1, longe=lg))
    # 2 lajes empilhadas
    l = [((0, -0.2, 0), (2.4, 0.9, 1.9), (0.1, 0.05, 0.1), 21, "marrom"), ((-0.35, 0.35, -0.1), (1.6, 2.2, 1.4), (0.5, 0.0, 0.16), 22, "marrom")]
    if q: l += [((0.70, 0.35, 0.1), (1.0, 1.2, 1.0), (0.9, 0.1, -0.1), 23, "marrom"), ((1.2, -0.1, 0.8), (0.8, 0.5, 0.7), (0.4, 0, 0), 24, "marrom")]
    F.append(pedra(l, TONS, n, seed=2, longe=lg))
    # 3 lamina alta e clara
    l = [((0, -0.4, 0), (1.9, 4.3, 1.2), (0.3, 0.06, -0.14), 31, "claro"), ((0.62, -0.3, 0.4), (1.5, 2.0, 1.2), (1.0, -0.12, 0.1), 32, "cinza")]
    if q: l += [((-0.9, -0.2, 0.3), (0.9, 1.1, 0.8), (0.2, 0, 0.1), 33, "cinza")]
    F.append(pedra(l, TONS, n, musgo=0.12, seed=3, longe=lg))
    # 4 placas deitadas em camadas
    l = [((0, -0.35, 0), (4.2, 0.8, 2.2), (0.1, 0.0, 0.22), 41, "escuro"), ((0.25, 0.22, -0.1), (3.9, 0.7, 1.9), (0.16, 0.0, 0.25), 42, "azul")]
    if q: l += [((0.6, 0.72, -0.1), (3.0, 0.6, 1.6), (0.05, 0.0, 0.27), 43, "escuro"), ((-1.7, -0.1, 0.8), (1.0, 0.6, 0.8), (0.8, 0, 0), 44, "azul")]
    F.append(pedra(l, TONS, n, musgo=0.2, seed=4, longe=lg))
    # 5 pilares alaranjados e cascalho
    l = [((-0.5, -0.2, 0), (1.0, 3.3, 1.0), (0.2, 0, 0.05), 51, "laranja"), ((0.30, -0.2, 0.1), (1.2, 2.6, 1.1), (0.6, 0, -0.06), 52, "laranja"), ((1.05, -0.2, 0.2), (1.1, 1.6, 1.1), (0.3, 0, -0.1), 53, "laranja")]
    if q: l += [((-1.2, -0.2, 0.2), (1.0, 1.3, 0.9), (0.9, 0, 0.12), 54, "laranja"), ((0.4, -0.1, 1.1), (1.0, 0.5, 0.7), (0.2, 0, 0), 55, "laranja"), ((-0.7, -0.1, 1.0), (0.7, 0.4, 0.6), (1.2, 0, 0), 56, "laranja")]
    F.append(pedra(l, TONS, n + 20, seed=5, longe=lg))
    # 6 blocos rachados
    l = [((0, -0.3, 0), (2.0, 2.5, 1.7), (0.3, 0.05, 0.1), 61, "azul"), ((1.1, -0.3, 0.1), (1.6, 1.7, 1.5), (0.8, 0, -0.12), 62, "escuro")]
    if q: l += [((-1.2, -0.3, 0.3), (1.2, 1.2, 1.1), (0.1, 0, 0.2), 63, "azul"), ((0.4, -0.2, 1.1), (1.2, 0.8, 0.8), (0.5, 0, 0), 64, "escuro")]
    F.append(pedra(l, TONS, n, musgo=0.25, seed=6, longe=lg))
    # 7 pedras em pe, com musgo
    l = [((-0.5, -0.3, 0), (0.9, 3.2, 0.8), (0.2, 0.03, 0.07), 71, "claro"), ((0.42, -0.3, 0.1), (1.2, 2.3, 1.0), (0.7, 0, -0.22), 72, "cinza")]
    if q: l += [((0.1, -0.2, 0.7), (1.3, 0.8, 0.8), (0.2, 0, 0), 73, "cinza")]
    F.append(pedra(l, TONS, n - 20, musgo=0.75, seed=7, longe=lg))
    # 8 matacoes claros arredondados
    l = [((0, -0.4, 0), (2.6, 1.9, 2.1), (0.4, 0, 0.05), 81, "claro"), ((1.35, -0.3, 0.5), (1.6, 1.2, 1.4), (1.0, 0, 0), 82, "claro")]
    if q: l += [((-1.4, -0.3, 0.7), (1.2, 0.9, 1.1), (0.2, 0, 0), 83, "areia")]
    F.append(pedra(l, TONS, n, musgo=0.15, seed=8, claro=0.05, longe=lg))
    return F


def rolada(m, rng, c, tam, n, tom, giro):
    """pedra rolada pela agua: elipsoide amassado, com a luz macia de vertice a vertice; o que fica debaixo da terra nao entra"""
    k = np.arange(n) + 0.5; ph = np.arccos(1 - 2 * k / n); th = np.pi * (1 + 5 ** 0.5) * k + giro
    d = np.stack([np.cos(th) * np.sin(ph), np.cos(ph), np.sin(th) * np.sin(ph)], -1); r = rng.uniform(0.84, 1.08, (n, 1)); p = d * r * np.array(tam) * 0.5
    cg, sg = np.cos(giro), np.sin(giro); R = np.array([[cg, 0, -sg], [0, 1, 0], [sg, 0, cg]]); q = p @ R; nv = (d / np.array(tam)) @ R; nv /= np.linalg.norm(nv, axis=1, keepdims=True)
    q = q + np.array(c); q[:, 1] += tam[1] * 0.16; hull = ConvexHull(q)
    for sm, eq in zip(hull.simplices, hull.equations):
        a, b, e = sm; nrm = eq[:3]
        if max(q[a][1], q[b][1], q[e][1]) < 0.02 or nrm[1] < -0.55: continue
        if np.cross(q[b] - q[a], q[e] - q[a]) @ nrm < 0: b, e = e, b
        ax = int(np.argmax(np.abs(nrm))); ex = {0: (2, 1), 1: (0, 2), 2: (0, 1)}[ax]; cs = []
        for i in (a, b, e):
            l = nv[i] * 0.7 + nrm * 0.3; luz = (0.52 + 0.62 * max(0, l @ SUN) + 0.20 * max(0, l[1])) * (0.56 + 0.44 * np.clip((q[i][1] + 0.05) / 0.22, 0, 1))      # molhada embaixo
            cs.append(np.array(tom) * luz)
        m.face(TX_ROCK, [q[a], q[b], q[e]], cs, [(q[i][ex[0]] * 0.55 + c[0], -q[i][ex[1]] * 0.55 + c[2]) for i in (a, b, e)])


def seixos(seed, lod):
    """fileira de pedras roladas ao longo da margem (x = o sentido do rio), 4 m de comprido"""
    rng = np.random.RandomState(seed); m = Malha(); tons = [(152, 142, 124), (134, 128, 116), (172, 160, 138), (116, 112, 106), (146, 132, 112)]; pts = []
    lista = [(0.0, 1.15)] * 2 + [(0.0, 0.78)] * 4 + [(0.0, 0.44)] * 5
    for k, (_, t) in enumerate(lista):
        for _ in range(60):
            x = rng.uniform(-1.9, 1.9); z = rng.normal(0, 0.42) + (0.12 if t > 1 else 0)
            if all(np.hypot(x - a, (z - b) * 1.2) > (t + u) * 0.42 for a, b, u in pts): break
        pts.append((x, z, t)); e = t * rng.uniform(0.85, 1.15); tam = (e * rng.uniform(1.0, 1.35), e * rng.uniform(0.50, 0.68), e * rng.uniform(0.80, 1.0)); g = rng.uniform(-0.5, 0.5); tom = tons[rng.randint(5)]
        n = (22 if t > 1 else 15 if t > 0.6 else 10) if lod == 0 else (12 if t > 1 else 9 if t > 0.6 else 0)
        st = rng.randint(1 << 30)
        if n: rolada(m, np.random.RandomState(st), (x, 0.0, z), tam, n, tom, g)
    return m


# ---------------------------------------------------------------- trigo e flores (quadrados de 2 x 2 m)
def tufo(m, tex, x, z, w, h, ang, u, cb, ct, tomba=0.0):
    d = np.array([np.cos(ang), 0, np.sin(ang)]); n = np.array([-d[2], 0, d[0]]) * tomba * h
    a, b = np.array([x, 0, z]) - d * w, np.array([x, 0, z]) + d * w
    m.face(tex, [a, b, b + (0, h, 0) + n, a + (0, h, 0) + n], [cb, cb, ct, ct], [(u[0], 1), (u[1], 1), (u[1], 0), (u[0], 0)])


def trigo(seed):
    rng = np.random.RandomState(seed); m = Malha()
    for i in range(3):                                # fileiras cruzadas que se emendam com as do quadrado vizinho
        z = -0.72 + 0.68 * i + rng.uniform(-0.1, 0.1); u = rng.randint(4) * 0.25
        for x in (-0.5, 0.5):
            kl = rng.uniform(0.90, 1.06); cb = np.array([92, 74, 44]) * kl; ct = np.array([136, 128, 112]) * kl
            tufo(m, TX_TRIGO, x, z + rng.uniform(-0.08, 0.08), 0.56, rng.uniform(0.86, 1.02), rng.uniform(-0.16, 0.16), (u, u + 1), cb, ct, rng.uniform(-0.10, 0.14))
    for i in range(2):
        x = -0.5 + 1.0 * i + rng.uniform(-0.12, 0.12); u = rng.randint(4) * 0.25
        for z in (-0.5, 0.5):
            kl = rng.uniform(0.86, 1.02); cb = np.array([88, 70, 42]) * kl; ct = np.array([130, 120, 104]) * kl
            tufo(m, TX_TRIGO, x, z, 0.56, rng.uniform(0.84, 1.0), np.pi / 2 + rng.uniform(-0.16, 0.16), (u, u + 1), cb, ct, rng.uniform(-0.12, 0.12))
    return m


def campo_flor(seed, nf, nt):
    rng = np.random.RandomState(seed); m = Malha(); pts = []
    for k in range(nf + nt):
        for _ in range(40):
            p = rng.uniform(-0.92, 0.92, 2)
            if all(np.hypot(*(p - q)) > 0.26 for q in pts): break
        pts.append(p); fl = k < nf; h = rng.uniform(0.26, 0.42) if fl else rng.uniform(0.20, 0.34); w = h * rng.uniform(0.42, 0.55); kl = rng.uniform(0.86, 1.05); a = rng.uniform(0, np.pi)
        cb = np.array([94, 88, 66]) * kl; ct = np.array([138, 126, 132] if fl else [152, 130, 104]) * kl
        for b in (a, a + np.pi / 2): tufo(m, TX_FLOWERS if fl else TX_TUFT, p[0], p[1], w, h, b, (0, 1), cb, ct)
    return m


# ---------------------------------------------------------------- desenho por software (previas e impostores)
def desenha(ms, tx, W, H, cam, fundo=(0, 0, 0, 0), persp=False):
    """cam(p) -> x, y em pixels e profundidade (persp: em perspectiva). Devolve RGBA (alfa 0 onde nada aparece)"""
    img = np.zeros((H, W, 4)); img[:] = fundo; zb = np.full((H, W), 1e9)
    for m in ms:
        for tex, v in m.f:
            T = tx.rgba(tex); th, tw = T.shape[:2]
            P = np.array([cam(q[0]) for q in v]); K = np.array([q[1] for q in v]); U = np.array([q[2] for q in v])
            for t in range(len(v) - 2):
                i = [0, t + 1, t + 2]; a, b, c = P[i]
                x0, x1 = int(max(min(a[0], b[0], c[0]), 0)), int(min(max(a[0], b[0], c[0]) + 1, W - 1)); y0, y1 = int(max(min(a[1], b[1], c[1]), 0)), int(min(max(a[1], b[1], c[1]) + 1, H - 1))
                if x1 < x0 or y1 < y0: continue
                yy, xx = np.mgrid[y0:y1 + 1, x0:x1 + 1]; xx = xx + 0.5; yy = yy + 0.5
                d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
                if abs(d) < 1e-9: continue
                w0 = ((b[1] - c[1]) * (xx - c[0]) + (c[0] - b[0]) * (yy - c[1])) / d; w1 = ((c[1] - a[1]) * (xx - c[0]) + (a[0] - c[0]) * (yy - c[1])) / d; w2 = 1 - w0 - w1
                if persp: w0, w1, w2 = w0 / a[2], w1 / b[2], w2 / c[2]; z = 1 / np.maximum(w0 + w1 + w2, 1e-9); w0, w1, w2 = w0 * z, w1 * z, w2 * z
                else: z = w0 * a[2] + w1 * b[2] + w2 * c[2]
                ok = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6) & (z < zb[y0:y1 + 1, x0:x1 + 1])
                if not ok.any(): continue
                uv = w0[..., None] * U[i[0]] + w1[..., None] * U[i[1]] + w2[..., None] * U[i[2]]; k = w0[..., None] * K[i[0]] + w1[..., None] * K[i[1]] + w2[..., None] * K[i[2]]
                s = T[(np.floor(uv[..., 1] * th).astype(int)) % th, (np.floor(uv[..., 0] * tw).astype(int)) % tw]
                ok &= s[..., 3] >= 16
                cor = np.clip(s[..., :3] * k / 128.0, 0, 255); alvo = img[y0:y1 + 1, x0:x1 + 1]
                alvo[ok, :3] = cor[ok]; alvo[ok, 3] = 255; zb[y0:y1 + 1, x0:x1 + 1][ok] = z[ok]
    return img


def reduz(img, f):
    """media de f x f pixels, pesada pelo alfa"""
    h, w = img.shape[0] // f, img.shape[1] // f; a = img[:h * f, :w * f].reshape(h, f, w, f, 4); al = a[..., 3:] / 255.0
    s = al.sum((1, 3)); c = (a[..., :3] * al).sum((1, 3)) / np.maximum(s, 1e-6)
    return np.concatenate([c, 255 * s / (f * f)], -1)


# ---------------------------------------------------------------- texturas novas
def folha_trigo():
    """espigas em pe, 64 x 64, que se emendam dos lados"""
    rng = np.random.RandomState(5); W, F = 64, 4; img = np.zeros((W * F, W * F * 3, 4))
    im = Image.new("RGBA", (W * F * 3, W * F)); from PIL import ImageDraw
    d = ImageDraw.Draw(im); hastes = []
    for k in range(34): hastes.append((rng.uniform(0, W * F), rng.uniform(0.02, 0.34) * W * F, rng.uniform(-0.10, 0.10) * W * F, rng.uniform(0.80, 1.12)))
    hastes.sort(key=lambda h: h[1])
    for x, y, t, k in hastes:
        for o in (0, 1, 2):
            X = x + o * W * F; c = lambda r, g, b, q=1.0: (int(min(r * k * q, 255)), int(min(g * k * q, 255)), int(min(b * k * q, 255)), 255)
            pt = [(X + t * (1 - (1 - s) ** 2), W * F - (W * F - y) * s) for s in np.linspace(0, 1, 9)]
            d.line(pt, fill=c(196, 160, 82), width=5)
            if rng.rand() < 0.5: d.line([(pt[3][0], pt[3][1]), (pt[3][0] + rng.uniform(-26, 26), pt[3][1] - rng.uniform(6, 40))], fill=c(180, 158, 80, 0.9), width=4)
            ex, ey = pt[-1]; L = rng.uniform(0.17, 0.23) * W * F; dx = t * 0.35
            for s in np.linspace(0, 1, 7):
                px, py = ex + dx * s, ey - L * s; r = 9.5 * (1 - 0.45 * s)
                d.ellipse([px - r, py - r * 1.5, px + r * 0.2, py + r * 0.7], fill=c(232, 190, 98, 0.94 + 0.12 * (int(s * 6) % 2)))
                d.ellipse([px - r * 0.2, py - r * 1.5, px + r, py + r * 0.7], fill=c(214, 170, 80, 0.94 + 0.12 * (int(s * 6) % 2)))
                d.line([(px, py), (px + rng.uniform(-14, 14), py - rng.uniform(16, 30))], fill=c(226, 196, 120), width=2)
    a = np.array(im).astype(float)[:, W * F:2 * W * F]
    return reduz(a, F)


def folha_copa():
    """ramo da copa, 128 x 128: raminhos que saem do meio com folhas miudas, as de tras escuras e as da frente claras"""
    from PIL import ImageDraw
    rng = np.random.RandomState(77); F = 8; W = 128 * F; im = Image.new("RGBA", (W, W)); d = ImageDraw.Draw(im)
    def folha(x, y, a, c, cor):
        ca, sa = np.cos(a), np.sin(a); p = [(0, 0), (0.30, 0.24), (0.62, 0.25), (1, 0), (0.62, -0.25), (0.30, -0.24)]
        q = [(x + (u * ca - v * sa) * c, y + (u * sa + v * ca) * c) for u, v in p]; d.polygon(q, fill=tuple(int(min(z, 255)) for z in cor) + (255,))
        d.line([q[0], q[3]], fill=tuple(int(z * 0.86) for z in cor) + (255,), width=3)
    f = rng.uniform(0, 6.28, 5)
    def beira(a): return 0.40 + 0.045 * np.sin(3 * a + f[0]) + 0.035 * np.sin(5 * a + f[1]) + 0.030 * np.sin(8 * a + f[2]) + 0.02 * np.sin(13 * a + f[3])
    furos = [(W * (0.5 + 0.27 * np.cos(a + f[4])), W * (0.5 + 0.27 * np.sin(a + f[4])), W * rng.uniform(0.035, 0.060)) for a in np.arange(6) * 1.05]
    for camada, (n, claro) in enumerate(((620, 0.58), (520, 0.84), (420, 1.12))):
        for i in range(n):
            a = rng.uniform(0, 2 * np.pi); q = np.sqrt(rng.uniform(0, 1)); x = W / 2 + np.cos(a) * q * beira(a) * W; y = W / 2 + np.sin(a) * q * beira(a) * W
            if any(np.hypot(x - u, y - v) < w for u, v, w in furos): continue
            c = rng.uniform(36, 58) * (1.0 - 0.10 * camada); m = min(x, y, W - x, W - y)
            if m < c: continue
            verde = rng.uniform(0, 1); cor = np.array([92 + 58 * verde, 142 + 34 * verde, 44 + 12 * verde]) * claro * rng.uniform(0.88, 1.12)
            folha(x, y, a + rng.uniform(-1.2, 1.2), c, cor)
    return reduz(np.array(im).astype(float), F)


def folha_pinho():
    """galho de abeto, 128 x 128, da raiz (esquerda) ate a ponta: raminhos para os dois lados, cada um cheio de agulhas, claras na ponta"""
    from PIL import ImageDraw
    rng = np.random.RandomState(31); F = 8; W = 128 * F; im = Image.new("RGBA", (W, W)); d = ImageDraw.Draw(im); C = lambda u: W * (0.5 + 0.018 * np.sin(u * 5.0))
    def agulhas(p, q, larg, tom, passo):
        """um raminho de p a q com agulhas dos dois lados"""
        p, q = np.array(p, float), np.array(q, float); L = np.hypot(*(q - p)); dr = (q - p) / max(L, 1); n = max(int(L / passo), 2)
        d.line([tuple(p), tuple(q)], fill=(96, 92, 50, 255), width=6)
        for i in range(n):
            s = i / (n - 1); c = p + (q - p) * s
            for lado in (-1, 1):
                a = np.arctan2(dr[1], dr[0]) + lado * rng.uniform(0.62, 0.95); l = larg * (1.0 - 0.45 * s) * rng.uniform(0.80, 1.18); k = tom * (0.72 + 0.46 * s) * rng.uniform(0.84, 1.16); am = rng.uniform(0, 1) ** 2 * 0.5 * s
                cor = (int(min((84 + 60 * am) * k, 255)), int(min((166 + 22 * am) * k, 255)), int(min((86 - 6 * am) * k, 255)), 255); d.line([tuple(c), (c[0] + np.cos(a) * l, c[1] + np.sin(a) * l)], fill=cor, width=7)
        d.line([tuple(q - dr * larg * 0.4), tuple(q + dr * larg * 0.7)], fill=(int(96 * tom), int(178 * tom), int(82 * tom), 255), width=8)
    us = np.linspace(0.05, 0.90, 17)
    for camada, tom in ((0, 0.74), (1, 1.06)):            # os raminhos de tras, mais escuros, e os da frente
        for i, u in enumerate(us):
            for lado in (-1, 1):
                if (i + (lado > 0)) % 2 != camada: continue
                L = W * (0.470 * (0.97 - u) ** 0.90 * min(u / 0.20 + 0.42, 1.0) + 0.012) * rng.uniform(0.84, 1.10); a = lado * (1.02 - 0.34 * u + rng.uniform(-0.07, 0.07)); x, y = u * W, C(u); ag = 41 * (1.0 - 0.42 * u)
                m = np.array([x + np.cos(a) * L * 0.55, y + np.sin(a) * L * 0.55]); e = np.array([min(x + np.cos(a * 0.80) * L, W * 0.985), np.clip(y + np.sin(a * 0.90) * L, W * 0.02, W * 0.98)]); agulhas((x, y), m, ag, tom, 9); agulhas(m, e, ag * 0.92, tom * 1.05, 9)
    for i in range(12): u0, u1 = i / 12 * 0.95, (i + 1) / 12 * 0.95; agulhas((u0 * W, C(u0)), (u1 * W, C(u1)), 40 * (1 - 0.5 * u0), 1.0, 10)
    return reduz(np.array(im).astype(float), F)


def folha_flores():
    """campo da serra, 64 x 64: capim alto, espigas cor-de-rosa e umbelas brancas miudas"""
    from PIL import ImageDraw
    rng = np.random.RandomState(8); F = 8; W = 64 * F; im = Image.new("RGBA", (W, W)); d = ImageDraw.Draw(im)
    def haste(x, h, t, cor, larg):
        pt = [(x + t * q * q, W - h * q) for q in np.linspace(0, 1, 7)]
        for i in range(6): d.line([pt[i], pt[i + 1]], fill=tuple(int(c * (0.62 + 0.40 * (i + 1) / 6)) for c in cor) + (255,), width=max(int(larg * (1 - 0.55 * i / 6)), 6))
        return pt[-1]
    for i in range(40):
        g = rng.uniform(0, 1); haste(rng.uniform(0.08, 0.92) * W, rng.uniform(0.28, 0.66) * W, rng.uniform(-0.16, 0.16) * W, (104 + 46 * g, 142 + 22 * g, 58 + 10 * g), rng.uniform(13, 20))
    for x, h, t in ((0.20, 0.90, -0.05), (0.38, 0.74, 0.03), (0.55, 0.95, 0.04), (0.72, 0.80, -0.02), (0.85, 0.64, 0.05)):          # espigas
        x, h, t = x * W, h * W, t * W; px, py = haste(x, h - 0.10 * W, t, (112, 146, 70), 10)
        for q in np.linspace(0, 1, 9):
            r = 21 * (1 - 0.55 * q) * (0.80 + 0.2 * (q > 0.1)); y = py + 0.02 * W - q * 0.155 * W
            for lado in (-1, 0, 1):
                k = rng.uniform(0.92, 1.06) * (1.0 if lado <= 0 else 0.88); d.ellipse([px + lado * r * 0.45 - r * 0.62, y - r * 0.7, px + lado * r * 0.45 + r * 0.62, y + r * 0.7], fill=(int(min(240 * k, 255)), int((172 + 26 * q) * k), int((212 + 10 * q) * k), 255))
    for x, h in ((0.29, 0.56), (0.47, 0.62), (0.64, 0.52), (0.93, 0.48), (0.08, 0.50)):                                       # umbelas brancas
        px, py = haste(x * W, h * W, rng.uniform(-0.03, 0.03) * W, (112, 146, 70), 9)
        for _ in range(7):
            a, b = rng.uniform(-26, 26), rng.uniform(-12, 8); d.ellipse([px + a - 9, py + b - 8, px + a + 9, py + b + 8], fill=(242, 240, 226, 255))
    return reduz(np.array(im).astype(float), F)


def nuvens():
    """o ceu visto de lado, 128 x 128: 90 graus de volta (emenda dos lados) por 52 de altura, com o horizonte embaixo. Cumulos de base reta,
    claros do lado do sol e azulados por baixo, cada vez menores para o horizonte, e uns fiapos no alto"""
    from scipy import ndimage as ndi
    N = 1024; rng = np.random.RandomState(12); C = np.zeros((N, N, 3)); A = np.zeros((N, N))
    def ruido(escalas, sd):
        r = np.random.RandomState(sd); o = np.zeros((N, N))
        for s, w in escalas:
            z = ndi.gaussian_filter(r.normal(size=(N, N)), s, mode="wrap"); o += w * z / z.std()
        return o / sum(w for _, w in escalas)
    nz, nz2 = ruido(((26, 1.0), (11, 0.7), (5, 0.4)), 1), ruido(((40, 1.0), (14, 0.6)), 2); L = np.array([-0.46, -0.70, 0.54])
    def tufo_(cx, cy, r, base, alto, a, nev):
        x0, y0, w = int(cx - r * 1.5), max(int(cy - r * 1.5), 0), int(r * 3); y1 = min(y0 + w, N); ix = np.arange(x0, x0 + w) % N; yy, xx = np.mgrid[y0:y1, x0:x0 + w]
        if y1 <= y0: return
        n_ = nz[y0:y1][:, ix]; dx, dy = (xx - cx) / r, (yy - cy) / r; q = np.hypot(dx, dy) + 0.26 * n_
        al = np.clip((1.02 - q) / 0.46, 0, 1) ** 1.2 * a * np.clip((base + 24 + 16 * nz2[y0:y1][:, ix] - yy) / 52.0, 0, 1)
        z = np.sqrt(np.clip(1 - np.minimum(q, 1) ** 2, 0, 1)); s = np.clip(dx * L[0] + dy * L[1] + z * L[2], 0, 1) * 0.70 + 0.50 * np.clip((base - yy) / alto, 0, 1) - 0.06 + 0.07 * nz2[y0:y1][:, ix]
        s = np.clip(s, 0, 1)[..., None]; cor = np.array([132, 150, 180.]) * (1 - s) + np.array([255, 253, 247.]) * s; cor = cor * (1 - nev) + np.array([206, 219, 234.]) * nev
        C[y0:y1, ix] = C[y0:y1, ix] * (1 - al[..., None]) + cor * al[..., None]; A[y0:y1, ix] = A[y0:y1, ix] + al * (1 - A[y0:y1, ix])
    def cumulo(cx, base, larg, alto, a=0.95, nev=0.0):
        n = int(34 + larg / 4.4); ps = []
        for _ in range(n):
            u = rng.uniform(-1, 1); u = np.sign(u) * abs(u) ** 1.15; env = max(1 - abs(u) ** 1.7, 0.04) * (0.62 + 0.38 * np.sin(u * 4.2 + cx) * 0.6 + 0.2); v = rng.uniform(0, 1) ** 0.85
            r = alto * rng.uniform(0.12, 0.28) * (1.08 - 0.45 * v) * (0.72 + 0.5 * env); ps.append((cx + u * larg / 2, base - r * 0.35 - v * env * (alto - r), r))
        for x, y, r in sorted(ps, key=lambda p: p[1]): tufo_(x, y, r, base, alto, a, nev)
    for k in range(9):                                       # fiapos no alto
        cx, cy = rng.uniform(0, N), rng.uniform(120, 330)
        for _ in range(16): tufo_(cx + rng.uniform(-150, 150), cy + rng.uniform(-16, 16), rng.uniform(26, 58), 2000, 2000, 0.10, 0.2)
    for x, b, l, h in ((90, 985, 170, 46), (260, 972, 240, 62), (470, 990, 150, 40), (610, 975, 210, 58), (800, 984, 180, 48), (955, 974, 200, 60)): cumulo(x, b, l, h, 0.72, 0.42)
    for x, b, l, h in ((150, 905, 330, 122), (520, 918, 280, 104), (880, 902, 340, 128)): cumulo(x, b, l, h, 0.88, 0.16)
    for x, b, l, h in ((330, 800, 520, 268), (830, 742, 430, 236)): cumulo(x, b, l, h)
    cumulo(600, 560, 300, 128, 0.85); cumulo(60, 520, 260, 110, 0.8)
    img = np.concatenate([C / np.maximum(A, 1e-6)[..., None], 255 * A[..., None]], -1); img[A < 1e-4, :3] = (235, 240, 246)
    return reduz(img, 8)


def paleta_alfa(img):
    """RGBA com alfa continuo -> indices e paleta de 256 (A ate 0x80), com os mipmaps na mesma paleta"""
    from scipy.cluster.vq import kmeans2
    from scipy.spatial import cKDTree
    ims = [img]
    for _ in range(3): ims.append(reduz(ims[-1], 2))
    def esp(i): a = i[..., 3:] / 255.0; return np.concatenate([i[..., :3] * a, 255 * a * 1.2], -1).reshape(-1, 4)       # cor pesada pelo alfa: o que nao aparece nao gasta paleta
    p = esp(img); vis = p[p[:, 3] > 3]; np.random.seed(3); c, _ = kmeans2(vis, 254, 24, minit="++"); c = np.concatenate([[[0, 0, 0, 0]], c[~np.isnan(c).any(1)]]); kd = cKDTree(c); pal = []
    for r, g, b, a in c:
        q = max(a / 1.2 / 255.0, 1e-6); v = [int(np.clip(x / q, 0, 255) + 0.5) for x in (r, g, b)] if a > 0 else [235, 240, 246]; pal.append(v[0] | v[1] << 8 | v[2] << 16 | int(min(q, 1) * 128 + 0.5) << 24 if a > 0 else v[0] | v[1] << 8 | v[2] << 16)
    pal += [0] * (256 - len(pal)); return [kd.query(esp(i))[1].reshape(i.shape[:2]).astype(int) for i in ims], pal


def alfa_duro(img, lim=0.42):
    a = img[..., 3] / 255.0; o = img.copy()
    # cor das bordas para dentro do recorte: sem franja escura nos mipmaps
    from scipy.ndimage import distance_transform_edt
    ok = a > 0.12
    if ok.any():
        _, (iy, ix) = distance_transform_edt(~ok, return_indices=True); o[..., :3] = o[iy, ix, :3]
    o[..., 3] = np.where(a >= lim, 255, 0)
    return o


def alfa_liso(img, peso):
    """recorte de borda lisa: o GS filtra o alfa e so entao corta (0x10), entao na beira ele vale o quanto a folha cobre do texel; no miolo, 0x80"""
    from scipy.ndimage import minimum_filter, distance_transform_edt
    cov = img[..., 3] / 255.0; a = np.where(minimum_filter(cov, 3, mode="nearest") > .97, 128.0, np.minimum(cov * peso, 56.0)); o = img.copy(); ok = cov > .06
    if ok.any(): _, (iy, ix) = distance_transform_edt(~ok, return_indices=True); o[..., :3] = o[iy, ix, :3]
    o[..., 3] = np.where(ok, a, 0); return o


def paleta_lisa(img, niveis=3):
    """RGBA (alfa = quanto a folha cobre) -> indices, paleta com beiras lisas e mipmaps com a mesma paleta. Indice 0 = transparente"""
    from scipy.cluster.vq import kmeans2
    from scipy.spatial import cKDTree
    ims = [img]
    for _ in range(niveis): ims.append(reduz(ims[-1], 2))
    ims = [alfa_liso(i, p) for i, p in zip(ims, (40.0, 44.0, 50.0, 58.0))]; tudo = np.concatenate([i.reshape(-1, 4) for i in ims]); np.random.seed(3)
    miolo, beira = tudo[tudo[:, 3] >= 100][:, :3], tudo[(tudo[:, 3] > 0) & (tudo[:, 3] < 100)] * [.6, .6, .6, 2.2]
    n = int(np.clip(255 * len(beira) / max(len(miolo) + len(beira), 1), 70, 150)); cm, _ = kmeans2(miolo, 255 - n, 20, minit="++"); cb, _ = kmeans2(beira, n, 20, minit="++")
    med = tudo[tudo[:, 3] > 0][:, :3].mean(0); c = np.concatenate([[[med[0], med[1], med[2], 0]], np.concatenate([cm, np.full((len(cm), 1), 128.0)], 1), cb / [.6, .6, .6, 2.2]]); c = np.nan_to_num(c, nan=0.0)
    pal = [int(r + .5) | int(g + .5) << 8 | int(b + .5) << 16 | int(a + .5) << 24 for r, g, b, a in np.clip(c, 0, [255, 255, 255, 128])]; pal += [0] * (256 - len(pal)); km, kb = cKDTree(cm), cKDTree(cb); idx = []
    for i in ims:
        m = 1 + km.query(i[..., :3].reshape(-1, 3))[1].reshape(i.shape[:2]); b = 1 + len(cm) + kb.query((i * [.6, .6, .6, 2.2]).reshape(-1, 4))[1].reshape(i.shape[:2]); idx.append(np.where(i[..., 3] >= 100, m, np.where(i[..., 3] > 0, b, 0)).astype(int))
    return idx, pal


def alisa_antiga(vaga, nome, tx, forca=0.6):
    """folhagens que ja vieram com recorte duro (degraus): a beira fica lisa. So uma vez: depois o alfa ja tem meios-tons"""
    from scipy.ndimage import gaussian_filter, distance_transform_edt
    z = tx.rgba(vaga).copy(); v = np.unique(z[..., 3])
    if len(v) > 2: return
    a = z[..., 3] >= 64; _, (iy, ix) = distance_transform_edt(~a, return_indices=True); z[..., :3] = z[iy, ix, :3]; z[..., 3] = 255 * gaussian_filter(a.astype(float), forca, mode="nearest")
    dens = float(re.search(r"ti_%s_m3 \}, ([\d.]+)f" % nome, tx.src).group(1)); troca_tex(vaga, nome, z, dens, "folhagem com recorte")


def paleta(img, niveis=3):
    """RGBA -> indices, paleta (A 0x80 ou 0) e mipmaps com a mesma paleta. Indice 0 = transparente"""
    ims = [img]
    for _ in range(niveis): ims.append(reduz(ims[-1], 2))
    duro = [alfa_duro(i) if k == 0 else alfa_duro(i, 0.40) for k, i in enumerate(ims)]
    pts = np.concatenate([d[d[..., 3] > 0][:, :3] for d in duro]); pil = Image.fromarray(np.clip(pts, 0, 255).astype(np.uint8).reshape(-1, 1, 3))
    q = pil.quantize(255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE); pal = np.array(q.getpalette()[:255 * 3]).reshape(-1, 3).astype(float)
    from scipy.spatial import cKDTree
    kd = cKDTree(pal); med = pts.mean(0).astype(int); full = [int(med[0]) | int(med[1]) << 8 | int(med[2]) << 16]
    for c in pal.astype(int): full.append(int(c[0]) | int(c[1]) << 8 | int(c[2]) << 16 | 0x80000000)
    full += [0x80000000] * (256 - len(full)); idx = []
    for d in duro:
        i = kd.query(d[..., :3].reshape(-1, 3))[1].reshape(d.shape[:2]) + 1; i[d[..., 3] == 0] = 0; idx.append(i.astype(int))
    return idx, full


def troca_tex(vaga, nome, img, dens, comentario, alfa=False):
    """poe a textura na vaga: tira as tabelas antigas com o mesmo nome e muda a linha da tabela geral"""
    p = os.path.join(SRC, "tex_data.c"); s = open(p).read(); idx, pal = {0: paleta, 1: paleta_alfa, 2: paleta_lisa}[int(alfa)](img); w = img.shape[1]
    ini = s.index("const TexImage tex_images[TX_COUNT] = {"); linhas = s[ini:].split("\n"); velha = re.search(r"tp_(\w+),", linhas[1 + vaga])
    for n in {nome} | ({velha.group(1)} if velha else set()):
        s = re.sub(r"static const unsigned (?:int|char) t[pi]_%s(?:_m\d)?\[\d+\][^=]*= \{.*?\};\n" % n, "", s, flags=re.S)
    t = "static const unsigned int tp_%s[256] __attribute__((aligned(16))) = {\n" % nome + "".join("    " + ", ".join("0x%08x" % v for v in pal[i:i + 8]) + ",\n" for i in range(0, 256, 8)) + "};\n"
    for k, a in enumerate(idx):
        a = a.ravel(); t += "static const unsigned char ti_%s%s[%d] __attribute__((aligned(16))) = {\n" % (nome, "_m%d" % k if k else "", len(a))
        t += "".join("    " + ",".join("%d" % v for v in a[i:i + 32]) + ",\n" for i in range(0, len(a), 32)) + "};\n"
    ini = s.index("const TexImage tex_images[TX_COUNT] = {"); linhas = s[ini:].split("\n")
    linhas[1 + vaga] = "    { %d, %d, ti_%s, tp_%s, { ti_%s_m1, ti_%s_m2, ti_%s_m3 }, %.1ff },   /* %s */" % (w, img.shape[0], nome, nome, nome, nome, nome, dens, comentario)
    corte = s.rindex("/* cor do vertice que devolve", 0, ini) if "/* cor do vertice que devolve" in s[:ini] else ini
    s = s[:corte] + t + "\n" + s[corte:ini] + "\n".join(linhas)
    open(p, "w").write(s)


# ---------------------------------------------------------------- pedra das encostas (texturas CC0 da ambientCG, pasta ext/acg)
def penhasco():
    """Rock026, 003, 024 e 021 com o contraste igualado, para nenhuma mancha se repetir a vista nas encostas grandes"""
    from scipy import ndimage as ndi
    base = os.environ.get("ACG", os.path.join(HERE, "..", "..", "ext", "acg", "rock"))
    def le(n, rot=0, flip=False):
        a = np.array(Image.open(os.path.join(base, n, "1K-JPG", n + "_1K-JPG_Color.jpg")).convert("L").resize((512, 512), Image.LANCZOS)).astype(float)
        a = np.rot90(a, rot); return a[:, ::-1] if flip else a
    def norma(a, s):
        d = a - ndi.gaussian_filter(a, s, mode="wrap"); return d / (np.sqrt(ndi.gaussian_filter(d * d, s * 1.4, mode="wrap")) + 3)
    r = 1.05 * norma(le("Rock026"), 26) + 0.30 * norma(le("Rock003", 1), 30) + 0.38 * norma(le("Rock024"), 22) + 0.20 * norma(le("Rock021"), 40)
    r += 0.35 * norma(ndi.gaussian_filter(le("Rock026", 1, True), 6, mode="wrap"), 40)
    r = (r - r.mean()) / r.std(); r = np.tanh(r * 0.62) / 0.62
    a = np.array(Image.fromarray(np.clip(128 + r * 36, 0, 255).astype(np.uint8)).resize((128, 128), Image.LANCZOS)).astype(float)
    a = a + 0.55 * (a - ndi.gaussian_filter(a, 1.2, mode="wrap")); a = np.clip(a + 128 - a.mean(), 14, 252)
    return np.stack([a, a, a, np.full(a.shape, 255.0)], -1)


# ---------------------------------------------------------------- saida
def grava(modelos, out):
    with open(out, "w") as f:
        f.write("/* gerado por tools/build_natureza.py */\n#include \"trees.h\"\n#include \"tex.h\"\n"); tab = []
        for nome, lods in modelos:
            for k, m in enumerate(lods):
                if k and m is lods[0]: tab.append(tab[-1]); continue
                v, t = [], []
                for tex, q in m.f:
                    mu = np.floor(min(e[2][0] for e in q)); mv = np.floor(min(e[2][1] for e in q))
                    for i in range(len(q) - 2):
                        t.append(tex)
                        for e in (q[0], q[i + 1], q[i + 2]): v += list(e[0]) + list(np.clip(e[1], 0, 255)) + [e[2][0] - mu, e[2][1] - mv]
                n = "%s_%s" % (nome, "longe" if k else "perto")
                f.write("static const float nt_%s_v[%d] = {\n" % (n, len(v)))
                for i in range(0, len(v), 16): f.write(" " + ",".join(("%.3f" % x).rstrip("0").rstrip(".") + ("f" if "." in ("%.3f" % x).rstrip("0").rstrip(".") else "") for x in v[i:i + 16]) + ",\n")
                f.write("};\nstatic const unsigned char nt_%s_t[%d] = { %s };\n" % (n, len(t), ",".join(map(str, t))))
                tab.append("    { %d, nt_%s_v, nt_%s_t, %.3ff, %.3ff }," % (len(t) * 3, n, n, m.altura(), m.raio()))
                print("%-14s %4d triangulos  altura %.1f raio %.1f" % (n, len(t), m.altura(), m.raio()))
        # perto e longe iguais: uma tabela so
        f.write("const TreeLod natureza_lods[] = {\n" + "\n".join(tab) + "\n};\n")


def main():
    prev = next((a for a in sys.argv[1:] if not a.startswith("--")), None)
    tx = Tex()
    perto, longe = formacoes(0), formacoes(1)
    modelos = [("pinho1", [pinheiro(3, 12.0, 2.45, 80, 0.44), pinheiro(3, 12.0, 2.6, 30, 0.64, 4)]), ("pinho2", [pinheiro(8, 9.4, 2.15, 68, 0.46), pinheiro(8, 9.4, 2.3, 26, 0.66, 4)])]
    modelos += [("fronde1", [frondosa(5, 9.6, 4.0, 84, 1.12), frondosa(5, 9.6, 4.0, 31, 1.72, True)]), ("fronde2", [frondosa(11, 8.0, 3.3, 72, 0.98), frondosa(11, 8.0, 3.3, 27, 1.50, True)])]
    modelos += [("pedra%d" % (k + 1), [perto[k], longe[k]]) for k in range(8)] + [("seixo%d" % (k + 1), [seixos(41 + k, 0), seixos(41 + k, 1)]) for k in range(2)]
    tri = [trigo(s) for s in (4, 9)]; flo = [campo_flor(6, 9, 4), campo_flor(7, 5, 7)]; cap = [campo_flor(21, 0, 13), campo_flor(22, 1, 12), campo_flor(23, 0, 10)]
    modelos += [("trigo%d" % (k + 1), [m, m]) for k, m in enumerate(tri)] + [("flor%d" % (k + 1), [m, m]) for k, m in enumerate(flo)] + [("capim%d" % (k + 1), [m, m]) for k, m in enumerate(cap)]
    if "--so-malha" not in sys.argv:
        ft = folha_trigo(); troca_tex(TX_TRIGO, "trigo", ft, 64.0, "trigo em pe, com recorte", 2)
        troca_tex(TX_LEAVES, "leaves", folha_copa(), 90.0, "ramo da copa das arvores, com recorte", 2)
        troca_tex(TX_PINEBR, "pinebr", folha_pinho(), 90.0, "galho de pinheiro, com recorte", 2)
        troca_tex(TX_FLOWERS, "flowers", folha_flores(), 120.0, "capim alto e flores da serra, com recorte", 2)
        for v_, n_ in ((TX_TUFT, "tuft"), (23, "bushleaf"), (24, "ivy")): alisa_antiga(v_, n_, tx)
        troca_tex(TX_CLOUDS, "clouds", nuvens(), 0.0, "o ceu visto de lado: 90 x 52 graus, com o horizonte embaixo", True); tx = Tex()
        F = 4
        def lado(m, larg, alt, W, H, giro=0.0, dx=0.0):
            c, s = np.cos(giro), np.sin(giro)
            return lambda p: ((p[0] * c + p[2] * s + dx + larg / 2) / larg * W, (alt - p[1]) / alt * H, -(-p[0] * s + p[2] * c))
        def espiga(b, l):                                  # a ponta do pinheiro tem menos de um texel no quadro: engrossa o tronco dela, senao vira contas soltas
            m = Malha().junta(b); H = b.altura(); k = [128, 87, 70]; uv = [(.25, .47), (.25, .53), (.75, .53), (.75, .47)]
            m.face(TX_PINEBR, [(-l, H * .52, 0), (l, H * .52, 0), (l * .7, H * .99, 0), (-l * .7, H * .99, 0)], [k] * 4, uv); m.face(TX_PINEBR, [(0, H * .52, -l), (0, H * .52, l), (0, H * .99, l * .7), (0, H * .99, -l * .7)], [k] * 4, uv); return m
        # quadro do pinheiro no atlas (o do terceiro carvalho) e os conjuntos: varias arvores de costas umas para as outras
        ims = [reduz(desenha([modelos[2][1][0]], tx, 64 * F, 64 * F, lado(0, 10.4, 10.4, 64 * F, 64 * F, 0.5)), F), reduz(desenha([modelos[3][1][0]], tx, 64 * F, 64 * F, lado(0, 8.7, 8.7, 64 * F, 64 * F, 0.2)), F),
               reduz(desenha([espiga(modelos[0][1][0], .10)], tx, 64 * F, 64 * F, lado(0, 12.4, 12.4, 64 * F, 64 * F, 0.3)), F)]
        ant = Image.open(os.path.join(HERE, "arbusto_longe.png")) if os.path.exists(os.path.join(HERE, "arbusto_longe.png")) else None
        if ant is None:
            z = tx.rgba(TX_TREEIMP)[64:, 64:].copy(); z[..., 3] = np.where(z[..., 3] >= 64, 255, 0); Image.fromarray(z.astype(np.uint8)).save(os.path.join(HERE, "arbusto_longe.png")); ant = Image.fromarray(z.astype(np.uint8))
        moita = np.array(ant).astype(float) * np.array([57.0 / SOMBRA] * 3 + [1.0])
        yy, xx = np.mgrid[0:64, 0:64]; an = np.arctan2(42 - yy, xx - 32); rr = np.hypot((xx - 32) / 25.0, (yy - 42) / np.where(yy < 42, 24.0, 15.0)) + 0.07 * np.sin(an * 5 + 0.6) + 0.05 * np.sin(an * 11 + 2.0) + 0.05 * np.sin(an * 19)      # moita arredondada, de beira recortada (a foto antiga era quase um quadrado)
        moita[..., 3] *= np.clip((1.02 - rr) * 9, 0, 1); imp = np.zeros((128, 128, 4)); imp[64:, 64:] = moita
        for (y, x), q in zip(((0, 0), (0, 64), (64, 0)), ims): q[..., :3] *= 128.0 / SOMBRA; imp[y:y + 64, x:x + 64] = np.clip(q, 0, 255)
        troca_tex(TX_TREEIMP, "treeimp", imp, 0.0, "arvores e arbusto de longe", 2)
        rng = np.random.RandomState(12); conj = []
        for tipo in range(2):
            ms = []; n = 8 if tipo else 6
            for fila in range(2):                         # a de tras mais alta e a da frente afundada, para tapar os troncos
                for k in range(n):
                    m = Malha(); b = espiga(modelos[k % 2][1][0], .085) if tipo else modelos[2 + (k + fila) % 2][1][0]
                    x = (-7.0 + 14.0 * (k + 0.25 + 0.5 * fila) / n) * (1.0 if tipo else 0.74) + rng.uniform(-0.4, 0.4); e = rng.uniform(0.70, 1.0) * (0.80 if tipo else 1.02)
                    ms.append(m.junta(b, (x, -0.2 - fila * (1.6 if tipo else 3.1), 3.0 * fila - 1.5 + rng.uniform(-0.5, 0.5)), rng.uniform(0, 6.28), e))
            q = reduz(desenha(ms, tx, 128 * F, 64 * F, lado(0, 17.6, 9.6, 128 * F, 64 * F)), F); conj.append(q)
        c = np.concatenate(conj, 0); c[..., :3] *= 128.0 / SOMBRA
        troca_tex(TX_CONJ, "conj", np.clip(c, 0, 255), 0.0, "conjuntos de arvores de longe: em cima carvalhos, embaixo pinheiros", 2)
        troca_tex(TX_ROCK, "rock", penhasco(), 27.0, "pedra: encostas, falesias e formacoes")
        if tx.rgba(4).shape[1] == 128:                    # neve a 64 x 64: cede as duas paginas que os conjuntos pedem na memoria de video
            troca_tex(4, "snow", reduz(np.concatenate([tx.rgba(4)[..., :3], np.full((128, 128, 1), 255.0)], -1), 2), 27.0, "neve")
        q = open(os.path.join(SRC, "tex_data.c")).read()
        q = re.sub(r"const float tex_imp_info\[4\]\[2\] = \{.*?\};", "const float tex_imp_info[4][2] = { { 10.4f, 0.0f }, { 8.7f, 0.0f }, { 12.4f, 0.0f }, { 1.493f, -0.098f } };", q, flags=re.S)
        q = re.sub(r"const int tex_imp_shade = \d+;", "const int tex_imp_shade = %d;" % SOMBRA, q)
        open(os.path.join(SRC, "tex_data.c"), "w").write(q)
        tx = Tex()
    grava(modelos, os.path.join(SRC, "natureza_data.c"))
    if prev:
        os.makedirs(prev, exist_ok=True); W = 300; im = Image.new("RGB", (W * 6, W * 6), (120, 140, 160)); k = 0
        for nome, lods in modelos:
            for m in lods if nome.startswith(("pinho", "pedra", "fronde", "seixo")) else lods[:1]:
                h, r = max(m.altura(), 0.6), max(m.raio(), 0.6); e = W * 0.86 / max(h * 1.05, 2 * r); cp, sp = np.cos(0.22), np.sin(0.22); g = 0.6
                f = lambda p: (W / 2 + (p[0] * np.cos(g) + p[2] * np.sin(g)) * e, W * 0.93 - (p[1] * cp + (-p[0] * np.sin(g) + p[2] * np.cos(g)) * -sp) * e, -(-p[0] * np.sin(g) + p[2] * np.cos(g)) * cp - p[1] * sp)
                a = desenha([m], tx, W, W, f, (120, 140, 160, 255)); im.paste(Image.fromarray(np.clip(a[..., :3], 0, 255).astype(np.uint8)), ((k % 6) * W, (k // 6) * W)); k += 1
        im.save(os.path.join(prev, "modelos.png"))
        fo = Image.new("RGB", (128 * 4 * 3, 128 * 4), (90, 60, 110))
        for i, t in enumerate((TX_FLOWERS, TX_TREEIMP, TX_CONJ)):
            a = tx.rgba(t); q = Image.fromarray(a[..., :3].astype(np.uint8)).resize((512, 512), 0); mk = Image.fromarray(np.clip(a[..., 3] * 2, 0, 255).astype(np.uint8)).resize((512, 512), Image.BILINEAR).point(lambda q: 255 if q >= 32 else 0); fo.paste(q, (i * 512, 0), mk)
        fo.save(os.path.join(prev, "folhas.png"))


def carvalho_antigo(tx):
    """os carvalhos que ja estao no jogo, lidos de src/tree_data.c"""
    s = open(os.path.join(SRC, "tree_data.c")).read(); out = []
    for k in (1, 2, 3):
        v = np.array([float(x.rstrip("f")) for x in re.search(r"tr_oak%d_near_v\[\d+\] = \{(.*?)\};" % k, s, re.S).group(1).replace("\n", " ").split(",") if x.strip()]).reshape(-1, 3, 8)
        t = [int(x) for x in re.search(r"tr_oak%d_near_t\[\d+\] = \{(.*?)\};" % k, s, re.S).group(1).split(",") if x.strip()]
        m = Malha()
        for a, b in zip(v, t): m.face(b, a[:, :3], a[:, 3:6], a[:, 6:])
        out.append(m)
    return out


if __name__ == "__main__":
    main()
