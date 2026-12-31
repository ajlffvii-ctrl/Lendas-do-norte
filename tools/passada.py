"""Trotar, correr e disparar feitos para o jogo e a arma levada nas duas maos andando e correndo. Usado por tools/build_combat.py.

O tronco fica reto, um pouco inclinado para a frente, com os ombros girando pouco contra o quadril (as corridas da biblioteca torciam o peito 60
graus para cada lado); as pernas fazem os angulos de uma corrida de verdade."""
import numpy as np

import rig as R

MEIO = 0.26                                                      # fase do ciclo em que o apoio do pe esquerdo esta no meio (igual a da caminhada)

_reto = None


def reto():
    """boneco para andar e correr: de pe, reto, sem o meio perfil da guarda; os dedos sao os da mao fechada na arma"""
    global _reto
    if _reto is None:
        import build_combat as bc
        _reto = R.Rig('m', np.repeat(np.eye(4)[None], 65, 0), dedos=bc.rig_de('m').rel)
    return _reto


def monta(C, n):
    """controles -> quadros (n, 65, 4, 4), sem repetir o primeiro no fim, e quanto a perna faltou para alcancar o pe"""
    rg = reto(); S = np.zeros((n, 65, 4, 4)); est = 0.0
    for i in range(n):
        c = {k: v.copy() for k, v in rg.rest.items()}; c.update({k: v[i] for k, v in C.items()}); d = {}; S[i] = rg.pose(c, 0.0, d); est = max(est, d['est'])
    return S, est


# ------------------------------------------------------------------ trotar, correr e disparar
# v: m/s em que o pe nao patina; ciclo: s de dois passos; pisa, sai: onde a ponta do pe toca e larga o chao em relacao ao quadril (m); no ar valem os
# angulos: coxa (graus para a frente), joelho (dobra) e sola (quanto a ponta do pe desce alem da canela), em fracoes da volta da perna
CORRE = dict(
    TROTE=dict(v=3.2, ciclo=0.74, pisa=0.35, sai=-0.45, sola0=-7, sola1=46, alto=(-0.058, 0.026),
               coxa=[(0.06, -25), (0.22, -12), (0.38, 8), (0.54, 27), (0.68, 38), (0.80, 39), (0.91, 33)],
               joelho=[(0.10, 34), (0.22, 62), (0.34, 83), (0.45, 89), (0.58, 79), (0.70, 55), (0.82, 28), (0.92, 14)],
               sola=[(0.0, 14), (0.15, 24), (0.45, 12), (0.75, -4), (1.0, 2)],
               pelv=(7, 5, 1.3, 3.0), chest=(10, 8, 1.2, -1.8), braco=([128, 62, 22], [0.25, 0.27, 0.38], [1.01, 1.05, 1.20])),
    RUN=dict(v=5.4, ciclo=0.66, pisa=0.40, sai=-0.46, sola0=-6, sola1=50, alto=(-0.060, 0.034),
             coxa=[(0.06, -27), (0.20, -14), (0.34, 8), (0.48, 30), (0.62, 46), (0.74, 50), (0.86, 43), (0.94, 34)],
             joelho=[(0.10, 38), (0.22, 76), (0.34, 102), (0.44, 108), (0.56, 98), (0.68, 70), (0.80, 36), (0.90, 17)],
             sola=[(0.0, 14), (0.15, 26), (0.45, 12), (0.75, -4), (1.0, 2)],
             pelv=(8, 7, 1.5, 3.4), chest=(11, 12, 1.4, -2.0), braco=([126, 64, 20], [0.26, 0.27, 0.40], [1.02, 1.05, 1.25])),
    SPRINT=dict(v=9.0, ciclo=0.54, pisa=0.39, sai=-0.52, sola0=-4, sola1=54, alto=(-0.052, 0.027),
                coxa=[(0.06, -29), (0.18, -15), (0.32, 14), (0.46, 44), (0.58, 62), (0.68, 66), (0.80, 57), (0.91, 42)],
                joelho=[(0.09, 46), (0.20, 94), (0.31, 122), (0.41, 127), (0.52, 116), (0.65, 82), (0.78, 45), (0.90, 22)],
                sola=[(0.0, 14), (0.15, 28), (0.45, 12), (0.75, -4), (1.0, 4)],
                pelv=(9, 9, 1.5, 3.8), chest=(13, 17, 1.6, -2.2), braco=([134, 66, 16], [0.29, 0.28, 0.43], [1.05, 1.06, 1.32])))


