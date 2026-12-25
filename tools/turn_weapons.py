#!/usr/bin/env python3
"""Vira as quatro armas do heroi 90 graus dentro da mao: o fio (e a lamina do machado) fica na direcao dos nos dos dedos, como se
segura uma arma de verdade. Antes ele apontava para as costas da mao, e todo golpe batia com o lado chato.
Roda uma vez so (deixa uma marca no arquivo)."""
import re
import sys

import numpy as np

MARCA = '/* armas viradas na mao por tools/turn_weapons.py */'
EIXO = {'m': (-0.7704, 1.4505), 'f': (-0.7050, 1.4133)}


def troca(txt, nome, f, fmt):
    m = re.search(r'(%s\[\d+\] = \{)([^}]*)(\};)' % nome, txt)
    v = np.array([float(x.rstrip('f')) for x in m.group(2).replace('\n', ' ').split(',') if x.strip()]).reshape(-1, 3)
    v = f(v)
    L = []
    for i in range(0, len(v), 4):
        L.append('    ' + ', '.join(fmt(x) for r in v[i:i + 4] for x in r) + ',')
    return txt[:m.start(2)] + '\n' + '\n'.join(L) + '\n' + txt[m.end(2):]


def main(src):
    for sx, arq in (('m', 'skin_data.c'), ('f', 'skin_data_c.c')):
        p = src + '/' + arq
        t = open(p).read()
        if MARCA in t:
            print(arq, 'ja estava virado')
            continue
        cx, cy = EIXO[sx]
        for k in (3, 4, 5, 6):
            n = 'hero_%s_e%d' % (sx, k)
            t = troca(t, n + '_pos', lambda v: np.stack([cx - (v[:, 1] - cy), cy + (v[:, 0] - cx), v[:, 2]], 1), lambda x: '%.6ff' % x)
            t = troca(t, n + '_nrm', lambda v: np.stack([-v[:, 1], v[:, 0], v[:, 2]], 1), lambda x: '%d' % round(x))
        i = t.index('\n', t.index('#include'))
        t = t[:i + 1] + MARCA + '\n' + t[i + 1:]
        open(p, 'w').write(t)
        print(arq, 'ok')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'src')
