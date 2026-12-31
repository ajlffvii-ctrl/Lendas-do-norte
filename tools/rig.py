"""Boneco de animacao: monta poses do corpo humano (65 ossos dos Universal Base Characters) a partir de controles simples e as
transforma nas matrizes de pele do jogo. Usado por tools/build_combat.py.

Eixos: +z = para a frente do personagem, +x = lado ESQUERDO dele, +y = para cima. Angulos em graus:
  yaw + = gira para a esquerda; pitch + = inclina para a frente; roll + = inclina para o lado direito.

Controles (cada um e uma curva no tempo, ver Golpe):
  root  (x, z)        quanto o corpo todo ja andou (o jogo aplica isso na posicao do personagem)
  hip   (x, y, z)     quadril, em relacao ao repouso
  pelv  (yaw, pitch, roll)   giro do quadril
  chest (yaw, pitch, roll)   giro do peito (absoluto: a coluna faz a passagem do quadril ate ele)
  look  (yaw, pitch, roll)   giro da cabeca (absoluto)
  fl, fr (x, z, alto, yaw, calcanhar)   ponta do pe (articulacao dos dedos) no chao, no espaco do MUNDO (o rig desconta o root)
  rh, lh (angulo, raio, altura)   pulso, em volta do quadril: angulo 0 = frente, + = lado direito; altura cai junto com o quadril
  rp, lp (x, y, z)    para onde aponta o cotovelo, no espaco do peito (so o yaw)
  bl    (yaw, pitch)  direcao da lamina (yaw + = para a DIREITA, como o angulo das maos)
  ew    peso do alinhamento do fio da lamina com o movimento
  lf    (x, y, z, peso)   para onde olha a face do escudo (preso no antebraco esquerdo)
  lb    (yaw, pitch, peso)   direcao da "lamina" da mao esquerda (adaga, punho)
  lx    graus que a mao esquerda dobra para tras (palma para a frente: magia, empurrao)
  rx    o mesmo na mao direita (mao apoiada na cintura)
  duas  1 = arma nas duas maos: rh passa a ser o ponto do cabo no meio da mao direita, a esquerda fica logo atras (lh e lb nao valem), rp e lp
        sao so a preferencia dos cotovelos. Os bracos saem de tools/bracos.py, no movimento inteiro de uma vez
O que uma chave nao diz vem do repouso, medido na pose de base."""
import numpy as np

import build_bow as bb

# onde o cabo da arma passa na mao fechada, na pose de ligacao (o mesmo de T_MAO em tools/build_armas.py; na esquerda, espelhado), e a
# distancia entre as duas maos no cabo. [homem, mulher]
PEGA = dict(m=(-0.8025, 1.4300, -0.0600), f=(-0.7069, 1.3953, -0.0500))
VAO = dict(m=0.100, f=0.095)

CORE = list(range(0, 11)) + list(range(31, 35)) + list(range(55, 65))
FING = [11, 12, 13, 15, 16, 17, 19, 20, 21, 23, 24, 25, 27, 28, 29, 35, 36, 37, 39, 40, 41, 43, 44, 45, 47, 48, 49, 51, 52, 53]
HAND = [10] * 15 + [34] * 15
X, Y, Z = np.eye(3)


def unit(v, fb=None):
    n = np.linalg.norm(v)
    return v / n if n > 1e-9 else (np.asarray(fb, float) if fb is not None else v)


def rx(a):
    c, s = np.cos(np.radians(a)), np.sin(np.radians(a))
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def ry(a):
    c, s = np.cos(np.radians(a)), np.sin(np.radians(a))
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def rz(a):
    c, s = np.cos(np.radians(a)), np.sin(np.radians(a))
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


def euler(ypr):
    return ry(ypr[0]) @ rx(ypr[1]) @ rz(ypr[2])


def axis_rot(ax, a):
    """a em radianos"""
    x, y, z = ax
    c, s = np.cos(a), np.sin(a)
    C = 1 - c
    return np.array([[c + x * x * C, x * y * C - z * s, x * z * C + y * s],
                     [y * x * C + z * s, c + y * y * C, y * z * C - x * s],
                     [z * x * C - y * s, z * y * C + x * s, c + z * z * C]])


