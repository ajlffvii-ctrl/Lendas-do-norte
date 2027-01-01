#!/usr/bin/env python3
"""Tela de abertura (antes da de carregamento): logo da D20 Games, apoio ao projeto e credito -> src/abertura_data.c.

A logo e a da D20 Traducoes, do Antonio, refeita em contornos com o nome novo: o dado e desenhado aqui, o dragao e assets/logo/dragao.svg (tirado
da logo dele, com o que as letras tapavam completado) e as letras sao Cardo Bold (SIL OFL 1.1, assets/logo/Cardo-OFL.txt), a mesma da original.

A arte tem 1280 x 896 pontos, o dobro da tela do PS2 (como o HUD, ver build_ui.py), em 256 cores com transparencia e comprimida (comprime).
O que e degrade fica de fora: src/abertura.c desenha por baixo (CEU). Desenhada em 4:3: cada ponto e um pouco mais estreito do que alto.
O QR Code (tools/qr_pix.py) entra por ultimo, com cada quadradinho em exatamente 3 x 3 pixels da tela do PS2; no fim ele e lido de volta da tela pronta.

Uso: python3 tools/build_abertura.py [previa.png]         (precisa do rsvg-convert)"""
import math
import os
import subprocess
import sys
import tempfile

import cv2
import numpy as np
from PIL import Image
from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont
from scipy import ndimage as ni
from scipy.cluster.vq import kmeans2

import qr_pix

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LOGO = os.path.join(RAIZ, 'assets/logo')
W, H = 1280, 896
AZUL, OURO, PRETO, MARFIM = '#0E1420', '#C98D22', '#000000', '#F3EDDE'

# ---------------------------------------------------------------- textos da tela
NOME = 'GAMES'
APOIO = 'Apoie o projeto'
CHAVE = 'Chave Pix'
PIX, PIX_NOME, PIX_CIDADE = 'antonio97ajlc@gmail.com', 'ANTONIO J FREIRE', 'BRASIL'
CREDITO = 'Criado por Antônio J. Freire'

# ---------------------------------------------------------------- letras em contorno
_f = {}


def fonte():
    if not _f:
        f = TTFont(os.path.join(LOGO, 'Cardo-Bold.ttf')); _f.update(gs=f.getGlyphSet(), cm=f.getBestCmap(), u=f['head'].unitsPerEm)
    return _f


def caixa(ch):
    f = fonte(); b = BoundsPen(f['gs']); f['gs'][f['cm'][ord(ch)]].draw(b); return b.bounds


def avanco(ch):
    f = fonte(); return f['gs'][f['cm'][ord(ch)]].width


def glifo(ch, x, y, e):
    """letra com a origem em (x, y); e = pontos por unidade da fonte"""
    f = fonte(); s = SVGPathPen(f['gs'], lambda v: ('%.2f' % v).rstrip('0').rstrip('.')); f['gs'][f['cm'][ord(ch)]].draw(TransformPen(s, (e, 0, 0, -e, x, y))); return s.getCommands()


def linha(t, x, y, corpo, esp=0.0, alinh=0):
    """frase com a linha de base em y; esp = espaco a mais entre as letras (fracao do corpo); alinh: 0 esquerda, 1 centro, 2 direita
    -> contorno, x em que a tinta comeca, x em que acaba"""
    e = corpo / fonte()['u']; larg = sum(avanco(c) * e + esp * corpo for c in t) - esp * corpo; a = caixa(t[0])[0] * e; b = (avanco(t[-1]) - caixa(t[-1])[2]) * e
    x0 = {0: x - a, 1: x - (larg - a - b) / 2 - a, 2: x - larg + b}[alinh]; o = []; c = x0
    for ch in t:
        if ch != ' ':
            o.append(glifo(ch, c, y, e))
        c += avanco(ch) * e + esp * corpo
    return ' '.join(o), x0 + a, x0 + larg - b


def forma(d, cor, mais=''):
    return '<path d="%s" fill="%s"%s/>\n' % (d, cor, ' ' + mais if mais else '')


