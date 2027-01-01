"""Andar, trotar, correr e disparar com as animacoes de Quaternius: Walk_Loop, Jog_Fwd_Loop e Sprint_Loop da Universal Animation Library, com todos
os quadros do original (tools/passos_ual.npz, tirado por tools/tira_passos.py). Usado por tools/build_combat.py.

1. corpo: cada osso do personagem recebe o mesmo giro do osso da biblioteca, e o quadril sobe e desce na medida da perna dele. O trote, que a biblioteca
   nao tem, e a mistura da caminhada com a corrida na mesma fase.
2. leva: com arma, escudo ou arco o corpo nao muda; so o vaivem do braco diminui, e a mao leva o que esta nela.

Em todos os ciclos o apoio do pe esquerdo tem o meio na fase MEIO: as trocas de passo nao trocam de pe."""
import os

import numpy as np

import rig as R

MEIO = 0.325
_r = {}


def reto():
    """boneco em pe na pose de ligacao, com a mao direita fechada na arma"""
    if 'reto' not in _r:
        import build_combat as bc
        _r['reto'] = R.Rig('m', np.repeat(np.eye(4)[None], 65, 0), dedos=bc.rig_de('m').rel)
    return _r['reto']


# ------------------------------------------------------------------ o movimento da biblioteca no corpo do jogo
RODA = dict(anda=0, corre=6, dispara=4)                         # quadros para o apoio do pe esquerdo cair na fase MEIO


def le(nome):
    """-> giros dos 22 ossos (n, 22, 4), caminho do quadril em pernas (n, 3), segundos por ciclo"""
    if nome not in _r:
        with np.load(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'passos_ual.npz')) as z:
            q, h, d = z[nome + '_q'] / 32767.0, z[nome + '_h'] / 1e4, float(z[nome + '_d'])
        _r[nome] = np.roll(q, RODA[nome], axis=0), np.roll(h, RODA[nome], axis=0), d
    return _r[nome]


def _em(v, n):
    """ciclo v em n quadros"""
    x = np.arange(n) * len(v) / n; i = x.astype(int); a = (x - i).reshape((-1,) + (1,) * (v.ndim - 1)); w = v[(i + 1) % len(v)]
    if v.shape[-1] == 4:
        w = w * np.where((v[i] * w).sum(-1, keepdims=True) < 0, -1.0, 1.0)
    return v[i] * (1 - a) + w * a


def mistura(a, b, w, n):
    """entre dois ciclos (as fases ja batem)"""
    (qa, ha, da), (qb, hb, db) = a, b; qa, qb, ha, hb = _em(qa, n), _em(qb, n), _em(ha, n), _em(hb, n); qb = qb * np.where((qa * qb).sum(-1, keepdims=True) < 0, -1.0, 1.0)
    return qa * (1 - w) + qb * w, ha * (1 - w) + hb * w, da * (1 - w) + db * w


def corpo(rg, q, h, sobe=0.0):
    """-> quadros (n, 65, 4, 4)"""
    import clipc
    S = clipc.matrizes(q, rg.J[1] + [0, sobe, 0] + h * (rg.len['thl'] + rg.len['cal']), rg.J)
    for s in S:
        _dedos(rg, s)
    return S


def _dedos(rg, s, lado='lr', rel=None):
    rel = rg.rel if rel is None else rel
    for l, h, q, f in (('l', 10, slice(0, 15), rg.leaf[:5]), ('r', 34, slice(15, 30), rg.leaf[5:])):
        if l in lado:
            s[R.FING[q]] = s[h] @ rel[q]; s[f] = s[h]


def abre(rg, S, k, desce=0.0):
    """passada k vezes a da biblioteca: cada pe vai k vezes mais longe para a frente e para tras, na mesma altura e com o mesmo giro; o joelho dobra para
    onde dobrava. desce (m): o quadril baixa um pouco, para a perna alcancar"""
    S = S.copy(); ix, J = rg.ix, rg.J; S[:, 1:, 1, 3] -= desce
    for l in 'lr':
        th, ca, fo, ba = (o + '_' + l for o in ('thigh', 'calf', 'foot', 'ball')); L1, L2 = rg.len['th' + l], rg.len['ca' + l]
        A = np.array([rg.jp(s, fo) for s in S]); z = A[:, 2].mean() * 0.5 + (A[:, 2].max() + A[:, 2].min()) * 0.25      # em volta do meio da passada
        for s, a in zip(S, A):
            h, K, Rf, Rb = rg.jp(s, th), rg.jp(s, ca), s[ix[fo], :3, :3].copy(), s[ix[ba], :3, :3].copy(); v0 = R.unit(a - h); jo = K - h - v0 * np.dot(K - h, v0)
            d = np.array([a[0], a[1] + desce, z + (a[2] - z) * k]) - h; D = np.linalg.norm(d); u = d / D; q = D / (L1 + L2)
            if q > 0.975:                                        # quase esticada, a perna para aos poucos em vez de travar
                D = (L1 + L2) * (0.975 + 0.022 * (1 - np.exp(-(q - 0.975) / 0.022)))
            x = (L1 * L1 - L2 * L2 + D * D) / (2 * D); N = h + u * x + R.unit(jo - u * np.dot(jo, u), R.Z) * np.sqrt(max(L1 * L1 - x * x, 1e-9)); P = h + u * D
            rg._set(s, ca, R.between(a - K, P - N) @ s[ix[ca], :3, :3], N); rg._set(s, th, R.between(K - h, N - h) @ s[ix[th], :3, :3], h)
            rg._set(s, fo, Rf, P); rg._set(s, ba, Rb, rg.jp2(s, fo, J[ix[ba]])); s[ix['ball_leaf_' + l]] = s[ix[ba]]
    return S


