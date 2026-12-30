"""Fogueiras dos acampamentos (geometria propria): roda de pedras chamuscadas, cinza, lenha com casca que carboniza para o lado do
fogo, carvoes que ficam em brasa a noite. Tres jeitos de montar a lenha: cabana, estrela e caldeirao no tripe.

De dia a fogueira fica apagada; a noite as brasas acendem junto com os lampioes (marca 192 no byte da textura, ver src/props.h), as
chamas vem de tools/build_chama.py e as faiscas e a fumaca sao particulas (src/game.c). Entra em src/prop_data.c por tools/build_props.py.
"""
import numpy as np
import build_casas as bc
from build_casas import V, M, unit, IRON

X, Y, Z = V(1, 0, 0), V(0, 1, 0), V(0, 0, 1)
CASCA = V(1.02, .92, .80)                  # casca seca; o carvao fica quase preto
LENHA = V(.76, .88, 1.0)                   # a folha de madeira do kit puxa para o laranja
CARVAO = V(.17, .16, .165)
sm = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))


def eixos(f):
    f = unit(f)
    s = unit(np.cross(f, V(.21, .13, .97) if abs(f[2]) < .9 else V(.97, .2, .1)))
    return f, s, np.cross(s, f)


def tora(m, a, b, ra, rb, queima, n=6, seg=3, torto=.012, r=None, casca=CASCA, topo=(1, 1), giro=None):
    """galho redondo de a ate b; queima(t) = 0 madeira, 1 carvao, ao longo dele"""
    r = r or m.r
    a, b = V(a), V(b)
    f, s, u = eixos(b - a)
    L = np.linalg.norm(b - a)
    g0 = r.uniform(0, 6.28) if giro is None else giro
    oval = 1 + r.uniform(-.10, .10, n)
    dx, dy = r.uniform(-torto, torto, 2)
    C, R, K = [], [], []
    for k in range(seg + 1):
        t = k / seg
        arco = 4 * t * (1 - t)
        C.append(a + (b - a) * t + s * dx * arco + u * dy * arco)
        q = float(queima(t))
        R.append((ra + (rb - ra) * t) * (1 - .16 * q) * r.uniform(.95, 1.05))
        K.append(casca * (1 - q) + CARVAO * q)
    A = [g0 + 2 * np.pi * i / n for i in range(n)]
    D = [s * np.cos(x) + u * np.sin(x) for x in A]
    P = [[C[k] + D[i] * R[k] * oval[i] for i in range(n)] for k in range(seg + 1)]
    u0 = r.rand()
    tom = r.uniform(.86, 1.12)
    for k in range(seg):
        for i in range(n):
            j = (i + 1) % n
            uv = [(u0 + i / n, k / seg * L * 1.7), (u0 + i / n, (k + 1) / seg * L * 1.7), (u0 + (i + 1) / n, (k + 1) / seg * L * 1.7), (u0 + (i + 1) / n, k / seg * L * 1.7)]
            q = [P[k][i], P[k + 1][i], P[k + 1][j], P[k][j]]
            nr = [D[i], D[i], D[j], D[j]]
            kk = [K[k] * tom, K[k + 1] * tom, K[k + 1] * tom, K[k] * tom]
            if np.dot(np.cross(q[1] - q[0], q[2] - q[0]), D[i] + D[j]) < 0:
                q, uv, nr, kk = q[::-1], uv[::-1], nr[::-1], kk[::-1]
            m.quad(*q, *uv, "casca", kk, nrm=nr)
    for ponta, k in ((0, 0), (1, seg)):
        if topo[ponta]:
            tampo(m, P[k], C[k], f * (1 if ponta else -1), K[k] / np.maximum(casca, .01), r)
    return C, R


