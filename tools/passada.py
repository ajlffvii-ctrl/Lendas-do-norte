"""Trote feito para o jogo (entre a caminhada e a corrida da biblioteca) e a arma levada nas duas maos andando e correndo. Usado por
tools/build_combat.py."""
import numpy as np

import rig as R

V, CICLO = 3.2, 0.74                                             # trote: velocidade (m/s) e duracao de dois passos
FASE = 0.07                                                      # quando o pe esquerdo pisa (o meio do apoio cai junto com o da caminhada)
APOIO = 0.38                                                     # parte do ciclo com o pe no chao


def _per(t, y, x):
    """curva fechada, suave, que nao passa das chaves"""
    from golpe import pchip
    t = np.asarray(t, float); y = np.asarray(y, float); tt = np.r_[t - 1, t, t + 1]; yy = np.r_[y, y, y]
    return pchip(tt, yy, np.asarray(x, float) % 1.0)[:, 0]


def pe(p):
    """ponta do pe em relacao ao corpo na fase p (0 = pisou): z, altura, calcanhar"""
    p = np.asarray(p, float) % 1.0; ap = V * CICLO; z0 = 0.37
    z = np.where(p <= APOIO, z0 - ap * p, _per([APOIO, 0.44, 0.52, 0.64, 0.78, 0.89, 0.95, 1.0], [z0 - ap * APOIO, z0 - ap * APOIO - 0.10, z0 - ap * APOIO - 0.08, -0.22, 0.22, 0.43, 0.43, z0], p))
    h = np.where(p <= APOIO, 0.0, _per([0.0, APOIO, 0.45, 0.55, 0.66, 0.78, 0.89, 0.96], [0.0, 0.0, 0.09, 0.27, 0.25, 0.13, 0.085, 0.022], p))
    c = _per([0.0, 0.05, 0.12, 0.22, 0.31, APOIO, 0.45, 0.55, 0.66, 0.78, 0.89, 0.96], [-9, 0, 0, 3, 20, 48, 74, 82, 54, 18, -8, -12], p)
    return z, h, c


def controles(n):
    """controles do boneco (tools/rig.py) em n instantes do ciclo do trote"""
    f = np.arange(n) / n; co = lambda c, k=1: np.cos(2 * np.pi * k * (f - c)); m = FASE + APOIO / 2; C = {}
    zl, hl, cl = pe(f - FASE); zr, hr, cr = pe(f - FASE - 0.5)
    C['fl'] = np.stack([np.full(n, 0.085), zl, hl, np.full(n, 3.0), cl], 1); C['fr'] = np.stack([np.full(n, -0.085), zr, hr, np.full(n, -3.0), cr], 1)
    C['hip'] = np.stack([0.013 * co(m), -0.040 - 0.026 * co(m + 0.015, 2), 0.02 + 0.006 * co(m + 0.1, 2)], 1)
    a = co(FASE + 0.01)
    C['pelv'] = np.stack([-9 * a, 6 + 1.5 * co(m, 2), 3.2 * co(m)], 1)
    C['chest'] = np.stack([13 * co(FASE + 0.03), 11 + 1.2 * co(m + 0.05, 2), -1.8 * co(m + 0.03)], 1)
    C['look'] = np.stack([2 * a, 1.5 - 0.8 * co(m + 0.06, 2), 0 * f], 1)
    s = co(FASE + 0.02)                                          # o braco direito vai a frente com a perna esquerda
    q = lambda s, a, b, c: (np.interp(s, [-1, 0, 1], a), np.interp(s, [-1, 0, 1], b), np.interp(s, [-1, 0, 1], c))
    C['rh'] = np.stack(q(s, [128, 62, 22], [0.27, 0.28, 0.40], [1.01, 1.05, 1.20]), 1)
    C['lh'] = np.stack(q(-s, [-128, -62, -22], [0.27, 0.28, 0.40], [1.03, 1.07, 1.22]), 1)
    C['rp'] = np.tile([-0.45, -0.25, -0.9], (n, 1)); C['lp'] = np.tile([0.45, -0.25, -0.9], (n, 1))
    C['bl'] = np.stack([8 - 8 * s, 50 + 8 * s], 1)
    return C


def trote(rg, n=24):
    """quadros do trote (n, 65, 4, 4), sem repetir o primeiro no fim"""
    C = controles(n); S = np.zeros((n, 65, 4, 4)); est = 0.0
    for i in range(n):
        c = {k: v.copy() for k, v in rg.rest.items()}; c.update({k: v[i] for k, v in C.items()}); d = {}; S[i] = rg.pose(c, 0.0, d); est = max(est, d['est'])
    return S, est


