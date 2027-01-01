#!/bin/sh
# mostra, em avisos do GitHub Actions, a ordem das variaveis do vu1.c e das bibliotecas na memoria do PS2
P=mips64r5900el-ps2-elf-
E=$1
$P""nm -n -S --defined-only $E > /tmp/nm.txt
diz() { t=$1; awk 'BEGIN{ORS=""} {gsub(/%/,"%25"); print $0 "%0A"}' | cut -c1-4000 | sed "s/^/::$2 title=$t::/"; echo; }
{ $P""gcc --version | head -1; grep -n "aberto" /tmp/nm.txt; $P""size $E; } | diz versao notice
grep -A45 " aberto" /tmp/nm.txt | sed 's/^0*//' | diz depois_do_aberto notice
grep -B12 " aberto" /tmp/nm.txt | sed 's/^0*//' | diz antes_do_aberto notice
grep -B14 -A14 "__lock___malloc_recursive_mutex" /tmp/nm.txt | sed 's/^0*//' | diz vizinhos_da_trava notice
$P""objdump -d --no-show-raw-insn $E --disassemble=__retarget_lock_acquire_recursive | tail -45 | sed 's/^ *//' | diz trava_pega notice
$P""objdump -d --no-show-raw-insn $E --disassemble=__retarget_lock_release_recursive | tail -60 | sed 's/^ *//' | diz trava_solta notice
$P""nm -n -S src/vu1.o | grep -i " b " | sed 's/^0*//' | head -90 | diz bss_vu1 notice
$P""nm -n -S src/platform_ps2.o | grep -i " b " | sed 's/^0*//' | head -90 | diz bss_plat notice
$P""nm -n -S src/world.o | grep -i " b " | sed 's/^0*//' | head -90 | diz bss_world notice
