"""Compactador de clipes: matrizes de pele (n, 65, 4, 4) -> clipe de quaternios do jogo (src/skin.h, SkinClip).

Guarda o giro dos 22 ossos do corpo e a posicao do quadril, e escolhe os quadros que fazem falta: entre dois quadros guardados o
jogo mistura os giros, e o erro de qualquer ponto do corpo (e da ponta da lamina) fica abaixo da tolerancia. Golpes rapidos ficam
com quadros juntos; pausas, quase nenhum. Os dedos viram poucas poses de mao, em relacao a mao."""
import numpy as np

import build_bow as bb

CORE = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 31, 32, 33, 34, 55, 56, 57, 58, 60, 61, 62, 63]
UP = [-1, 0, 1, 2, 3, 4, 3, 6, 7, 8, 3, 10, 11, 12, 0, 14, 15, 16, 0, 18, 19, 20]
FING = [11, 12, 13, 15, 16, 17, 19, 20, 21, 23, 24, 25, 27, 28, 29, 35, 36, 37, 39, 40, 41, 43, 44, 45, 47, 48, 49, 51, 52, 53]
PESCOCO_F = 10.0             # graus a mais para a frente no pescoco da mulher, em todos os clipes (neck_lean em skin.c)
_J = {}


def juntas(sexo):
    if sexo not in _J:
        _J[sexo] = bb.skeleton(bb.MODELS[sexo][1])
    return _J[sexo]


# ---- giros ----
def quat(R):
    """(…, 3, 3) -> (…, 4) w x y z, com w >= 0"""
    R = np.asarray(R, float)
    m = R.reshape(-1, 3, 3)
    t = np.trace(m, axis1=1, axis2=2)
    K = np.zeros((len(m), 4, 4))                              # metodo de Bar-Itzhack: autovetor maior
    K[:, 0, 0] = t
    v = np.stack([m[:, 2, 1] - m[:, 1, 2], m[:, 0, 2] - m[:, 2, 0], m[:, 1, 0] - m[:, 0, 1]], 1)
    K[:, 0, 1:] = v; K[:, 1:, 0] = v
    K[:, 1:, 1:] = m + np.transpose(m, (0, 2, 1)) - t[:, None, None] * np.eye(3)
    w, V = np.linalg.eigh(K)
    q = V[:, :, -1]
    q = q * np.where(q[:, :1] < 0, -1.0, 1.0)
    return q.reshape(R.shape[:-2] + (4,))


def mat(q):
    q = q / np.linalg.norm(q, axis=-1, keepdims=True)
    w, x, y, z = np.moveaxis(q, -1, 0)
    return np.stack([np.stack([1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)], -1),
                     np.stack([2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)], -1),
                     np.stack([2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)], -1)], -2)


def cadeia(q, p, J):
    """giros (n, 22, 4) e quadril (n, 3) -> R (n, 22, 3, 3), P (n, 22, 3) das articulacoes, como em qbone() do jogo"""
    R = mat(q)
    P = np.zeros(R.shape[:2] + (3,))
    P[:, 0] = p
    for c in range(1, 22):
        u = UP[c]
        P[:, c] = P[:, u] + np.einsum('fij,j->fi', R[:, u], J[CORE[c]] - J[CORE[u]])
    return R, P


def matrizes(q, p, J, H=None):
    """-> matrizes de pele (n, 65, 4, 4); H (30, 3, 3) = giros dos dedos em relacao a mao"""
    R, P = cadeia(q, p, J)
    n = len(R)
    S = np.zeros((n, 65, 4, 4)); S[:, :, 3, 3] = 1; S[:, 0] = np.eye(4)
    for c, b in enumerate(CORE):
        S[:, b, :3, :3] = R[:, c]; S[:, b, :3, 3] = P[:, c] - R[:, c] @ J[b]
    S[:, 59] = S[:, 58]; S[:, 64] = S[:, 63]
    for b in (14, 18, 22, 26, 30):
        S[:, b] = S[:, 10]
    for b in (38, 42, 46, 50, 54):
        S[:, b] = S[:, 34]
    if H is not None:
        for i, b in enumerate(FING):
            ha = 10 if i < 15 else 34
            Rb = S[:, ha, :3, :3] @ H[i]
            u = ha if i % 3 == 0 else FING[i - 1]
            Pb = np.einsum('fij,j->fi', S[:, u, :3, :3], J[b]) + S[:, u, :3, 3]
            S[:, b, :3, :3] = Rb; S[:, b, :3, 3] = Pb - Rb @ J[b]
    return S


def entre(a, b):
    """giro minimo que leva a em b, por quadro (n, 3)"""
    a = a / np.linalg.norm(a, axis=1, keepdims=True); b = b / np.linalg.norm(b, axis=1, keepdims=True)
    v = np.cross(a, b); c = (a * b).sum(1)
    K = np.zeros((len(a), 3, 3))
    K[:, 0, 1], K[:, 0, 2], K[:, 1, 0], K[:, 1, 2], K[:, 2, 0], K[:, 2, 1] = -v[:, 2], v[:, 1], v[:, 2], -v[:, 0], -v[:, 1], v[:, 0]
    return np.eye(3) + K + K @ K / (1 + c)[:, None, None]