def tampo(m, borda, c, nrm, k, r):
    """ponta serrada: aneis da madeira (ou carvao)"""
    g = bc.GRAIN[r.randint(2)]
    cu, cv, ru, rv = (g[0] + g[2]) / 2, (g[1] + g[3]) / 2, (g[2] - g[0]) * .5, (g[3] - g[1]) * .5
    n = len(borda)
    s = unit(borda[0] - c); t = np.cross(nrm, s)
    rm = max(np.linalg.norm(p - c) for p in borda)
    uv = [(cu + (p - c) @ s / rm * ru, cv + (p - c) @ t / rm * rv) for p in borda]
    tint = V(1.12, 1.02, .88) * np.clip(k, 0, 1)
    for i in range(1, n - 1):
        q, w = [borda[0], borda[i], borda[i + 1]], [uv[0], uv[i], uv[i + 1]]
        if np.dot(np.cross(q[1] - q[0], q[2] - q[0]), nrm) < 0:
            q, w = q[::-1], w[::-1]
        m.tri(q, w, "wood", tint)


def rachada(m, a, b, ra, rb, queima, seg=3, r=None, giro=0.0, aberta=1.25, torto=.008, topo=(1, 1)):
    """lenha rachada: uma fatia da tora, casca por fora e madeira clara nas duas faces do corte"""
    r = r or m.r
    a, b = V(a), V(b)
    f, s, u = eixos(b - a)
    L = np.linalg.norm(b - a)
    dx, dy = r.uniform(-torto, torto, 2)
    ang = [giro - aberta / 2 * 1.35, giro - aberta * .22, giro + aberta * .22, giro + aberta / 2 * 1.35]
    pt = lambda t, i: None
    P, K = [], []
    for k in range(seg + 1):
        t = k / seg
        c = a + (b - a) * t + (s * dx + u * dy) * 4 * t * (1 - t)
        q = float(queima(t))
        R = (ra + (rb - ra) * t) * (1 - .18 * q) * r.uniform(.94, 1.06)
        d = [s * np.cos(x) + u * np.sin(x) for x in ang]
        mid = s * np.cos(giro) + u * np.sin(giro)
        P.append([c - mid * R * .62] + [c + (e * 1.0 - mid * .38) * R * 1.06 for e in d])
        K.append(q)
    n = 5
    tom = r.uniform(.88, 1.12)
    v0 = r.rand(); w = max(ra, rb) * 1.5
    sl = [bc.strip_uv(m, bc.LIGHT, w) for _ in range(2)]
    cen = [np.mean(p, 0) for p in P]
    for k in range(seg):
        for i in range(n):
            j = (i + 1) % n
            corte = i in (0, 4)
            q = [P[k][i], P[k + 1][i], P[k + 1][j], P[k][j]]
            if corte:
                u0, va, vb = sl[0 if i == 0 else 1]
                y0, y1 = u0 + k / seg * L * bc.WU * 1.6, u0 + (k + 1) / seg * L * bc.WU * 1.6
                uv = [(y0, va), (y1, va), (y1, vb), (y0, vb)]
                base = LENHA
            else:
                x0, x1 = v0 + i * .2, v0 + (i + 1) * .2
                uv = [(x0, k / seg * L * 1.7), (x0, (k + 1) / seg * L * 1.7), (x1, (k + 1) / seg * L * 1.7), (x1, k / seg * L * 1.7)]
                base = CASCA
            kk = [(base * (1 - z) + CARVAO * z) * tom for z in (K[k], K[k + 1], K[k + 1], K[k])]
            fora = (q[0] + q[1] + q[2] + q[3]) / 4 - (cen[k] + cen[k + 1]) / 2
            if np.dot(np.cross(q[1] - q[0], q[2] - q[0]), fora) < 0:
                q, uv, kk = q[::-1], uv[::-1], kk[::-1]
            m.quad(*q, *uv, "wood" if corte else "casca", kk)
    for ponta, k in ((0, 0), (1, seg)):
        if topo[ponta]:
            tampo(m, P[k], cen[k], f * (1 if ponta else -1), V(1, 1, 1) * (1 - K[k]) + V(.2, .19, .2) * K[k], r)