# ------------------------------------------------------------------ andar, trotar, correr e disparar
# mistura: quanto da corrida entra na caminhada; sobe (m): com a perna de uma e o quadril da outra, a sola afundava no chao; dur: no compasso da corrida,
# senao o trote pareceria camera lenta; abre: ver a funcao (o heroi anda mais depressa do que a caminhada da biblioteca; no trote, a passada encurta
# o que o compasso ganhou)
PASSO = dict(WALK=dict(de='anda', sobe=0.007, abre=(1.14, 0.012)), TROTE=dict(mistura=0.50, n=28, sobe=0.030, dur=0.933, abre=(0.82, 0.0)),
             BANDIDO=dict(mistura=0.65, n=28, sobe=0.026, dur=0.933, abre=(0.87, 0.0)), RUN=dict(de='corre'), SPRINT=dict(de='dispara'))


def passo(vaga):
    """-> quadros (copia), segundos por ciclo"""
    if ('p', vaga) not in _r:
        j = PASSO[vaga]; q, h, dur = mistura(le('anda'), le('corre'), j['mistura'], j['n']) if 'mistura' in j else le(j['de']); S = corpo(reto(), q, h, j.get('sobe', 0.0))
        _r['p', vaga] = abre(reto(), S, *j['abre']) if 'abre' in j else S, j.get('dur', dur)
    return _r['p', vaga][0].copy(), _r['p', vaga][1]


# ------------------------------------------------------------------ bracos levando alguma coisa
# pos: pulso medio em relacao ao ombro (x para fora, y, z); vai: quanto do vaivem gravado fica; cot: para onde aponta o cotovelo; lam: (graus para fora,
# graus para cima) da arma ou do braco de cima do arco; mexe: quanto ela balanca com o braco; dobra: ate onde o pulso entorta; face: para onde olha o escudo;
# segue: quanto a mao acompanha o giro do peito (a corrida da biblioteca gira 50 graus para cada lado, e a ponta da espada iria junto)
ARMA = dict(WALK=dict(pos=(0.09, -0.455, 0.055), vai=(0.5, 0.5, 0.45), cot=(0.35, -0.1, -1), lam=(10, -38), mexe=(2, 7), dobra=54),
            TROTE=dict(pos=(0.07, -0.275, 0.165), vai=(0.5, 0.55, 0.55), cot=(0.45, -0.35, -0.9), lam=(12, 52), mexe=(3, 8), segue=0.65),
            RUN=dict(pos=(0.07, -0.26, 0.16), vai=(0.5, 0.55, 0.50), cot=(0.45, -0.35, -0.9), lam=(12, 52), mexe=(3, 8), segue=0.55),
            SPRINT=dict(pos=(0.075, -0.27, 0.15), vai=(0.5, 0.55, 0.50), cot=(0.45, -0.3, -0.9), lam=(12, 46), mexe=(3, 8), segue=0.55))
ESCUDO = dict(WALK=dict(pos=(0.10, -0.37, 0.13), vai=(0.4, 0.4, 0.30), cot=(0.9, -0.4, -0.6), face=(0.92, 0.0, 0.38)),
              TROTE=dict(pos=(0.07, -0.25, 0.19), vai=(0.35, 0.4, 0.38), cot=(0.95, -0.45, -0.5), face=(0.85, 0.05, 0.52), segue=0.60),
              RUN=dict(pos=(0.07, -0.25, 0.19), vai=(0.35, 0.4, 0.35), cot=(0.95, -0.45, -0.5), face=(0.85, 0.05, 0.52), segue=0.45),
              SPRINT=dict(pos=(0.075, -0.255, 0.17), vai=(0.35, 0.4, 0.35), cot=(0.95, -0.45, -0.5), face=(0.88, 0.03, 0.46), segue=0.45))