# ---------------------------------------------------------------- a logo, nas medidas da original (2413 x 1548)
HEXA = [(1265, 53), (1524, 200.5), (1524, 499.5), (1265, 647), (1006, 499.5), (1006, 200.5)]
FACE = [(1265, 194), (1430, 474), (1100, 474)]


def logo(d20=AZUL, dado=AZUL, ouro=OURO, dragao=PRETO):
    poli = lambda P: 'M' + 'L'.join('%g %g' % p for p in P) + 'Z'
    T, X = FACE, HEXA; arestas = [(T[0], X[0]), (T[0], X[1]), (T[0], X[5]), (T[1], X[1]), (T[1], X[2]), (T[1], X[3]), (T[2], X[3]), (T[2], X[4]), (T[2], X[5])]
    dentro = poli(T) + ' '.join('M%g %gL%g %g' % (*a, *b) for a, b in arestas)
    e = 94 / (caixa('2')[3] - caixa('2')[1]); numero = glifo('2', 1201 - caixa('2')[0] * e, 414, e) + ' ' + glifo('0', 1272 - caixa('0')[0] * e, 414, e)
    e = 472 / (caixa('D')[3] - caixa('D')[1]); grande = ' '.join(glifo(c, x - caixa(c)[0] * e, 1133, e) for c, x in (('D', 584), ('2', 1203), ('0', 1584)))
    nome, xa, xb = linha(NOME, 1256, 1392, 208, 0.40, 1); y = 1392 - caixa('E')[3] * 208 / fonte()['u'] / 2      # os fios ficam no meio da altura do nome
    s = open(os.path.join(LOGO, 'dragao.svg')).read(); silhueta = s.split('<path d="')[1].split('"')[0]
    return (forma(silhueta, dragao) + forma(grande, d20) + forma(poli(HEXA), dado, 'stroke="%s" stroke-width="20" stroke-linejoin="round"' % ouro) +
            forma(dentro, 'none', 'stroke="%s" stroke-width="12" stroke-linejoin="round"' % ouro) + forma(numero, ouro) + forma(nome, ouro) +
            forma('M108 %gH%gv12H108Z M%g %gH2365v12H%gZ' % (y - 6, xa - 128, xb + 128, y - 6, xb + 128), ouro))


# ---------------------------------------------------------------- paisagem (1280 x 960)
def serra(y, amp, sem, rug=0.55, pico=0.0, passo=4):
    """perfil de montanhas: soma de zigue-zagues com tamanhos cada vez menores"""
    g = np.random.default_rng(sem); x = np.arange(-20, 1301, passo); h = np.zeros(len(x)); a, l = 1.0, 420.0
    for _ in range(7):
        v = g.random(int(np.ceil(1320 / l)) + 3); f = g.random() * l; k = (x + 20 + f) / l; i = np.floor(k).astype(int); t = k - i; h += a * (v[i] * (1 - t) + v[i + 1] * t); a *= rug; l *= 0.5
    h = ((h - h.min()) / (h.max() - h.min())) ** (1 + pico); return 'M-20 980L' + 'L'.join('%g %.1f' % (a, b) for a, b in zip(x, y - amp * h)) + 'L1300 980Z'


def pinheiros(y0, sem, n, hmin, hmax):
    """chao ondulado com pinheiros, mais altos nas beiradas da tela"""
    g = np.random.default_rng(sem); chao = lambda x: y0 + 13 * (math.sin(x * 0.006 + sem) + math.sin(x * 0.013 + 2 * sem)); o = ['M-20 980L' + 'L'.join('%g %.1f' % (x, chao(x)) for x in range(-20, 1301, 20)) + 'L1300 980Z']
    for x in np.sort(g.random(n) * 1300 - 10):
        h = (hmin + (hmax - hmin) * g.random()) * (0.45 + 0.75 * abs(x - 640) / 640); y = chao(x) + 3; w = h * 0.24; p = [(x, y - h)]
        for k in range(1, 6):
            yy, ww = y - h + h * 1.06 * k / 5, w * (k / 5) ** 0.85; p.append((x + ww, yy))
            if k < 5:
                p.append((x + ww * 0.52, yy - h * 0.015))
        o.append('M' + 'L'.join('%.1f %.1f' % v for v in p + [(2 * x - a, b) for a, b in p[1:]][::-1]) + 'Z')
    return ' '.join(o)


