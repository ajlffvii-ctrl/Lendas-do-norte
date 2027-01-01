"""Tira da Universal Animation Library de Quaternius (CC0) as animacoes de andar e correr, para tools/passos.py. So precisa rodar de novo para trocar
os clipes:

    python3 tools/tira_passos.py <UAL1_Standard.glb>       ->  tools/passos_ual.npz

Guarda todos os quadros do original (30 por segundo): o giro dos 22 ossos do corpo em relacao a pose de ligacao e o caminho do quadril em pernas (a
altura da coxa mais a da canela), porque o corpo do jogo tem outro tamanho."""
import os
import sys

import numpy as np

import clipc
import gltf

CLIPES = dict(anda='Walk_Loop', corre='Jog_Fwd_Loop', dispara='Sprint_Loop')


def pernas(nomes, J):
    i = [nomes.index(b) for b in ('thigh_l', 'calf_l', 'foot_l')]
    return np.linalg.norm(J[i[0]] - J[i[1]]) + np.linalg.norm(J[i[1]] - J[i[2]])


def tira(arq):
    g = gltf.GLTF(arq); an = g.animations(); sk = g.j['skins'][0]; jo = sk['joints']; ibm = g.acc(sk['inverseBindMatrices']).reshape(-1, 4, 4).transpose(0, 2, 1)
    J = np.array([np.linalg.inv(m)[:3, 3] for m in ibm]); nomes = [g.nodes[j]['name'] for j in jo]; out = {}
    assert nomes == clipc.juntas('m')[0], 'o esqueleto da biblioteca mudou'
    for nome, clipe in CLIPES.items():
        dur, ch = an[clipe]; n = int(round(dur * 30)); S = np.zeros((n, 65, 4, 4))
        for i in range(n):
            loc = {}
            for nd in range(len(g.nodes)):
                v = dict(zip(('translation', 'rotation', 'scale'), g.rest_trs(nd)))
                for c, x in ch.get(nd, {}).items():
                    v[c] = gltf.sample_channel(*x, i * dur / n, c)
                loc[nd] = tuple(np.asarray(v[c], float) for c in ('translation', 'rotation', 'scale'))
            G = g.globals(loc); S[i] = [G[j] @ m for j, m in zip(jo, ibm)]
        q = clipc.quat(S[:, clipc.CORE, :3, :3]); h = np.einsum('nij,j->ni', S[:, 1, :3, :3], J[1]) + S[:, 1, :3, 3] - J[1]
        for i in range(1, n):                                    # mesmo sinal de um quadro para o outro
            q[i] *= np.where((q[i] * q[i - 1]).sum(1, keepdims=True) < 0, -1.0, 1.0)
        out[nome + '_q'] = np.round(q * 32767).astype(np.int16); out[nome + '_h'] = np.round(h / pernas(nomes, J) * 1e4).astype(np.int16); out[nome + '_d'] = np.float32(dur)
        print('%-8s %-13s %2d quadros, %.3f s' % (nome, clipe, n, dur))
    return out


if __name__ == '__main__':
    d = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'passos_ual.npz'); np.savez_compressed(d, **tira(sys.argv[1])); print('%.0f KB' % (os.path.getsize(d) / 1024))
