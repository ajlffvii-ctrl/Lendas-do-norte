"""Folha dos fios (256 x 256, com alfa) usada por todos os cabelos e barbas: lencol da raiz a ponta, mechas soltas com pontas recortadas,
fios avulsos, tranca (renderizada de um trancado de verdade), barba crespa, bigode, couro e metal das amarras. Tons de cinza em volta
de 128: a cor do cabelo vem do vertice. Pintada fio por fio a 4x (cada um com sombra, corpo e brilho) e reduzida.

uso: python3 tools/cabelo_fios.py previa.png [estilo]     (so para olhar; quem grava no jogo e tools/build_cabecas.py)
"""
import sys

import cv2
import numpy as np

AT, S = 256, 4
# regioes: x, y, largura, altura
LENCOL = (1, 1, 86, 166)
MECHAS = [(89, 1, 38, 166), (128, 1, 38, 166), (167, 1, 31, 166), (199, 1, 31, 166)]
AVULSO = (231, 1, 24, 166)
TRANCA = (1, 169, 50, 86)
BARBA = (53, 169, 86, 86)
BMECHAS = [(140, 169, 28, 86), (169, 169, 28, 86)]
BIGODE = (198, 169, 57, 40)
COURO = (198, 211, 28, 18)
METAL = (227, 211, 28, 18)
CRESPO = (198, 231, 57, 24)                         # miolo escuro, fios curtos sem ponta (coques e enchimento)

# jeitos de pintar: quanto os fios se juntam em gomos, grossura, contraste, quanto a ponta se abre
ESTILOS = {
    "fino": dict(gomos=1.0, grosso=1.0, contraste=1.0, ponta=1.0, brilho=1.0),
    "marcado": dict(gomos=0.55, grosso=1.40, contraste=1.20, ponta=0.60, brilho=0.90),
}


def ss(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


class Tela:
    def __init__(s, w, h, fundo=None):
        s.w, s.h = w * S, h * S
        s.L = np.full((s.h, s.w), 60.0 if fundo is None else float(fundo), np.float32)
        s.A = np.zeros((s.h, s.w), np.float32) if fundo is None else np.ones((s.h, s.w), np.float32)

    def _linha(s, pts, esp, x0, y0, m):
        q = np.round((pts - [x0, y0]) * 16).astype(np.int32).reshape(-1, 1, 2)
        cv2.polylines(m, [q], False, 255, max(1, int(round(esp))), cv2.LINE_AA, 4)

    def fio(s, P, esp, tom, alfa=1.0, sombra=0.5, brilho=0.35, afina=(0.75, 0.12), raiz=0.0):
        """um fio ao longo de P (n, 2), em pontos da folha (nao ampliados); esp em pontos. afina: onde comeca a afinar e a espessura na ponta.
        raiz: fracao do comeco em que ele nasce do nada"""
        P = np.asarray(P, np.float32) * S; e = esp * S; n = len(P)
        g = e + 6; x0, y0 = np.floor(P.min(0) - g).astype(int); x1, y1 = np.ceil(P.max(0) + g).astype(int)
        x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, s.w), min(y1, s.h)
        if x1 - x0 < 2 or y1 - y0 < 2:
            return
        M = np.zeros((y1 - y0, x1 - x0), np.uint8); K = np.zeros_like(M); B = np.zeros_like(M)
        t = np.linspace(0, 1, n); w = np.where(t < afina[0], 1.0, 1 - (1 - afina[1]) * ((t - afina[0]) / max(1 - afina[0], 1e-6)))
        cortes = [0] + [int(round(n * f)) for f in (0.55, 0.72, 0.84, 0.93)] + [n]
        for a, b in zip(cortes[:-1], cortes[1:]):
            if b - a < 1:
                continue
            q = P[a:min(b + 1, n)]; ww = float(w[a:min(b + 1, n)].mean())
            if len(q) < 2:
                continue
            s._linha(q, e * ww, x0, y0, M)
            if sombra:
                s._linha(q + [0.30 * e, 0.10 * e], e * ww + 2.6, x0, y0, K)
            if brilho:
                s._linha(q - [0.20 * e, 0], max(1, e * ww * 0.34), x0, y0, B)
        L, A = s.L[y0:y1, x0:x1], s.A[y0:y1, x0:x1]; m = M.astype(np.float32) / 255 * alfa
        if raiz > 0:                                                            # some para cima
            yy = np.arange(y0, y1, dtype=np.float32)[:, None]; m = m * np.clip((yy - P[0, 1]) / max(raiz * (P[-1, 1] - P[0, 1]), 1), 0, 1)
        if sombra:
            L *= 1 - sombra * (K.astype(np.float32) / 255) * min(1.0, alfa * 1.2)
        L += (tom - L) * m
        if brilho:
            L += tom * brilho * (B.astype(np.float32) / 255) * alfa
        A += (1 - A) * m

    def pronto(s):
        """reduz com o alfa multiplicado (a cor das beiras e a dos proprios fios)"""
        h, w = s.h // S, s.w // S
        A = s.A.reshape(h, S, w, S).mean((1, 3)); C = (s.L * s.A).reshape(h, S, w, S).mean((1, 3)) / np.maximum(A, 1e-3)
        # atras das beiras vazias fica a cor dos fios vizinhos
        k = (A > 0.03).astype(np.float32); X = C * k; Y = k.copy()
        for q in (1.5, 4, 12):
            bx, by = cv2.GaussianBlur(X, (0, 0), q), cv2.GaussianBlur(Y, (0, 0), q); m = (Y < 0.5) & (by > 1e-3); C = np.where(m, bx / np.maximum(by, 1e-3), C); X = np.where(m, C, X); Y = np.where(m, 1, Y)
        return C, A


