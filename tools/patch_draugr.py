#!/usr/bin/env python3
"""Troca o corpo dos mortos-vivos em src/skin_data*.c pelo de tools/build_clothes.py (outfit_data_z.c): sai a malha antiga do
draugr, ficam os clipes, as ancoras e o esqueleto. O modelo passa a usar os ossos de junta das roupas (cotovelos e joelhos).
Rodar uma vez, depois de build_zombie.py e patch_roupas.py. Uso: python3 patch_draugr.py [dir_src]"""
import glob
import os
import re
import sys


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")
    a = b = 0
    for f in sorted(glob.glob(os.path.join(src, "skin_data*.c"))):
        t = open(f).read(); a += len(t)
        t = re.sub(r"^extern const (?:unsigned |signed )?\w+ draugr_p\d_l\d(?:_\w+)?(?:\[\])?;\n", "", t, flags=re.M)
        t = re.sub(r"^const (?:unsigned |signed )?\w+ draugr_p\d_l\d(?:_\w+)?(?:\[\d+\])? = \{.*?\};\n", "", t, flags=re.M | re.S)
        t = re.sub(r"^const SkinPart draugr_parts\[1\] = .*?;\n",
                   "extern const SkinMesh of_m_zumbi[4];      /* outfit_data_z.c */\nconst SkinPart draugr_parts[1] = { { { &of_m_zumbi[1], &of_m_zumbi[2] } } };\n", t, flags=re.M)
        t = re.sub(r"^const SkinModel skin_draugr = \{([^}]*draugr_lower) \};\n",
                   r"extern const float outfit_joints_m[24];\nconst SkinModel skin_draugr = {\1, 0, outfit_joints_m };\n", t, flags=re.M)
        b += len(t)
        open(f, "w").write(t)
    print("fonte: %.0f KB -> %.0f KB" % (a / 1024.0, b / 1024.0))


if __name__ == "__main__":
    main()
