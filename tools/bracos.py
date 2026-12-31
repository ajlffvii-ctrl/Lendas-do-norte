"""Bracos dos golpes com a arma nas duas maos: a arma tem o caminho dela (onde fica o cabo e para onde aponta a lamina) e cada braco procura,
quadro a quadro, o giro da mao em volta do cabo e o lugar do cotovelo mais confortaveis: pulso reto, antebraco sem torcer demais, cotovelo
fora do corpo, o fio da lamina na direcao do corte. A escolha e feita no movimento inteiro de uma vez (programacao dinamica), para nenhum
cotovelo pular de um lado para o outro. Usado por tools/golpe.py (Mov.assa, quando o controle duas esta ligado)."""
import numpy as np

import rig as R

GR = np.pi / 180


def _u(v, fb=None):
    n = np.linalg.norm(v, axis=-1, keepdims=True)
    return v / np.maximum(n, 1e-9)


def _dot(a, b):
    return (a * b).sum(-1)


def transporte(b):
    """duas direcoes perpendiculares a b(t) que acompanham b sem girar em volta dele -> e1, e2 (n, 3)"""
    n = len(b); e1 = np.zeros((n, 3)); e = R.unit(np.cross(b[0], R.X if abs(b[0][0]) < 0.8 else R.Y))
    for i in range(n):
        if i:
            e = R.between(b[i - 1], b[i]) @ e
        e = R.unit(e - b[i] * np.dot(e, b[i])); e1[i] = e
    return e1, np.cross(b, e1)


class Braco:
    """um braco (l ou r) durante o movimento inteiro. S: matrizes com o tronco pronto; P: ponto do cabo no meio da mao; b: direcao da lamina"""

    def __init__(self, rg, S, lado, P, b, pole, Ryc, reach=0.985):
        self.rg, self.lado, self.reach = rg, lado, reach; self.sg = 1.0 if lado == 'l' else -1.0
        self.C = np.array(R.PEGA[rg.sexo]) * [-self.sg, 1, 1]; ix = rg.ix
        self.Jh = rg.J[ix['hand_' + lado]]; self.L1, self.L2 = rg.len['ua' + lado], rg.len['fa' + lado]
        self.b = b; self.e1, self.e2 = transporte(b); self.n = len(S); self.S = S
        self.pole = np.einsum('nij,nj->ni', Ryc, pole)
        self.muda(P)

    def muda(self, P):
        """novo caminho do cabo: a clavicula acompanha a mao, como em Rig.braco"""
        rg, S, s, ix = self.rg, self.S, self.lado, self.rg.ix
        self.P = P; jp = lambda n: np.einsum('nij,j->ni', S[:, ix[n], :3, :3], rg.J[ix[n]]) + S[:, ix[n], :3, 3]
        C, sh = jp('clavicle_' + s), jp('upperarm_' + s); c = _u(sh - C); L = self.L1 + self.L2
        e = np.clip((P[:, 1] - sh[:, 1]) / L, -1, 1)
        hz = P - sh; hz[:, 1] = 0; m = np.linalg.norm(hz, axis=1, keepdims=True); hz = hz / np.maximum(m, 1e-6) * np.minimum(1.0, m / 0.25)
        lat = c.copy(); lat[:, 1] = 0; lat = _u(lat); inw = _dot(hz, lat)[:, None]; hz = np.where(inw < 0, hz - lat * inw * 1.0, hz)
        alvo = c + R.Y * (0.50 * np.maximum(0.0, e))[:, None] + hz * 0.26
        self.Rcl = np.array([R.between(c[i], alvo[i]) for i in range(self.n)]); self.Ccl = C
        self.sh = C + np.einsum('nij,nj->ni', self.Rcl, sh - C)

    def calcula(self, rho, phi, i=None):
        """rho, phi: (n, J, K) ou menores (que se completam) -> dicionario com punho, cotovelo, angulos"""
        q = slice(None) if i is None else i
        ex = lambda v: v[q][:, None, None, :]
        b, e1, e2, sh, P, pole = ex(self.b), ex(self.e1), ex(self.e2), ex(self.sh), ex(self.P), ex(self.pole); sg = self.sg
        r = rho[..., None]; d = np.cos(r) * e1 + np.sin(r) * e2; z = np.broadcast_to(b, d.shape)
        if self.lado == 'l':                                     # o cabo pode atravessar um pouco a palma da mao de tras
            u0 = _u(P - sh); c = _dot(u0, b)[..., None]; t = np.clip(np.degrees(np.arcsin(np.clip(np.abs(c), 0, 1))) - 22.0, 0, 13.0) * np.sign(c) * _dot(u0, d)[..., None].clip(0, 1)
            z = _u(b - d * np.tan(t * GR)); d = _u(d - z * _dot(d, z)[..., None])
        x = d * sg; y = np.cross(z, x); v = self.C - self.Jh
        W = P - (x * v[0] + y * v[1] + z * v[2])
        w = W - sh; dl = np.linalg.norm(w, axis=-1); u = w / np.maximum(dl, 1e-9)[..., None]; full = (self.L1 + self.L2) * self.reach
        dist = np.clip(dl, abs(self.L1 - self.L2) + 0.03, full); a = (self.L1 ** 2 - self.L2 ** 2 + dist ** 2) / (2 * dist); h = np.sqrt(np.maximum(self.L1 ** 2 - a * a, 1e-8))
        v1 = pole - u * _dot(pole, u)[..., None]; m = np.linalg.norm(v1, axis=-1, keepdims=True); v1 = v1 / np.maximum(m, 1e-6); v2 = np.cross(u, v1); k = phi[..., None]
        pv = np.cos(k) * v1 + np.sin(k) * v2; E = sh + u * a[..., None] + pv * h[..., None]; W2 = sh + u * dist[..., None]
        f = (W2 - E) / self.L2; p2 = _u(pv - f * _dot(pv, f)[..., None])
        fx, fy, fz = _dot(f, d), _dot(f, y), _dot(f, z)
        dev = np.arctan2(fz, np.maximum(fx, 1e-3)); flex = np.arctan2(fy, np.hypot(np.maximum(fx, 0), fz) + 1e-6); atras = np.maximum(0.0, 0.25 - fx)
        n0 = -p2; zz = _u(z - f * _dot(z, f)[..., None]); tw = np.arctan2(_dot(np.cross(n0, zz), f), _dot(n0, zz))
        return dict(W=W2, E=E, f=f, pv=pv, d=d, x=x, y=y, z=z, dev=dev, flex=flex, atras=atras, tw=tw, falta=dl - full, m=m[..., 0], u=u)