# ---------------------------------------------------------------- a tela
QR_X, QR_Y, QR_P, QR_BORDA = 174, 580, 6, 24            # canto e quadradinho do QR Code, em pontos de 1280 x 896 (pares: caem certinho nos pixels), e a margem clara
CEU = [(0.0, '#0B1424'), (0.45, '#23395A'), (0.72, '#5E7C9E'), (1.0, '#8FA8BF')]      # degrade por baixo da arte: altura (0..1), cor


def tela():
    """tudo o que nao e degrade, em 1280 x 960"""
    o = [forma(serra(640, 190, 5, pico=0.5), '#3E5878'), forma(serra(690, 170, 11, pico=0.4), '#2A3F5B'), forma(serra(735, 120, 23, 0.6, 0.2), '#1A2A40'),
         forma(pinheiros(760, 3, 120, 46, 120), '#0F1928'), forma(pinheiros(812, 8, 90, 60, 150), '#080E18')]
    ouro = '#E0A53A'; e = 822 / 2413; o.append('<g transform="translate(%.2f 40) scale(%.5f)">\n%s</g>\n' % (640 - 1240 * e, e, logo(MARFIM, AZUL, ouro)))
    k = 960 / H; l = qr_pix.LADO * QR_P + 2 * QR_BORDA; o.append('<rect x="%g" y="%.2f" width="%g" height="%.2f" rx="16" ry="%.2f" fill="%s"/>\n' % (QR_X - QR_BORDA, (QR_Y - QR_BORDA) * k, l, l * k, 16 * k, MARFIM))
    for t, x, y, corpo, esp, al, cor in ((APOIO, 500, 694, 58, 0.025, 0, ouro), (CHAVE, 500, 752, 36, 0.02, 0, '#C4CDDA'), (PIX, 500, 808, 54, 0.012, 0, MARFIM),
                                         (CREDITO, 1214, 902, 34, 0.012, 2, '#A9B4C6')):
        o.append(forma(linha(t, x, y, corpo, esp, al)[0], cor)); print('%s: de %.0f a %.0f' % ((t,) + linha(t, x, y, corpo, esp, al)[1:]))
    return ''.join(o)


def desenha(corpo, w, h, caixa_):
    with tempfile.TemporaryDirectory() as d:
        subprocess.run(['rsvg-convert', '-o', d + '/a.png'], check=True, input=('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="%s" preserveAspectRatio="none">%s</svg>' % (w, h, caixa_, corpo)).encode())
        return np.asarray(Image.open(d + '/a.png').convert('RGBA')).astype(np.float32)


def arte(s=3):
    """a tela em 1280 x 896, RGBA: desenhada s vezes maior e reduzida"""
    a = desenha(tela(), W * s, H * s, '0 0 1280 960'); al = a[..., 3:] / 255; p = np.concatenate([a[..., :3] * al, al], 2).reshape(H, s, W, s, 4).mean((1, 3))
    al = p[..., 3:]; a = np.concatenate([np.where(al > 1e-4, p[..., :3] / np.maximum(al, 1e-4), 0), al * 255], 2)
    q = np.kron(qr_pix.desenho(qr_pix.texto(PIX, PIX_NOME, PIX_CIDADE)), np.ones((QR_P, QR_P), int)) > 0; n = len(q)
    a[QR_Y:QR_Y + n, QR_X:QR_X + n][q] = [int(AZUL[k:k + 2], 16) for k in (1, 3, 5)] + [255]; return a


