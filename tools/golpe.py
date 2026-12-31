"""Movimento de combate: controles do boneco (tools/rig.py) ao longo do tempo -> quadros. Usado por tools/build_combat.py.

Mov(nome, dur, chaves, passos=..., ini=(outro, t)):
  chaves  [(t, dict(controle=valor))]: cada controle tem as suas; antes da primeira vale o comeco, no fim volta ao repouso
  passos  [(pe, t0, t1, (x, z, yaw), altura)]: o pe sai do chao em t0 e pisa em t1, no espaco do mundo (o corpo anda com root)
  pes     {pe: [(t, (x, z, alto, yaw, calcanhar))]}: chaves do pe no lugar de passos
  ini     de onde parte: o repouso, ou o ponto em que outro golpe emenda neste (a sequencia fica continua)
O quadril puxa o peito, que puxa a mao, que puxa a lamina (LEAD); o fio da lamina se alinha com o movimento (giro do pulso)."""
import numpy as np

import rig as R

FPS = 120.0
LEAD = dict(pelv=0.026, hip=0.018, chest=0.012, look=0.02, rh=0.0, rp=0.0, bl=-0.012, lh=-0.006, lp=0.0, root=0.0)
DIM = dict(root=2, hip=3, pelv=3, chest=3, look=3, rh=3, lh=3, rp=3, lp=3, bl=2, ew=1, lf=4, lb=3, lx=1, rx=1, duas=1)


def pchip(t, y, x, d0=None, d1=None):
    """curva suave que passa pelas chaves sem passar do ponto (Fritsch-Carlson), parada nas pontas"""
    t = np.asarray(t, float); y = np.asarray(y, float).reshape(len(t), -1); x = np.asarray(x, float)
    if len(t) == 1:
        return np.repeat(y, len(x), 0)
    h = np.diff(t)[:, None]; m = np.diff(y, axis=0) / h
    d = np.zeros_like(y)
    if len(t) > 2:
        w1 = 2 * h[1:] + h[:-1]; w2 = h[1:] + 2 * h[:-1]
        ok = m[1:] * m[:-1] > 0
        with np.errstate(divide='ignore', invalid='ignore'):
            v = (w1 + w2) / (w1 / m[:-1] + w2 / m[1:])
        d[1:-1] = np.where(ok, v, 0.0)
    if d0 is not None:
        d[0] = d0
    if d1 is not None:
        d[-1] = d1
    k = np.clip(np.searchsorted(t, x, side='right') - 1, 0, len(t) - 2)
    hk = h[k]; s = np.clip((x[:, None] - t[k][:, None]) / hk, 0, 1)
    s2, s3 = s * s, s * s * s
    return (2 * s3 - 3 * s2 + 1) * y[k] + (s3 - 2 * s2 + s) * hk * d[k] + (-2 * s3 + 3 * s2) * y[k + 1] + (s3 - s2) * hk * d[k + 1]


def _ciclo(t, y, x):
    """curva fechada (a ultima chave = a primeira)"""
    from scipy.interpolate import CubicSpline
    y = np.asarray(y, float).reshape(len(t), -1).copy()
    if len(t) < 3:
        return np.repeat(y[:1], len(x), 0)
    y[-1] = y[0]
    return CubicSpline(t, y, bc_type='periodic')(np.asarray(x, float) % t[-1])


def ease(u):
    u = np.clip(u, 0, 1)
    return u * u * u * (u * (u * 6 - 15) + 10)