def pedra(m, c, tam, r, fogo=(0, 0), n=6, lados=None):
    """pedra solta arredondada; a face virada para o fogo fica preta de fuligem"""
    c = V(c)
    rx, h, rz = tam
    g0 = r.uniform(0, 6.28)
    tom = r.uniform(.70, 1.02) * (V(1.0, .98, .94) if r.rand() < .6 else V(1.03, .95, .86))
    jb, jm = r.uniform(.88, 1.10, n), r.uniform(.84, 1.10, n)
    ym = r.uniform(.42, .60, n)
    A = [g0 + 2 * np.pi * i / n for i in range(n)]
    B = [c + V(np.cos(x) * rx * jb[i], -.35 * h, np.sin(x) * rz * jb[i]) for i, x in enumerate(A)]
    T = [c + V(np.cos(x) * rx * .92 * jm[i], h * ym[i], np.sin(x) * rz * .92 * jm[i]) for i, x in enumerate(A)]
    top = c + V(r.uniform(-.2, .2) * rx, h, r.uniform(-.2, .2) * rz)
    ce = c + V(0, h * .15, 0)
    d = V(fogo[0] - c[0], 0, fogo[1] - c[2]); d = unit(d)

    def cor(p):
        q = unit(p - ce)
        sj = np.clip(.52 + .62 * (q @ d), 0, 1) * (1 - .25 * np.clip((p[1] - c[1]) / h, 0, 1))
        return tom * (1 - .72 * sj) * (V(1, 1, 1) * (1 - sj) + V(.92, .92, 1.0) * sj)

    def uv(p, x):
        return (x * .55 + tom[0] * 7, (p[1] - c[1]) * 2.6 + tom[0] * 3)
    nrm = lambda p: unit((p - ce) / V(rx * rx, h * h * .6, rz * rz))
    for i in range(n):
        j = (i + 1) % n
        x0, x1 = i / n * 2.2, (i + 1) / n * 2.2
        q = [B[j], B[i], T[i], T[j]]
        w = [uv(B[j], x1), uv(B[i], x0), uv(T[i], x0), uv(T[j], x1)]
        if np.dot(np.cross(q[1] - q[0], q[2] - q[0]), (q[0] + q[1]) / 2 - ce) < 0:
            q, w = q[::-1], w[::-1]
        m.quad(*q, *w, "rocha", [cor(p) for p in q], nrm=[nrm(p) for p in q])
        t = [T[j], T[i], top]
        ut = [((p[0] - c[0]) * 2.6 + tom[0] * 5, (p[2] - c[2]) * 2.6 + tom[0] * 9) for p in t]
        if np.cross(t[1] - t[0], t[2] - t[0])[1] < 0:
            t, ut = t[::-1], ut[::-1]
        m.tri(t, ut, "rocha", [cor(p) * 1.06 for p in t], [nrm(p) for p in t])


def roda(m, r, raio, n, tam=(.115, .15, .095), pular=()):
    """pedras em volta, encostadas umas nas outras, cada uma de um tamanho"""
    a = r.uniform(0, .4)
    w = r.uniform(.80, 1.22, n); w = w / w.sum() * 2 * np.pi
    for k in range(n):
        a += w[k] / 2
        if k not in pular:
            e = w[k] * raio / 2 * 1.02
            rr = raio + r.uniform(-.018, .022)
            tx, th, tz = e, tam[1] * r.uniform(.72, 1.18), tam[2] * r.uniform(.85, 1.15)
            # eixo comprido da pedra acompanhando a roda
            m2 = M(0); m2.r = r
            pedra(m2, (0, 0, 0), (tx, th, tz), r, fogo=(0, -raio))
            c, s = np.cos(a), np.sin(a)
            Rm = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
            junta(m, m2, Rm, V(s * rr, 0, c * rr))
        a += w[k] / 2


def junta(m, o, R, d):
    """copia o que foi desenhado em o para m, girado e deslocado"""
    base = len(m.P)
    for k in range(len(o.P)):
        m.P.append(o.P[k] @ R.T + d); m.UV.append(o.UV[k]); m.T.append(o.T[k]); m.C.append(o.C[k]); m.N.append(np.asarray(o.N[k]) @ R.T); m.cast.append(o.cast[k])
    m.Q += [q + base for q in o.Q]