class Tronco:
    """tronco e cabeca como tubos ovais, para medir se um ponto do braco entra neles"""

    def __init__(self, rg, S):
        ix = rg.ix; jp = lambda n: np.einsum('nij,j->ni', S[:, ix[n], :3, :3], rg.J[ix[n]]) + S[:, ix[n], :3, 3]
        k = rg.kh; self.p = np.stack([jp('pelvis') - S[:, ix['pelvis'], :3, 1] * 0.06, jp('spine_01'), jp('spine_02'), jp('spine_03') + S[:, ix['spine_03'], :3, 1] * 0.10, jp('neck_01')], 1)
        self.R = np.stack([S[:, ix[n], :3, :3] for n in ('pelvis', 'spine_01', 'spine_02', 'spine_03', 'spine_03')], 1)
        self.r = np.array([[0.175, 0.140], [0.158, 0.125], [0.165, 0.130], [0.185, 0.135], [0.075, 0.075]]) * k
        self.cab = np.einsum('nij,j->ni', S[:, 6, :3, :3], rg.J[6] + np.array([0, 0.10, 0.02])) + S[:, 6, :3, 3]

    def dist(self, X, raio, i=None):
        """X (n, ..., 3) -> distancia (m) ate a superficie, negativa dentro"""
        q = slice(None) if i is None else i; s = X.shape; n = s[0]; X = X.reshape(n, -1, 3); o = np.full(X.shape[:2], 9.0)
        p, Rm = self.p[q], self.R[q]
        for j in range(4):
            a, c = p[:, j][:, None], p[:, j + 1][:, None]; ac = c - a; t = np.clip(_dot(X - a, ac) / _dot(ac, ac), 0, 1); q0 = X - (a + ac * t[..., None])
            L = np.einsum('nij,nki->nkj', Rm[:, j], q0); r = self.r[j] * (1 - t[..., None]) + self.r[j + 1] * t[..., None]
            g = np.sqrt((L[..., 0] / r[..., 0]) ** 2 + (L[..., 2] / r[..., 1]) ** 2 + (L[..., 1] / r[..., 1]) ** 2)
            o = np.minimum(o, (g - 1) * np.linalg.norm(q0, axis=-1) / np.maximum(g, 1e-6))
        o = np.minimum(o, np.linalg.norm(X - self.cab[q][:, None], axis=-1) - 0.118)
        return (o - raio).reshape(s[:-1])


