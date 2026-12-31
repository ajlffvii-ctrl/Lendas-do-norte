"""Mede como gente de verdade anda e corre, para tools/gente.py. So precisa rodar de novo para trocar as gravacoes.

As gravacoes sao do banco de captura de movimento da Carnegie Mellon (mocap.cs.cmu.edu), que nao poe restricao de uso, na conversao para BVH de
Bruce Hahne (cgspeed.com). Baixe os arquivos (por exemplo de github.com/una-dinosauria/cmu-mocap) e rode:

    python3 tools/mede_passos.py <pasta data>       ->  tools/passos_gente.npz

Cada passo (de um pe pisando ate o outro pisar) vira uma metade do ciclo; as de pe direito sao espelhadas. A media de muitas metades tira o jeito
de cada pessoa e o tremido da gravacao, e o ciclo inteiro e a metade seguida do espelho dela: simetrico e sem emenda."""
import os
import sys

import numpy as np

METRO = 0.056444                                                # unidade da conversao de Hahne (polegada / 0,45) em metros
OSSOS = ['Hips', 'LowerBack', 'Spine', 'Spine1', 'Neck', 'Head', 'LeftArm', 'LeftForeArm', 'LeftHand', 'RightArm', 'RightForeArm', 'RightHand',
         'LeftUpLeg', 'LeftLeg', 'LeftFoot', 'RightUpLeg', 'RightLeg', 'RightFoot']
TROCA = [OSSOS.index(o.replace('Left', '#').replace('Right', 'Left').replace('#', 'Right')) for o in OSSOS]
ESP = np.diag([-1.0, 1, 1])
# quem anda e quem corre: (arquivos, velocidade minima do passo para valer)
GRAVA = dict(anda=(['35_%02d' % k for k in list(range(1, 17)) + list(range(28, 35))], 0.9),
             trota=(['35_%02d' % k for k in range(17, 27)], 2.5),
             corre=(['16_45', '16_46'], 3.5),
             dispara=(['127_07', '127_08'], 3.5))


def le(arq):
    """BVH -> nomes, posicoes (n, ossos, 3) e giros globais (n, ossos, 3, 3), segundos por quadro. O quadro 0 e a pose em T"""
    h, m = open(arq).read().split('MOTION')
    nomes, pai, off, can, pilha, k = [], [], [], [], [], -1
    for l in h.split('\n'):
        w = l.split()
        if not w:
            continue
        if w[0] in ('ROOT', 'JOINT', 'End'):
            nomes.append(w[1] if w[0] != 'End' else nomes[pilha[-1]] + '_fim'); pai.append(pilha[-1] if pilha else -1); off.append(None); can.append([]); k = len(nomes) - 1
        elif w[0] == '{':
            pilha.append(k)
        elif w[0] == '}':
            pilha.pop()
        elif w[0] == 'OFFSET':
            off[k] = [float(x) for x in w[1:4]]
        elif w[0] == 'CHANNELS':
            can[k] = w[2:]
    L = m.strip().split('\n'); n = int(L[0].split()[1]); dt = float(L[1].split()[2]); V = np.array([[float(x) for x in l.split()] for l in L[2:2 + n]])
    P, G, c = np.zeros((n, len(nomes), 3)), np.zeros((n, len(nomes), 3, 3)), 0
    for i, (p, ch) in enumerate(zip(pai, can)):
        T, R = np.tile(np.array(off[i], float), (n, 1)), np.tile(np.eye(3), (n, 1, 1))
        for e in ch:
            v = V[:, c]; c += 1; x = 'XYZ'.index(e[0])
            if e.endswith('position'):
                T[:, x] = v
            else:
                a = np.radians(v); E = np.tile(np.eye(3), (n, 1, 1)); j, k = (x + 1) % 3, (x + 2) % 3
                E[:, j, j] = E[:, k, k] = np.cos(a); E[:, j, k] = -np.sin(a); E[:, k, j] = np.sin(a); R = R @ E
        P[:, i], G[:, i] = (T, R) if p < 0 else (P[:, p] + np.einsum('nij,nj->ni', G[:, p], T), G[:, p] @ R)
    return nomes, P * METRO, G, dt


def quat(R):
    """matrizes (..., 3, 3) -> quaternios (w, x, y, z)"""
    m = R.reshape(-1, 3, 3); t = np.trace(m, axis1=1, axis2=2); K = np.zeros((len(m), 4, 4)); K[:, 0, 0] = t
    for i, (a, b) in enumerate(((2, 1), (0, 2), (1, 0))):
        K[:, 0, i + 1] = K[:, i + 1, 0] = m[:, a, b] - m[:, b, a]
    K[:, 1:, 1:] = m + m.transpose(0, 2, 1) - t[:, None, None] * np.eye(3); q = np.linalg.eigh(K)[1][:, :, -1]
    return (q * np.where(q[:, :1] < 0, -1, 1)).reshape(R.shape[:-2] + (4,))


def mat(q):
    q = np.asarray(q, float); q = q / np.linalg.norm(q, axis=-1, keepdims=True); w, x, y, z = np.moveaxis(q, -1, 0)
    return np.stack([1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y), 2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x),
                     2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)], -1).reshape(q.shape[:-1] + (3, 3))


def liso(x, w):
    k = np.hanning(2 * w + 3)[1:-1]; k /= k.sum()
    return np.apply_along_axis(lambda v: np.convolve(np.pad(v, (w, w), 'reflect', reflect_type='odd'), k, 'valid'), 0, x)


