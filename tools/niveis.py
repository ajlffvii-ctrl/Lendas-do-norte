"""Tira triangulos de uma malha com pele na ordem que menos muda a aparencia em varias poses (conta em niveis.c)."""
import ctypes
import os
import subprocess

import numpy as np

AM = np.array([(4, 1, 1), (1, 4, 1), (1, 1, 4), (2, 2, 2)]) / 6.0            # onde ficam os pontos medidos em cada triangulo
_L = None


def lib():
    global _L
    if _L is None:
        so, c = "/tmp/niveis_ldn.so", os.path.join(os.path.dirname(os.path.abspath(__file__)), "niveis.c")
        if not os.path.exists(so) or os.path.getmtime(so) < os.path.getmtime(c):
            subprocess.run(["gcc", "-O3", "-march=native", "-ffast-math", "-shared", "-fPIC", "-o", so, c, "-lm"], check=True)
        _L = ctypes.CDLL(so); f, i, b = [np.ctypeslib.ndpointer(t, flags="C") for t in (np.float32, np.int32, np.uint8)]; n = ctypes.c_int
        _L.niveis.argtypes = [n, n, f, n, i, i, i, f, n, f, f, i, f, f, b, n, b]
    return _L


def componentes(n, a, b):
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    return connected_components(coo_matrix((np.ones(len(a)), (a, b)), shape=(n, n)), directed=False)[1]


def junta(Ps, V, T, cl, uvm, alvo, vale, lam, trava=None):
    """Ps: posicoes dos pontos soldados em cada pose; V, T: ponto soldado e vertice (com UV) em cada canto; cl: peca de cada triangulo; uvm: UV em
    metros por vertice; vale (triangulos, 4): importancia; lam: peso da textura por peca; trava: pontos que nao somem -> (T novo, quem ficou)"""
    nb = len(AM); P0 = np.ascontiguousarray(np.stack(Ps), np.float32); uvm = np.ascontiguousarray(uvm, np.float32)
    WP = np.stack([np.einsum("sk,tkc->tsc", AM, P[V]).reshape(-1, 3) for P in Ps]).astype(np.float32); WU = np.einsum("sk,tkc->tsc", AM, uvm[T]).reshape(-1, 2).astype(np.float32); wf = np.repeat(np.arange(len(T)), nb).astype(np.int32)
    ar = np.linalg.norm(np.cross(Ps[0][V[:, 1]] - Ps[0][V[:, 0]], Ps[0][V[:, 2]] - Ps[0][V[:, 0]]), axis=1) / 2; ww = (np.repeat(ar / nb, nb) * 1e4 * vale.ravel()).astype(np.float32)
    fv, fg = V.astype(np.int32).copy(), T.astype(np.int32).copy(); vivo = np.zeros(len(T), np.uint8); lk = np.zeros(P0.shape[1], np.uint8) if trava is None else np.ascontiguousarray(trava, np.uint8)
    lib().niveis(P0.shape[1], len(Ps), P0, len(T), fv, fg, np.ascontiguousarray(cl, np.int32), uvm, WP.shape[1], WP, WU, wf, ww, np.ascontiguousarray(lam, np.float32), lk, int(alvo), vivo)
    k = vivo > 0; return fg[k].astype(int), k