def _custo(B, q, tr, i, fio=None, outro=None):
    """desconforto de cada opcao (n, J, K)"""
    dev, flex, tw = np.degrees(q['dev']), np.degrees(q['flex']), np.degrees(q['tw'])
    c = (dev / 34.0) ** 2 + (np.maximum(np.abs(dev) - 38, 0) / 7.0) ** 2 + (flex / 38.0) ** 2 + (np.maximum(np.abs(flex) - 42, 0) / 8.0) ** 2
    c = c + (tw / 62.0) ** 2 + (np.maximum(np.abs(tw) - 78, 0) / 9.0) ** 2 + (q['atras'] * 14.0) ** 2
    c = c + (np.maximum(q['falta'], 0) / 0.006) ** 2
    E, W = q['E'], q['W']
    for t, r in ((0.0, 0.050), (0.35, 0.046), (0.7, 0.040), (1.0, 0.036)):
        d = tr.dist(E * (1 - t) + W * t, r, i); c = c + np.minimum((np.maximum(0.010 - d, 0) / 0.022) ** 2, 40.0)
    # o cotovelo nao sobe acima da linha do ombro com a mao baixa
    sh = B.sh[slice(None) if i is None else i][:, None, None, :]; so = E[..., 1] - sh[..., 1]; alto = np.maximum(0, so - np.maximum(0.02, (W[..., 1] - sh[..., 1]) * 0.8)); c = c + (alto / 0.05) ** 2
    if fio is not None:
        ang, w, modo = fio[:3]; w = w[slice(None) if i is None else i][:, None, None] * (fio[3] if len(fio) > 3 else 1.0)
        ex = ang[slice(None) if i is None else i][:, None, None, :]; k = _dot(np.broadcast_to(ex, q['d'].shape), q['d'])
        c = c + w * ((1 - k * k) * 26.0 if modo == 0 else np.minimum((1 - k) * 30.0, 45.0))
    if outro is not None:                                        # os antebracos nao se atravessam
        Eo, Wo = outro[0][slice(None) if i is None else i][:, None, None, :], outro[1][slice(None) if i is None else i][:, None, None, :]
        for t in (0.25, 0.55, 0.8):
            X = E * (1 - t) + W * t; ab = Wo - Eo; s = np.clip(_dot(X - Eo, ab) / _dot(ab, ab), 0, 1)[..., None]; d = np.linalg.norm(X - Eo - ab * s, axis=-1) - 0.078; c = c + (np.maximum(-d, 0) / 0.016) ** 2
    return c


def escolhe(B, tr, T, fio=None, outro=None, ini=None, fim=None, loop=False, pref=0.55):
    """giro da mao rho(t) e do cotovelo phi(t). ini, fim: (direcao dos dedos, phi) nas pontas"""
    n = B.n; dt = np.diff(T); vr, vp = 9.0, 7.0                 # quanto e normal girar (rad/s)
    ini, fim = [None if a is None else (np.arctan2(np.dot(a[0], B.e2[k]), np.dot(a[0], B.e1[k])), a[1]) for a, k in ((ini, 0), (fim, -1))]
    cen_r = np.zeros(n); cen_p = np.zeros(n)
    passos = [(np.arange(-12, 12) * 15.0, np.arange(-8, 9) * 15.0, True), (np.arange(-4, 5) * 4.0, np.arange(-4, 5) * 4.0, False), (np.arange(-4, 5) * 1.0, np.arange(-4, 5) * 1.0, False)]
    for rodada, (gr, gp, volta) in enumerate(passos):
        rr, pp = gr * GR, gp * GR; J, K = len(rr), len(pp)
        rho = cen_r[:, None, None] + rr[None, :, None]; phi = cen_p[:, None, None] + pp[None, None, :]
        rho, phi = np.broadcast_arrays(rho, phi); c = np.zeros((n, J, K))
        for a in range(0, n, 24):
            i = np.arange(a, min(n, a + 24)); q = B.calcula(rho[i], phi[i], i); c[i] = _custo(B, q, tr, i, fio, outro) + pref * (phi[i] / (55 * GR)) ** 2
        for k, alvo in ((0, ini), (n - 1, fim)):
            if alvo is not None:                                 # comeca e termina onde o outro movimento esta
                dr = (rho[k] - alvo[0] + np.pi) % (2 * np.pi) - np.pi; c[k] = 900.0 * (dr ** 2 + (phi[k] - alvo[1]) ** 2)
        c = c.reshape(n, -1); M = J * K; best = c[0].copy(); volt = np.zeros((n, M), int)
        r0, p0 = rho.reshape(n, -1), phi.reshape(n, -1)
        for k in range(1, n):
            dr = r0[k][:, None] - r0[k - 1][None]
            if volta:
                dr = (dr + np.pi) % (2 * np.pi) - np.pi
            dp = p0[k][:, None] - p0[k - 1][None]; h = dt[k - 1]
            tc = ((dr / (h * vr)) ** 2 + (dp / (h * vp)) ** 2) * 0.9 * (h * 60.0); s = tc + best[None]; volt[k] = s.argmin(1); best = c[k] + s.min(1)
        j = int(best.argmin()); idx = np.zeros(n, int); idx[-1] = j
        for k in range(n - 1, 0, -1):
            idx[k - 1] = volt[k][idx[k]]
        nr = np.unwrap(r0[np.arange(n), idx]); np_ = p0[np.arange(n), idx]
        s = [0.030, 0.016, 0.012][rodada]                        # alisa
        cen_r, cen_p = _liso(T, nr, s, loop), _liso(T, np_, s, loop)
    for v, k in ((cen_r, 0), (cen_p, 1)):                        # pontas exatas
        for lado, alvo in ((0, ini), (-1, fim)):
            if alvo is not None:
                e = alvo[k] - v[lado]
                if k == 0:
                    e = (e + np.pi) % (2 * np.pi) - np.pi
                v += e * np.clip(1 - np.abs(T - T[lado]) / 0.12, 0, 1) ** 2 * (3 - 2 * np.clip(1 - np.abs(T - T[lado]) / 0.12, 0, 1))
    return cen_r, cen_p