# ------------------------------------------------------------------ a arma nas duas maos, andando e correndo
# calma: quanto fica do giro do peito da biblioteca; vira: peito virado para a direita (graus); cabo: ponto sob a mao direita em relacao ao meio
# dos ombros (x para a esquerda, y, z); lamina: (yaw, pitch); mexe: quanto ela balanca com o passo; mole: quanto a arma acompanha o sobe e desce
JEITO = dict(
    WALK=dict(calma=0.9, vira=-8, cabo=(-0.105, -0.400, 0.345), lamina=(-14, 46), mexe=(2.5, 1.5), mole=0.75),
    TROTE=dict(calma=0.75, vira=-12, cabo=(-0.120, -0.330, 0.330), lamina=(-6, 56), mexe=(4, 3), mole=0.65),
    RUN=dict(calma=0.28, vira=-16, cabo=(-0.150, -0.270, 0.325), lamina=(18, 66), mexe=(6, 4), mole=0.60),
    SPRINT=dict(calma=0.25, vira=-24, cabo=(-0.190, -0.170, 0.285), lamina=(150, 52), mexe=(5, 4), mole=0.60))


def _gira(S, k, R_, piv):
    M = np.eye(4); M[:3, :3] = R_; M[:3, 3] = piv - R_ @ piv
    S[k] = M @ S[k]


def _atrasa(v, dt, ganho, atraso):
    """curva fechada v (n,) com a oscilacao menor e mais tarde (o peso da arma)"""
    F = np.fft.rfft(v); w = 2 * np.pi * np.fft.rfftfreq(len(v), dt); F[1:] *= ganho * np.exp(-1j * w[1:] * atraso)
    return np.fft.irfft(F, len(v))


def duas_maos(rg, S, dur, jeito):
    """S: quadros de um ciclo (pernas e tronco prontos) -> os mesmos com a arma nas duas maos"""
    import bracos
    j = JEITO[jeito] if isinstance(jeito, str) else jeito; n = len(S); S = S.copy(); T = np.linspace(0, dur, n + 1); ix = rg.ix; yaw = np.zeros(n)
    yc = np.array([np.arctan2(s[4, 0, 2], s[4, 2, 2]) for s in S]); novo = yc.mean() * 0 + (yc - yc.mean()) * j['calma'] + np.radians(j['vira'])
    for i in range(n):
        s = S[i]; d = novo[i] - yc[i]
        for nm, f in (('spine_01', 1 / 3), ('spine_02', 1 / 3), ('spine_03', 1 / 3)):
            _gira(s, rg.sub[ix[nm]], R.ry(np.degrees(d) * f), rg.jp(s, nm))
        for nm in ('neck_01', 'Head'):
            _gira(s, rg.sub[ix[nm]], R.ry(-np.degrees(d) * 0.5), rg.jp(s, nm))
    M = np.array([(rg.jp(s, 'upperarm_l') + rg.jp(s, 'upperarm_r')) / 2 for s in S]); dt = dur / n
    Mv = np.stack([_atrasa(M[:, 0], dt, 0.8, 0.02), _atrasa(M[:, 1], dt, j['mole'], 0.035), _atrasa(M[:, 2], dt, 0.8, 0.02)], 1)
    yb = _atrasa(novo, dt, 0.85, 0.03); G = np.array([Mv[i] + R.ry(np.degrees(yb[i]) * 0.75) @ np.array(j['cabo']) for i in range(n)])
    f = yb - yb.mean(); f = f / max(np.abs(f).max(), 1e-6); g = Mv[:, 1] - Mv[:, 1].mean(); g = g / max(np.abs(g).max(), 1e-6)
    b = np.array([R.dir_of(j['lamina'][0] - j['mexe'][0] * f[i], j['lamina'][1] - j['mexe'][1] * g[i]) for i in range(n)])
    fe = lambda v: np.concatenate([v, v[:1]]); Y = np.array([R.ry(np.degrees(a)) for a in fe(novo)]); m = n + 1
    rp, lp = np.tile(j.get('rp', (-0.85, -0.65, -0.2)), (m, 1)), np.tile(j.get('lp', (0.75, -0.8, 0.0)), (m, 1)); A = (rg, fe(S), T, fe(G), fe(b), rp, lp, Y, None)
    _, _, e, (qd, qe, _, _, _) = bracos.duas(*A, None, None, True)
    p = tuple((q['d'][0], (r[1][0] + r[1][-1]) / 2) for q, r in zip((qd, qe), e))
    S2, G2, e, (qd, qe, tr, _, _) = bracos.duas(*A, p, p, True); S2 = S2[:n]
    S2[:, R.FING] = S2[:, R.HAND] @ rg.rel; S2[:, rg.leaf[:5]] = S2[:, 10:11]; S2[:, rg.leaf[5:]] = S2[:, 34:35]
    med = {k: {a: np.degrees(np.abs(q[a])).max() for a in ('dev', 'flex', 'tw')} for k, q in (('d', qd), ('e', qe))}
    med['corpo'] = {k: min(float(tr.dist((q['E'] * (1 - t) + q['W'] * t)[:, None], r).min()) for t, r in ((0, .05), (0.35, .046), (0.7, .04), (1, .036))) for k, q in (('d', qd), ('e', qe))}
    return S2, med