def lencol(r, q):
    x, y, w, h = LENCOL; T = Tela(w, h, 76); n = 30; Y = np.linspace(0, 1, n)
    ng = int(12 * q["gomos"] + 2); cg = (np.arange(ng) + r.uniform(-.25, .25, ng) + 0.5) / ng * w; onda = r.uniform(0, 6.28, (ng, 3))
    corre = lambda g, t: 1.7 * np.sin(t * 3.1 + onda[g, 0]) + 0.9 * np.sin(t * 7.3 + onda[g, 1])
    T.A[:] = 0
    for camada, (k, esp, a, b) in enumerate(((330, 2.4, 48, 100), (520, 1.35, 78, 156), (420, 0.95, 116, 206))):
        for i in range(k):
            g = r.randint(-1, ng + 1); gg = g % ng; u = r.normal(0, 0.36 if camada else 0.6) * w / ng; xx = cg[gg] + (g - gg) / ng * w + u
            y0 = r.uniform(-0.005, 0.080) * h if camada else r.uniform(.03, .095) * h; f = h * (0.80 + 0.20 * r.beta(2.2, 1.6)) if camada else h * r.uniform(.80, .97)
            t = Y; P = np.stack([xx + corre(gg, t) + r.uniform(-1.6, 1.6) * np.sin(t * r.uniform(2, 5) + r.uniform(0, 6)) + (cg[gg] + (g - gg) / ng * w - xx) * 0.55 * ss(.72, 1.0, t) * q["ponta"], y0 + (f - y0) * t], 1)
            borda = np.exp(-(u / (w / ng) * 1.7) ** 2); tom = r.uniform(a, b) * (0.78 + 0.28 * borda * q["contraste"])
            T.fio(P, esp * r.uniform(.7, 1.25) * q["grosso"], tom, r.uniform(.8, 1), 0.28 if camada else 0.2, 0.22 * q["brilho"] * (camada == 2), raiz=0.05)
    C, A = T.pronto(); v = np.linspace(0, 1, h)[:, None]
    A = np.where(v < 0.80, np.maximum(A, ss(0.055, 0.110, v)), A)                # corpo fechado; so a raiz e a ponta recortam
    return perfil(C, v, q), A


def perfil(C, v, q):
    """raiz mais escura, faixa de brilho no alto e ponta mais clara"""
    return C * (0.90 + 0.10 * ss(0, .16, v)) * (1 + 0.08 * q["brilho"] * np.exp(-((v - .27) / .11) ** 2)) * (1 + 0.06 * ss(.6, 1, v))


