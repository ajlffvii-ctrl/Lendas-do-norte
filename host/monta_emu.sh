#!/bin/bash
# monta_emu.sh PASTA_DO_PS2SDK [saida] [flags]: o simulador do PC com a VU1 de verdade (host/vu1_emu.c). Precisa do codigo do PS2SDK (ee/packet2 e os
# cabecalhos); sem PIE, para os ponteiros caberem nas cadeias DMA
S=$(cd "$(dirname "$0")/.." && pwd); K=$1; O=${2:-$S/host/lendas_emu}; F="$3"; D=${O}_obj; mkdir -p "$D"
I=""; for d in common/include ee/kernel/include ee/rpc/pad/include ee/libcglue/include ee/packet2/include ee/dma/include ee/draw/include ee/graph/include ee/math3d/include ee/packet/include; do I="$I -I$K/$d"; done
python3 $S/tools/vu_c.py $S/src/vu1_draw.vsm $D/vu1_prog.h || exit 1
L=$(sed -n '/^host:/,/^$/p' $S/Makefile | grep -o 'src/[a-z0-9_]*\.c')
for f in $L host/platform_host.c host/audio_host.c; do o=$D/$(basename $f .c).o
  if [ ! -f $o ] || [ $S/$f -nt $o ]; then echo "$S/$f $o"
  elif case $f in *_data*) false;; *) true;; esac && [ -n "$(find $S/src -name '*.h' -newer $o | head -1)" ]; then echo "$S/$f $o"; fi; done |
  xargs -P2 -r -L1 sh -c 'gcc -std=c99 -O2 -w -fno-pie '"$F"' -DHOST_BUILD -DVU1_EMU -I'$S'/src -I'$S'/host -c $0 -o $1' || exit 1
for f in packet2 packet2_vif; do gcc -std=gnu99 -O2 -w -fno-pie $F -D_EE $I -c $K/ee/packet2/src/$f.c -o $D/$f.o || exit 1; done
gcc -std=gnu99 -O2 -w -fno-pie -fno-strict-aliasing $F -D_EE -DHOST_BUILD -DVU1_EMU -I$D -I$S/src $I -c $S/host/vu1_emu.c -o $D/vu1_emu.o || exit 1
gcc -no-pie $F -o $O $D/*.o -lm