def _perna_corrida(rg, j, p, H):
    """ponta do pe (z, altura) e giro da sola na fase p (0 = pisou), com a junta da coxa em H (y, z). No chao o pe acompanha o terreno; no ar a
    perna faz os angulos de uma corrida de verdade"""
    J, ix = rg.J, rg.ix; aj, bj = J[ix['foot_l']][1:], J[ix['ball_l']][1:]; heel = np.array([0.0, aj[1] - 0.05]); L1, L2 = rg.len['thl'], rg.len['cal']; ap = (j['pisa'] - j['sai']) / (j['v'] * j['ciclo'])
    gira = lambda c, v: np.array([v[0] * np.cos(np.radians(c)) - v[1] * np.sin(np.radians(c)), v[0] * np.sin(np.radians(c)) + v[1] * np.cos(np.radians(c))])      # (y, z)

    def tornozelo(z, h, c):
        b = np.array([bj[0] + h, z]); return b + gira(c, aj - bj) if c >= 0 else b + (heel - bj) + gira(c, aj - heel)

    def ponta(A, c):
        b = A + gira(c, bj - aj) if c >= 0 else A + gira(c, heel - aj) - (heel - bj); return b[1], b[0] - bj[0]

    def angulos(z, h, c, Hh):
        d = tornozelo(z, h, c) - Hh; D = min(np.hypot(*d), (L1 + L2) * 0.995); k = 180 - np.degrees(np.arccos(np.clip((L1 * L1 + L2 * L2 - D * D) / (2 * L1 * L2), -1, 1)))
        a = np.degrees(np.arccos(np.clip((L1 * L1 + D * D - L2 * L2) / (2 * L1 * D), -1, 1))); return np.degrees(np.arctan2(d[1], -d[0])) + a, k
    if p <= ap:
        u = p / ap; c = _pch([0, 0.16, 0.42, 0.70, 0.88, 1.0], [j['sola0'], 0, 2, 15, 34, j['sola1']], u); return j['pisa'] - j['v'] * j['ciclo'] * p, 0.0, c
    u = (p - ap) / (1 - ap); t1, k1 = angulos(j['sai'], 0.0, j['sola1'], H(ap)); t0, k0 = angulos(j['pisa'], 0.0, j['sola0'], H(1.0))
    e = lambda q, a, b: _pch([0] + [x for x, _ in q] + [1], [a] + [y for _, y in q] + [b], u)
    t, k = e(j['coxa'], t1, t0), e(j['joelho'], k1, k0); s = k - t; q = j['sola']; c1, c0 = j['sola1'] - (k1 - t1), j['sola0'] - (k0 - t0)
    c = s + _pch([x for x, _ in q], [c1] + [y for _, y in q[1:-1]] + [c0], u); r = np.radians
    A = H(p) + L1 * np.array([-np.cos(r(t)), np.sin(r(t))]) + L2 * np.array([-np.cos(r(s)), -np.sin(r(s))]); z, h = ponta(A, c); return z, h, c


def _pch(t, y, x):
    from golpe import pchip
    return float(pchip(np.asarray(t, float), np.asarray(y, float), np.array([x]))[0, 0])


def corrida(nome, n):
    """trotar (TROTE), correr (RUN) ou disparar (SPRINT): quadros (n, 65, 4, 4) e o que faltou para a perna alcancar"""
    j = CORRE[nome]; rg = reto(); ap = (j['pisa'] - j['sai']) / (j['v'] * j['ciclo']); fase = MEIO - ap / 2
    m = fase + ap / 2; co = lambda f, c, k=1: np.cos(2 * np.pi * k * (f - c)); yb, am = j['alto']; gy, gp, gp2, gr = j['pelv']; ty, tp, tp2, tr = j['chest']
    hip = lambda f: np.stack([0.009 * co(f, m), yb - am * co(f, m + 0.012, 2), 0.02 + 0.005 * co(f, m + 0.1, 2)], -1)
    pelv = lambda f: np.stack([-gy * co(f, fase + 0.01), gp + gp2 * co(f, m, 2), gr * co(f, m)], -1)

    def junta(f, lado):
        """(y, z) da junta da coxa"""
        P = rg.pv0 + hip(f) * rg.kl + R.euler(pelv(f)) @ (rg.J[rg.ix['thigh_' + lado]] - rg.pv0); return P[1:]
    f = np.arange(n) / n; C = dict(hip=hip(f), pelv=pelv(f)); a = co(f, fase + 0.01)
    for lado, d, x in (('l', 0.0, 0.072), ('r', 0.5, -0.072)):
        q = np.array([_perna_corrida(rg, j, (k - fase - d) % 1.0, lambda p, d=d, lado=lado: junta(p + fase + d, lado)) for k in f])
        C['f' + lado] = np.stack([np.full(n, x), q[:, 0], q[:, 1], np.full(n, np.sign(x) * 2.0), q[:, 2]], 1)
    C['chest'] = np.stack([ty * co(f, fase + 0.03), tp + tp2 * co(f, m + 0.05, 2), tr * co(f, m + 0.03)], 1); C['look'] = np.stack([1.5 * a, 3 - 0.8 * co(f, m + 0.06, 2), 0 * f], 1)
    s = co(f, fase + 0.02); A, B, D = j['braco']; e = lambda s: (np.interp(s, [-1, 0, 1], A), np.interp(s, [-1, 0, 1], B), np.interp(s, [-1, 0, 1], D))
    C['rh'] = np.stack(e(s), 1); C['lh'] = np.stack(e(-s), 1) * [-1, 1, 1]; C['rp'] = np.tile([-0.45, -0.25, -0.9], (n, 1)); C['lp'] = np.tile([0.45, -0.25, -0.9], (n, 1))
    C['bl'] = np.stack([8 - 8 * s, 50 + 8 * s], 1); return monta(C, n)


# ------------------------------------------------------------------ a arma nas duas maos, andando e correndo
# calma: quanto fica do giro do peito; vira: peito virado para a direita (graus); cabo: ponto sob a mao direita em relacao ao meio
# dos ombros (x para a esquerda, y, z); lamina: (yaw, pitch); mexe: quanto ela balanca com o passo; mole: quanto a arma acompanha o sobe e desce
JEITO = dict(
    WALK=dict(calma=0.9, vira=-8, cabo=(-0.105, -0.400, 0.345), lamina=(-14, 46), mexe=(2.5, 1.5), mole=0.75),
    TROTE=dict(calma=0.75, vira=-11, cabo=(-0.120, -0.330, 0.330), lamina=(-6, 56), mexe=(4, 3), mole=0.65),
    RUN=dict(calma=0.65, vira=-13, cabo=(-0.145, -0.280, 0.325), lamina=(14, 64), mexe=(5, 4), mole=0.60),
    SPRINT=dict(calma=0.60, vira=-19, cabo=(-0.185, -0.180, 0.290), lamina=(150, 52), mexe=(5, 4), mole=0.60))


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