def para_q(S, sexo, conserta=True):
    """matrizes de pele -> giros e quadril. Clipes convertidos com ossos soltos (coxa fora do quadril) sao religados: o quadril
    fica no meio, e pernas e bracos sao dobrados de novo para o pe e a mao ficarem onde estavam"""
    J = juntas(sexo)[1]
    R = S[:, CORE, :3, :3]
    P = np.einsum('fbij,bj->fbi', R, J[CORE]) + S[:, CORE][:, :, :3, 3]
    p = P[:, 0].copy()
    q = quat(R)
    R2, P2 = cadeia(q, p, J)
    err = np.linalg.norm(P2 - P, axis=2).max()
    if err < 0.002 or not conserta:
        return q, p, err
    R = R.copy()
    d = [P[:, c] - (P[:, 0] + np.einsum('fij,j->fi', R[:, 0], J[CORE[c]] - J[1])) for c in (14, 18)]
    p = p + (d[0] + d[1]) / 2
    for a, b, c in ((14, 15, 16), (18, 19, 20), (7, 8, 9), (11, 12, 13)):
        P2 = cadeia(quat(R), p, J)[1]
        h, alvo = P2[:, a], P[:, c]
        L1 = np.linalg.norm(J[CORE[b]] - J[CORE[a]]); L2 = np.linalg.norm(J[CORE[c]] - J[CORE[b]])
        v = alvo - h; dist = np.clip(np.linalg.norm(v, axis=1), abs(L1 - L2) + 0.02, (L1 + L2) * 0.999)
        u = v / np.linalg.norm(v, axis=1, keepdims=True)
        k = P[:, b] - P[:, a]
        pv = k - u * (k * u).sum(1, keepdims=True); pv /= np.linalg.norm(pv, axis=1, keepdims=True)
        x = (L1 * L1 - L2 * L2 + dist * dist) / (2 * dist)
        K = h + u * x[:, None] + pv * np.sqrt(np.maximum(L1 * L1 - x * x, 0))[:, None]
        W = h + u * dist[:, None]
        R[:, a] = entre(np.einsum('fij,j->fi', R[:, a], J[CORE[b]] - J[CORE[a]]), K - h) @ R[:, a]
        R[:, b] = entre(np.einsum('fij,j->fi', R[:, b], J[CORE[c]] - J[CORE[b]]), W - K) @ R[:, b]
    q = quat(R)
    R2, P2 = cadeia(q, p, J)
    return q, p, np.linalg.norm((P2 - P)[:, [9, 13, 16, 20]], axis=2).max()


# ---- escolha dos quadros ----
def pontos(sexo):
    """(indice do osso em CORE, ponto na pose de ligacao, tolerancia em m) para medir o erro"""
    J = juntas(sexo)[1]
    out = []
    for c, b in enumerate(CORE):
        r = 0.09 if b in (1, 2, 3, 4, 6, 55, 60) else 0.055
        for d in np.vstack([np.zeros((1, 3)), np.eye(3) * r]):
            out.append((c, J[b] + d, 0.006))
    out.append((5, J[6] + [0, 0.22, 0.05], 0.006))
    h = J[34]
    out += [(13, np.array([h[0] - 0.07, h[1], 0.80]), 0.016), (13, np.array([h[0] - 0.07, h[1], 0.35]), 0.010)]
    out += [(8, np.array([0.56, J[9][1] + 0.12, z]), 0.010) for z in (-0.38, 0.24)]
    return np.array([p[0] for p in out]), np.array([p[1] for p in out]), np.array([p[2] for p in out])


def mundo(q, p, J, b, pt, r):
    R, P = cadeia(q, p, J)
    return P[:, b] + np.einsum('fkij,kj->fki', R[:, b], pt - J[np.array(CORE)[b]]) + np.stack([r[:, 0], np.zeros(len(r)), r[:, 1]], 1)[:, None]


def nlerp(a, b, u):
    s = np.where((a * b).sum(-1, keepdims=True) < 0, -1.0, 1.0)
    return a * (1 - u) + b * s * u


def escolhe(q, p, r, T, sexo, tolk, maxms=2500, passo=1):
    J = juntas(sexo)[1]
    b, pt, tol = pontos(sexo)
    tol = tol * tolk
    X = mundo(q, p, J, b, pt, r)
    n = len(T)

    def erro(i, j):
        if j <= i + 1:
            return 0.0
        k = np.arange(i + 1, j)
        if len(k) > 14:
            k = k[np.unique(np.linspace(0, len(k) - 1, 14).round().astype(int))]
        u = ((T[k] - T[i]) / (T[j] - T[i]))
        qq = nlerp(q[i][None], q[j][None], u[:, None, None])
        pp = p[i] + (p[j] - p[i]) * u[:, None]; rr = r[i] + (r[j] - r[i]) * u[:, None]
        return (np.linalg.norm(mundo(qq, pp, J, b, pt, rr) - X[k], axis=2) / tol).max()
    keep = [0]; i = 0
    while i < n - 1:
        best = i + 1; j = i + 2; ruim = 0; st = 1
        while j < n and (T[j] - T[i]) * 1000 <= maxms:
            if erro(i, j) <= 1.0:
                best = j; ruim = 0
            else:
                ruim += 1
                if ruim > 4:
                    break
            j += 1
        keep.append(best); i = best
    return keep