def rot_vec(R):
    """matriz -> eixo * angulo"""
    c = np.clip((np.trace(R) - 1) / 2, -1, 1)
    a = np.arccos(c)
    if a < 1e-7:
        return np.zeros(3)
    if a > np.pi - 1e-4:
        w = np.sqrt(np.maximum((np.diag(R) + 1) / 2, 0))
        k = int(np.argmax(w))
        v = R[:, k] + np.eye(3)[:, k]
        return unit(v) * a
    return np.array([R[2, 1] - R[1, 2], R[0, 2] - R[2, 0], R[1, 0] - R[0, 1]]) / (2 * np.sin(a)) * a


def vec_rot(v):
    a = np.linalg.norm(v)
    return np.eye(3) if a < 1e-9 else axis_rot(v / a, a)


def slerp(A, B, u):
    return vec_rot(rot_vec(B @ A.T) * u) @ A


def between(a, b):
    a = unit(a); b = unit(b)
    v = np.cross(a, b); s = np.linalg.norm(v); c = float(np.dot(a, b))
    if s < 1e-8:
        if c > 0:
            return np.eye(3)
        p = unit(np.cross(a, X if abs(a[0]) < 0.9 else Y))
        return 2 * np.outer(p, p) - np.eye(3)
    return axis_rot(v / s, np.arctan2(s, c))


def dir_of(yaw, pitch):
    y, p = np.radians(yaw), np.radians(pitch)
    return np.array([-np.sin(y) * np.cos(p), np.sin(p), np.cos(y) * np.cos(p)])


def twist_about(R, ax):
    """angulo (rad) da parte de R que gira em volta de ax"""
    q0 = np.sqrt(max(0.0, 1 + np.trace(R))) / 2
    if q0 < 1e-6:
        v = rot_vec(R)
        return float(np.dot(v, ax))
    v = np.array([R[2, 1] - R[1, 2], R[0, 2] - R[2, 0], R[1, 0] - R[0, 1]]) / (4 * q0)
    return 2 * np.arctan2(np.dot(v, ax), q0)


def espelha(M):
    """matrizes (n, 4, 4) de um lado do corpo para o outro"""
    E = np.diag([-1.0, 1, 1, 1])
    return E @ M @ E