ARCO = dict(WALK=dict(pos=(0.105, -0.455, 0.065), vai=(0.5, 0.5, 0.50), cot=(0.35, -0.1, -1), lam=(8, 14), mexe=(1, 6)),
            TROTE=dict(pos=(0.10, -0.33, 0.165), vai=(0.5, 0.55, 0.55), cot=(0.45, -0.35, -0.9), lam=(12, 30), mexe=(2, 8), segue=0.65),
            RUN=dict(pos=(0.10, -0.32, 0.16), vai=(0.5, 0.55, 0.50), cot=(0.45, -0.35, -0.9), lam=(12, 32), mexe=(2, 9), segue=0.55),
            SPRINT=dict(pos=(0.105, -0.33, 0.14), vai=(0.5, 0.55, 0.50), cot=(0.45, -0.3, -0.9), lam=(12, 28), mexe=(2, 10), segue=0.55))

ADAGA = dict(BANDIDO=dict(pos=(0.115, -0.315, 0.125), vai=(0.55, 0.75, 0.80), cot=(0.5, -0.35, -0.9), lam=(10, 6), mexe=(4, 10), segue=0.65))      # uma em cada mao, com a ponta para a frente
CALMA = dict(WALK=0.85, TROTE=0.70, RUN=0.60, SPRINT=0.60, BANDIDO=0.75)      # com peso na mao o tronco torce menos


def calma(rg, S, k):
    """o peito gira k vezes o original em relacao ao quadril; a cabeca compensa metade"""
    S = S.copy(); y = lambda s, b: np.arctan2(s[b, 0, 2], s[b, 2, 2])
    for s in S:
        a = np.degrees(y(s, 4) - y(s, 1)) * (k - 1)
        for b, w in (('spine_01', 1 / 3), ('spine_02', 1 / 3), ('spine_03', 1 / 3), ('neck_01', -0.5), ('Head', -0.5)):
            rg._rot(s, b, R.ry(a * w), rg.jp(s, b))
    return S


def leva(rg, S, l, pos, vai, cot, lam=None, mexe=(0, 0), dobra=40.0, face=None, rel=None, segue=0.8):
    """o braco l (l ou r) leva uma arma ou o arco (lam) ou o escudo, preso no antebraco (face)"""
    ix = rg.ix; sg = 1.0 if l == 'l' else -1.0; cl, up, lo, ha = (o + '_' + l for o in ('clavicle', 'upperarm', 'lowerarm', 'hand')); L = lambda v: np.array(v, float) * [sg, 1, 1]; S = S.copy()
    yaw = np.degrees([np.arctan2(s[4, 0, 2], s[4, 2, 2]) for s in S]); W = np.array([R.ry(-y) @ (rg.jp(s, ha) - rg.jp(s, up)) for s, y in zip(S, yaw)]); d = W - W.mean(0); fz = d[:, 2] / max(np.abs(d[:, 2]).max(), 1e-6)
    for i, s in enumerate(S):
        Rc, Y = s[4, :3, :3], R.ry(yaw[i] * segue); rg._set(s, cl, Rc, rg.jp2(s, 'spine_03', rg.J[ix[cl]])); rg._set(s, up, Rc, rg.jp2(s, cl, rg.J[ix[up]]))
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
    import build_combat as bc
    rg = reto(); S, dur = passo(vaga)
    if como is None:
        return S, dur
    S = calma(rg, S, CALMA[vaga])
    if como in ('arma', 'escudo'):
        S = leva(rg, S, 'r', **ARMA[vaga])
        if como == 'escudo':
            S = leva(rg, S, 'l', **ESCUDO[vaga])
    elif como == 'adagas':
        rel = bc.rig_de('t').rel
        for l in 'lr':
            S = leva(rg, S, l, rel=rel, **ADAGA[vaga])
    elif como == 'arco':
        rel = bc.rig_de('a').rel; S = leva(rg, S, 'l', rel=rel, **ARCO[vaga])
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


if __name__ == '__main__':                                      # em que fase cada pe pisa e sai, e em que velocidade (m/s) ele nao patina
    rg = reto()
    for vaga in PASSO:
        S, dur = passo(vaga); n = len(S); t = np.array([rg.jp(s, 'ball_l') for s in S]); a = np.array([min(rg.jp2(s, 'foot_l', rg.J[rg.ix['foot_l']] * [1, 0, 1] - [0, 0, 0.05])[1], rg.jp2(s, 'ball_l', rg.J[rg.ix['ball_l']] * [1, 0, 1])[1]) for s in S])
        vz = -(np.roll(t[:, 2], -1) - np.roll(t[:, 2], 1)) / (2 * dur / n); c = np.nonzero(a < a.min() + 0.030)[0]; c = c[np.abs((c / n - MEIO + 0.5) % 1 - 0.5) < 0.33]
        print('%-8s ciclo %.3f s, pe esquerdo no chao de %.3f a %.3f (o mais baixo %+.1f cm), %.2f m/s' % (vaga, dur, c[0] / n, c[-1] / n, a.min() * 100, np.median(vz[c])))