def mecha(r, reg, q, jeito):
    """uma mecha inteira: nasce fechada, abre no meio e termina em varias pontas"""
    x, y, w, h = reg; T = Tela(w, h); n = 34; t = np.linspace(0, 1, n); c = w / 2
    cheia, npts, onda = jeito; np_ = max(2, int(round(npts * (0.6 + 0.4 * q["gomos"]))))
    alvo = np.linspace(-1, 1, np_) * 0.62 + r.uniform(-.12, .12, np_); fim = 1 - 0.30 * np.abs(alvo) ** 1.3 * r.uniform(.6, 1.2, np_) * q["ponta"] - r.uniform(0, .05, np_); fase = r.uniform(0, 6.28, (np_, 2))
    fx = r.normal(0, 1, 9); veio = lambda u: 1 + 0.15 * q["contraste"] * float(np.interp((u + 1) * 4, np.arange(9), fx))      # veios mais claros e mais escuros, que sobram de longe
    geral = lambda t: onda * (np.sin(t * 5.2 + 0.7) * ss(0.05, .5, t)) * w * 0.10
    fecha = lambda t: (0.50 + 0.50 * ss(0, .22, t)) * (1 - 0.10 * ss(.55, 1, t))                 # largura da mecha
    for camada, (k, esp, a, b) in enumerate(((int(150 * cheia), 2.3, 50, 104), (int(270 * cheia), 1.25, 80, 156), (int(230 * cheia), 0.85, 112, 200))):
        for i in range(k):
            g = r.randint(np_); u = np.clip(r.normal(alvo[g], 0.27), -.98, .98); L = fim[g] * (r.uniform(.80, 1.0) if camada else r.uniform(.70, .93)); tt = t * L
            junta = ss(.40, 1.0, t) * 0.88 * q["ponta"] + 0.10; uu = u * (1 - junta) + alvo[g] * junta
            xx = c + uu * (c - 4.2) * fecha(tt) + geral(tt) + 0.8 * np.sin(tt * 6 + fase[g, 0]) * ss(.1, .5, tt) + r.uniform(-.9, .9) * np.sin(tt * r.uniform(3, 7) + r.uniform(0, 6))
            y0 = r.uniform(-.005, .035) * h; P = np.stack([np.clip(xx, 3.0, w - 3.0), y0 + (h - 1.5 - y0) * tt], 1)
            meio = np.exp(-((u - alvo[g]) / .30) ** 2); lado = 1 - 0.30 * abs(u) ** 2
            T.fio(P, esp * r.uniform(.7, 1.25) * q["grosso"], r.uniform(a, b) * (.78 + .28 * meio * q["contraste"]) * lado * veio(u), r.uniform(.75, 1), 0.30 if camada else .2, .22 * q["brilho"] * (camada == 2), raiz=.04)
    for i in range(int(16 * q["ponta"] + 3)):                                    # fios que escapam pelos lados
        sg = r.choice([-1, 1]); a0 = r.uniform(.05, .6); L = r.uniform(.25, .42); tt = a0 + t * L; xx = c + sg * (c - 3.6) * fecha(tt) * (0.80 + 0.22 * np.sin(t * 2.6)) + geral(tt)
        P = np.stack([np.clip(xx, 2.2, w - 2.2), np.minimum(tt, .995) * h], 1); T.fio(P, .55 * q["grosso"] ** .5, r.uniform(110, 170), .75, 0, 0, raiz=.2)
    C, A = T.pronto(); return perfil(C, np.linspace(0, 1, h)[:, None], q), A


def avulso(r, q):
    x, y, w, h = AVULSO; T = Tela(w, h); n = 34; t = np.linspace(0, 1, n)
    for i in range(int(22 * q["ponta"] + 8)):
        a = r.uniform(-.7, .7); b = r.uniform(-.9, .9); L = r.uniform(.6, 1); f = r.uniform(0, 6.28); xx = w / 2 + (a + (b - a) * t ** 1.4) * (w / 2 - 3.5) + 1.3 * np.sin(t * r.uniform(3, 7) + f)
        T.fio(np.stack([np.clip(xx, 2.4, w - 2.4), 1 + (h - 2.5) * t * L], 1), r.uniform(.55, 1.1) * q["grosso"] ** .5, r.uniform(100, 180), r.uniform(.7, .95), .15, .2, raiz=.30)
    C, A = T.pronto(); return C, A