def _liso(T, v, s, loop):
    d = (T[:, None] - T[None]) / s; w = np.exp(-0.5 * d * d); m = (T[:, None] + T[None]) / s; w2 = np.exp(-0.5 * m * m); q = (2 * T[-1] - T[:, None] - T[None]) / s; w3 = np.exp(-0.5 * q * q)
    return (w @ v + w2 @ (2 * v[0] - v) + w3 @ (2 * v[-1] - v)) / (w + w2 + w3).sum(1)      # espelha nas pontas para nao encolher


def aplica(B, S, rho, phi):
    """escreve o braco em S. -> medidas"""
    rg, s, ix = B.rg, B.lado, B.rg.ix; q = B.calcula(rho[:, None, None], phi[:, None, None]); q = {k: v[:, 0, 0] for k, v in q.items()}; sg = B.sg
    for i in range(B.n):
        T = np.eye(4); T[:3, :3] = B.Rcl[i]; T[:3, 3] = B.Ccl[i] - B.Rcl[i] @ B.Ccl[i]; k = ix['clavicle_' + s]; S[i, k] = T @ S[i, k]
        sh, E, W, f, pv = B.sh[i], q['E'][i], q['W'][i], q['f'][i], q['pv'][i]; uu = (E - sh) / B.L1; p = R.unit(pv - uu * np.dot(pv, uu)); xb = uu * sg; zb = -p
        R1 = np.stack([xb, np.cross(zb, xb), zb], 1); R2 = R.between(uu, f) @ R1; Rh = np.stack([q['x'][i], q['y'][i], q['z'][i]], 1)
        rg._set(S[i], 'upperarm_' + s, R1, sh); rg._set(S[i], 'lowerarm_' + s, R.axis_rot(f, q['tw'][i] * 0.62) @ R2, E); rg._set(S[i], 'hand_' + s, Rh, W)
    return q