class Mov:
    def __init__(self, nome, dur, chaves, passos=(), giros=(), calc=(), ini=None, fim=True, loop=False, ew=None, fio=0, roll=(), lead=None,
                 base=None, alt=False, corpo='h', pes=None, **meta):
        """fio: 0 = qualquer um dos dois lados corta (espada), 1 = so o lado dos nos dos dedos (machado), -1 = tanto faz (maca)
        giros [(pe, t0, t1, yaw)]: vira o pe no lugar; calc [(pe, [(t, graus)])]: calcanhar levantado (chaves)"""
        self.nome, self.dur, self.chaves, self.passos, self.giros, self.calc = nome, dur, list(chaves), list(passos), list(giros), list(calc)
        self.ini, self.fim, self.loop, self.fio, self.meta, self.base = ini, fim, loop, fio, meta, base
        self.alt, self.corpo, self.pes = alt, corpo, pes or {}
        self.lead = dict(LEAD, **(lead or {}))
        self.rollk = list(roll)

    # ---- controles no tempo ----
    def controles(self, rg, x):
        """dict controle -> (len(x), dim); pes em coordenadas do mundo"""
        rest = rg.rest
        if self.base:
            rest = {k: np.array(v, float) for k, v in rest.items()}
            for k, v in self.base.items():
                rest[k] = np.array(v, float).reshape(-1) if np.ndim(v) else np.array([v], float)
        st = {k: np.array(v, float) for k, v in rest.items()}
        if self.ini is not None:
            m, t = self.ini
            c = m.controles(rg, np.array([t]))
            for k in st:
                st[k] = c[k][0].copy()
            rt = st['root'].copy()
            for s in 'lr':
                st['f' + s][0] -= rt[0]; st['f' + s][1] -= rt[1]
            st['root'][:] = 0
        if self.alt:                                             # mesma direcao da lamina, contada por cima da cabeca (pitch > 90)
            y, p = st['bl']
            st['bl'] = np.array([y - 180 if y > 0 else y + 180, 180 - p])
        out = {}
        for k in DIM:
            tk, vk = [0.0], [st[k]]
            for t, d in self.chaves:
                if k in d:
                    v = np.array(d[k], float).reshape(-1)
                    if t <= 1e-6:
                        vk[0] = v
                    else:
                        tk.append(t); vk.append(v)
            if self.fim and tk[-1] < self.dur - 1e-6:
                tk.append(self.dur)
                vk.append(vk[-1] if k == 'root' else rest[k] if not (k in ('ew',)) else np.zeros(1))
            xx = np.asarray(x, float)
            ld = self.lead.get(k, 0.0)
            if ld:                                               # adianta/atrasa no meio, exato nas pontas
                e = np.clip(np.minimum(xx, self.dur - xx) / 0.10, 0, 1)
                xx = np.clip(xx + ld * e, 0, self.dur)
            out[k] = pchip(tk, vk, xx) if not self.loop else _ciclo(tk, vk, xx)
        # pes
        x = np.asarray(x, float)
        for s in 'lr':
            f = np.repeat(st['f' + s][None], len(x), 0)
            cur = st['f' + s].copy()
            ev = [(p[1], 'p', p) for p in self.passos if p[0] == s] + [(g[1], 'g', g) for g in self.giros if g[0] == s]
            for t0, tipo, e in sorted(ev, key=lambda q: q[0]):
                t1 = e[2]
                u = np.clip((x - t0) / (t1 - t0), 0, 1); w = ease(u)[:, None]
                if tipo == 'p':
                    alvo = np.array([e[3][0], e[3][1], 0, e[3][2], 0.0])
                    a = np.sin(np.pi * np.clip(u, 0, 1)) ** 0.9 * e[4]
                    lp = np.interp(u, [0, 0.22, 0.55, 0.86, 1.0], [0, 34, 14, -10, 0])
                    d = np.linalg.norm(alvo[:2] - cur[:2])
                    lp = lp * min(1.0, d / 0.35 + 0.25)
                    n = cur + (alvo - cur) * w
                    n[:, 2] = cur[2] * (1 - w[:, 0]) + a
                    n[:, 4] = cur[4] * (1 - np.clip(u * 3, 0, 1)) + lp
                else:
                    alvo = cur.copy(); alvo[3] = e[3]
                    n = cur + (alvo - cur) * w
                f = np.where((x >= t0)[:, None], n, f); cur = alvo
            for p, ks in self.calc:
                if p == s:
                    tk = [0.0] + [q[0] for q in ks]; vk = [st['f' + s][4]] + [q[1] for q in ks]
                    if ks[0][0] <= 1e-6:
                        tk, vk = tk[1:], vk[1:]
                    if tk[-1] < self.dur:
                        tk.append(self.dur); vk.append(0.0)
                    f[:, 4] += pchip(tk, vk, x)[:, 0]
            if s in self.pes:                                     # chaves do pe escritas a mao (chutes, quedas)
                ks = self.pes[s]
                tk = [0.0] + [q[0] for q in ks]; vk = [st['f' + s]] + [q[1] for q in ks]
                f = pchip(tk, np.array([np.r_[v, 0, 0, 0, 0, 0][:5] for v in vk]), x)
            out['f' + s] = f
        return out

    def assa(self, rg, fps=FPS, rel=None):
        """-> tempos, matrizes (n, 65, 4, 4), root (n, 2), info"""
        n = max(2, int(round(self.dur * fps)) + 1)
        T = np.linspace(0, self.dur, n)
        C = self.controles(rg, T)
        if C['duas'].max() > 0.5:
            return self._assa_duas(rg, T, C)
        inf = []
        def cc(i):
            return {k: v[i] for k, v in C.items()}
        for i in range(n):
            d = {}
            rg.pose(cc(i), 0.0, d); inf.append(d)
        rt = C['root']
        W = np.array([d['W'] for d in inf]); B = np.array([d['b'] for d in inf])
        tip = W + B * 0.62; tip[:, 0] += rt[:, 0]; tip[:, 2] += rt[:, 1]
        v = np.gradient(tip, T, axis=0)
        e = v - (v * B).sum(1, keepdims=True) * B
        sp = np.linalg.norm(e, axis=1)
        ew = C['ew'][:, 0] if np.abs(C['ew']).max() > 0 else np.ones(n)
        K = np.array([d['Rh'] @ -R.X for d in inf])
        Q = np.cross(B, K)
        ang = np.arctan2((e * Q).sum(1), (e * K).sum(1))
        w = np.clip(sp / 9.0, 0, 1) ** 2 * ew
        if self.fio < 0:
            w = w * 0
        if self.fio == 0:                                        # espada: o fio mais perto
            ang = (ang + np.pi / 2) % np.pi - np.pi / 2
        ang = np.clip(ang, -np.radians(48), np.radians(48))
        for t0, t1, g in self.rollk:                             # giro escolhido a mao num trecho
            q = (T >= t0) & (T <= t1); ang[q] = np.radians(g); w[q] = 1.0
        A = np.diag(w + 0.02 + 40.0 * (np.minimum(T, self.dur - T) < 0.02))
        D = np.diff(np.eye(n), 2, axis=0)
        A = A + (fps / 120.0) ** 4 * 900.0 * D.T @ D
        rl = np.linalg.solve(A, w * ang)
        S = np.zeros((n, 65, 4, 4)); est = np.zeros(n); tw = np.zeros(n); wr = np.zeros(n)
        for i in range(n):
            d = {}
            S[i] = rg.pose(cc(i), rl[i], d); est[i] = d['est']; tw[i] = np.degrees(d['tw']); wr[i] = d['wr']
        erro = np.degrees(np.abs(rl - ang))
        k = sp > 0.6 * sp.max() if sp.max() > 1 else np.zeros(n, bool)
        info = dict(T=T, C=C, vel=sp, est=est, tw=tw, wr=wr, roll=np.degrees(rl), fio=float(erro[k].mean()) if k.any() else 0.0, W=W, B=B, root=rt)
        return T, S, rt, info


    def _assa_duas(self, rg, T, C):
        """arma nas duas maos (tools/bracos.py): primeiro o tronco e as pernas, depois os dois bracos no movimento inteiro"""
        import bracos
        n = len(T); S = np.zeros((n, 65, 4, 4)); inf = []
        for i in range(n):
            d = {}; S[i] = rg.pose({k: v[i] for k, v in C.items()}, 0.0, d); inf.append(d)
        G = np.array([d['G'] for d in inf]); B = np.array([d['b'] for d in inf]); Y = np.array([d['Ryc'] for d in inf]); rt = C['root']
        fio = None; sp = np.zeros(n)
        if n > 2 and not self.loop:
            tip = G + B * 0.62; tip[:, 0] += rt[:, 0]; tip[:, 2] += rt[:, 1]
            v = np.gradient(tip, T, axis=0); e = v - (v * B).sum(1, keepdims=True) * B; sp = np.linalg.norm(e, axis=1)
            if self.fio >= 0:
                ew = C['ew'][:, 0] if np.abs(C['ew']).max() > 0 else np.ones(n)
                fio = e / np.maximum(sp, 1e-6)[:, None], np.clip(sp / 10.0, 0, 1) ** 2 * ew, self.fio, self.meta.get('afia', 1.0)
        # comeca e termina como os vizinhos: a parada (base) e o golpe de onde este emenda
        ini = fim = None
        if n > 2:
            p = self._parado(rg); fim = p if self.fim or self.loop else None
            ini = p if self.ini is None else self.ini[0].estado(rg, self.ini[1])
        S, G2, est, (qd, qe, tr, D, E) = bracos.duas(rg, S, T, G, B, C['rp'], C['lp'], Y, fio, ini, fim, self.loop, self.meta.get('preso', 1.0))
        S[:, R.FING] = S[:, R.HAND] @ rg.rel; S[:, rg.leaf[:5]] = S[:, 10:11]; S[:, rg.leaf[5:]] = S[:, 34:35]
        self._est = {id(rg): (T, [(a['d'], r[1]) for a, r in zip((qd, qe), est)])}
        k = sp > 0.6 * sp.max() if sp.max() > 1 else np.zeros(n, bool); erro = 0.0
        if fio is not None and k.any():
            c = (fio[0] * qd['d']).sum(1); erro = float(np.degrees(np.arccos(np.clip(np.abs(c) if self.fio == 0 else c, -1, 1)))[k].mean())
        info = dict(T=T, C=C, vel=sp, est=np.array([d['est'] for d in inf]), G=G2, puxou=np.linalg.norm(G2 - G, axis=1), qd=qd, qe=qe, tr=tr, B=B, root=rt, fio=erro, bracos=est)
        return T, S, rt, info

    def _parado(self, rg):
        """giro das maos e cotovelos na pose de base"""
        ch = rg.__dict__.setdefault('_parados', {}); k = repr(sorted((a, repr(b)) for a, b in (self.base or {}).items()))
        if k not in ch:
            m = Mov('base', 0.0, [], base=self.base, fim=False, fio=-1)
            m._assa_duas(rg, np.zeros(1), m.controles(rg, np.zeros(1)))
            ch[k] = tuple((d[0], phi[0]) for d, phi in m._est[id(rg)][1])
        return ch[k]

    def estado(self, rg, t):
        """giro das maos e cotovelos no instante t (para o golpe seguinte emendar)"""
        if id(rg) not in getattr(self, '_est', {}):
            self.assa(rg)
        T, est = self._est[id(rg)]
        return tuple((R.unit(np.array([np.interp(t, T, d[:, c]) for c in range(3)])), float(np.interp(t, T, phi))) for d, phi in est)