def cinza(m, r, raio, n=13, alto=.05, borda=.10):
    """monte raso de cinza clara no meio, terra queimada em volta (a beira some debaixo das pedras)"""
    A = [2 * np.pi * (k + r.uniform(-.2, .2)) / n for k in range(n)]
    an = [(0.0, alto, V(1.62, 2.02, 2.72)), (raio * .52, alto * .82, V(1.36, 1.70, 2.28)), (raio * .84, alto * .42, V(.62, .74, .95)), (raio + borda, -.012, V(.56, .60, .66))]
    P, K = [], []
    for q, (rr, y, cor) in enumerate(an):
        P.append([V(np.sin(a) * rr * (1 + (r.uniform(-.12, .12) if 0 < q < 3 else r.uniform(-.05, .08) if q else 0)), y + (r.uniform(-.008, .012) if 0 < q < 3 else 0), np.cos(a) * rr) for a in A])
        K.append([cor * r.uniform(.84, 1.14) for a in A])
    uv = lambda p: (p[0] * 1.35 + .2, p[2] * 1.35 + .6)
    for k in range(n):
        j = (k + 1) % n
        m.tri([V(0, alto, 0), P[1][k], P[1][j]], [uv(V(0, 0, 0)), uv(P[1][k]), uv(P[1][j])], "terra", [K[0][0], K[1][k], K[1][j]], cast=False)
        for q in (1, 2):
            m.quad(P[q][k], P[q + 1][k], P[q + 1][j], P[q][j], *(uv(p) for p in (P[q][k], P[q + 1][k], P[q + 1][j], P[q][j])), "terra",
                   (K[q][k], K[q + 1][k], K[q + 1][j], K[q][j]), cast=False)


