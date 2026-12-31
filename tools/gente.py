"""Andar, trotar, correr e disparar com o movimento de gente de verdade (tools/passos_gente.npz, medido por tools/mede_passos.py em gravacoes da
Carnegie Mellon). Usado por tools/build_combat.py.

1. corpo: cada osso do personagem recebe o mesmo giro do osso gravado: tronco quase reto, ombros e quadril girando pouco, bracos soltos.
2. firma: o corpo do jogo tem outro tamanho e outra velocidade, entao os pes sao postos de volta no chao: no apoio a ponta anda para tras na
   velocidade do jogo (nao patina); no ar volta aos poucos para o movimento gravado. O joelho dobra para onde dobrava.
3. leva: com arma, escudo ou arco o corpo nao muda; so o vaivem do braco diminui, e a mao leva o que esta nela.

Velocidades maiores do que as gravadas: a passada fica do mesmo tamanho no chao, o apoio encurta e o voo cresce (tempo), como numa corrida de verdade.
Em todos os ciclos o apoio do pe esquerdo tem o meio na fase MEIO: as trocas de passo nao trocam de pe."""
import os

import numpy as np

import mede_passos as mp
import rig as R

MEIO = 0.26
_r = {}


def reto():
    """boneco em pe na pose de ligacao, com a mao direita fechada na arma"""
    if 'reto' not in _r:
        import build_combat as bc
        _r['reto'] = R.Rig('m', np.repeat(np.eye(4)[None], 65, 0), dedos=bc.rig_de('m').rel)
    return _r['reto']


# ------------------------------------------------------------------ o movimento gravado no corpo do jogo
OSSO = dict(pelvis='Hips', spine_01='LowerBack', spine_02='Spine', spine_03='Spine1', neck_01='Neck', Head='Head', upperarm_l='LeftArm', lowerarm_l='LeftForeArm', hand_l='LeftHand',
            upperarm_r='RightArm', lowerarm_r='RightForeArm', hand_r='RightHand', thigh_l='LeftUpLeg', calf_l='LeftLeg', foot_l='LeftFoot', thigh_r='RightUpLeg', calf_r='RightLeg', foot_r='RightFoot')
FILHO = dict(upperarm='lowerarm', lowerarm='hand', thigh='calf', calf='foot')
TRONCO = (('spine_01', 'pelvis'), ('spine_02', 'spine_01'), ('spine_03', 'spine_02'), ('neck_01', 'spine_03'), ('Head', 'neck_01'))
BRACO_T = 0.0875                                                # na pose em T da gravacao os bracos caem 5 graus


def le(nome):
    """ciclo inteiro: a metade medida e o espelho dela -> dict(q, h, v, dur, perna)"""
    if nome not in _r:
        with np.load(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'passos_gente.npz')) as z:
            q, h, i = z[nome + '_q'] / 32767.0, z[nome + '_h'] / 1e5, z[nome + '_i']
        q = q / np.linalg.norm(q, axis=-1, keepdims=True); q = np.concatenate([q, mp.quat(mp.ESP @ mp.mat(q) @ mp.ESP)[:, mp.TROCA]]); h = np.concatenate([h, h @ mp.ESP])
        _r[nome] = dict(q=q, h=h - h.mean(0), v=float(i[0]), dur=float(i[1]), perna=float(i[2]))
    return _r[nome]


def mistura(a, b, w):
    """entre dois ciclos (as fases ja batem)"""
    s = np.sign((a['q'] * b['q']).sum(-1, keepdims=True)); s[s == 0] = 1; q = a['q'] * (1 - w) + b['q'] * s * w
    return dict({k: a[k] * (1 - w) + b[k] * w for k in ('h', 'v', 'dur', 'perna')}, q=q / np.linalg.norm(q, axis=-1, keepdims=True))


