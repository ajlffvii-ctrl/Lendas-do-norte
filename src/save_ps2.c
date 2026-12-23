/* Lendas do Norte - jogo salvo no Memory Card (slot 1)
   Pasta mc0:LENDASDONORTE com icon.sys e lendas.ico (o que o navegador do PS2 mostra: escudo e titulo)
   e DADOS.BIN (o progresso). Usa os modulos MCMAN/MCSERV da ROM do console. */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <kernel.h>
#include <loadfile.h>
#include <libmc.h>
#include "platform.h"

extern const unsigned char save_icon_sys[], save_icon_ico[];
extern const int save_icon_sys_size, save_icon_ico_size;

#define MC_DIR "LENDASDONORTE"
#define MC_NEED_KB 40          /* icone (33 KB) + dados + pasta */

static int mc_state = -1;      /* -1 = nao iniciado, 0 = falhou, 1 = pronto */
static const char *mc_err = "";

int plat_save_init(void)
{
    if (mc_state >= 0) return mc_state;
    mc_state = 0;
    if (SifLoadModule("rom0:MCMAN", 0, NULL) < 0) return 0;
    if (SifLoadModule("rom0:MCSERV", 0, NULL) < 0) return 0;
    if (mcInit(MC_TYPE_MC) < 0) return 0;
    mc_state = 1;
    return 1;
}

/* cartao de PS2 no slot 1? devolve KB livres + 1 (0 = sem cartao) */
static int card_free(void)
{
    int type = 0, freec = 0, format = 0, ret = -10, k;
    if (plat_save_init() != 1) { mc_err = "MEMORY CARD INDISPONÍVEL"; return 0; }
    for (k = 0; k < 3; k++) {          /* a primeira leitura depois de trocar o cartao devolve -1 */
        mcGetInfo(0, 0, &type, &freec, &format);
        mcSync(0, NULL, &ret);
        if (ret == 0) break;
    }
    if (ret < -1 || type != MC_TYPE_PS2) { mc_err = "SEM MEMORY CARD DE PS2 NO SLOT 1"; return 0; }
    return freec + 1;
}

static int write_file(const char *name, const void *data, int size)
{
    char path[64];
    int fd, n;
    snprintf(path, sizeof(path), "mc0:" MC_DIR "/%s", name);
    fd = open(path, O_WRONLY | O_CREAT);
    if (fd < 0) return 0;
    n = (int)write(fd, data, (size_t)size);
    close(fd);
    return n == size;
}

static int read_file(const char *name, void *data, int size)
{
    char path[64];
    int fd, n;
    snprintf(path, sizeof(path), "mc0:" MC_DIR "/%s", name);
    fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    n = (int)read(fd, data, (size_t)size);
    close(fd);
    return n;
}

int plat_save_write(const void *data, int size)
{
    int fr, ret, r = 0;
    char probe[4];
    plat_watchdog_hold(1);             /* gravar leva uns segundos: o vigia nao conta como travado */
    fr = card_free();
    if (fr) {
        if (read_file("DADOS.BIN", probe, 4) < 0 && fr - 1 < MC_NEED_KB) {
            mc_err = "MEMORY CARD CHEIO (PRECISA DE 40 KB)";
            r = -1;
        } else {
            mcMkDir(0, 0, MC_DIR);
            mcSync(0, NULL, &ret);     /* -4: a pasta ja existe */
            if (write_file("icon.sys", save_icon_sys, save_icon_sys_size) &&
                write_file("lendas.ico", save_icon_ico, save_icon_ico_size) &&
                write_file("DADOS.BIN", data, size))
                r = 1;
            else mc_err = "ERRO AO GRAVAR NO MEMORY CARD";
        }
    }
    plat_watchdog_hold(0);
    return r;
}

int plat_save_read(void *data, int size)
{
    int n = 0;
    plat_watchdog_hold(1);
    if (card_free()) {
        n = read_file("DADOS.BIN", data, size);
        if (n < 0) { mc_err = "NENHUM JOGO SALVO NO MEMORY CARD"; n = 0; }
    }
    plat_watchdog_hold(0);
    return n;
}

const char *plat_save_error(void) { return mc_err; }