def capsulas(rg, S):
    """distancias minimas (m) da lamina e da mao/antebraco ao corpo, por quadro"""
    J = np.c_[rg.J, np.ones(65)]
    P = np.einsum('fbij,bj->fbi', S, J)[..., :3]
    ix = rg.ix
    f = lambda n: P[:, ix[n]]
    hd = np.einsum('fij,j->fi', S[:, 6], np.r_[rg.J[6] + [0, 0.10, 0.02], 1])[:, :3]
    corpo = [(hd, hd, 0.115), (f('spine_01'), f('spine_03'), 0.150), (f('spine_03'), f('neck_01'), 0.12), (f('pelvis'), f('spine_01'), 0.150),
             (f('thigh_l'), f('calf_l'), 0.080), (f('thigh_r'), f('calf_r'), 0.080), (f('calf_l'), f('foot_l'), 0.055), (f('calf_r'), f('foot_r'), 0.055)]
    W = f('hand_r'); B = S[:, 34, :3, 2]; E = f('lowerarm_r')

    def seg(p, a, b):
        ab = b - a
        t = np.clip(((p - a) * ab).sum(1) / np.maximum((ab * ab).sum(1), 1e-9), 0, 1)
        return np.linalg.norm(p - a - ab * t[:, None], axis=1)
    la = np.min([seg(W + B * u, a, b) - r for a, b, r in corpo for u in (0.1, 0.2, 0.3, 0.42, 0.54, 0.66, 0.78)], axis=0)
    mo = np.min([seg(W * (1 - u) + E * u, a, b) - r - 0.03 for a, b, r in corpo[:4] for u in (0.0, 0.3, 0.6)], axis=0)
    # a lamina contra o escudo/antebraco esquerdo
    El, Wl = f('lowerarm_l'), f('hand_l')
    es = np.min([seg(W + B * u, El, Wl) - 0.05 for u in (0.2, 0.35, 0.5, 0.65)], axis=0)
    return la, mo, es