def pisadas(P, N, dt, lado):
    """quadros em que o pe para em relacao ao chao, na frente do quadril"""
    h, f = P[:, N.index('Hips')], P[:, N.index(lado + 'Foot')]; v = np.gradient(liso(h, 6), dt, axis=0)[:, [0, 2]]; vq = np.linalg.norm(v, axis=1); d = v / np.maximum(vq, 1e-6)[:, None]
    fr = ((f - h)[:, [0, 2]] * d).sum(1); vf = (np.gradient(liso(f, 2), dt, axis=0)[:, [0, 2]] * d).sum(1); r = []
    for i in range(3, len(P) - 3):
        if vf[i - 1] > 0.35 * vq[i - 1] and vf[i] <= 0.35 * vq[i] and fr[i] > 0.05 and (not r or (i - r[-1]) * dt > 0.3):
            r.append(i)
    return r


def metades(arq, vmin, M):
    """passos de uma gravacao, virados para andar em +z e com o pe esquerdo pisando primeiro -> (giros em relacao a pose em T, quadril, v, s)"""
    N, P, G, dt = le(arq); ix = [N.index(o) for o in OSSOS]; R = np.einsum('nkij,klj->nkil', G[1:, ix], G[0, ix]); P = P[1:]; h = P[:, N.index('Hips')]
    perna = np.linalg.norm(P[0, ix[12]] - P[0, ix[13]]) + np.linalg.norm(P[0, ix[13]] - P[0, ix[14]])
    L = sorted([(a, 'Left') for a in pisadas(P, N, dt, 'Left')] + [(a, 'Right') for a in pisadas(P, N, dt, 'Right')]); out = []
    for (a, s), (b, z) in zip(L, L[1:]):
        if s == z or not 0.2 < (b - a) * dt < 0.85:
            continue
        k = (b - a) // 2; d = h[min(len(P) - 1, b + k)] - h[max(0, a - k)]; an = -np.arctan2(d[0], d[2]); c, e = np.cos(an), np.sin(an); Y = np.array([[c, 0, e], [0, 1, 0], [-e, 0, c]])
        v = np.hypot(*(h[b] - h[a])[[0, 2]]) / ((b - a) * dt)
        if v < vmin:
            continue
        H = (h[a:b + 1] - [h[a, 0], 0, h[a, 2]]) @ Y.T; Q = Y @ R[a:b + 1]
        if s == 'Right':
            H = H @ ESP; Q = (ESP @ Q @ ESP)[:, TROCA]
        q = quat(Q)
        for n in range(1, len(q)):
            q[n] *= np.where((q[n] * q[n - 1]).sum(-1, keepdims=True) < 0, -1, 1)
        u = np.linspace(0, 1, M + 1) * (b - a); i = np.clip(u.astype(int), 0, b - a - 1); w = u - i
        H = H[i] * (1 - w)[:, None] + H[i + 1] * w[:, None]; q = q[i] * (1 - w)[:, None, None] + q[i + 1] * w[:, None, None]
        H[:, 0] -= H[:, 0].mean(); H[:, 2] -= np.linspace(H[0, 2], H[-1, 2], M + 1)      # sem o avanco
        out.append((q / np.linalg.norm(q, axis=-1, keepdims=True), H, v, (b - a) * dt, perna))
    return out


def ciclo(L):
    """media das metades, com o fim igual ao espelho do comeco -> giros (M, ossos, 4) e quadril (M, 3) da primeira metade"""
    q = np.array([l[0] for l in L]); s = np.sign((q * q[:1]).sum(-1, keepdims=True)); s[s == 0] = 1; q = (q * s).mean(0); q /= np.linalg.norm(q, axis=-1, keepdims=True); H = np.mean([l[1] for l in L], 0)
    M = len(q) - 1; esp = lambda x: quat(ESP @ mat(x) @ ESP)[TROCA]; u = np.linspace(0, 1, M + 1); u = u * u * (3 - 2 * u)
    b = esp(q[-1]); a0 = q[0] + b * np.where((q[0] * b).sum(-1, keepdims=True) < 0, -1, 1); a0 /= np.linalg.norm(a0, axis=-1, keepdims=True); a1 = esp(a0)
    c0, c1 = quat(mat(a0) @ mat(q[0]).transpose(0, 2, 1)), quat(mat(a1) @ mat(q[-1]).transpose(0, 2, 1)); out = np.array([quat(mat((1 - u[n]) * c0 + u[n] * c1) @ mat(q[n])) for n in range(M + 1)])
    h0 = (H[0] + H[-1] @ ESP) / 2; H = H + np.outer(1 - u, h0 - H[0]) + np.outer(u, h0 @ ESP - H[-1])
    return out[:-1], H[:-1]


if __name__ == '__main__':
    D, M, Z = sys.argv[1], 60, {}
    for nome, (arqs, vmin) in GRAVA.items():
        L = [l for a in arqs for l in metades(os.path.join(D, '%03d' % int(a.split('_')[0]), a + '.bvh'), vmin, M)]; q, H = ciclo(L); v, s, perna = (float(np.mean([l[k] for l in L])) for k in (2, 3, 4))
        Z[nome + '_q'] = np.round(q * 32767).astype(np.int16); Z[nome + '_h'] = np.round(H * 1e5).astype(np.int32); Z[nome + '_i'] = np.array([v, 2 * s, perna, len(L)], np.float32)
        print('%-8s %3d passos  %.2f m/s  ciclo %.3f s  perna %.3f m' % (nome, len(L), v, 2 * s, perna))
    np.savez_compressed(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'passos_gente.npz'), **Z)