def tranca(r, q):
    """trancado de tres pernas visto de frente: um passo inteiro na altura da regiao (repete na vertical)"""
    x, y, w, h = TRANCA; W, H = w * S, h * S; passos = 1; P = H / passos
    Z = np.full((H, W), -9.0, np.float32); QU = np.zeros((H, W), np.float32); QT = np.zeros_like(QU); QK = np.zeros((H, W), int)
    R = W * 0.268; ax = W * 0.222; az = R * 0.80; gx = np.arange(W) + .5; gy = np.arange(H) + .5
    for k in range(3):
        for t in np.arange(-0.5, passos + 0.5, 1 / 300.0):
            f = 2 * np.pi * (t + k / 3.0); cx = W / 2 + ax * np.sin(f); cz = az * np.sin(2 * f); cy = t * P
            dx = ax * np.cos(f) * 2 * np.pi; dy = P; l = np.hypot(dx, dy); dx, dy = dx / l, dy / l
            y0, y1 = int(max(0, cy - R - 1)), int(min(H, cy + R + 2)); x0, x1 = int(max(0, cx - R - 1)), int(min(W, cx + R + 2))
            if y1 <= y0 or x1 <= x0:
                continue
            X, Yy = np.meshgrid(gx[x0:x1] - cx, gy[y0:y1] - cy); lado = X * dy - Yy * dx; longe = X * dx + Yy * dy; d2 = lado ** 2 + (longe * 1.0) ** 2; ok = d2 < R * R
            z = cz + np.sqrt(np.maximum(R * R - d2, 0)) * 0.86; m = ok & (z > Z[y0:y1, x0:x1])
            Z[y0:y1, x0:x1][m] = z[m]; QU[y0:y1, x0:x1][m] = (lado / R)[m]; QT[y0:y1, x0:x1][m] = t % 1.0 + k * 7.3; QK[y0:y1, x0:x1][m] = k
    dentro = Z > -8; Zf = np.where(dentro, Z, -R * 0.6); gyy, gxx = np.gradient(cv2.GaussianBlur(np.vstack([Zf, Zf, Zf]).astype(np.float32), (0, 0), 1.2)[H:2 * H]); nz = 1 / np.sqrt(1 + gxx ** 2 + gyy ** 2)
    fundo = cv2.GaussianBlur(np.vstack([Zf, Zf, Zf]).astype(np.float32), (0, 0), R * .42)[H:2 * H]; ao = np.clip(1 + (Zf - fundo) / (R * .75), .28, 1.18)
    # fibras: ruido que corre ao longo da perna
    fib = np.zeros((H, W), np.float32)
    for esc, am in ((9, 26), (19, 24), (37, 16)):
        base = r.normal(0, 1, 512); u = (QU * .5 + .5) * esc + QK * 37 + 0.35 * np.sin(QT * 2 * np.pi); i = np.floor(u).astype(int); fr = u - i; fr = fr * fr * (3 - 2 * fr); fib += am * (base[i % 512] * (1 - fr) + base[(i + 1) % 512] * fr)
    L = (128 + fib * q["contraste"] ** .5) * (.36 + .80 * nz ** .8) * ao * (1 + .16 * -np.clip(gxx, -1, 1)); A = dentro.astype(np.float32)
    A = cv2.GaussianBlur(np.vstack([A, A, A]), (0, 0), 1.6)[H:2 * H]
    f2 = lambda M: M.reshape(h, S, w, S).mean((1, 3)); al = f2(A); C = f2(L * A) / np.maximum(al, 1e-3)
    return np.where(al > .02, C, 70), np.clip(al * 1.25 - .10, 0, 1)