class Rig:
    """esqueleto de um corpo (m ou f) com uma pose de base"""
    def __init__(self, sexo, S0, dedos=None):
        self.sexo = sexo
        self.names, self.J, sub = bb.skeleton(bb.MODELS[sexo][1])
        self.sub = {k: np.array(v) for k, v in sub.items()}
        self.ix = {n: i for i, n in enumerate(self.names)}
        self.S0 = np.array(S0, float)
        J = self.J
        ix = self.ix
        self.len = {}
        for s in "lr":
            self.len["ua" + s] = np.linalg.norm(J[ix["lowerarm_" + s]] - J[ix["upperarm_" + s]])
            self.len["fa" + s] = np.linalg.norm(J[ix["hand_" + s]] - J[ix["lowerarm_" + s]])
            self.len["th" + s] = np.linalg.norm(J[ix["calf_" + s]] - J[ix["thigh_" + s]])
            self.len["ca" + s] = np.linalg.norm(J[ix["foot_" + s]] - J[ix["calf_" + s]])
        self.kh = J[ix["upperarm_r"]][1] / 1.455                 # altura e braco em relacao ao corpo masculino
        self.ka = (self.len["uar"] + self.len["far"]) / 0.494
        self.kl = J[ix["thigh_r"]][1] / 0.971
        inv = {h: np.linalg.inv(self.S0[h]) for h in (10, 34)}
        self.rel = np.array([inv[h] @ self.S0[f] for f, h in zip(FING, HAND)]) if dedos is None else dedos
        self.leaf = [14, 18, 22, 26, 30, 38, 42, 46, 50, 54]
        self.rest = self._mede()

    def jp(self, S, n):
        k = self.ix[n]
        return S[k, :3, :3] @ self.J[k] + S[k, :3, 3]

    def _mede(self):
        """controles que reproduzem a pose de base"""
        S = self.S0
        pv = self.jp(S, "pelvis")
        self.pv0 = pv
        r = dict(root=(0, 0), hip=(0, 0, 0), pelv=(0, 0, 0), chest=(0, 0, 0), look=(0, 0, 0), ew=(0.0,), lf=(0, 0, 1, 0), lb=(0, 0, 0), lx=(0.0,), rx=(0.0,), duas=(0.0,))
        for s in "lr":
            b = self.jp(S, "ball_" + s)
            f = S[self.ix["foot_" + s], :3, :3] @ Z
            r["f" + s] = (b[0], b[2], 0.0, np.degrees(np.arctan2(f[0], f[2])), 0.0)
            w = self.jp(S, "hand_" + s) - np.array([pv[0], 0, pv[2]])
            r[s + "h"] = (np.degrees(np.arctan2(-w[0], w[2])), np.hypot(w[0], w[2]) / self.ka, w[1] / self.kh)
            sh, el, wr = self.jp(S, "upperarm_" + s), self.jp(S, "lowerarm_" + s), self.jp(S, "hand_" + s)
            u = unit(wr - sh)
            r[s + "p"] = tuple(unit((el - sh) - np.dot(el - sh, u) * u, -Y))
        bd = S[34, :3, :3] @ Z
        r["bl"] = (np.degrees(np.arctan2(-bd[0], bd[2])), np.degrees(np.arcsin(np.clip(bd[1], -1, 1))))
        return {k: np.array(v, float) for k, v in r.items()}

    # ---- partes ----
    def _rot(self, S, n, R, piv):
        T = np.eye(4); T[:3, :3] = R; T[:3, 3] = piv - R @ piv
        k = self.sub[self.ix[n]]
        S[k] = T @ S[k]

    def _set(self, S, n, R, pos):
        """osso n com rotacao R (em relacao a pose de ligacao) e a articulacao em pos"""
        k = self.ix[n]
        S[k] = np.eye(4); S[k, :3, :3] = R; S[k, :3, 3] = pos - R @ self.J[k]

    def braco(self, S, s, T, pole, chest, reach):
        sg = 1.0 if s == "l" else -1.0
        up, lo, ha, cl = "upperarm_" + s, "lowerarm_" + s, "hand_" + s, "clavicle_" + s
        L1, L2 = self.len["ua" + s], self.len["fa" + s]
        # o ombro acompanha a mao: sobe com ela e vai a frente (cruzando o corpo ele nao entra no pescoco)
        C, sh = self.jp(S, cl), self.jp(S, up)
        c = unit(sh - C)
        e = np.clip((T[1] - sh[1]) / (L1 + L2), -1, 1)
        hz = np.array([T[0] - sh[0], 0, T[2] - sh[2]])
        hz = unit(hz) * min(1.0, np.linalg.norm(hz) / 0.25) if np.linalg.norm(hz) > 1e-6 else hz
        lat = unit(np.array([c[0], 0, c[2]]))
        inw = np.dot(hz, lat)
        if inw < 0:
            hz = hz - lat * inw * 1.15
        self._rot(S, cl, between(c, c + Y * 0.50 * max(0.0, e) + hz * 0.24), C)
        sh = self.jp(S, up)
        d = T - sh
        dist = np.clip(np.linalg.norm(d), abs(L1 - L2) + 0.03, (L1 + L2) * reach)
        u = unit(d, Z)
        a = (L1 * L1 - L2 * L2 + dist * dist) / (2 * dist)
        h = np.sqrt(max(L1 * L1 - a * a, 1e-8))
        pv = pole - u * np.dot(pole, u)
        pv = unit(pv, unit(np.cross(u, X)))
        E = sh + u * a + pv * h
        W = sh + u * dist
        uu = (E - sh) / L1; f = (W - E) / L2
        p = unit(pv - uu * np.dot(pv, uu))                      # para onde aponta a ponta do cotovelo
        xb = uu * sg                                              # na pose de ligacao o braco esta em +-x, palma para baixo, a dobra abre para +z
        zb = -p
        R1 = np.stack([xb, np.cross(zb, xb), zb], 1)
        R2 = between(uu, f) @ R1
        return sh, E, W, R1, R2, f

    def perna(self, S, s, ft):
        """ft = (x, z, alto, yaw, calcanhar) no espaco do corpo"""
        th, ca, fo, ba = "thigh_" + s, "calf_" + s, "foot_" + s, "ball_" + s
        J, ix = self.J, self.ix
        L1, L2 = self.len["th" + s], self.len["ca" + s]
        Ry_ = ry(ft[3])
        bj, aj = J[ix[ba]], J[ix[fo]]
        phi = ft[4]
        hp = self.jp(S, th)
        full = (L1 + L2) * 0.997
        ball = np.array([ft[0], bj[1] + ft[2], ft[1]])

        def torno(phi):
            Rf = Ry_ @ rx(phi)
            if phi >= 0:                                         # calcanhar no ar: gira na ponta do pe
                return Rf, ball + Rf @ (aj - bj)
            heel = np.array([aj[0], 0.0, aj[2] - 0.05])         # ponta no ar: gira no calcanhar
            return Rf, ball + Ry_ @ (heel - bj) + Rf @ (aj - heel)
        Rf, ank = torno(phi)
        if np.linalg.norm(ank - hp) > full * 0.992 and phi >= 0:  # a perna nao alcanca: o calcanhar sobe sozinho
            lo, hi = phi, 62.0
            if np.linalg.norm(torno(hi)[1] - hp) <= full * 0.992:
                for _ in range(14):
                    m = (lo + hi) / 2
                    if np.linalg.norm(torno(m)[1] - hp) > full * 0.992:
                        lo = m
                    else:
                        hi = m
            phi = hi
            Rf, ank = torno(phi)
        d = ank - hp
        dl = np.linalg.norm(d)
        esticou = dl - full
        dist = np.clip(dl, abs(L1 - L2) + 0.05, full)
        u = unit(d, -Y)
        if esticou > 0:                                          # nao alcanca: o pe vem junto (avisa em Golpe)
            ank = hp + u * dist
        a = (L1 * L1 - L2 * L2 + dist * dist) / (2 * dist)
        h = np.sqrt(max(L1 * L1 - a * a, 1e-8))
        # joelho: para a frente, entre a direcao do pe e a do quadril
        sg = 1.0 if s == "l" else -1.0
        kn = unit(Ry_ @ np.array([0.10 * sg, 0, 1.0]) + S[ix["pelvis"], :3, :3] @ np.array([0.16 * sg, 0, 0.8]))
        pv = unit(kn - u * np.dot(kn, u), Z)
        K = hp + u * a + pv * h
        uu = (K - hp) / L1; f = (ank - K) / L2
        k = unit(pv - uu * np.dot(pv, uu))
        yb = -uu
        R1 = np.stack([np.cross(yb, k), yb, k], 1)
        R2 = between(uu, f) @ R1
        self._set(S, th, R1, hp); self._set(S, ca, R2, K); self._set(S, fo, Rf, ank)
        bp = self.jp2(S, fo, bj)
        self._set(S, ba, Ry_ if phi >= 0 else Rf, bp)
        S[ix["ball_leaf_" + s]] = S[ix[ba]]
        return max(esticou, 0.0)

    def jp2(self, S, n, p):
        k = self.ix[n]
        return S[k, :3, :3] @ p + S[k, :3, 3]

    def _bracos(self, S, c, roll, info, mao, Rc, Ryc):
        """uma mao na arma: cada braco vai ate o alvo dele"""
        # braco direito e arma
        sh, E, W, R1, R2, f = self.braco(S, "r", mao(c["rh"]), Ryc @ np.asarray(c["rp"], float), Rc, c.get("reach", 0.965))
        b = dir_of(*c["bl"])
        ca = np.clip(np.dot(b, f), -1, 1)                       # o pulso so dobra ate certo ponto: a lamina nao fica na linha do antebraco
        lim = np.cos(np.radians(38.0))
        if abs(ca) > lim:
            t = unit(b - f * ca, R2 @ Z)
            b = f * lim * np.sign(ca) + t * np.sqrt(1 - lim * lim)
        Rh = between(R2 @ Z, b) @ R2
        if roll:
            Rh = axis_rot(b, roll) @ Rh
        tw = twist_about(Rh @ R2.T, f)
        if abs(float(c["rx"][0])) > 0.1:
            Rh = Rh @ rz(-float(c["rx"][0]))
        self._set(S, "upperarm_r", R1, sh)
        self._set(S, "lowerarm_r", axis_rot(f, tw * 0.62) @ R2, E)
        self._set(S, "hand_r", Rh, W)
        if info is not None:
            info.update(b=b, W=W, E=E, sh=sh, f=f, R2=R2, Rh=Rh, tw=tw, wr=np.degrees(np.arccos(np.clip(np.dot(Rh @ -X, f), -1, 1))))
        # braco esquerdo: escudo (face presa no antebraco) ou punho/adaga
        sh, E, W, R1, R2, f = self.braco(S, "l", mao(c["lh"]), Ryc @ np.asarray(c["lp"], float), Rc, c.get("reach", 0.965))
        lf, lb = np.asarray(c["lf"], float), np.asarray(c["lb"], float)
        Rh = R2
        if lf[3] > 1e-3:
            fc = unit(lf[:3], Z)
            n = R2 @ Y
            pn, pw = n - f * np.dot(n, f), fc - f * np.dot(fc, f)
            if np.linalg.norm(pn) > 1e-6 and np.linalg.norm(pw) > 1e-6:
                pn, pw = unit(pn), unit(pw)
                a = np.arctan2(np.dot(np.cross(pn, pw), f), np.dot(pn, pw)) * min(1.0, lf[3])
                R2 = axis_rot(f, a) @ R2
            Rh = R2
        if lb[2] > 1e-3:
            b = dir_of(lb[0], lb[1])
            ca = np.clip(np.dot(b, f), -1, 1)
            if abs(ca) > lim:
                b = f * lim * np.sign(ca) + unit(b - f * ca, R2 @ Z) * np.sqrt(1 - lim * lim)
            Rb = between(R2 @ Z, b) @ R2
            Rh = slerp(R2, Rb, min(1.0, lb[2]))
            tw = twist_about(Rh @ R2.T, f)
            R2 = axis_rot(f, tw * 0.62) @ R2
        if abs(float(c["lx"][0])) > 0.1:
            Rh = Rh @ rz(float(c["lx"][0]))
        self._set(S, "upperarm_l", R1, sh); self._set(S, "lowerarm_l", R2, E); self._set(S, "hand_l", Rh, W)

    def pose(self, c, roll=0.0, info=None):
        """c: dict de controles -> matrizes de pele (65, 4, 4)"""
        S = self.S0.copy()
        ix = self.ix
        kh, ka, kl = self.kh, self.ka, self.kl
        hip = np.asarray(c["hip"], float) * kl
        Rp = euler(c["pelv"]); Rc = euler(c["chest"]); Rl = euler(c["look"])
        pv = self.pv0
        T = np.eye(4); T[:3, :3] = Rp; T[:3, 3] = pv + hip - Rp @ pv
        S[self.sub[ix["pelvis"]]] = T @ S[self.sub[ix["pelvis"]]]
        prev = Rp
        for n, f in (("spine_01", 0.32), ("spine_02", 0.68), ("spine_03", 1.0)):
            R = slerp(Rp, Rc, f)
            self._rot(S, n, R @ prev.T, self.jp(S, n)); prev = R
        Rn = slerp(Rc, Rl, 0.45)
        self._rot(S, "neck_01", Rn @ Rc.T, self.jp(S, "neck_01"))
        self._rot(S, "Head", Rl @ Rn.T, self.jp(S, "Head"))
        cen = np.array([pv[0] + hip[0], 0, pv[2] + hip[2]])
        Ryc = ry(c["chest"][0])

        def mao(h):
            a = np.radians(h[0])
            return cen + np.array([-h[1] * ka * np.sin(a), h[2] * kh + hip[1], h[1] * ka * np.cos(a)])
        duas = float(c["duas"][0]) > 0.5
        if duas and info is not None:
            info.update(G=mao(c["rh"]), b=dir_of(*c["bl"]), Ryc=Ryc)
        if not duas:
            self._bracos(S, c, roll, info, mao, Rc, Ryc)
        # dedos presos na mao
        S[FING] = S[HAND] @ self.rel
        S[self.leaf[:5]] = S[10]; S[self.leaf[5:]] = S[34]
        # pernas
        rt = np.asarray(c["root"], float)
        est = 0.0
        for s in "lr":
            ft = np.array(c["f" + s], float)
            ft[0] = ft[0] * kl - rt[0]; ft[1] = ft[1] * kl - rt[1]
            est = max(est, self.perna(S, s, ft))
        if info is not None:
            info["est"] = est
        return S
