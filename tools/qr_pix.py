"""QR Code do Pix (estatico, sem valor) para a tela de abertura: o texto do BR Code e o desenho do codigo.

Texto: Manual de Padroes para Iniciacao do Pix, do Banco Central (2.6, QR Code estatico): campos 00, 26 (GUI e chave), 52, 53, 58, 59, 60, 62 e 63 (CRC16,
polinomio 0x1021 comecando em 0xFFFF). Quem paga ve o nome cadastrado na chave; o nome e a cidade daqui so preenchem os campos obrigatorios.
Desenho: ISO/IEC 18004, versao 6 (41 x 41) com correcao M (15%). `python3 tools/qr_pix.py` confere com o exemplo do manual."""
import numpy as np

ALFA = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:'
VERSAO, LADO, DADOS, BLOCOS, ECC, ALINHA = 6, 41, 108, 4, 16, 34      # versao 6-M: 4 blocos de 27 bytes de dados e 16 de correcao


def crc16(t):
    c = 0xFFFF
    for b in t.encode():
        c ^= b << 8
        for _ in range(8):
            c = (c << 1 ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
    return '%04X' % c


def campo(i, v):
    assert len(v) < 100; return '%02d%02d%s' % (i, len(v), v)


def texto(chave, nome, cidade):
    """-> partes do BR Code: maiusculas e numeros, a chave, maiusculas e numeros"""
    assert 0 < len(nome) <= 25 and 0 < len(cidade) <= 15 and all(c in ALFA for c in nome + cidade)
    conta = campo(0, 'BR.GOV.BCB.PIX') + '01%02d' % len(chave); a = campo(0, '01') + '26%02d' % (len(conta) + len(chave)) + conta
    b = campo(52, '0000') + campo(53, '986') + campo(58, 'BR') + campo(59, nome) + campo(60, cidade) + campo(62, campo(5, '***')) + '6304'; return [a, chave, b + crc16(a + chave + b)]


# ---------------------------------------------------------------- correcao de erros (corpo de 256 elementos, polinomio 0x11D)
EXP = [1] * 512
for _i in range(1, 512):
    _v = EXP[_i - 1] << 1; EXP[_i] = _v ^ 0x11D if _v & 256 else _v
LOG = {EXP[i]: i for i in range(255)}
vezes = lambda a, b: EXP[LOG[a] + LOG[b]] if a and b else 0


def correcao(d, n):
    g = [1]
    for i in range(n):
        g = [(g[k] if k < len(g) else 0) ^ vezes(g[k - 1], EXP[i]) if k else g[0] for k in range(len(g) + 1)]
    r = list(d) + [0] * n
    for i in range(len(d)):
        f = r[i]
        for k in range(1, n + 1):
            r[i + k] ^= vezes(g[k], f)
    return r[-n:]


def bytes_de(partes):
    """partes: cada uma no modo mais curto que serve para ela (letras maiusculas e numeros, ou bytes)"""
    s = ''
    for p in partes:
        if all(c in ALFA for c in p):
            s += '0010' + format(len(p), '09b'); v = [ALFA.index(c) for c in p]
            s += ''.join(format(v[i] * 45 + v[i + 1], '011b') if i + 1 < len(v) else format(v[i], '06b') for i in range(0, len(v), 2))
        else:
            s += '0100' + format(len(p), '08b') + ''.join(format(b, '08b') for b in p.encode())
    assert len(s) <= DADOS * 8, 'nao cabe'; s += '0' * min(4, DADOS * 8 - len(s)); s += '0' * (-len(s) % 8); d = [int(s[i:i + 8], 2) for i in range(0, len(s), 8)]
    return (d + [0xEC, 0x11] * DADOS)[:DADOS]


MASCARA = [lambda y, x: (y + x) % 2, lambda y, x: y % 2, lambda y, x: x % 3, lambda y, x: (y + x) % 3, lambda y, x: (y // 2 + x // 3) % 2,
           lambda y, x: y * x % 2 + y * x % 3, lambda y, x: (y * x % 2 + y * x % 3) % 2, lambda y, x: ((y + x) % 2 + y * x % 3) % 2]


def nota(m):
    """penalidade de uma mascara (quanto menor, mais facil de ler)"""
    p = 0
    for a in (m, m.T):
        for l in a:
            r = np.diff(np.flatnonzero(np.diff(np.concatenate([[2], l, [2]])))); p += int((r[r >= 5] - 2).sum()); s = ''.join(map(str, l))
            for f in ('10111010000', '00001011101'):
                k = s.find(f)
                while k >= 0:
                    p += 40; k = s.find(f, k + 1)
    b = m[:-1, :-1] + m[1:, :-1] + m[:-1, 1:] + m[1:, 1:]; return p + 3 * int(((b == 0) | (b == 4)).sum()) + 10 * int(abs(m.mean() * 100 - 50) // 5)


def desenho(partes):
    """-> matriz 41 x 41, 1 = escuro"""
    d = bytes_de(partes); n = DADOS // BLOCOS; B = [d[i * n:(i + 1) * n] for i in range(BLOCOS)]; C = [correcao(b, ECC) for b in B]
    bits = ''.join(format(b[i], '08b') for L, t in ((B, n), (C, ECC)) for i in range(t) for b in L) + '0' * 7
    m = np.zeros((LADO, LADO), int); fixo = np.zeros((LADO, LADO), bool)
    for y, x in ((0, 0), (0, LADO - 7), (LADO - 7, 0)):                                     # os tres cantos
        fixo[max(0, y - 1):y + 8, max(0, x - 1):x + 8] = True; m[y:y + 7, x:x + 7] = 1; m[y + 1:y + 6, x + 1:x + 6] = 0; m[y + 2:y + 5, x + 2:x + 5] = 1
    for k in range(8, LADO - 8):                                                             # as reguas
        m[6, k] = m[k, 6] = 1 - k % 2; fixo[6, k] = fixo[k, 6] = True
    a = ALINHA; m[a - 2:a + 3, a - 2:a + 3] = 1; m[a - 1:a + 2, a - 1:a + 2] = 0; m[a, a] = 1; fixo[a - 2:a + 3, a - 2:a + 3] = True
    fixo[8, :9] = fixo[:9, 8] = fixo[8, -8:] = fixo[-8:, 8] = True; m[LADO - 8, 8] = 1
    i, x, sobe = 0, LADO - 1, True
    while x > 0:                                                                             # os dados, em zigue-zague de duas colunas
        if x == 6:
            x -= 1
        for y in (range(LADO - 1, -1, -1) if sobe else range(LADO)):
            for c in (x, x - 1):
                if not fixo[y, c]:
                    m[y, c] = int(bits[i]); i += 1
        x -= 2; sobe = not sobe
    assert i == len(bits), (i, len(bits)); melhor = None
    for k, f in enumerate(MASCARA):
        q = m.copy(); yy, xx = np.nonzero(~fixo); q[yy, xx] ^= np.array([f(y, x) == 0 for y, x in zip(yy, xx)], int)
        v = 0 << 3 | k; r = v << 10                                                          # nivel M = 00
        for j in range(14, 9, -1):
            if r >> j & 1:
                r ^= 0x537 << (j - 10)
        t = [(v << 10 | r) ^ 0x5412]; b = [t[0] >> j & 1 for j in range(15)]                 # b[0] = o menos significativo
        for j in range(15):
            y = j if j < 6 else j + 1 if j < 8 else LADO - 15 + j; q[y, 8] = b[j]
            x = LADO - 1 - j if j < 8 else 7 if j == 8 else 14 - j; q[8, x] = b[j]
        q[LADO - 8, 8] = 1; s = nota(q)
        if melhor is None or s < melhor[0]:
            melhor = s, k, q
    return melhor[2]


if __name__ == '__main__':
    ex = '00020126580014br.gov.bcb.pix0136123e4567-e12b-12d1-a456-4266554400005204000053039865802BR5913Fulano de Tal6008BRASILIA62070503***6304'
    assert crc16(ex) == '1D3D'; print('CRC igual ao do exemplo do manual')
    import build_abertura as a
    p = texto(a.PIX, a.PIX_NOME, a.PIX_CIDADE); print(''.join(p)); [print(''.join('##' if v else '  ' for v in l)) for l in desenho(p)]
