#!/bin/sh
# mostra, em avisos do GitHub Actions, o que a etapa "DESENHO DOS OBJETOS" chama no programa do PS2 e quem pode dormir
P=mips64r5900el-ps2-elf-
E=$1
diz() { t=$1; awk 'BEGIN{ORS=""} {gsub(/%/,"%25"); print $0 "%0A"}' | cut -c1-4000 | sed "s/^/::$2 title=$t::/"; echo; }
$P""objdump -d --no-show-raw-insn $E > /tmp/d.txt
# arestas: funcao chamada
awk '/^[0-9a-f]+ <.*>:$/ { f=$2; gsub(/[<>:]/,"",f); next }
     /\t(jal|j|bal|b|beqz|bnez)\t/ { if (match($0,/<[^>]*>/)) { g=substr($0,RSTART+1,RLENGTH-2); sub(/\+0x.*/,"",g); if (g!=f) print f, g } }
     /\tjalr\t/ { print f, "*jalr*" }' /tmp/d.txt | sort -u > /tmp/g.txt
awk '$2 ~ /^(WaitSema|SleepThread|DeleteSema|CreateSema|SignalSema|ExitThread|TerminateThread|SuspendThread|ChangeThreadPriority|DIntr|EIntr)$/ {a[$2]=a[$2] " " $1} END{for(k in a) print k ":" a[k]}' /tmp/g.txt | diz quem_dorme notice
awk -v ini=world_draw_objects '{ n[$1]++; e[$1, n[$1]]=$2 } END { q[1]=ini; v[ini]="-"; qt=1; for (i=1;i<=qt;i++) { a=q[i]; for (k=1;k<=n[a];k++) { b=e[a,k]; if (!(b in v)) { v[b]=a; q[++qt]=b } } } for (i=1;i<=qt;i++) print q[i] "<" v[q[i]] }' /tmp/g.txt > /tmp/alc.txt
wc -l < /tmp/alc.txt | diz alcance_n notice
sed -n 1,95p /tmp/alc.txt | diz alcance1 notice
sed -n 96,190p /tmp/alc.txt | diz alcance2 notice
sed -n 191,290p /tmp/alc.txt | diz alcance3 notice
# armadilhas (teq) e acessos de 128 bits nas funcoes alcancadas
sed 's/<.*//' /tmp/alc.txt > /tmp/fa.txt
awk 'NR==FNR { q[$1]=1; next } /^[0-9a-f]+ <.*>:$/ { f=$2; gsub(/[<>:]/,"",f); next } (f in q) && /\t(teq|tne|tge|tlt|tgeu|tltu|break|add|sub|addi)\t/ { t[f]++ } (f in q) && /\t(lq|sq)\t/ { s[f]++ } END { for (k in t) printf "%s teq%d ", k, t[k]; print ""; for (k in s) printf "%s q%d ", k, s[k]; print "" }' /tmp/fa.txt /tmp/d.txt | diz armadilhas notice
awk '/^[0-9a-f]+ <(WaitSema|SleepThread|memset|calloc|free|malloc|memalign|GetThreadId|__assert_func|FlushCache|SyncDCache|DIntr|EIntr)>:$/ {p=14} p>0 {print; p--}' /tmp/d.txt | sed 's/^ *//' | diz chamadas notice