def em_256(a):
    """-> indices, paleta (RGBA 0 a 255). As cores chapadas ficam exatas; as das beiradas sao agrupadas. O ponto transparente encostado na arte leva a cor
    dela, para o filtro bilinear nao escurecer a beirada; o resto do transparente e o indice 0"""
    a = np.rint(a); vis = a[..., 3] > 1.5; d, (iy, ix) = ni.distance_transform_edt(~vis, return_indices=True); perto = ~vis & (d <= 2.9)
    a[perto, :3] = a[iy[perto], ix[perto], :3]; a[~vis, 3] = 0; a[~vis & ~perto] = 0
    P = a.reshape(-1, 4).astype(int); u, inv, cnt = np.unique(P[:, 0] << 24 | P[:, 1] << 16 | P[:, 2] << 8 | P[:, 3], return_inverse=True, return_counts=True)
    U = np.stack([u >> 24 & 255, u >> 16 & 255, u >> 8 & 255, u & 255], 1).astype(float); peso = lambda q: 0.25 + 0.75 * np.clip(q, 0, 255) / 255
    F = lambda C: np.concatenate([C[:, :3] * peso(C[:, 3:]), C[:, 3:] * 1.5], 1); f = F(U)          # cor que quase nao aparece pesa pouco
    fixa = np.nonzero((cnt > W * H * 0.0012) & ((U[:, 3] == 0) | (U[:, 3] == 255)))[0]; resto = np.setdiff1d(np.arange(len(u)), fixa)
    resto = resto[((f[resto][:, None] - f[fixa][None]) ** 2).sum(2).min(1) > 18]; n = min(256 - len(fixa), len(resto)); g = np.random.default_rng(7)
    am = g.choice(resto, 60000, p=cnt[resto] / cnt[resto].sum()); C, r = kmeans2(f[am] + g.normal(0, 0.01, (len(am), 4)), f[resto[np.argsort(-cnt[resto])[:n]]], minit='matrix', iter=25, missing='warn'); C = C[np.unique(r)]
    al = C[:, 3:] / 1.5; pal = np.clip(np.rint(np.concatenate([U[fixa], np.concatenate([C[:, :3] / peso(al), al], 1)])), 0, 255); z = int(np.nonzero(pal.sum(1) == 0)[0][0]); pal[[0, z]] = pal[[z, 0]]
    fp = F(pal); m = np.concatenate([((f[i:i + 4000][:, None] - fp[None]) ** 2).sum(2).argmin(1) for i in range(0, len(u), 4000)])
    return m[inv].reshape(H, W).astype(np.uint8), np.vstack([pal, np.zeros((256 - len(pal), 4))]).astype(int)