def carvoes(m, r, n, raio, y=.045, tam=(.028, .058)):
    """pedacos de carvao na cinza; a noite metade deles vira brasa (faces que acendem)"""
    for k in range(n):
        a, d = r.uniform(0, 6.28), raio * np.sqrt(r.rand())
        s = r.uniform(*tam)
        c = V(np.sin(a) * d, y * (1 - .5 * d / raio) + s * .25, np.cos(a) * d)
        g = r.uniform(0, 6.28)
        ex = unit(V(np.cos(g), r.uniform(-.25, .25), np.sin(g))); ez = unit(np.cross(ex, Y)); ey = np.cross(ez, ex)
        h = (s * r.uniform(.9, 1.7), s * .62, s * r.uniform(.6, .95))
        co = lambda i, j, q: c + ex * h[0] * i * (.8 if j > 0 else 1) + ey * h[1] * j + ez * h[2] * q * (.8 if j > 0 else 1)
        faces = [[(-1, 1, 1), (1, 1, 1), (1, 1, -1), (-1, 1, -1)], [(-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1)], [(1, -1, -1), (-1, -1, -1), (-1, 1, -1), (1, 1, -1)],
                 [(1, -1, 1), (1, -1, -1), (1, 1, -1), (1, 1, 1)], [(-1, -1, -1), (-1, -1, 1), (-1, 1, 1), (-1, 1, -1)]]
        quente = np.clip(1.15 - d / raio, 0, 1) * r.uniform(.55, 1.0)
        for i, q in enumerate(faces):
            p = [co(*x) for x in q]
            if quente > .35:
                f = quente * (.62 if i == 0 else 1.0)       # por cima a brasa ja tem cinza
                m.brasa.append((p, tuple(f * r.uniform(.55, 1.0) for _ in p), V(30, 26, 25) * r.uniform(.8, 1.3)))
            else:
                m.quad(*p, (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(34, 31, 30) * r.uniform(.7, 1.3))


def fenda(m, a, b, larg, nrm, f0, f1):
    """veio em brasa na lenha carbonizada: de a a b, rente a superficie"""
    a, b, nrm = V(a), V(b), unit(nrm)
    t = unit(np.cross(nrm, b - a)) * larg / 2
    p = [a - t + nrm * .004, b - t * .6 + nrm * .004, b + t * .6 + nrm * .004, a + t + nrm * .004]
    if np.dot(np.cross(p[1] - p[0], p[2] - p[0]), nrm) < 0:
        p = p[::-1]; f0, f1 = f1, f0
        m.brasa.append((p, (f1, f0, f0, f1), V(26, 23, 23)))
    else:
        m.brasa.append((p, (f0, f1, f1, f0), V(26, 23, 23)))


def _nova(seed, base=.10, alto=.75):
    m = M(seed)
    m.brasa = []
    m.musgo = 0.0
    m.fogo = [(V(0, base, 0), alto, 3.4, 1.15)]        # luz da chama assada nos vertices (build_casas.bake)
    m.rebote = .30
    return m


def cabana(near=True):
    """lenha em pe, encostada no alto, com gravetos e carvao por dentro"""
    m = _nova(31, .10, .85)
    r = np.random.RandomState(31)
    if near:
        cinza(m, r, .44)
        roda(m, r, .55, 11)
        n = 8
        for k in range(n):
            a = 2 * np.pi * k / n + r.uniform(-.13, .13)
            pe = r.uniform(.33, .39)
            alto = r.uniform(.50, .60)
            ini = V(np.sin(a) * pe, .015, np.cos(a) * pe)
            passa = r.uniform(.03, .09)
            fim = V(-np.sin(a + .35) * passa, alto, -np.cos(a + .35) * passa)
            q = lambda t, k0=r.uniform(.18, .34): sm(k0, k0 + .42, t)
            if k % 3 == 2:
                tora(m, ini, fim, .046, .034, q, n=6, r=r)
            else:
                rachada(m, ini, fim, .078, .056, q, r=r, giro=r.uniform(0, 6.28))
        for k in range(6):                       # gravetos
            a = r.uniform(0, 6.28)
            tora(m, (np.sin(a) * .27, .03, np.cos(a) * .27), (-np.sin(a) * .04, r.uniform(.20, .34), -np.cos(a) * .04), .013, .009, lambda t: sm(.0, .6, t), n=3, seg=1, r=r, topo=(0, 0), torto=0)
        tora(m, (.62, .035, -.52), (1.02, .040, -.20), .034, .028, lambda t: 0.0, n=5, seg=1, r=r)      # lenha solta ao lado
        rachada(m, (.70, .045, -.56), (1.06, .05, -.36), .060, .054, lambda t: 0.0, seg=1, r=r, giro=2.2)
        carvoes(m, r, 15, .27)
    else:
        cinza(m, r, .50, n=7, borda=.12)
        for k in range(7):
            a = 2 * np.pi * k / 7
            pedra(m, (np.sin(a) * .55, 0, np.cos(a) * .55), (.17, .15, .17), r, n=4)
        for k in range(5):
            a = 2 * np.pi * k / 5
            tora(m, (np.sin(a) * .36, 0, np.cos(a) * .36), (-np.sin(a) * .05, .55, -np.cos(a) * .05), .062, .046, lambda t: sm(.2, .7, t), n=3, seg=2, r=r, topo=(0, 0))
    m.lamps.append(V(0, .30, 0))
    return m


def estrela(near=True):
    """toras deitadas em estrela, empurradas para o meio conforme queimam"""
    m = _nova(47, .14, .70)
    r = np.random.RandomState(47)
    n = 6
    giro = .22
    if near:
        cinza(m, r, .40, borda=.13)
        for k in range(n):                       # duas ou tres pedras em cada vao
            a0 = 2 * np.pi * (k + .5) / n + giro
            for e, d, s in ((-.17, .50, 1.0), (.18, .51, .92), (.01, .60, .72)):
                a = a0 + e + r.uniform(-.03, .03)
                m2 = _nova(0); m2.r = r
                pedra(m2, (0, 0, 0), (.098 * s * r.uniform(.9, 1.15), .13 * s * r.uniform(.8, 1.15), .085 * s), r, fogo=(0, -.5))
                c, z = np.cos(a), np.sin(a)
                junta(m, m2, np.array([[c, 0, z], [0, 1, 0], [-z, 0, c]]), V(z * d, 0, c * d))
        for k in range(n):
            a = 2 * np.pi * k / n + giro + r.uniform(-.06, .06)
            fora, dentro = r.uniform(.86, 1.02), r.uniform(.05, .10)
            ra = r.uniform(.060, .076)
            d = V(np.sin(a), 0, np.cos(a))
            ini, fim = d * fora + Y * (ra * .92), d * dentro + Y * (.105 + .03 * (k % 2))
            q = lambda t, k0=r.uniform(.42, .56): sm(k0, k0 + .28, t)
            if k % 2:
                tora(m, ini, fim, ra, ra * .80, q, n=7, seg=4, r=r)
            else:
                rachada(m, ini, fim, ra * 1.45, ra * 1.12, q, seg=4, r=r, giro=r.uniform(0, 6.28))
            for e in (-1, 1):                    # veios em brasa na ponta
                s = np.cross(d, Y) * e
                p = fim + (ini - fim) * .30
                fenda(m, fim + s * ra * .52 + Y * ra * .42, p + s * ra * .60 + Y * ra * .50, .020, s + Y * .9, .95, .0)
        carvoes(m, r, 17, .25)
    else:
        cinza(m, r, .46, n=6, borda=.14)
        for k in range(n):
            a = 2 * np.pi * (k + .5) / n + giro
            pedra(m, (np.sin(a) * .52, 0, np.cos(a) * .52), (.17, .13, .17), r, n=4)
            a = 2 * np.pi * k / n + giro
            tora(m, (np.sin(a) * .94, .06, np.cos(a) * .94), (np.sin(a) * .07, .12, np.cos(a) * .07), .068, .055, lambda t: sm(.45, .75, t), n=4, seg=2, r=r, topo=(1, 0))
    m.lamps.append(V(0, .34, 0))
    return m


def panela(m, c, R, H, n, near, r):
    """caldeirao de ferro: bojo, borda virada, tres pezinhos e o ensopado"""
    c = V(c)
    perfil = [(.10, 0.0), (.74, .06), (1.0, .32), (1.0, .58), (.86, .86), (.90, .94), (1.0, 1.0)] if near else [(.35, 0.0), (1.0, .35), (.86, .86), (1.0, 1.0)]
    fe = V(56, 54, 56)
    P = [[c + V(np.sin(2 * np.pi * i / n) * R * a, H * y, np.cos(2 * np.pi * i / n) * R * a) for i in range(n)] for a, y in perfil]
    for k in range(len(perfil) - 1):
        for i in range(n):
            j = (i + 1) % n
            q = [P[k][i], P[k][j], P[k + 1][j], P[k + 1][i]]
            ce = c + V(0, H * .45, 0)
            nr = [unit((p - ce) * V(1, .8, 1)) for p in q]
            fulig = [fe * (.42 + .75 * np.clip((p[1] - c[1]) / H, 0, 1)) for p in q]
            m.quad(*q, (0, 0), (1, 0), (1, 1), (0, 1), "flat", fulig, nrm=nr)
    y1 = H * .90
    for i in range(n):                           # ensopado
        j = (i + 1) % n
        a, b = c + V(np.sin(2 * np.pi * i / n) * R * .87, y1, np.cos(2 * np.pi * i / n) * R * .87), c + V(np.sin(2 * np.pi * j / n) * R * .87, y1, np.cos(2 * np.pi * j / n) * R * .87)
        m.tri([c + Y * y1, a, b], [(.5, .5), (.5 + .3 * np.sin(2 * np.pi * i / n), .5), (.5 + .3 * np.sin(2 * np.pi * j / n), .7)], "terra", V(1.55, 1.25, .85))
        if near:                                 # dentro da borda
            m.quad(b, a, P[-1][i], P[-1][j], (0, 0), (1, 0), (1, 1), (0, 1), "flat", fe * .6, cast=False)
    if near:
        for k in range(5):                       # legumes boiando
            a, d = r.uniform(0, 6.28), R * r.uniform(.15, .62)
            bc.flat_box(m, c + V(np.sin(a) * d, y1 + .004, np.cos(a) * d), (V(np.cos(a * 3), 0, np.sin(a * 3)), Y, V(-np.sin(a * 3), 0, np.cos(a * 3))), (.022, .012, .016),
                        (V(186, 96, 40), V(170, 150, 96), V(96, 118, 52))[k % 3] * .8, "xXzZy")
        alca = []                                # alca
        for k in range(7):
            t = np.pi * k / 6
            alca.append(c + V(np.cos(t) * R * .98, H * .95 + np.sin(t) * R * 1.05, 0))
        for k in range(6):
            _fio(m, alca[k], alca[k + 1], .009, V(48, 46, 48))
        return c + V(0, H * .95 + R * 1.05, 0)
    return c + V(0, H, 0)


def _fio(m, a, b, e, cor):
    f, s, u = eixos(V(b) - V(a))
    for d0, d1 in ((s, u), (u, -s), (-s, -u), (-u, s)):
        q = [V(a) + d0 * e, V(b) + d0 * e, V(b) + d1 * e, V(a) + d1 * e]
        if np.dot(np.cross(q[1] - q[0], q[2] - q[0]), d0 + d1) < 0:
            q = q[::-1]
        m.quad(*q, (0, 0), (1, 0), (1, 1), (0, 1), "flat", cor)


def caldeirao(near=True):
    """fogo baixo entre pedras, com o caldeirao pendurado num tripe de galhos"""
    m = _nova(59, .10, .42)
    r = np.random.RandomState(59)
    apex = V(0, 1.58, 0)
    if near:
        cinza(m, r, .42)
        roda(m, r, .54, 11, (.115, .155, .10))
        for cam, (y, giro) in enumerate(((.075, .35), (.165, .35 + np.pi / 2), (.250, .42))):      # lenha cruzada em camadas
            for e in (-1, 1):
                d = V(np.sin(giro), 0, np.cos(giro)); s = np.cross(Y, d)
                L = .33 - .03 * cam
                c = s * e * (.145 - .015 * cam) + Y * y
                q = lambda t: sm(.12, .34, t) * (1 - sm(.68, .90, t))
                a, b = c - d * L * r.uniform(.94, 1.1), c + d * L * r.uniform(.94, 1.1)
                if (cam + (e > 0)) % 2:
                    tora(m, a, b, .045, .042, q, n=6, seg=4, r=r)
                else:
                    rachada(m, a, b, .066, .060, q, seg=4, r=r, giro=r.uniform(0, 6.28))
        carvoes(m, r, 16, .26)
        for k in range(3):                       # tripe
            a = 2 * np.pi * k / 3 + .55
            pe = V(np.sin(a) * .88, -.05, np.cos(a) * .88)
            d = unit(apex - pe)
            tora(m, pe, apex + d * r.uniform(.12, .20) + V(np.cos(a), 0, -np.sin(a)) * .022, .034, .024, lambda t: 0.0, n=5, seg=3, r=r, torto=.018, casca=V(1.0, .86, .70))
        for k in range(5):                       # corda no alto
            t = 2 * np.pi * k / 5
            for y in (-.035, .012):
                p0, p1 = apex + V(np.cos(t) * .062, y + .012 * (k % 2), np.sin(t) * .062), apex + V(np.cos(t + 1.2566) * .062, y + .012 * ((k + 1) % 2), np.sin(t + 1.2566) * .062)
                _fio(m, p0, p1, .013, V(150, 124, 84))
        g = panela(m, (0, .50, 0), .205, .27, 10, True, r)
        y = g[1]
        k = 0
        while y < apex[1] - .03:                 # corrente
            d = (X, Z)[k % 2] * .013
            for e in (-1, 1):
                _fio(m, V(0, y, 0) + d * e, V(0, y + .062, 0) + d * e, .0055, V(62, 60, 62))
            y += .054; k += 1
    else:
        cinza(m, r, .48, n=6, borda=.12)
        for k in range(7):
            a = 2 * np.pi * k / 7
            pedra(m, (np.sin(a) * .54, 0, np.cos(a) * .54), (.17, .155, .17), r, n=4)
        for e, y in ((.35, .08), (1.92, .19)):
            d = V(np.sin(e), 0, np.cos(e)); s = np.cross(Y, d)
            for q in (-1, 1):
                tora(m, s * q * .14 - d * .33 + Y * y, s * q * .14 + d * .33 + Y * y, .052, .050, lambda t: 4 * t * (1 - t), n=3, seg=2, r=r, topo=(0, 0))
        for k in range(3):
            a = 2 * np.pi * k / 3 + .55
            pe = V(np.sin(a) * .88, -.05, np.cos(a) * .88)
            tora(m, pe, apex + unit(apex - pe) * .15, .036, .026, lambda t: 0.0, n=3, seg=1, r=r, topo=(0, 0), torto=0, casca=V(1.0, .86, .70))
        panela(m, (0, .50, 0), .205, .27, 6, False, r)
        _fio(m, (0, .77, 0), apex, .010, V(56, 54, 56))
    m.lamps.append(V(0, .22, 0))
    return m


def brasas_forja(m, near=True):
    """carvao em brasa no meio da forja, aceso dia e noite (a cor propria ja e quente; a noite a marca de brasa devolve o que o
    escuro tira)"""
    m.brasa = getattr(m, "brasa", [])
    r = np.random.RandomState(8)
    X0, Z0, y0 = .605, .405, .785
    calor = lambda x, z: max(0.0, 1 - (x / .62) ** 2) * max(0.0, 1 - (z / .44) ** 2)
    chao = lambda x, z: V(x, y0 + .075 * calor(x, z), z)
    nx, nz = (5, 3) if near else (1, 1)
    cor = lambda q: V(58, 20, 10) * (1 - q) + V(238, 92, 20) * q
    for i in range(nx):
        for j in range(nz):
            p = [(-X0 + 2 * X0 * (i + a) / nx, -Z0 + 2 * Z0 * (j + b) / nz) for a, b in ((0, 1), (1, 1), (1, 0), (0, 0))]
            q = [calor(*e) * r.uniform(.6, 1) if near else .55 for e in p]
            m.brasa.append(([chao(*e) for e in p], tuple(.10 + .50 * k for k in q), [cor(k) for k in q]))
    if not near:
        return
    for k in range(20):
        x, z = r.uniform(-.46, .46), r.uniform(-.27, .27)
        s = r.uniform(.034, .062)
        c = chao(x, z) + V(0, s * .3, 0)
        g = r.uniform(0, 6.28)
        ex = unit(V(np.cos(g), r.uniform(-.3, .3), np.sin(g))); ez = unit(np.cross(ex, Y)); ey = np.cross(ez, ex)
        h = (s * r.uniform(.9, 1.5), s * .7, s * r.uniform(.7, 1.0))
        co = lambda i, j, q: c + ex * h[0] * i * (.72 if j > 0 else 1) + ey * h[1] * j + ez * h[2] * q * (.72 if j > 0 else 1)
        q0 = .35 + .65 * calor(x, z)
        for i, q in enumerate(([(-1, 1, 1), (1, 1, 1), (1, 1, -1), (-1, 1, -1)], [(-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1)], [(1, -1, -1), (-1, -1, -1), (-1, 1, -1), (1, 1, -1)],
                               [(1, -1, 1), (1, -1, -1), (1, 1, -1), (1, 1, 1)], [(-1, -1, -1), (-1, -1, 1), (-1, 1, 1), (-1, 1, -1)])):
            e = [q0 * (r.uniform(.05, .30) if w[1] > 0 else r.uniform(.8, 1.0)) for w in q]     # quente embaixo, cinza por cima
            m.brasa.append(([co(*w) for w in q], tuple(.62 * v for v in e), [V(46, 34, 32) * (1 - v) + V(255, 138, 34) * v for v in e]))


def modelos():
    """nome em src/props.h, perto, longe"""
    f = lambda fn: (lambda: fn(True), lambda: fn(False))
    return [("FIRE_CABANA", *f(cabana)), ("FIRE_ESTRELA", *f(estrela)), ("FIRE_PANELA", *f(caldeirao))]