def corpo(rg, cyc, n, tempo=lambda f: f):
    """quadros (n, 65, 4, 4) com os giros gravados; tempo: fase do jogo -> fase da gravacao"""
    ix, J = rg.ix, rg.J; esc = (rg.len['thl'] + rg.len['cal']) / cyc['perna']; N = len(cyc['q']); S = np.tile(np.eye(4), (n, 65, 1, 1)); ali = {}
    for b in OSSO:                                               # os ossos do jogo nao apontam bem para onde os da gravacao apontavam
        if b[:-2] in FILHO:
            sg = 1 if b[-1] == 'l' else -1; ali[b] = R.between(J[ix[FILHO[b[:-2]] + b[-2:]]] - J[ix[b]], np.array([sg, -BRACO_T, 0]) if 'arm' in b else -R.Y)
    for i in range(n):
        x = tempo(i / n) % 1.0 * N; k = int(x) % N; a = x - int(x); q0, q1 = cyc['q'][k], cyc['q'][(k + 1) % N]; s = S[i]
        q = mp.mat(q0 * (1 - a) + q1 * np.where((q0 * q1).sum(-1, keepdims=True) < 0, -1, 1) * a); h = cyc['h'][k] * (1 - a) + cyc['h'][(k + 1) % N] * a
        M = {b: q[mp.OSSOS.index(o)] @ ali.get(b, np.eye(3)) for b, o in OSSO.items()}
        rg._set(s, 'pelvis', M['pelvis'], J[ix['pelvis']] + h * esc)
        for b, p in TRONCO:
            rg._set(s, b, M[b], rg.jp2(s, p, J[ix[b]]))
        for l in 'lr':
            cl, up, lo, ha, th, ca, fo, ba = (o + '_' + l for o in ('clavicle', 'upperarm', 'lowerarm', 'hand', 'thigh', 'calf', 'foot', 'ball')); Rc = M['spine_03']
            u = R.unit(J[ix[lo]] - J[ix[up]]); c = Rc @ (J[ix[up]] - J[ix[cl]]); Rk = R.between(c, c + R.Z * (M[up] @ u)[2] * 0.035)        # o ombro acompanha um pouco o braco
            rg._set(s, cl, Rk @ Rc, rg.jp2(s, 'spine_03', J[ix[cl]]))
            for b, p, Rb in ((up, cl, M[up]), (lo, up, M[lo]), (ha, lo, R.slerp(M[lo], M[ha], 0.25)), (th, 'pelvis', M[th]), (ca, th, M[ca]), (fo, ca, M[fo]), (ba, fo, M[fo])):
                rg._set(s, b, Rb, rg.jp2(s, p, J[ix[b]]))
            s[ix['ball_leaf_' + l]] = s[ix[ba]]
        _dedos(rg, s)
    return S


def _dedos(rg, s, lado='lr', rel=None):
    rel = rg.rel if rel is None else rel
    for l, h, q, f in (('l', 10, slice(0, 15), rg.leaf[:5]), ('r', 34, slice(15, 30), rg.leaf[5:])):
        if l in lado:
            s[R.FING[q]] = s[h] @ rel[q]; s[f] = s[h]


# ------------------------------------------------------------------ pes no chao
def _pe(rg, s, l):
    """(x, z, altura da ponta, giro, calcanhar) do pe, como em rig.Rig.perna"""
    ix, J = rg.ix, rg.J; Rf = s[ix['foot_' + l], :3, :3]; f = Rf @ R.Z; yaw = np.degrees(np.arctan2(f[0], f[2])); phi = np.degrees(np.arcsin(np.clip(-f[1], -1, 1)))
    b = rg.jp(s, 'foot_' + l) - _torno(rg, l, phi, yaw, 0.0, 0.0)[1]
    return np.array([b[0], b[2], b[1], yaw, phi])


def _torno(rg, l, phi, yaw, x, z, alto=0.0):
    """giro do pe e lugar do tornozelo: com o calcanhar no ar gira na ponta; com a ponta no ar, no calcanhar"""
    J, ix = rg.J, rg.ix; aj, bj = J[ix['foot_' + l]], J[ix['ball_' + l]]; Ry = R.ry(yaw); Rf = Ry @ R.rx(phi); b = np.array([x, bj[1] + alto, z])
    if phi >= 0:
        return Rf, b + Rf @ (aj - bj)
    c = np.array([aj[0], 0.0, aj[2] - 0.05]); return Rf, b + Ry @ (c - bj) + Rf @ (aj - c)