# ---------------------------------------------------------------- compressao (abre em src/abertura.c)
def comprime(b, larg):
    """copias de trechos ja abertos. Cada comando: 1 byte (3 bits: quantos bytes novos; 5 bits: tamanho da copia - 2; o maximo continua no byte seguinte), os
    bytes novos e de onde copiar: 0 = o ponto de tras; 1 a 191 = a linha de cima, 95 pontos para cada lado; 192 a 255 + 1 byte = ate 16383 pontos atras"""
    n = len(b); melhor = np.zeros(n, np.int32); de = np.zeros(n, np.int32); idx = np.arange(n)
    for o in [1] + list(range(larg - 95, larg + 96)) + [2 * larg + k for k in range(-24, 25)]:
        dif = np.ones(n, bool); dif[o:] = b[o:] != b[:-o]; fim = np.minimum.accumulate(np.where(dif, idx, n)[::-1])[::-1]; t = fim - idx; t[:o] = 0; m = t > melhor + (o > larg + 95); melhor[m] = t[m]; de[m] = o
    mais = lambda v, k: bytes([]) if v < k else bytes([255] * ((v - k) // 255) + [(v - k) % 255]); saida = bytearray(); i = novo = 0; B, D = melhor.tolist(), de.tolist(); dados = b.tobytes()
    while i < n:
        t = B[i]
        if t < 3 or (i + 1 < n and B[i + 1] > t + 1):
            i += 1
            continue
        k, o = i - novo, D[i]; saida.append(min(k, 7) << 5 | min(t - 2, 31)); saida += mais(k, 7) + mais(t - 2, 31) + dados[novo:i]
        saida += bytes([0]) if o == 1 else bytes([o - larg + 96]) if abs(o - larg) <= 95 else bytes([192 | o >> 8, o & 255]); i += t; novo = i
    if novo < n:
        k = n - novo; saida.append(min(k, 7) << 5); saida += mais(k, 7) + dados[novo:]
    return bytes(saida)


def abre(z, n, larg):
    o = bytearray(); i = 0
    while len(o) < n:
        c = z[i]; i += 1; k, t = c >> 5, (c & 31) + 2
        for q in (0, 1):
            if (k == 7 and q == 0) or (t == 33 and q == 1):
                while True:
                    v = z[i]; i += 1
                    if q == 0: k += v
                    else: t += v
                    if v != 255: break
        o += z[i:i + k]; i += k
        if len(o) >= n: break
        v = z[i]; i += 1; d = 1 if v == 0 else larg + v - 96 if v < 192 else (v & 63) << 8 | z[i]; i += v >= 192
        for _ in range(t): o.append(o[-d])
    return bytes(o)


def pronta(idx, pal):
    """a tela como aparece no jogo, com o degrade por baixo (1280 x 896)"""
    g = np.array([[int(c[k:k + 2], 16) for k in (1, 3, 5)] for _, c in CEU], float); y = (np.arange(H) + 0.5) / H
    f = np.stack([np.interp(y, [v for v, _ in CEU], g[:, k]) for k in range(3)], 1)[:, None]; c = pal[idx].astype(float); a = c[..., 3:] / 255
    return Image.fromarray((f * (1 - a) + c[..., :3] * a + 0.5).astype(np.uint8))


def main():
    idx, pal = em_256(arte()); z = comprime(idx.reshape(-1), W); assert abre(z, W * H, W) == idx.tobytes(), 'nao abre igual'; im = pronta(idx, pal)
    lido = cv2.QRCodeDetector().detectAndDecode(np.asarray(im.resize((640, 448), Image.BOX).resize((1280, 960), Image.BICUBIC).convert('L')))[0]
    assert lido == ''.join(qr_pix.texto(PIX, PIX_NOME, PIX_CIDADE)), 'o QR Code nao foi lido de volta'; print('QR Code lido da tela pronta:', lido)
    with open(os.path.join(LOGO, 'd20_games.svg'), 'w') as f:
        f.write('<svg xmlns="http://www.w3.org/2000/svg" width="2413" height="1548" viewBox="0 0 2413 1548">\n%s</svg>\n' % logo())
    with open(os.path.join(RAIZ, 'src/abertura_data.c'), 'w') as f:
        f.write('/* gerado por tools/build_abertura.py */\n#include "abertura.h"\n\nconst AberturaCeu abertura_ceu[ABERTURA_CEU] = {')
        f.write(', '.join('{ %.2ff, { %d, %d, %d } }' % (y, *(int(c[k:k + 2], 16) for k in (1, 3, 5))) for y, c in CEU) + '};\n')
        f.write('const unsigned int abertura_pal[256] = {\n' + ''.join('    ' + ' '.join('0x%08x,' % (r | g << 8 | b << 16 | (a * 128 + 127) // 255 << 24) for r, g, b, a in pal[i:i + 8]) + '\n' for i in range(0, 256, 8)) + '};\n')
        f.write('/* %d x %d pontos, ver comprime() */\nconst unsigned char abertura_lz[%d] = {\n' % (W, H, len(z)) + ''.join('    ' + ' '.join('%d,' % v for v in z[i:i + 32]) + '\n' for i in range(0, len(z), 32)) + '};\n')
    print('abertura_data.c: %.1f KB, %d cores' % (len(z) / 1024, len(np.unique(idx))))
    if len(sys.argv) > 1:
        im.resize((1280, 960), Image.LANCZOS).save(sys.argv[1])


if __name__ == '__main__':
    main()