def crespos(r, w, h, k, onda, esp, q, forma, comp, sob=(0.34, 0.30)):
    """fios curtos e ondulados que descem; forma(u, v) = chance de haver fio ali (0 a 1)"""
    T = Tela(w, h); n = 26; t = np.linspace(0, 1, n)
    for camada, (kk, e, a, b) in enumerate(((k, 1.9, 46, 96), (int(k * 1.7), 1.1, 78, 152), (int(k * 1.3), 0.8, 114, 200))):
        feitos = tent = 0
        while feitos < kk and tent < kk * 12:
            tent += 1; u, v = r.uniform(-.02, 1.02), r.uniform(-.04, .92); L = r.uniform(*comp)
            if r.rand() > forma(u, v) or r.rand() > forma(u, min(v + L * .8, 1.0)) ** .6:
                continue
            feitos += 1; am = r.uniform(.5, 1.25) * onda; f = r.uniform(0, 6.28); w_ = r.uniform(9, 17); des = r.uniform(-.05, .05) + (u - .5) * -.05
            P = np.stack([(u + des * t) * w + am * np.sin(t * L * w_ + f) * (0.4 + 0.6 * t), (v + L * t) * h], 1)
            T.fio(P, e * r.uniform(.7, 1.25) * q["grosso"], r.uniform(a, b), r.uniform(.8, 1), sob[0] if camada else .2, sob[1] * q["brilho"] * (camada == 2), afina=(.62, .10), raiz=.12)
    return T.pronto()


def bigode(r, q):
    """metade de um bigode: os fios nascem debaixo do nariz (esquerda) e viram para o lado e para baixo"""
    x, y, w, h = BIGODE; T = Tela(w, h); n = 26; t = np.linspace(0, 1, n)
    for camada, (k, e, a, b) in enumerate(((190, 2.0, 34, 84), (250, 1.4, 70, 146), (190, 1.0, 108, 208))):
        for i in range(k):
            s0 = r.uniform(-.06, .72); v0 = r.uniform(.05, .60) * (1 - .25 * s0) + .10 * s0; L = r.uniform(.24, .46); desce = r.uniform(.20, .62) * (0.45 + 0.75 * s0)
            X = s0 + L * (t - .22 * t * t); Yv = v0 + desce * t ** 1.5 + .012 * np.sin(t * r.uniform(4, 9) + r.uniform(0, 6)); lim = .97 - .16 * np.clip((X - .55) / .45, 0, 1) ** 2 * 0
            P = np.stack([np.clip(X, -.05, .985) * w, np.minimum(Yv, lim) * h], 1); T.fio(P, e * r.uniform(.7, 1.2) * q["grosso"], r.uniform(a, b), r.uniform(.8, 1), .34 if camada else .2, .3 * q["brilho"] * (camada == 2), afina=(.6, .1))
    return T.pronto()


def pinta(estilo="fino", seed=3):
    """devolve (cinza 0-255, alfa 0-1), 256 x 256"""
    q = ESTILOS[estilo]; r = np.random.RandomState(seed); C = np.full((AT, AT), 96.0, np.float32); A = np.zeros((AT, AT), np.float32)

    def poe(reg, ca):
        x, y, w, h = reg; C[y:y + h, x:x + w] = ca[0]; A[y:y + h, x:x + w] = ca[1]
    poe(LENCOL, lencol(r, q))
    for reg, j in zip(MECHAS, ((1.0, 4, .35), (1.0, 3, -.9), (.72, 3, .8), (.72, 4, -.3))):
        poe(reg, mecha(r, reg, q, j))
    poe(AVULSO, avulso(r, q)); poe(TRANCA, tranca(r, q))
    x, y, w, h = BARBA
    poe(BARBA, crespos(r, w, h, 470, 0.8, 1.0, q, lambda u, v: ss(-.02, .15, u) * ss(1.02, .85, u) * ss(-.04, .10, v) * ss(1.05, .55, v) ** .55, (.26, .48)))
    for k, reg in enumerate(BMECHAS):
        x, y, w, h = reg; larg = lambda v, k=k: .42 * (1 - .52 * ss(.30, 1.0, v)) * (.72 + .28 * ss(0, .18, v))
        poe(reg, crespos(r, w, h, 170, 1.9 if k else 1.2, 1.0, q, lambda u, v, larg=larg: float(abs(u - .5) < larg(v)) * ss(1.03, .70, v) ** .5, (.26, .46)))
    poe(BIGODE, bigode(r, q))
    x, y, w, h = CRESPO; c, a = crespos(r, w, h, 260, 1.0, 1.0, q, lambda u, v: 1.0, (.4, .7)); poe(CRESPO, (c * .85, np.ones_like(a)))
    x, y, w, h = COURO; v = np.linspace(0, 1, h)[:, None]; u = np.linspace(0, 1, w)[None]; volta = np.abs(((v * 4 + u * .35) % 1) - .5) * 2
    poe(COURO, ((74 + 92 * (1 - volta ** 2.2)) * (1 + .10 * np.sin(u * 60 + v * 9)), np.ones((h, w))))
    x, y, w, h = METAL; volta = np.abs(((v * 3) % 1) - .5) * 2; poe(METAL, (60 + 150 * (1 - volta ** 1.6) ** 1.4 + 34 * np.exp(-((v - .5) / .10) ** 2) + 0 * u, np.ones((h, w))))
    fios = np.zeros((AT, AT), bool)                                              # mesma claridade media em qualquer estilo: a cor do cabelo manda
    for x, y, w, h in [LENCOL, *MECHAS, TRANCA, BARBA, *BMECHAS, BIGODE]:
        fios[y:y + h, x:x + w] = True
    C[fios] *= 126.0 / C[fios & (A > 0.9)].mean()
    return np.clip(C, 0, 255), np.clip(A, 0, 1)