def _perna(rg, s, l, A, Rf, dedos, jo, cede):
    """coxa e canela ate o tornozelo A, com o joelho para jo. Quase esticada (cede), a perna para aos poucos em vez de travar"""
    ix, J = rg.ix, rg.J; L1, L2 = rg.len['th' + l], rg.len['ca' + l]; h = rg.jp(s, 'thigh_' + l); d = A - h; D = np.linalg.norm(d); q = D / (L1 + L2); u = d / D
    if q > cede[0]:
        D = (L1 + L2) * (cede[0] + cede[1] * (1 - np.exp(-(q - cede[0]) / cede[1])))
    A = h + u * D; a = (L1 * L1 - L2 * L2 + D * D) / (2 * D); K = h + u * a + R.unit(jo - u * np.dot(jo, u), R.Z) * np.sqrt(max(L1 * L1 - a * a, 1e-9))
    v, f = (K - h) / L1, (A - K) / L2; k = R.unit(jo - v * np.dot(jo, v)); R1 = np.stack([np.cross(-v, k), -v, k], 1)
    rg._set(s, 'thigh_' + l, R1, h); rg._set(s, 'calf_' + l, R.between(v, f) @ R1, K); rg._set(s, 'foot_' + l, Rf, A)
    rg._set(s, 'ball_' + l, Rf @ R.rx(-dedos), rg.jp2(s, 'foot_' + l, J[ix['ball_' + l]])); s[ix['ball_leaf_' + l]] = s[ix['ball_' + l]]
    return max(0.0, q - 1) * (L1 + L2)


def _curva(y):
    """funcao periodica pelos quadros de um ciclo"""
    y = np.append(y, y[0]); t = np.linspace(0, 1, len(y)); return lambda p: np.interp(np.asarray(p) % 1.0, t, y)


_s = lambda u: np.clip(u, 0, 1) ** 2 * (3 - 2 * np.clip(u, 0, 1))


def _apoio(rg, cyc, n=60):
    """na gravacao: fase em que o pe esquerdo pisa, em que sai do chao, e quantos metros o chao anda por ciclo"""
    F = np.array([_pe(rg, s, 'l') for s in corpo(rg, cyc, n)]); z, a = _curva(F[:, 1]), _curva(F[:, 2]); vz = lambda p: (z(p + 0.01) - z(p - 0.01)) / 0.02
    chao = a(np.arange(0.06, 0.20, 0.01)).min(); vn = -np.median(vz(np.arange(0.08, 0.22, 0.01))); p0, p1 = 0.08, 0.18
    while p0 > -0.04 and a(p0 - 0.005) - chao < 0.014:
        p0 -= 0.005
    while p1 < 0.62 and -vz(p1 + 0.005) > 0.90 * vn:
        p1 += 0.005
    return p0, p1, float(z(p0) - z(p1)) / (p1 - p0)


def _tempo(p0, p1, r, meio):
    """fase do jogo -> fase da gravacao: o apoio (p0..p1) fica r vezes o tamanho, com o meio em meio, e o resto estica; igual nas duas pernas e sem quina"""
    m = (p1 - p0) * r / 2; b = np.sort([meio + s * m + k * 0.5 for k in range(-4, 5) for s in (-1, 1)]); a = np.sort([p + k * 0.5 for k in range(-4, 5) for p in (p0, p1)])
    h = np.diff(b); d = np.diff(a) / h; g = np.r_[d[0], 2 * d[1:] * d[:-1] / (d[1:] + d[:-1]), d[-1]]

    def t(f):
        i = int(np.clip(np.searchsorted(b, f, 'right') - 1, 0, len(h) - 1)); u = (f - b[i]) / h[i]; v = 1 - u
        return a[i] * (1 + 2 * u) * v * v + a[i + 1] * (3 - 2 * u) * u * u + h[i] * (g[i] * u * v * v - g[i + 1] * u * u * v)
    return t