def dedos(S):
    """giros dos dedos em relacao a mao (n, 30, 4)"""
    R = S[:, :, :3, :3]
    A = np.transpose(R[:, [10, 34]], (0, 1, 3, 2))
    return quat(np.concatenate([A[:, 0:1] @ R[:, FING[:15]], A[:, 1:2] @ R[:, FING[15:]]], 1))


def escolhe_dedos(F, T, sexo, tol=0.012):
    J = juntas(sexo)[1]
    def pts(f):
        R = mat(f); P = np.zeros(R.shape[:2] + (3,)); out = []
        for i, b in enumerate(FING):
            u = J[10 if i < 15 else 34] if i % 3 == 0 else J[FING[i - 1]]
            P[:, i] = J[b] if i % 3 == 0 else P[:, i - 1] + np.einsum('fij,j->fi', R[:, i - 1], J[b] - u)
            out += [P[:, i], P[:, i] + R[:, i, :, 0] * 0.03]
        return np.stack(out, 1)
    X = pts(F)
    if np.linalg.norm(X - X[:1], axis=2).max() < 0.006:
        return [0]
    keep = [0]; i = 0; n = len(T)
    while i < n - 1:
        best = i + 1
        for j in range(i + 2, n):
            k = np.arange(i + 1, j); u = (T[k] - T[i]) / (T[j] - T[i])
            if np.linalg.norm(pts(nlerp(F[i][None], F[j][None], u[:, None, None])) - X[k], axis=2).max() <= tol:
                best = j
            elif j > best + 3:
                break
        keep.append(best); i = best
    return keep


def compacta(S, T, loop, sexo, root=None, tolk=1.0, proprio=1, qp=None, F=None):
    """S (n, 65, 4, 4) nos instantes T (s); se loop, T tem n+1 valores (o ultimo = duracao, volta ao quadro 0)"""
    T = np.asarray(T, float)
    q, p, _ = para_q(np.asarray(S, float), sexo) if qp is None else (qp[0], qp[1], 0)
    if F is None:
        F = dedos(S)
    n = len(q)
    if loop:
        assert len(T) == n + 1
        q = np.concatenate([q, q[:1]]); p = np.concatenate([p, p[:1]]); F = np.concatenate([F, F[:1]])
    r = np.zeros((len(q), 2)) if root is None else np.asarray(root, float)
    k = escolhe(q, p, r, T, sexo, tolk)
    ms = np.round(T[k] * 1000).astype(int)
    if loop:
        ks = k[:-1]; rr = r[k]
    else:
        ks = k; ms = np.r_[ms, ms[-1]]; rr = np.r_[r[k], r[k[-1:]]]
    c = dict(n=len(ks), loop=int(loop), ms=ms, own=proprio,
             quat=np.concatenate([np.round(q[ks] * 32767).reshape(len(ks), -1), np.round(p[ks] * 8192)], 1).astype(int),
             root=None if np.abs(r).max() < 1e-4 else np.round(rr * 4096).astype(int))
    kh = escolhe_dedos(F, T[:len(F)], sexo)
    c.update(hands=np.round(F[kh] * 32767).astype(int), hms=np.round(T[kh] * 1000).astype(int) if len(kh) > 1 else None)
    return c


class Saida:
    """junta os clipes num arquivo C, sem repetir listas iguais"""
    def __init__(self):
        self.arr = {}
        self.txt = []
        self.bytes = 0

    def lista(self, tipo, nome, v):
        v = np.asarray(v).astype(np.int64).ravel()
        key = (tipo, v.tobytes())
        if key in self.arr:
            return self.arr[key]
        self.arr[key] = nome
        L = ['static const %s %s[%d] = {' % (tipo, nome, len(v))]
        for i in range(0, len(v), 26):
            L.append(','.join(str(x) for x in v[i:i + 26]) + ',')
        L.append('};')
        self.txt.append('\n'.join(L))
        self.bytes += len(v) * 2
        return nome

    def clipe(self, nome, c):
        q = self.lista('short', nome + '_q', c['quat'])
        t = self.lista('unsigned short', nome + '_t', c['ms'])
        r = self.lista('short', nome + '_r', c['root']) if c['root'] is not None else '0'
        h = self.lista('short', nome + '_h', c['hands'])
        g = self.lista('unsigned short', nome + '_g', c['hms']) if c['hms'] is not None else '0'
        return '{ %d, 0.0f, %d, 0, %s, %s, %s, %s, %s, %d, %d }' % (c['n'], c['loop'], q, t, r, h, g, len(c['hands']), c['own'])