def niveis(C, A):
    """nivel cheio e tres mipmaps, com o alfa multiplicado na media: lista de (cinza, alfa 0-1)"""
    out = [(C, A)]
    for _ in range(3):
        c, a = out[-1]; h = len(c) // 2; m = a.reshape(h, 2, h, 2).mean((1, 3)); k = (c * (a + 1e-3)).reshape(h, 2, h, 2).sum((1, 3)) / (a + 1e-3).reshape(h, 2, h, 2).sum((1, 3))
        out.append((k, np.clip(m * 1.06, 0, 1)))                                 # um pouco mais fechado de longe, para o cabelo nao ralear
    return out


def paleta(nv, n=256):
    """256 pares (cinza, alfa) escolhidos por k-medias; devolve as cores RGBA (alfa ate 128) e os indices de cada nivel"""
    X = np.concatenate([np.c_[c.ravel() * np.where(a.ravel() < .02, 0, 1) + 96 * (a.ravel() < .02), a.ravel() * 128] for c, a in nv]).astype(np.float32); pes = np.where(X[:, 1] < 2, .02, 1.0)
    esc = np.array([1.0, 1.35], np.float32); r = np.random.RandomState(1); Y = X * esc; ini = Y[r.choice(len(Y), n - 1, replace=False, p=pes / pes.sum())]
    for _ in range(24):
        k = np.concatenate([np.argmin(((Y[i:i + 20000, None] - ini[None]) ** 2).sum(2), 1) for i in range(0, len(Y), 20000)]); w = np.bincount(k, pes, n - 1)
        nova = np.stack([np.bincount(k, Y[:, j] * pes, n - 1) / np.maximum(w, 1e-6) for j in (0, 1)], 1); ini = np.where(w[:, None] > 1e-3, nova, Y[r.choice(len(Y), n - 1)])
    P = np.vstack([[96, 0], ini / esc]); P[:, 1] = np.where(P[:, 1] < 2.5, 0, P[:, 1]); P[:, 1] = np.where(P[:, 1] > 123, 128, P[:, 1]); P = np.round(P); idx = []
    for c, a in nv:
        q = np.c_[c.ravel(), a.ravel() * 128].astype(np.float32) * esc; k = np.concatenate([np.argmin(((q[i:i + 20000, None] - (P * esc)[None]) ** 2).sum(2), 1) for i in range(0, len(q), 20000)])
        k[a.ravel() < .012] = 0; idx.append(k.reshape(c.shape).astype(np.uint8))
    return np.c_[P[:, 0], P[:, 0], P[:, 0], P[:, 1]].astype(int), idx


if __name__ == "__main__":
    from PIL import Image
    C, A = pinta(sys.argv[2] if len(sys.argv) > 2 else "fino"); z = 4
    f = lambda M: cv2.resize(M.astype(np.float32), None, fx=z, fy=z, interpolation=cv2.INTER_LINEAR)
    c, a = f(C), f(A); X, Y = np.meshgrid(np.arange(AT * z), np.arange(AT * z)); bg = np.where(((X // 16) + (Y // 16)) % 2, 70, 100)
    cor = np.array([1.05, .72, .42]); o = (c[..., None] * cor) * a[..., None] + bg[..., None] * (1 - a[..., None]); Image.fromarray(np.uint8(np.clip(o, 0, 255))).save(sys.argv[1]); print("media", C[A > .9].mean())