def firma(rg, cyc, v, dur, n, sobe=(0.0, 0.0), cede=(0.982, 0.0135), voo=True):
    """ciclo gravado -> quadros na velocidade v (m/s), um ciclo a cada dur s. sobe: quadril mais alto (m, sempre e no meio do apoio: o esqueleto da
    gravacao tem o joelho sempre meio dobrado). voo: correndo, o que falta de passada vem do voo; andando (False), da perna. -> quadros, (fase em que o pe esquerdo pisa, em que sai), quanto a perna faltou (m)"""
    a0, a1, vn = _apoio(rg, cyc); r = vn / (v * dur) if voo else 1.0; m = (a1 - a0) * r / 2; p0, p1 = MEIO - m, MEIO + m; S = corpo(rg, cyc, n, _tempo(a0, a1, r, MEIO)); ix, ap, falta = rg.ix, p1 - p0, 0.0
    F = np.array([_pe(rg, s, 'l') for s in S]); z, alto, calc = _curva(F[:, 1]), _curva(F[:, 2]), _curva(F[:, 4]); chao = float(alto(np.linspace(p0 + 0.2 * ap, p0 + 0.65 * ap, 14)).min())
    q = np.linspace(p0 + 0.25 * ap, p0 + 0.65 * ap, 30); x, yaw, zc = _curva(F[:, 0])(q).mean(), _curva(F[:, 3])(q).mean(), float(z(MEIO)); e = 0.01
    S[:, :, 1, 3] -= (chao - sobe[0] - sobe[1] * np.cos(4 * np.pi * (np.arange(n) / n - MEIO)))[:, None]
    for l, off, sg in (('l', 0, 1.0), ('r', n // 2, -1.0)):
        P = [S[(i + off) % n] for i in range(n)]; T = [_curva(c) for c in np.array([rg.jp(s, 'foot_' + l) for s in P]).T]; G = np.array([s[ix['foot_' + l], :3, :3] for s in P]).copy()

        def gravado(p):
            k = p % 1.0 * n; i = int(k) % n; return R.slerp(G[i], G[(i + 1) % n], k - int(k)), np.array([c(p) for c in T])

        def no_chao(p):                                          # no comeco e no fim do apoio a ponta pode estar um pouco no ar, como na gravacao
            u = (p - p0) / ap; return _torno(rg, l, float(calc(p)), yaw * sg, x * sg, zc - v * dur * (p - MEIO), max(0.0, float(alto(p)) - chao) * (1 - _s(u / 0.22) + _s((u - 0.55) / 0.45)))
        D = lambda p: no_chao(p)[1] - gravado(p)[1]; g1, g0 = (R.rot_vec(no_chao(p)[0] @ gravado(p)[0].T) for p in (p1, p0)); L = 1 - ap
        d1, d0 = D(p1), D(p0); v1, v0 = (np.clip(w, -0.8, 0.8) * L for w in ((D(p1) - D(p1 - e)) / e, (D(p0 + e) - D(p0)) / e)); c, d = d0 - d1 - v1, v0 - v1; dobra1 = float(np.clip(calc(p1), 0, 55))
        for i, s in enumerate(P):
            p = i / n - (1 if i / n > 1 + p0 else 0)
            if p0 <= p <= p1:
                (Rf, A), dedos = no_chao(p), float(np.clip(calc(p), 0, 55))
            else:                                                # no ar: o que faltava no chao some e volta sem tranco
                q = p if p > p1 else p + 1; u = (q - p1) / L; Rf, A = gravado(p); A = A + d1 + v1 * u + (10 * c - 4 * d) * u ** 3 + (7 * d - 15 * c) * u ** 4 + (6 * c - 3 * d) * u ** 5
                Rf = R.vec_rot(g1 * (1 - _s(u / 0.2)) + g0 * _s((u - 0.8) / 0.2)) @ Rf; dedos = dobra1 * np.exp(-((q - p1) / 0.055) ** 1.5)
            h, K = rg.jp(s, 'thigh_' + l), rg.jp(s, 'calf_' + l); u = R.unit(rg.jp(s, 'foot_' + l) - h); jo = K - h - u * np.dot(K - h, u); w = min(1.0, np.linalg.norm(jo) / 0.10); fr = R.unit(np.array([0.10 * sg, 0, 1.0]))
            falta = max(falta, _perna(rg, s, l, A, Rf, dedos, R.unit(R.unit(jo, R.Z) * w + fr * (1.25 - w)), cede))
    return S, (p0, p1), falta


# ------------------------------------------------------------------ andar, trotar, correr e disparar
# v: velocidade em que o pe nao patina (passo_nat em src/game.c); dur: s por ciclo; n: quadros; sobe, cede: ver firma
PASSO = dict(WALK=dict(v=1.35, dur=1.10, n=30, sobe=(0.010, 0.013), cede=(0.984, 0.0125), voo=False), TROTE=dict(v=3.2, dur=0.76, n=26, sobe=(0.014, 0.0), cede=(0.982, 0.0135)),
             RUN=dict(v=5.4, dur=0.63, n=22, sobe=(0.014, 0.0), cede=(0.970, 0.025)), SPRINT=dict(v=9.0, dur=0.48, n=18, sobe=(0.014, 0.0), cede=(0.958, 0.037)))


def passo(vaga):
    """-> quadros (copia), segundos por ciclo"""
    if ('p', vaga) not in _r:
        cyc = mistura(le('corre'), le('dispara'), 0.5) if vaga == 'SPRINT' else le(dict(WALK='anda', TROTE='trota', RUN='corre')[vaga]); j = PASSO[vaga]; _r['p', vaga] = firma(reto(), cyc, **j)
    return _r['p', vaga][0].copy(), PASSO[vaga]['dur']


# ------------------------------------------------------------------ bracos levando alguma coisa
# pos: pulso medio em relacao ao ombro (x para fora, y, z); vai: quanto do vaivem gravado fica; cot: para onde aponta o cotovelo; lam: (graus para fora,
# graus para cima) da arma ou do braco de cima do arco; mexe: quanto ela balanca com o braco; dobra: ate onde o pulso entorta; face: para onde olha o escudo
ARMA = dict(WALK=dict(pos=(0.09, -0.455, 0.055), vai=(0.5, 0.5, 0.45), cot=(0.35, -0.1, -1), lam=(10, -38), mexe=(2, 7), dobra=54),
            TROTE=dict(pos=(0.07, -0.275, 0.165), vai=(0.5, 0.55, 0.55), cot=(0.45, -0.35, -0.9), lam=(12, 52), mexe=(3, 8)),
            RUN=dict(pos=(0.07, -0.26, 0.16), vai=(0.5, 0.55, 0.55), cot=(0.45, -0.35, -0.9), lam=(12, 55), mexe=(3, 9)),
            SPRINT=dict(pos=(0.075, -0.27, 0.13), vai=(0.5, 0.55, 0.55), cot=(0.45, -0.3, -0.9), lam=(12, 50), mexe=(3, 10)))
ESCUDO = dict(WALK=dict(pos=(0.10, -0.37, 0.13), vai=(0.4, 0.4, 0.30), cot=(0.9, -0.4, -0.6), face=(0.92, 0.0, 0.38)),
              TROTE=dict(pos=(0.07, -0.25, 0.19), vai=(0.35, 0.4, 0.40), cot=(0.95, -0.45, -0.5), face=(0.85, 0.05, 0.52)),
              RUN=dict(pos=(0.07, -0.25, 0.19), vai=(0.35, 0.4, 0.40), cot=(0.95, -0.45, -0.5), face=(0.85, 0.05, 0.52)),
              SPRINT=dict(pos=(0.075, -0.255, 0.17), vai=(0.35, 0.4, 0.42), cot=(0.95, -0.45, -0.5), face=(0.88, 0.03, 0.46)))
ARCO = dict(WALK=dict(pos=(0.105, -0.455, 0.065), vai=(0.5, 0.5, 0.50), cot=(0.35, -0.1, -1), lam=(8, 14), mexe=(1, 6)),
            TROTE=dict(pos=(0.10, -0.33, 0.165), vai=(0.5, 0.55, 0.55), cot=(0.45, -0.35, -0.9), lam=(12, 30), mexe=(2, 8)),
            RUN=dict(pos=(0.10, -0.32, 0.16), vai=(0.5, 0.55, 0.55), cot=(0.45, -0.35, -0.9), lam=(12, 32), mexe=(2, 9)),
            SPRINT=dict(pos=(0.105, -0.33, 0.13), vai=(0.5, 0.55, 0.60), cot=(0.45, -0.3, -0.9), lam=(12, 28), mexe=(2, 11)))

ADAGA = dict(RUN=dict(pos=(0.115, -0.315, 0.125), vai=(0.55, 0.75, 0.80), cot=(0.5, -0.35, -0.9), lam=(10, 6), mexe=(4, 10)))      # uma em cada mao, com a ponta para a frente


def calma(rg, S, k):
    """o peito gira k vezes o gravado em relacao ao quadril (com peso na mao o tronco torce menos); a cabeca compensa metade"""
    S = S.copy(); y = lambda s, b: np.arctan2(s[b, 0, 2], s[b, 2, 2])
    for s in S:
        a = np.degrees(y(s, 4) - y(s, 1)) * (k - 1)
        for b, w in (('spine_01', 1 / 3), ('spine_02', 1 / 3), ('spine_03', 1 / 3), ('neck_01', -0.5), ('Head', -0.5)):
            rg._rot(s, b, R.ry(a * w), rg.jp(s, b))
    return S


def leva(rg, S, l, pos, vai, cot, lam=None, mexe=(0, 0), dobra=40.0, face=None, rel=None):
    """o braco l (l ou r) leva uma arma ou o arco (lam) ou o escudo, preso no antebraco (face)"""
    ix = rg.ix; sg = 1.0 if l == 'l' else -1.0; cl, up, lo, ha = (o + '_' + l for o in ('clavicle', 'upperarm', 'lowerarm', 'hand')); L = lambda v: np.array(v, float) * [sg, 1, 1]; S = S.copy()
    yaw = np.degrees([np.arctan2(s[4, 0, 2], s[4, 2, 2]) for s in S]); W = np.array([R.ry(-y) @ (rg.jp(s, ha) - rg.jp(s, up)) for s, y in zip(S, yaw)]); d = W - W.mean(0); fz = d[:, 2] / max(np.abs(d[:, 2]).max(), 1e-6)
    for i, s in enumerate(S):
        Rc, Y = s[4, :3, :3], R.ry(yaw[i] * 0.8); rg._set(s, cl, Rc, rg.jp2(s, 'spine_03', rg.J[ix[cl]])); rg._set(s, up, Rc, rg.jp2(s, cl, rg.J[ix[up]]))
        sh, E, P, R1, R2, f = rg.braco(s, l, rg.jp(s, up) + Y @ (L(pos) + d[i] * np.array(vai)), Y @ L(cot), Rc, 0.975)
        if face is not None:                                     # o antebraco gira ate a face do escudo olhar para la
            a, b = (R.unit(v - f * np.dot(v, f)) for v in (R2 @ R.Y, Y @ R.unit(L(face)))); R2 = Rh = R.axis_rot(f, np.arctan2(np.dot(np.cross(a, b), f), np.dot(a, b))) @ R2
        else:
            b = Y @ R.dir_of(-sg * (lam[0] + mexe[0] * fz[i]), lam[1] + mexe[1] * fz[i]); ca, lim = np.clip(np.dot(b, f), -1, 1), np.sin(np.radians(dobra))
            if abs(ca) > lim:
                b = f * lim * np.sign(ca) + R.unit(b - f * ca, R2 @ R.Z) * np.sqrt(1 - lim * lim)
            Rh = R.between(R2 @ R.Z, b) @ R2; R2 = R.axis_rot(f, R.twist_about(Rh @ R2.T, f) * 0.62) @ R2
        rg._set(s, up, R1, sh); rg._set(s, lo, R2, E); rg._set(s, ha, Rh, P); _dedos(rg, s, l, rel)
    return S


def levando(vaga, como):
    """como: None (maos livres), 'arma' (numa mao, o outro braco solto), 'escudo' (e a arma na direita), 'arco' ou 'adagas' -> quadros, segundos por ciclo"""
    rg = reto(); S, dur = passo(vaga)
    if como == 'arma':
        S = leva(rg, calma(rg, S, 0.85), 'r', **ARMA[vaga])
    elif como == 'escudo':
        S = leva(rg, leva(rg, calma(rg, S, 0.80), 'r', **ARMA[vaga]), 'l', **ESCUDO[vaga])
    elif como == 'adagas':
        import build_combat as bc
        rel = bc.rig_de('t').rel; S = calma(rg, S, 0.90)
        for l in 'lr':
            S = leva(rg, S, l, rel=rel, **ADAGA[vaga])
    elif como == 'arco':
        import build_combat as bc
        rel = bc.rig_de('a').rel; S = leva(rg, calma(rg, S, 0.90), 'l', rel=rel, **ARCO[vaga])
        for s in S:
            _dedos(rg, s, 'r', rel)
    return S, dur


def parado(S, como):
    """S: quadros de alguem em pe. A arma desce para o lado da perna direita, como andando; o outro braco leva o escudo ou fica solto"""
    rg = reto()
    for s in S:                                                  # olhando em frente, e nao para o chao
        for b, a in (('neck_01', -3.0), ('Head', -6.0)):
            rg._rot(s, b, R.rx(a), rg.jp(s, b))
    S = leva(rg, S, 'r', **dict(ARMA['WALK'], pos=(0.095, -0.462, 0.020), vai=(0, 0, 0), mexe=(0.4, 0.8)))
    return leva(rg, S, 'l', **(dict(ESCUDO['WALK'], vai=(0, 0, 0)) if como == 'escudo' else dict(pos=(0.085, -0.468, 0.035), vai=(0, 0, 0), cot=(0.35, -0.1, -1), lam=(4, -22), dobra=50)))


if __name__ == '__main__':
    for vaga, j in PASSO.items():
        passo(vaga); _, (p0, p1), f = _r['p', vaga]; print('%-6s %.2f m/s: pisa em %.3f, sai em %.3f, apoio %3.0f ms, falta %2.0f mm' % (vaga, j['v'], p0 % 1, p1, (p1 - p0) * j['dur'] * 1000, f * 1000))
