"""Poses de mao feitas para o jogo: giros dos 30 ossos dos dedos em relacao a mao (na ordem de clipc.FING), a partir de quanto cada junta
dobra. Usado por tools/build_combat.py nos clipes do arco.

Na pose de ligacao os dedos da mao esquerda apontam para +x (os da direita para -x), a palma olha para -y e o polegar fica em +z."""
import numpy as np

import rig

ORDEM = ('ind', 'med', 'min', 'ane', 'pol')          # como em clipc.FING
FING = rig.FING
Z = np.array([0.0, 0, 1])


def mao(J, lado, dedos, polegar):
    """dedos: {ind, med, ane, min: (base, meio, ponta, abre)} em graus; polegar: tres direcoes (mao esquerda) dos ossos dele, ou None.
    -> (15, 3, 3) giros em relacao a mao"""
    s = 1.0 if lado == 'l' else -1.0; F = FING[:15] if lado == 'l' else FING[15:]
    H = np.zeros((15, 3, 3))
    for k, n in enumerate(ORDEM):
        if n == 'pol':
            folha = F[14] + 1
            for i in range(3):
                b = F[12 + i]; p = F[13 + i] if i < 2 else folha
                H[12 + i] = np.eye(3) if polegar is None else rig.between(J[p] - J[b], np.array(polegar[i], float) * [s, 1, 1])
            continue
        a = dedos[n]; soma = 0.0
        for i in range(3):
            soma += a[i]
            H[3 * k + i] = rig.ry(-s * a[3]) @ rig.rz(-s * soma)
    return H


def rel(J, HL, HR):
    """giros das duas maos -> matrizes (30, 4, 4) dos dedos em relacao a mao, para o boneco (rig.Rig, dedos=)"""
    M = np.tile(np.eye(4), (30, 1, 1)); H = np.concatenate([HL, HR]); P = np.zeros((30, 3))
    for i, b in enumerate(FING):
        P[i] = J[b] if i % 3 == 0 else P[i - 1] + H[i - 1] @ (J[b] - J[FING[i - 1]])
        M[i, :3, :3] = H[i]; M[i, :3, 3] = P[i] - H[i] @ J[b]
    return M


# mao esquerda fechada no punho do arco (raio de 19 mm, no lugar de PUNHO em build_arco.py): cada dedo da a volta nele sem entrar na madeira,
# e o polegar passa por cima da ponta dos outros
ARCO = (dict(ind=(80, 37, 57, -2), med=(79, 43, 64, 0), ane=(69, 46, 62, 1), min=(44, 56, 50, 4)), ((0.50, -0.80, 0.33), (0.90, -0.42, 0.05), (0.98, 0.02, -0.08)))
# mao direita solta, os dedos meio dobrados
SOLTA = (dict(ind=(18, 26, 12, -4), med=(26, 32, 15, 0), ane=(32, 36, 17, 3), min=(36, 38, 18, 8)), ((0.90, -0.42, 0.10), (0.92, -0.36, 0.14), (0.97, -0.24, 0.05)))
# mao direita fechada, encostada na cintura
PUNHO = (dict(ind=(66, 88, 48, 0), med=(70, 90, 50, 0), ane=(74, 90, 50, 0), min=(78, 88, 48, 0)), ((0.72, -0.62, 0.30), (0.86, -0.50, -0.10), (0.80, 0.20, -0.56)))
# mao direita na corda: tres dedos dobrados em gancho, o minimo solto
CORDA = (dict(ind=(22, 62, 40, -3), med=(24, 66, 42, 0), ane=(28, 66, 42, 2), min=(40, 58, 34, 6)), ((0.86, -0.46, 0.18), (0.90, -0.40, 0.10), (0.96, -0.26, 0.0)))
# mao aberta, chegando para pegar o arco; e a mao que acabou de soltar a corda
ABERTA = (dict(ind=(10, 14, 8, -5), med=(12, 16, 9, 0), ane=(14, 18, 10, 4), min=(16, 20, 10, 9)), ((0.84, -0.48, 0.26), (0.88, -0.40, 0.24), (0.94, -0.28, 0.18)))
SOLTOU = (dict(ind=(2, 16, 10, -5), med=(4, 18, 11, 0), ane=(8, 20, 12, 4), min=(12, 22, 12, 9)), ((0.84, -0.46, 0.28), (0.90, -0.36, 0.26), (0.95, -0.26, 0.16)))
# meio do punho do arco em relacao ao pulso esquerdo, na pose de ligacao: encostado na palma, onde os dedos de ARCO fecham. [homem, mulher]
PEGADA = dict(m=(0.092, -0.0385, 0.012), f=(0.066, -0.036, 0.012))
# onde a corda passa na mao direita em gancho (relativo ao pulso, na pose de ligacao): na dobra do meio dos dedos. [homem, mulher]
GANCHO = dict(m=(-0.149, -0.031, 0.010), f=(-0.121, -0.027, 0.004))


def no_tempo(J, chaves, T):
    """chaves [(t, pose esquerda, pose direita)] (nomes daqui) -> giros dos dedos (len(T), 30, 4) em cada instante"""
    import clipc
    Q = np.array([clipc.quat(np.concatenate([mao(J, 'l', *globals()[a]), mao(J, 'r', *globals()[b])])) for _, a, b in chaves]); tk = np.array([c[0] for c in chaves], float)
    for i in range(1, len(Q)):
        Q[i] *= np.where((Q[i] * Q[i - 1]).sum(-1, keepdims=True) < 0, -1.0, 1.0)
    o = np.zeros((len(T), 30, 4))
    for i, t in enumerate(T):
        k = int(np.clip(np.searchsorted(tk, t, side='right') - 1, 0, max(len(tk) - 2, 0)))
        if len(tk) == 1:
            o[i] = Q[0]; continue
        u = np.clip((t - tk[k]) / (tk[k + 1] - tk[k]), 0, 1); u = u * u * (3 - 2 * u); q = Q[k] * (1 - u) + Q[k + 1] * u; o[i] = q / np.linalg.norm(q, axis=1, keepdims=True)
    return o