def acomoda(rg, S, T, G, b, rp, lp, Ryc, fio, loop, peso=1.0, passo=0.04, solto=0.0):
    """desloca o caminho do cabo ate uns 9 cm (em cada direcao do peito) para onde os dois bracos ficam mais naturais. solto: segundos em cada
    ponta em que ele volta a ser o das chaves"""
    n = max(3, int(round(T[-1] / passo)) + 1); I = np.unique(np.linspace(0, len(T) - 1, n).astype(int)); Ti = T[I]; vao = R.VAO[rg.sexo]; tr = Tronco(rg, S[I])
    v = np.array([-0.09, -0.045, 0.0, 0.045, 0.09]); O = np.stack(np.meshgrid(v, v, v, indexing='ij'), -1).reshape(-1, 3); m = len(O); Y = Ryc[I]
    gr, gp = np.arange(-9, 9) * 20.0 * GR, np.arange(-5, 6) * 22.0 * GR; rho = np.broadcast_to(gr[None, :, None], (len(I), len(gr), len(gp))); phi = np.broadcast_to(gp[None, None, :], rho.shape)
    f2 = None if fio is None else (fio[0][I], fio[1][I]) + tuple(fio[2:]); c = np.zeros((len(I), m))
    for k, o in enumerate(O):
        g = G[I] + np.einsum('nij,j->ni', Y, o)
        for lado, P, pole in (('r', g, rp[I]), ('l', g - b[I] * vao, lp[I])):
            B = Braco(rg, S[I], lado, P, b[I], pole, Y, 0.975 if lado == 'r' else 0.99); q = B.calcula(rho, phi)
            c[:, k] += np.minimum((_custo(B, q, tr, None, f2 if lado == 'r' else None) + 0.55 * (phi / (55 * GR)) ** 2).reshape(len(I), -1).min(1), 400.0)
        d = tr.dist(g[:, None], 0.055)[:, 0]; c[:, k] += np.minimum((np.maximum(0.03 - d, 0) / 0.02) ** 2, 100.0)
    c += peso * ((O / 0.055) ** 2).sum(1)[None]
    tc = ((O[:, None] - O[None]) ** 2).sum(-1); best = c[0].copy(); volt = np.zeros((len(I), m), int)
    if solto > 0 or loop:
        best = best + (O ** 2).sum(1) * 1e5 * (solto > 0)
    for k in range(1, len(I)):
        h = Ti[k] - Ti[k - 1]; s = tc / (h * 0.55) ** 2 * 1.2 + best[None]; volt[k] = s.argmin(1); best = c[k] + s.min(1)
        if solto > 0 and k == len(I) - 1:
            best = best + (O ** 2).sum(1) * 1e5
    j = int(best.argmin()); idx = np.zeros(len(I), int); idx[-1] = j
    for k in range(len(I) - 1, 0, -1):
        idx[k - 1] = volt[k][idx[k]]
    from golpe import pchip
    o = pchip(Ti, O[idx], T); o = np.stack([_liso(T, o[:, a], 0.03, False) for a in range(3)], 1)
    if solto > 0:
        w = np.clip(np.minimum(T, T[-1] - T) / solto, 0, 1); o = o * (w * w * (3 - 2 * w))[:, None]
    return G + np.einsum('nij,nj->ni', Ryc, o), c.min(1), c[:, m // 2]


def duas(rg, S, T, G, b, rp, lp, Ryc, fio=None, ini=None, fim=None, loop=False, preso=1.0):
    """S: quadros com o tronco pronto (os bracos sao refeitos aqui). G: ponto do cabo sob a mao direita, b: lamina. ini/fim: (rho, phi) dos
    dois bracos nas pontas. preso: quanto o caminho do cabo resiste a sair das chaves. -> S, G corrigido, estados, medidas"""
    S = S.copy(); tr = Tronco(rg, S); vao = R.VAO[rg.sexo]; G = G.copy()
    if len(T) > 2 and not loop:
        G = acomoda(rg, S, T, G, b, rp, lp, Ryc, fio, loop, preso, solto=0.10)[0]
    for volta in range(4):
        D = Braco(rg, S, 'r', G, b, rp, Ryc, 0.975); E = Braco(rg, S, 'l', G - b * vao, b, lp, Ryc, 0.99)
        # distancia que falta com a mao do jeito mais reto: puxa o cabo para perto antes de escolher os cotovelos
        ex = np.zeros((len(T), 3))
        for B in (D, E):
            g = np.arange(-12, 12) * 15 * GR; q = B.calcula(np.broadcast_to(g[None, :, None], (len(T), 24, 1)), np.zeros((len(T), 1, 1))); k = q['falta'][:, :, 0].argmin(1); o = q['falta'][np.arange(len(T)), k, 0]; u = q['u'][np.arange(len(T)), k, 0]
            ex -= u * np.maximum(o + 0.012, 0)[:, None]
        if np.abs(ex).max() < 1e-3:
            break
        G = G + np.stack([_liso(T, ex[:, c], 0.02, loop) for c in range(3)], 1) * 1.1
    ini = ini or (None, None); fim = fim or (None, None)
    rd = escolhe(D, tr, T, fio, None, ini[0], fim[0], loop); qd = {k: v[:, 0, 0] for k, v in D.calcula(rd[0][:, None, None], rd[1][:, None, None]).items()}
    re = escolhe(E, tr, T, None, (qd['E'], qd['W']), ini[1], fim[1], loop)
    qd = aplica(D, S, *rd); qe = aplica(E, S, *re)
    return S, G, (rd, re), (qd, qe, tr, D, E)
