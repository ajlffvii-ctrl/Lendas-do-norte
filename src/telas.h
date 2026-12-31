/* Lendas do Norte - HUD, menus e telas. E parte de game.c (incluido so por ele): usa as variaveis do jogo.
   Medidas em pontos de 1280x896 (ver ui.h) */

#define C_FRACA   cor_a(UC_TINTA, 0.66f)
#define C_MEIA    cor_a(UC_TINTA, 0.80f)
#define DEG15     0.2617994f

static float tela_t;               /* ha quanto tempo a tela atual esta aberta (para aparecer suave) */
static float tela_dt;              /* duracao do quadro de verdade (o jogo pode estar parado) */
static float suave(float t) { t = clampf(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
static float chega(float a, float b, float v) { return a + (b - a) * clampf(v * tela_dt, 0.0f, 1.0f); }      /* a vai ate b */

/* setas do direcional ou do analogico esquerdo, uma vez por toque */
static int seta(const Input *in, unsigned pressed, int *lado)
{
    int up = (pressed & BTN_UP) || (in->ly < -0.6f && prev_ly >= -0.6f);
    int down = (pressed & BTN_DOWN) || (in->ly > 0.6f && prev_ly <= 0.6f);
    int left = (pressed & BTN_LEFT) || (in->lx < -0.6f && prev_lx >= -0.6f);
    int right = (pressed & BTN_RIGHT) || (in->lx > 0.6f && prev_lx <= 0.6f);
    prev_lx = in->lx; prev_ly = in->ly;
    if (lado) *lado = right ? 1 : left ? -1 : 0;
    return down ? 1 : up ? -1 : 0;
}

/* ---------- atalhos do direcional ---------- */
/* item (IT_*) ou pocao em cada direcao: cima, direita, baixo, esquerda; -1 = vazio */
enum { SC_CURA = 64, SC_VIGOR, SC_MAGIA };
static int atalho[4] = { SC_CURA, IT_BOW_HUNT, SC_MAGIA, SC_VIGOR };
static float atalho_t[4];          /* piscada curta de quando e usado */

static const signed char item_icone[N_ITEMS] = {
    IC_TR_VIAJANTE, IC_TR_COURO, IC_TR_MALHA, IC_TR_ACO, -1, -1, -1, -1, IC_ESP_FERRO, IC_ESP_ACO, IC_MACHADO, IC_MACA,
    IC_ESC_MADEIRA, IC_ESC_FERRO, IC_ARCO_CACA, IC_ARCO_LONGO, IC_TR_CACADOR, IC_TR_LINHO, IC_TR_LA, IC_CAPUZ
};
static int at_icone(int s) { return s == SC_CURA ? IC_POC_CURA : s == SC_VIGOR ? IC_POC_VIGOR : s == SC_MAGIA ? IC_POC_MAGIA : s >= 0 && s < N_ITEMS ? item_icone[s] : -1; }
static const char *at_nome(int s) { return s == SC_CURA ? "POÇÃO DE CURA" : s == SC_VIGOR ? "POÇÃO DE VIGOR" : s == SC_MAGIA ? "POÇÃO DE MAGIA" : items[s].name; }
static int at_qtd(int s)           /* -1 = nao se conta */
{
    if (s >= SC_CURA) return s == SC_CURA ? pl.potions : s == SC_VIGOR ? pl.spots : pl.mpots;
    return s >= 0 && items[s].cat == EQ_BOW ? pl.arrows : -1;
}
static int at_ativo(int s)         /* em uso agora */
{
    if (s < 0 || s >= N_ITEMS || equipped[items[s].cat] != s) return 0;
    return items[s].cat == EQ_BOW ? pl.bow_mode : items[s].cat == EQ_WEAPON ? !pl.bow_mode && pl.drawn : 1;
}

static void atalho_padrao(void)
{
    atalho[0] = SC_CURA; atalho[1] = equipped[EQ_BOW] >= 0 ? equipped[EQ_BOW] : -1; atalho[2] = SC_MAGIA; atalho[3] = SC_VIGOR;
}

/* item ja esta noutra direcao: os dois trocam de lugar */
static void atalho_poe(int k, int s)
{
    int i;
    for (i = 0; i < 4; i++) if (i != k && atalho[i] == s) atalho[i] = atalho[k];
    atalho[k] = atalho[k] == s ? -1 : s;
    atalho_t[k] = 0.35f;
}

/* arco trocado no menu ou na loja: o atalho do arco antigo passa a ser do novo */
static void atalho_arco(int novo)
{
    int i, ja = 0;
    for (i = 0; i < 4; i++) ja |= atalho[i] == novo;
    for (i = 0; i < 4 && !ja; i++) if (atalho[i] >= 0 && atalho[i] < N_ITEMS && items[atalho[i]].cat == EQ_BOW) { atalho[i] = novo; ja = 1; }
}

/* o arco vira a arma da vez (1) ou da lugar a espada (0). Quem saca e guarda e o Quadrado; armado, a troca se completa sozinha */
static void arma_arco(int on)
{
    static int dica;
    if (on && equipped[EQ_BOW] < 0) return;
    if (on && !pl.bow_mode && !pl.drawn && dica < 2) { dica++; msg_push("Quadrado: sacar o arco   R1: puxar a corda"); }
    pl.bow_mode = on;
}

static int beber(int s)
{
    int *n = s == SC_CURA ? &pl.potions : s == SC_VIGOR ? &pl.spots : &pl.mpots;
    float *v = s == SC_CURA ? &pl.hp : s == SC_VIGOR ? &pl.sp : &pl.mp, m = s == SC_CURA ? pl.maxhp : s == SC_VIGOR ? pl.maxsp : pl.maxmp;
    static const char *const sem[3] = { "Sem poções de cura", "Sem poções de vigor", "Sem poções de magia" };
    static const char *const ok[3] = { "Poção de cura: +50 de vida", "Poção de vigor: +80 de vigor", "Poção de magia: +50 de magia" };
    if (*n <= 0) { msg_push(sem[s - SC_CURA]); return 0; }
    if (*v >= m) return 0;
    (*n)--;
    *v = clampf(*v + (s == SC_VIGOR ? 80.0f : 50.0f), 0.0f, m);
    if (state == ST_PLAY) {
        msg_push(ok[s - SC_CURA]);
        spawn_particles(v3(pl.x, pl.y + 1.2f, pl.z), 8, s == SC_CURA ? col(240, 80, 90) : s == SC_VIGOR ? col(90, 210, 100) : col(90, 130, 250), 2.5f);
    }
    return 1;
}

/* direcional durante o jogo. livre: o heroi pode trocar de arma agora */
static void atalho_usa(int k, int livre)
{
    int s = atalho[k], c;
    atalho_t[k] = 0.35f;
    if (s < 0) { msg_push("Atalho vazio: escolha no menu de equipamentos"); return; }
    if (s >= SC_CURA) { beber(s); return; }
    if (!owned[s]) return;
    c = items[s].cat;
    if (c == EQ_BOW) {                                     /* escolhe o arco, ou volta para a espada; armado, uma arma da lugar a outra */
        if (!livre) return;
        if (equipped[EQ_BOW] != s) { equip_item(s); pl.bow_mode = 0; }
        arma_arco(!pl.bow_mode);
    } else if (c == EQ_WEAPON) {
        if (!livre) return;
        if (equipped[EQ_WEAPON] == s && !pl.bow_mode) { start_draw(!pl.drawn); return; }      /* a mesma arma: saca ou guarda */
        if (equipped[EQ_WEAPON] != s) { pl.drawn = 0; equip_item(s); }
        if (pl.bow_in) { pl.bow_mode = 0; return; }        /* o arco volta para as costas e a arma sai em seguida (update_player) */
        pl.bow_mode = 0;
        start_draw(1);
    } else if (c == EQ_SHIELD || c == EQ_HOOD) {
        if (c == EQ_SHIELD && !livre) return;
        if (equipped[c] == s) equipped[c] = -1; else equip_item(s);
    } else equip_item(s);
}

/* ---------- pecas do HUD ---------- */
static float compass_x(float wx, float wz)
{
    float d = wrap_angle(atan2f(wx - pl.x, wz - pl.z) - cam_yaw);
    return fabsf(d) > 1.40f ? -1.0f : 640.0f - d * 200.0f;
}

static void marca_tri(float x, float y, float w, float h, Cor c, Cor b)
{
    float p[3][2], q[3][2];
    p[0][0] = x; p[0][1] = y - 2.6f; p[1][0] = x + w + 2.6f; p[1][1] = y + h + 1.6f; p[2][0] = x - w - 2.6f; p[2][1] = y + h + 1.6f;
    q[0][0] = x; q[0][1] = y; q[1][0] = x + w; q[1][1] = y + h; q[2][0] = x - w; q[2][1] = y + h;
    ui_poli((const float (*)[2])p, 3, b);
    ui_poli((const float (*)[2])q, 3, c);
}

static void hud_bussola(void)
{
    static const char *const nome[8] = { "S", "SE", "L", "NE", "N", "NO", "O", "SO" };
    float ox, oz, x;
    int i;
    ui_faixa(280, 42, 720, 40, cor(7, 9, 12, 158), 0.22f, 0.78f);
    ui_fio(280, 42, 720, cor_a(UC_TINTA, 0.85f), 0.18f, 0.82f);
    ui_fio(280, 82, 720, cor_a(UC_TINTA, 0.85f), 0.18f, 0.82f);
    ui_losango(640, 42, 6, UC_TINTA);
    for (i = 0; i < 24; i++) {
        float d = wrap_angle((float)i * DEG15 - cam_yaw), f;
        if (fabsf(d) > 1.40f) continue;
        x = 640.0f - d * 200.0f;
        f = clampf((1.42f - fabsf(d)) / 0.35f, 0.0f, 1.0f);
        if (i % 3) { Cor c = cor_a(UC_TINTA, f * 0.55f); ui_linha_v(x, 57, 10, c, c); }
        else {
            int k = i / 3, um = !(k & 1);
            ui_texto(x, 62, um ? 28.0f : 19.0f, nome[k], cor_a(k == 4 ? cor(240, 178, 126, 255) : cor(244, 241, 232, 255), f * (um ? 1.0f : 0.85f)), 1, 0.02f);
        }
    }
    for (i = 0; i < n_en; i++) {                         /* inimigos em alerta */
        if (!en[i].alive || !en[i].aggro || dist2d(pl.x, pl.z, en[i].x, en[i].z) > 30.0f) continue;
        x = compass_x(en[i].x, en[i].z);
        if (x >= 0.0f) { ui_losango(x, 82, 8.2f, cor(32, 6, 4, 255)); ui_losango(x, 82, 6.2f, cor(216, 69, 58, 255)); }
    }
    for (i = 0; i < N_SQ; i++) {                         /* missoes das vilas */
        float qx, qz;
        if (!sq_target(i, &qx, &qz) || (x = compass_x(qx, qz)) < 0.0f) continue;
        marca_tri(x, 70, 8, 12, cor(143, 190, 242, 255), cor(10, 20, 32, 255));
    }
    if (objective_pos(&ox, &oz) && (x = compass_x(ox, oz)) >= 0.0f) marca_tri(x, 70, 9, 13, UC_OURO2, cor(26, 18, 6, 255));
}

static void quadradinho(float x, float y, float r, Cor fundo, Cor borda, float esp)      /* losango grande: fundo e contorno */
{
    float p[4][2];
    p[0][0] = x; p[0][1] = y - r; p[1][0] = x + r; p[1][1] = y; p[2][0] = x; p[2][1] = y + r; p[3][0] = x - r; p[3][1] = y;
    ui_poli((const float (*)[2])p, 4, fundo);
    ui_traco(x, y - r, x + r, y, esp, borda); ui_traco(x + r, y, x, y + r, esp, borda);
    ui_traco(x, y + r, x - r, y, esp, borda); ui_traco(x - r, y, x, y - r, esp, borda);
}

/* o direcional com os quatro atalhos; escolhe = 1: esperando a direcao (menu de equipamentos) */
static void hud_atalhos(float cx, float cy, int escolhe)
{
    static const signed char D[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
    static const signed char Q[4][2] = { { 20, 18 }, { 12, 21 }, { 20, 18 }, { 18, 19 } };
    int k;
    for (k = 0; k < 4; k++) {
        float x = cx + (float)D[k][0] * 47.0f, y = cy + (float)D[k][1] * 47.0f, f = clampf(atalho_t[k] / 0.35f, 0.0f, 1.0f);
        int s = atalho[k], ic = at_icone(s), q = at_qtd(s), on = at_ativo(s) && !escolhe;
        Cor fundo = cor_mix(cor(9, 12, 16, 148), cor(214, 190, 130, 168), f * 0.6f), borda = on || escolhe || f > 0.0f ? UC_OURO2 : cor_a(UC_TINTA, 0.8f);
        quadradinho(x, y, 41, fundo, borda, on || escolhe ? 2.2f : 1.8f);
        if (atalho_t[k] > 0.0f) atalho_t[k] -= tela_dt;
        if (ic < 0) continue;
        ui_icone_q(ic, x, y - 1.0f, 54, q == 0 ? 0.36f : 1.0f, q == 0);
        if (q >= 0) {
            char b[12];
            sprintf(b, "%d", q > 999 ? 999 : q);
            ui_texto(x + (float)Q[k][0], y + (float)Q[k][1], 25, b, q == 0 ? UC_FALTA : UC_TINTA, 1, 0.0f);
        }
    }
    ui_traco(cx, cy - 9.0f, cx, cy + 9.0f, 3.2f, UC_TINTA); ui_traco(cx - 9.0f, cy, cx + 9.0f, cy, 3.2f, UC_TINTA);
}

/* vida que acabou de sair: fica clara na barra por um instante */
static float fant[4];
static float barra_rastro(int i, float v) { fant[i] = v >= fant[i] ? v : fmaxf(v, fant[i] - 0.45f * tela_dt); return fant[i]; }

static void hud_barras(void)
{
    ui_leque(1280, 896, 520, 300, 180, 270, cor(0, 0, 0, 110));
    ui_barra(948, 784, 270, 11, pl.hp / pl.maxhp, barra_rastro(0, pl.hp / pl.maxhp), UC_VIDA);
    ui_barra(948, 811, 270, 11, pl.sp / pl.maxsp, -1.0f, UC_VIGOR);
    ui_barra(948, 838, 270, 11, pl.mp / pl.maxmp, -1.0f, UC_MAGIA);
}

static void hud_chefe(void)
{
    int i;
    for (i = 0; i < n_en; i++) {
        const Enemy *e = &en[i];
        float v = e->hp / e->maxhp;
        if (!e->boss || !e->alive || !e->aggro || dist2d(pl.x, pl.z, e->x, e->z) > 30.0f) continue;
        ui_texto(640, 124, 27, "SENHOR DRAUGR", UC_TINTA, 1, 0.24f);
        ui_barra(310, 158, 660, 9, v, barra_rastro(1, v), UC_CHEFE);
        ui_losango(300, 158, 7, UC_TINTA); ui_losango(980, 158, 7, UC_TINTA);
        return;
    }
    fant[1] = 1.0f;
}

/* barra pequena acima da cabeca: o alvo travado e quem levou um golpe ha pouco */
static void hud_inimigos(void)
{
    static float antes[MAX_EN], ver[MAX_EN], f[MAX_EN];
    int i;
    for (i = 0; i < n_en; i++) {
        const Enemy *e = &en[i];
        float v = e->hp / e->maxhp, sx, sy, d, y;
        if (v < antes[i] - 0.001f) { ver[i] = 3.0f; if (f[i] < antes[i]) f[i] = antes[i]; }
        antes[i] = v;
        if (v >= f[i]) f[i] = v; else f[i] = fmaxf(v, f[i] - 0.7f * tela_dt);
        if (ver[i] > 0.0f) ver[i] -= tela_dt;
        if (!e->alive || e->boss || (lock_t != i && ver[i] <= 0.0f)) continue;
        d = dist2d(pl.x, pl.z, e->x, e->z);
        y = e->y + (kinds[e->type].beast ? target_height(e) + 0.75f : 2.05f);
        if (d > 26.0f || !r_project(v3(e->x, y, e->z), &sx, &sy)) continue;
        sx *= 1280.0f / (float)plat_width(); sy *= 896.0f / (float)plat_height();
        if (sy < 196.0f) sy = 196.0f;
        ui_modo(lock_t == i ? 1.0f : clampf(ver[i] * 2.0f, 0.0f, 1.0f), 0, 0);
        ui_barra(sx - 58.0f, sy, 116, 4, v, f[i], UC_VIDA);
        if (lock_t == i) {
            char nm[32];
            sprintf(nm, "%s  %d", kinds[e->type].name, e->lvl);
            ui_texto(sx, sy - 22.0f, 20, nm, C_MEIA, 1, 0.08f);
        }
        ui_modo(1, 0, 0);
    }
}

static void hud_mira(void)
{
    float sx, sy, e = 1280.0f / (float)plat_width();
    if (pl.aim_t > 0.0f) {                               /* arco: fecha conforme a corda e puxada */
        float k = clampf((pl.aim_t - 0.2f) / 0.7f, 0.0f, 1.0f), g = 6.0f + 18.0f * (1.0f - k);
        Cor c = k >= 1.0f ? UC_OURO2 : UC_TINTA;
        ui_traco(640 - g - 14, 448, 640 - g, 448, 2.6f, c); ui_traco(640 + g, 448, 640 + g + 14, 448, 2.6f, c);
        ui_traco(640, 448 - g - 14, 640, 448 - g, 2.6f, c); ui_traco(640, 448 + g, 640, 448 + g + 14, 2.6f, c);
        return;
    }
    if (lock_t < 0) { if (cam_mode == 0) { ui_losango(640, 448, 5.0f, cor(0, 0, 0, 110)); ui_losango(640, 448, 3.2f, cor_a(UC_BRANCO, 0.8f)); } return; }
    if (!r_project(v3(en[lock_t].x, en[lock_t].y + target_height(&en[lock_t]), en[lock_t].z), &sx, &sy)) return;
    sx *= e; sy *= e;
    ui_traco(sx, sy - 12, sx + 12, sy, 2.4f, UC_BRANCO); ui_traco(sx + 12, sy, sx, sy + 12, 2.4f, UC_BRANCO);
    ui_traco(sx, sy + 12, sx - 12, sy, 2.4f, UC_BRANCO); ui_traco(sx - 12, sy, sx, sy - 12, 2.4f, UC_BRANCO);
    ui_losango(sx, sy, 4, UC_BRANCO);
}

static float hud_alfa = 1.0f;   /* < 1 so no fim da cutscene, o HUD entrando suave */
static void hud_avisos(void)
{
    float y = 214;
    int i;
    for (i = 0; i < MAX_MSG; i++) {                      /* mensagens: a mais nova em cima */
        float a = clampf(msg_t[i] / 0.5f, 0.0f, 1.0f) * clampf((4.0f - msg_t[i]) / 0.2f, 0.0f, 1.0f) * (i == 0 ? 1.0f : 0.72f);
        if (msg_t[i] <= 0.0f) continue;
        ui_losango(72, y, 5, cor_a(UC_OURO2, a));
        ui_texto(90, y, 25, msgs[i], cor_a(UC_TINTA, a), 0, 0.03f);
        y += 36;
    }
    if (notice_t > 0.0f) {                               /* aviso grande: "NOVA MISSAO: X" vira duas linhas */
        const char *p = strstr(notice, ": "), *t = p ? p + 2 : notice;
        float a = suave((3.0f - notice_t) / 0.4f) * suave(notice_t / 0.6f), c = 46.0f, w = ui_largura(c, t, 0.16f);
        if (w > 1040.0f) { c *= 1040.0f / w; w = 1040.0f; }
        ui_modo(a * hud_alfa, 0, 0);
        if (p) {
            char b[64];
            int n = (int)(p - notice);
            memcpy(b, notice, (size_t)n); b[n] = 0;
            ui_texto(640, 236, 25, b, UC_OURO, 1, 0.24f);
        }
        ui_faixa(640 - w * 0.5f - 140, 252, w + 280, 72, cor(6, 8, 11, 104), 0.28f, 0.72f);
        ui_texto(640, 286, c, t, UC_TINTA, 1, 0.16f);
        ui_fio(640 - 210, 326, 420, cor_a(UC_TINTA, 0.8f), 0.4f, 0.6f);
        ui_losango(640, 326, 6, UC_TINTA);
        ui_modo(hud_alfa, 0, 0);
    }
}

/* botao e o que ele faz, no meio da tela */
static void hud_acao(const char *s)
{
    float w = ui_largura(27, s, 0.06f) + 42.0f;
    ui_faixa(640 - w * 0.5f - 90, 536, w + 180, 52, cor(6, 8, 11, 128), 0.25f, 0.75f);
    ui_botao("X", 640 - w * 0.5f, 562);
    ui_texto(640 - w * 0.5f + 42, 562, 27, s, UC_TINTA, 0, 0.06f);
}

static void draw_hud(float alfa)
{
    char buf[64];
    int i, c = near_chest();
    hud_alfa = alfa;
    ui_modo(alfa, 0, 0);
    ui_leque(0, 896, 520, 330, 270, 360, cor(0, 0, 0, 112));
    hud_bussola();
    hud_atalhos(158, 744, 0);
    hud_barras();
    hud_chefe();
    hud_inimigos();
    hud_mira();
    hud_avisos();
    {   /* objetivo: aparece embaixo da bussola por uns segundos quando muda */
        static int oq = -1, ow = -1;
        static float ot;
        float t;
        if (quest != oq || wolves_killed != ow) { oq = quest; ow = wolves_killed; ot = gtime; }
        t = gtime - ot;
        if (t >= 0.0f && t < 4.5f && fant[1] >= 1.0f) {
            ui_modo(alfa * suave(t / 0.4f) * suave((4.5f - t) / 0.6f), 0, 0);
            ui_texto(640, 116, 25, objective(), UC_TINTA, 1, 0.10f);
            ui_modo(alfa, 0, 0);
        }
    }
    if (near_npc()) hud_acao("FALAR COM BJORN");
    else if (near_villager() >= 0) {
        const Villager *v = &vil[near_villager()];
        sprintf(buf, "FALAR COM %s, %s", v->name, v->role);
        hud_acao(buf);
    } else if (c >= 0 || near_camp_chest() >= 0) hud_acao("ABRIR BAÚ");
    else if (near_axe()) hud_acao("PEGAR O MACHADO DE ERIK");
    for (i = 0; i < world_sign_count(); i++) {           /* placas da estrada: o nome aparece na tabua de perto */
        V3 p;
        const char *t = world_sign_label(i, &p);
        float d = dist2d(pl.x, pl.z, p.x, p.z), sx, sy, e = 1280.0f / (float)plat_width();
        if (d > 10.0f || !r_sphere_visible(p, 0.4f) || !r_project(p, &sx, &sy)) continue;
        ui_texto(sx * e, sy * e, d < 5.0f ? 27 : 21, t, cor_a(cor(250, 232, 176, 255), clampf((10.0f - d) * 0.5f, 0.0f, 1.0f)), 1, 0.06f);
    }
}

/* ---------- fundo dos menus com o heroi (equipamentos e criacao) ---------- */
/* azul da noite em cima, verde escuro embaixo; quase preto no lado da lista. Vai atras da cena 3D (q = 0) */
static void fundo_cor(float x, float y, SV *v)
{
    float k = suave((x - 0.30f) / 0.45f), t = clampf(y, 0.0f, 1.0f);
    Col c = t < 0.55f ? colmix(col(19, 25, 47), col(15, 21, 32), t / 0.55f) : colmix(col(15, 21, 32), col(23, 32, 31), (t - 0.55f) / 0.45f);
    c = colmix(col(9 + 3 * t, 12 + 3 * t, 17 + 1 * t), c, 0.18f + 0.82f * k);
    v->x = x * (float)plat_width(); v->y = y * (float)plat_height(); v->q = 0.0f;
    v->r = (unsigned char)c.r; v->g = (unsigned char)c.g; v->b = (unsigned char)c.b; v->f = 255; v->u = v->v = 0.0f;
}
static void fundo_menu(float cx, float cy, float rx)      /* sombra nos pes: centro e raio, em fracao da tela */
{
    SV a, b, c, d;
    int i, j;
    for (j = 0; j < 7; j++) for (i = 0; i < 8; i++) {
        fundo_cor((float)i / 8.0f, (float)j / 7.0f, &a); fundo_cor((float)(i + 1) / 8.0f, (float)j / 7.0f, &b);
        fundo_cor((float)i / 8.0f, (float)(j + 1) / 7.0f, &c); fundo_cor((float)(i + 1) / 8.0f, (float)(j + 1) / 7.0f, &d);
        plat_tri(&a, &b, &c); plat_tri(&b, &d, &c);
    }
    if (rx <= 0.0f) return;
    for (j = 0; j < 3; j++) for (i = 0; i < 20; i++) {
        static const float R[4] = { 0.0f, 0.34f, 0.68f, 1.0f }, E[4] = { 0.40f, 0.52f, 0.82f, 1.0f };
        SV p[4];
        int k;
        for (k = 0; k < 4; k++) {
            float t = (float)(i + (k & 1)) * 0.3141593f, r = R[j + (k >> 1)], e = E[j + (k >> 1)];
            fundo_cor(cx + cosf(t) * rx * r, cy + sinf(t) * rx * 0.30f * r, &p[k]);
            p[k].r = (unsigned char)((float)p[k].r * e); p[k].g = (unsigned char)((float)p[k].g * e); p[k].b = (unsigned char)((float)p[k].b * e);
        }
        plat_tri(&p[0], &p[1], &p[2]); plat_tri(&p[1], &p[3], &p[2]);
    }
}

/* faixa da linha escolhida */
static void linha_sel(float x, float y, float w, float h)
{
    ui_grad(x, y - h * 0.5f, w * 0.7f, h, cor_a(UC_TINTA, 0.22f), cor_a(UC_TINTA, 0.10f), cor_a(UC_TINTA, 0.22f), cor_a(UC_TINTA, 0.10f));
    ui_grad(x + w * 0.7f, y - h * 0.5f, w * 0.3f, h, cor_a(UC_TINTA, 0.10f), cor_a(UC_TINTA, 0.0f), cor_a(UC_TINTA, 0.10f), cor_a(UC_TINTA, 0.0f));
    ui_ret(x, y - h * 0.5f, 3, h, UC_OURO2);
}

/* girar e aproximar o heroi com o analogico direito (ou L2 e R2) */
static void gira_heroi(const Input *in, float dt)
{
    preview_yaw += in->rx * 2.5f * dt;
    if (in->buttons & BTN_L2) preview_yaw -= 2.0f * dt;
    if (in->buttons & BTN_R2) preview_yaw += 2.0f * dt;
    skin_play(&pl_sa, state == ST_EQUIP && pl.bow_mode ? CLIP_BW_RELAX : CLIP_IDLE, 0, 1.0f);
    pl.yaw = preview_yaw;
}

/* ---------- equipamentos ---------- */
enum { AB_TRAJES, AB_ARMAS, AB_ESCUDOS, AB_POCOES, N_AB };
static const char *const ab_nome[N_AB] = { "TRAJES", "ARMAS", "ESCUDOS", "POÇÕES" };
static int eq_ab, eq_row, eq_pega;                       /* aba, linha, esperando a direcao do atalho */
static float eq_y;                                       /* faixa da linha escolhida, deslizando */
static float eq_saved_yaw;
static int eq_back = ST_PAUSE;                           /* para onde volta ao fechar */

static int eq_list(int ab, int *out)
{
    int i, c, n = 0;
    if (ab == AB_POCOES) { out[0] = SC_CURA; out[1] = SC_VIGOR; out[2] = SC_MAGIA; return 3; }
    for (c = 0; c < EQ_NCAT; c++) {
        int de = c == EQ_ARMOR || c == EQ_HOOD || c == EQ_CAPE ? AB_TRAJES : c == EQ_SHIELD ? AB_ESCUDOS : AB_ARMAS;
        if (de != ab || (c == EQ_CAPE && !CAPES)) continue;
        for (i = 0; i < N_ITEMS; i++) if (owned[i] && items[i].cat == c) out[n++] = i;
    }
    return n;
}
static int eq_on(int s) { return s < N_ITEMS && equipped[items[s].cat] == s; }
/* equipado e em uso: das armas, so a da vez (a espada ou o arco) */
static int eq_vez(int s) { return eq_on(s) && (items[s].cat == EQ_BOW ? pl.bow_mode : items[s].cat == EQ_WEAPON ? !pl.bow_mode : 1); }
static int item_dano(int s) { return (int)((14.0f + (float)pl.level * 3.0f) * items[s].dmg + 0.5f); }

static void open_equip(void)
{
    eq_back = state;
    state = ST_EQUIP;
    eq_row = 0; eq_pega = 0; tela_t = 0.0f; eq_y = 0.0f;
    eq_saved_yaw = pl.yaw;
    preview_yaw = cam_yaw + PI_F - 0.18f;                /* heroi de frente para a camera */
}

static void update_equip(const Input *in, unsigned pressed, float dt)
{
    int list[N_ITEMS + 4], n = eq_list(eq_ab, list), lado, v;
    if (in->buttons & BTN_SQUARE) {                      /* quadrado + direcional: poe no atalho */
        int k = (pressed & BTN_UP) ? 0 : (pressed & BTN_RIGHT) ? 1 : (pressed & BTN_DOWN) ? 2 : (pressed & BTN_LEFT) ? 3 : -1;
        eq_pega = 1;
        if (k >= 0 && n) atalho_poe(k, list[eq_row]);
        gira_heroi(in, dt);
        prev_lx = in->lx; prev_ly = in->ly;
        return;
    }
    eq_pega = 0;
    v = seta(in, pressed, &lado);
    if (pressed & BTN_L1) lado = -1;
    if (pressed & BTN_R1) lado = 1;
    if (lado) { eq_ab = (eq_ab + N_AB + lado) % N_AB; eq_row = 0; eq_y = 0.0f; n = eq_list(eq_ab, list); }
    if (n) {
        if (v) { eq_row = (eq_row + n + v) % n; }
        if (eq_row >= n) eq_row = 0;
        if (pressed & BTN_CROSS) {
            int s = list[eq_row];
            if (s >= SC_CURA) beber(s);
            else if (eq_vez(s)) {                                    /* tirar */
                equipped[items[s].cat] = -1;
                if (items[s].cat == EQ_BOW) pl.bow_mode = 0;
            } else {                                                 /* vestir; arma: passa a ser a da vez */
                if (!eq_on(s)) { equip_item(s); if (items[s].cat == EQ_BOW) atalho_arco(s); }
                if (items[s].cat == EQ_BOW) pl.bow_mode = 1;
                else if (items[s].cat == EQ_WEAPON) pl.bow_mode = 0;
            }
        }
    }
    gira_heroi(in, dt);
    if (pressed & (BTN_CIRCLE | BTN_START | BTN_TRIANGLE)) {
        pl.yaw = eq_saved_yaw;
        state = (pressed & BTN_START) ? ST_PLAY : eq_back;
        tela_t = 0.0f;
    }
}

/* linha "DEFESA 22 > 54 +32" */
static float compara(float x, float y, const char *nome, int de, int para, const char *un)
{
    char b[24];
    x += ui_texto(x, y, 25, nome, C_FRACA, 0, 0.09f) + 14.0f;
    if (de >= 0 && de != para) {
        Cor c = para > de ? UC_VERDE : UC_FALTA;
        sprintf(b, "%d", de); x += ui_texto(x, y, 31, b, C_MEIA, 0, 0.02f) + 12.0f;
        x += ui_texto(x, y, 31, "›", cor_a(UC_TINTA, 0.7f), 0, 0.0f) + 14.0f;
        sprintf(b, "%d%s", para, un); x += ui_texto(x, y, 33, b, c, 0, 0.02f) + 14.0f;
        sprintf(b, "%+d", para - de); x += ui_texto(x, y, 25, b, c, 0, 0.02f);
    } else { sprintf(b, "%d%s", para, un); x += ui_texto(x, y, 31, b, UC_TINTA, 0, 0.02f); }
    return x + 34.0f;
}

static void draw_equip(void)
{
    static const unsigned char ab_ic[N_AB] = { IC_TR_CACADOR, IC_ESP_ACO, IC_ESC_FERRO, IC_POC_CURA };
    int list[N_ITEMS + 4], n = eq_list(eq_ab, list), i;
    float h = n > 7 ? 50.0f : 56.0f, y, k = suave(tela_t / 0.22f);
    char buf[48];
    ui_modo(k, 0, 0);
    ui_texto(72, 84, 46, ab_nome[eq_ab], UC_TINTA, 0, 0.14f);
    sprintf(buf, "OURO %d", pl.gold);
    ui_texto(1208, 84, 26, buf, C_FRACA, 2, 0.09f);
    ui_botao("L1", 72, 162);
    ui_botao("R1", 460, 162);
    for (i = 0; i < N_AB; i++) {
        float x = 164.0f + (float)i * 84.0f;
        ui_icone_q(ab_ic[i], x, 160, 48, i == eq_ab ? 1.0f : 0.45f, 0);
        if (i == eq_ab) { ui_ret(x - 34, 195, 68, 3, UC_OURO2); ui_losango(x, 196.5f, 6, UC_OURO2); }
    }
    ui_linha(64, 207, 590, cor_a(UC_TINTA, 0.3f), cor_a(UC_TINTA, 0.3f));
    y = 248.0f - (56.0f - h) * 0.5f;
    if (n) {
        eq_y = chega(eq_y, (float)eq_row, 18.0f);
        linha_sel(64, y + eq_y * h, 590, h);
    } else ui_texto(72, y, 27, "Nada aqui ainda", C_FRACA, 0, 0.03f);
    for (i = 0; i < n; i++) {
        int s = list[i], q = s >= SC_CURA ? at_qtd(s) : items[s].dmg > 0.0f ? item_dano(s) : items[s].def;
        float yy = y + (float)i * h;
        Cor c = i == eq_row ? UC_BRANCO : C_MEIA;
        if (at_icone(s) >= 0) ui_icone_q(at_icone(s), 110, yy, h > 52.0f ? 48.0f : 44.0f, q == 0 ? 0.4f : 1.0f, q == 0);
        ui_texto(150, yy, 29, at_nome(s), c, 0, 0.05f);
        sprintf(buf, "%d", q);
        ui_texto(626, yy, 29, buf, q == 0 ? UC_FALTA : c, 2, 0.02f);
        if (eq_on(s)) ui_losango(562, yy, 7.5f, eq_vez(s) ? UC_OURO2 : cor_a(UC_OURO2, 0.38f));      /* apagado: equipada, mas a outra arma e a da vez */
    }
    if (n) {
        int s = list[eq_row], at = s < N_ITEMS ? equipped[items[s].cat] : -1;
        const char *d = s == SC_CURA ? "Restaura 50 de vida" : s == SC_VIGOR ? "Restaura 80 de vigor" : s == SC_MAGIA ? "Restaura 50 de magia" : items[s].desc;
        ui_linha(64, 655, 590, cor_a(UC_TINTA, 0.6f), cor_a(UC_TINTA, 0.0f));
        ui_paragrafo(72, 688, 575, 25, 30, d, C_MEIA, 0.02f, -1);
        y = ui_largura(25, d, 0.02f) > 575.0f ? 762.0f : 734.0f;
        if (s >= SC_CURA) compara(72, y, "VOCÊ TEM", -1, at_qtd(s), "");
        else if (items[s].dmg > 0.0f) {
            float x = compara(72, y, "DANO", at >= 0 ? item_dano(at) : -1, item_dano(s), "");
            x = compara(x, y, items[s].cat == EQ_BOW ? "PUXADA" : "RITMO", -1, (int)(items[s].speed * 100.0f + 0.5f), "%");
            if (items[s].cat == EQ_BOW) compara(x, y, "FLECHAS", -1, pl.arrows, "");
        } else compara(72, y, "DEFESA", at >= 0 ? items[at].def : 0, items[s].def, "");
    }
    ui_texto(1112, 560, 22, eq_pega ? "ESCOLHA A DIREÇÃO" : "ATALHOS", eq_pega ? UC_OURO2 : C_FRACA, 1, eq_pega ? 0.08f : 0.2f);
    hud_atalhos(1112, 676, eq_pega);
    ui_linha(64, 796, 1150, cor_a(UC_TINTA, 0.5f), cor_a(UC_TINTA, 0.0f));
    {
        int s = n ? list[eq_row] : -1;
        const char *const pe[] = { "X", s >= SC_CURA ? "BEBER" : s >= 0 && eq_vez(s) ? "TIRAR" : s >= 0 && eq_on(s) ? "USAR" : s >= 0 && items[s].dmg <= 0.0f && items[s].cat != EQ_SHIELD ? "VESTIR" : "EQUIPAR",
                                   "Q + D", "PÔR NO ATALHO", "O", "VOLTAR", 0 };
        static const char *const pd[] = { "R3", "GIRAR", 0 };
        ui_ajuda(72, 838, 0, pe);
        ui_ajuda(1208, 838, 1, pd);
    }
    ui_modo(1, 0, 0);
}

/* ---------- pausa ---------- */
enum { PM_CONTINUAR, PM_EQUIP, PM_MISSOES, PM_CONTROLES, PM_OPCOES, PM_SALVAR, N_PM };
static const char *const pm_nome[N_PM] = { "CONTINUAR", "EQUIPAMENTOS", "MISSÕES", "CONTROLES", "OPÇÕES", "SALVAR JOGO" };
static const char *const filtro_nome[4] = { "NENHUM", "SCANLINES", "CRT SUAVE", "QUENTE" };
#define N_OPC (3 + (vu1_ready() != 0))
static int pm_row, pm_dentro, op_row, salvar_em;         /* linha; dentro das opcoes; opcao; quadros ate gravar */
static float pm_y, pm_pag_t;
static char pm_msg[64];
static float pm_msg_t;

static void open_pause(void)
{
    state = ST_PAUSE;
    pm_row = pm_dentro = op_row = salvar_em = 0;
    pm_y = pm_msg_t = 0.0f; pm_pag_t = 1.0f; tela_t = 0.0f;
}

static void opcao_muda(int d)
{
    switch (op_row) {
    case 0: filtro = (filtro + 4 + d) % 4; break;
    case 1: cam_mode ^= 1; break;
    case 2: show_perf ^= 1; break;
    default: vu1_set_enabled(!vu1_enabled()); break;
    }
}

static void update_pause(const Input *in, unsigned pressed, float dt)
{
    int lado, v = seta(in, pressed, &lado);
    if (pm_msg_t > 0.0f) pm_msg_t -= dt;
    pm_pag_t += dt;
    if (salvar_em > 0) {                                 /* o quadro com "Salvando" ja apareceu */
        if (--salvar_em == 0) {
            const char *e = game_save();
            strncpy(pm_msg, e ? e : "Jogo salvo no Memory Card", 63); pm_msg[63] = 0;
            pm_msg_t = 4.0f;
        }
        return;
    }
    if (pressed & BTN_START) { state = ST_PLAY; return; }
    if (pressed & BTN_TRIANGLE) show_perf ^= 1;
    if (pm_dentro) {
        if (pressed & BTN_CIRCLE) { pm_dentro = 0; return; }
        if (v) op_row = (op_row + N_OPC + v) % N_OPC;
        if (lado || (pressed & BTN_CROSS)) opcao_muda(lado ? lado : 1);
        return;
    }
    if (pressed & BTN_CIRCLE) { state = ST_PLAY; return; }
    if (v) {
        int a = pm_row;
        pm_row = (pm_row + N_PM + v) % N_PM;
        if ((a >= PM_MISSOES && a <= PM_OPCOES) || (pm_row >= PM_MISSOES && pm_row <= PM_OPCOES)) pm_pag_t = 0.0f;      /* a pagina muda */
    }
    if (lado > 0 && pm_row == PM_OPCOES) { pm_dentro = 1; return; }
    if (!(pressed & BTN_CROSS)) return;
    switch (pm_row) {
    case PM_CONTINUAR: state = ST_PLAY; break;
    case PM_EQUIP: open_equip(); break;
    case PM_OPCOES: pm_dentro = 1; break;
    case PM_SALVAR: salvar_em = 2; break;
    default: break;
    }
}

static void emblema(float x, float y, float r, Cor c) { ui_quatro(UM_ESTRELA, x, y, r, c); }

static void divisa(float y) { ui_fio(560, y, 640, cor_a(UC_TINTA, 0.6f), 0.0f, 0.55f); ui_losango(564, y, 4, UC_TINTA); }

/* um passo de missao: 0 feito, 1 atual */
static void passo(float y, const char *s, int feito)
{
    if (feito) ui_masc_q(UM_CERTO, 561, y - 12, 26, 22, cor(159, 191, 138, 255), 0);
    else ui_losango(574, y, 8, UC_OURO2);
    ui_texto(600, y, feito ? 26 : 28, s, feito ? C_FRACA : UC_TINTA, 0, 0.03f);
}

static const char *const passos[6] = { "Fale com Bjorn em Pedrafria", "Cace os lobos da mata", "Volte e fale com Bjorn",
                                       "Acabe com os mortos de Valdrun", "Pegue o amuleto no baú", "Leve o amuleto a Bjorn" };
static int passo_atual(void) { return quest <= 2 ? quest : quest == 3 ? (boss_dead ? 4 : 3) : quest == 4 ? 5 : 6; }

static void pag_situacao(void)
{
    char b[48];
    int h, m, i, at = passo_atual(), ini;
    float y;
    static const char *const nb[3] = { "VIDA", "VIGOR", "MAGIA" };
    clock_hm(&h, &m);
    sprintf(b, "%02d:%02d", h, m);
    ui_texto(560, 122, 32, cur_place >= 0 ? world_place_name(cur_place) : "TERRAS SELVAGENS", UC_TINTA, 0, 0.07f);
    ui_texto(1200, 122, 30, b, UC_TINTA, 2, 0.04f);
    divisa(158);
    ui_quatro(UM_ANEL_G, 622, 246, 52.0f * (58.0f / 52.0f), cor_a(UC_TINTA, 0.28f));
    ui_arco(622, 246, 52, (float)pl.xp / (float)(pl.level * 60), UC_OURO2);
    sprintf(b, "%d", pl.level);
    ui_texto(622, 246, pl.level > 9 ? 46 : 54, b, UC_TINTA, 1, 0.0f);
    sprintf(b, "NÍVEL %d", pl.level);
    ui_texto(706, 226, 31, b, UC_TINTA, 0, 0.08f);
    sprintf(b, "XP %d / %d", pl.xp, pl.level * 60);
    ui_texto(706, 264, 23, b, C_FRACA, 0, 0.06f);
    for (i = 0; i < 3; i++) {
        static const char *const n[3] = { "OURO", "DEFESA", "DANO" };
        float x = 948.0f + 102.0f * (float)i;
        sprintf(b, "%d", i == 0 ? pl.gold : i == 1 ? armor_def() : (int)((14.0f + (float)pl.level * 3.0f) * weapon_dmg() + 0.5f));
        ui_texto(x, 226, 33, b, i == 0 ? UC_OURO : UC_TINTA, 1, 0.03f);
        ui_texto(x, 264, 21, n[i], C_FRACA, 1, 0.06f);
        if (i) ui_linha_v(x - 51.0f, 206, 72, cor_a(UC_TINTA, 0.22f), cor_a(UC_TINTA, 0.22f));
    }
    for (i = 0; i < 3; i++) {
        float v = i == 0 ? pl.hp : i == 1 ? pl.sp : pl.mp, mx = i == 0 ? pl.maxhp : i == 1 ? pl.maxsp : pl.maxmp;
        y = 350.0f + 42.0f * (float)i;
        ui_texto(560, y, 24, nb[i], C_FRACA, 0, 0.09f);
        ui_barra(682, y, 330, 12, v / mx, -1.0f, i == 0 ? UC_VIDA : i == 1 ? UC_VIGOR : UC_MAGIA);
        sprintf(b, "%d / %d", (int)v, (int)mx);
        ui_texto(1196, y, 26, b, UC_TINTA, 2, 0.04f);
    }
    divisa(486);
    ui_texto(560, 528, 22, "MISSÃO", C_FRACA, 0, 0.2f);
    ui_texto(560, 566, 33, quest == 0 ? "CHEGADA A PEDRAFRIA" : "O AMULETO DE VALDRUN", UC_OURO, 0, 0.07f);
    ini = at - 2 < 0 ? 0 : at - 2;
    if (at >= 6) ini = 4;
    for (i = ini, y = 614; i <= at && i < 6; i++, y += 40.0f) passo(y, i == at ? objective() : passos[i], i < at);
    if (at >= 6) passo(y, "Missão concluída", 0);
}

static void pag_missoes(void)
{
    int at = passo_atual(), i, q, algo = 0;
    float y = 210;
    ui_texto(560, 122, 32, "MISSÕES", UC_TINTA, 0, 0.07f);
    divisa(158);
    ui_texto(560, y, 30, quest == 0 ? "CHEGADA A PEDRAFRIA" : "O AMULETO DE VALDRUN", UC_OURO, 0, 0.07f);
    for (i = 0, y = 256; i <= at && i < 6; i++, y += 37.0f) passo(y, i == at ? objective() : passos[i], i < at);
    if (at >= 6) { passo(y, "Missão concluída", 0); y += 37.0f; }
    y += 14.0f;
    divisa(y);
    y += 42.0f;
    ui_texto(560, y, 22, "PEDIDOS DAS VILAS", C_FRACA, 0, 0.2f);
    y += 42.0f;
    for (q = 0; q < N_SQ; q++) {
        if (!sq_state[q]) continue;
        algo = 1;
        if (sq_state[q] == 3) ui_masc_q(UM_CERTO, 561, y - 12, 26, 22, cor(159, 191, 138, 255), 0);
        else ui_losango(574, y, 7, cor(143, 190, 242, 255));
        ui_texto(600, y, 27, sq_title[q], sq_state[q] == 3 ? C_FRACA : UC_TINTA, 0, 0.05f);
        if (sq_state[q] != 3) { y += 34.0f; ui_texto(600, y, 25, sq_objective(q), C_FRACA, 0, 0.03f); }
        y += 42.0f;
    }
    if (!algo) ui_paragrafo(560, y, 620, 26, 36, "Fale com os moradores de Freixal, Ventoalto e Brumafunda.", C_FRACA, 0.03f, -1);
}

static void pag_controles(void)
{
    static const char *const t[12][2] = {
        { "R1", "Atacar; segure: golpe forte" }, { "L1", "Defender; na hora certa, apara" }, { "L1 + R1", "Empurrar" }, { "X", "Esquivar, falar, abrir" },
        { "Q", "Sacar ou guardar a espada ou o arco" }, { "T", "Pular" }, { "L2", "Bola de fogo" }, { "R2", "Correr (segure)" },
        { "O", "Equipamentos" }, { "D", "Atalhos" }, { "R3", "Travar a mira" }, { "L3", "Aproximar a câmera" },
    };
    int i;
    ui_texto(560, 122, 32, "CONTROLES", UC_TINTA, 0, 0.07f);
    divisa(158);
    for (i = 0; i < 12; i++) {
        float y = 204.0f + 42.0f * (float)i;
        const char *p = t[i][0];
        if (strlen(p) > 2) { float w = ui_botao("L1", 560, y); ui_texto(560 + w + 6, y, 22, "+", C_FRACA, 0, 0); ui_botao("R1", 560 + w + 26, y); }
        else ui_botao(p, 560, y);
        ui_texto(690, y, 26, t[i][1], UC_TINTA, 0, 0.03f);
    }
    ui_paragrafo(560, 724, 640, 24, 32, "Direcional para a direita: espada ou arco. Com o arco, segure R1 para puxar a corda e solte para atirar.", C_FRACA, 0.03f, -1);
}

static void pag_opcoes(void)
{
    static const char *const nome[4] = { "FILTRO DE IMAGEM", "CÂMERA", "MOSTRAR FPS", "DESENHO PELA VU1" };
    int i;
    ui_texto(560, 122, 32, "OPÇÕES", UC_TINTA, 0, 0.07f);
    divisa(158);
    for (i = 0; i < N_OPC; i++) {
        float y = 222.0f + 62.0f * (float)i;
        int sel = pm_dentro && i == op_row;
        const char *v = i == 0 ? filtro_nome[filtro] : i == 1 ? (cam_mode ? "AFASTADA" : "NO OMBRO") : (i == 2 ? show_perf : vu1_enabled()) ? "SIM" : "NÃO";
        if (sel) linha_sel(548, y, 660, 54);
        ui_texto(576, y, 27, nome[i], sel ? UC_BRANCO : C_MEIA, 0, 0.06f);
        ui_texto(1070, y, 27, v, sel ? UC_OURO : UC_TINTA, 1, 0.06f);
        if (sel) { ui_texto(950, y, 31, "‹", UC_OURO2, 1, 0); ui_texto(1190, y, 31, "›", UC_OURO2, 1, 0); }
    }
}

static void draw_pause(void)
{
    static const char *const pe[] = { "X", "ESCOLHER", "START", "VOLTAR AO JOGO", "T", "MOSTRAR FPS", 0 };
    static const char *const po[] = { "D", "ESCOLHER E MUDAR", "O", "VOLTAR", 0 };
    float k = suave(tela_t / 0.2f), kp;
    int i, pag = pm_row == PM_MISSOES ? 1 : pm_row == PM_CONTROLES ? 2 : pm_row == PM_OPCOES ? 3 : 0;
    ui_modo(k, 0, 0);
    /* o jogo fica escuro atras */
    ui_grad(0, 0, 512, 896, cor(8, 11, 16, 230), cor(8, 11, 16, 210), cor(8, 11, 16, 230), cor(8, 11, 16, 210));
    ui_grad(512, 0, 768, 896, cor(8, 11, 16, 210), cor(8, 11, 16, 188), cor(8, 11, 16, 210), cor(8, 11, 16, 188));
    emblema(156, 138, 48, UC_TINTA);
    ui_texto(222, 122, 34, "LENDAS", UC_TINTA, 0, 0.24f);
    ui_texto(222, 158, 25, "DO NORTE", C_FRACA, 0, 0.31f);
    pm_y = chega(pm_y, (float)pm_row, 16.0f);
    ui_faixa(60, 261.0f + pm_y * 72.0f, 400, 58, cor_a(UC_TINTA, pm_dentro ? 0.08f : 0.17f), 0.25f, 0.30f);
    ui_losango(96, 290.0f + pm_y * 72.0f, 8, cor_a(UC_OURO2, pm_dentro ? 0.4f : 1.0f));
    for (i = 0; i < N_PM; i++)
        ui_texto(124, 290.0f + 72.0f * (float)i, i == pm_row ? 39 : 35, pm_nome[i], i == pm_row ? cor_a(UC_BRANCO, pm_dentro ? 0.7f : 1.0f) : C_FRACA, 0, 0.09f);
    ui_linha_v(500, 96, 340, cor_a(UC_TINTA, 0.0f), cor_a(UC_TINTA, 0.6f)); ui_linha_v(500, 436, 340, cor_a(UC_TINTA, 0.6f), cor_a(UC_TINTA, 0.0f));
    ui_losango(500, 436, 8, UC_TINTA);
    kp = suave(pm_pag_t / 0.18f);
    ui_modo(k * kp, (1.0f - kp) * 14.0f, 0);
    if (pag == 0) pag_situacao(); else if (pag == 1) pag_missoes(); else if (pag == 2) pag_controles(); else pag_opcoes();
    ui_modo(k, 0, 0);
    if (salvar_em || pm_msg_t > 0.0f) ui_texto(124, 710, 25, salvar_em ? "Salvando..." : pm_msg, cor_a(UC_OURO, salvar_em ? 1.0f : clampf(pm_msg_t * 2.0f, 0.0f, 1.0f)), 0, 0.03f);
    ui_ajuda(96, 838, 0, pm_dentro ? po : pe);
    ui_modo(1, 0, 0);
}

/* ---------- criacao do personagem ---------- */
enum { CR_SEXO, CR_CABELO, CR_BARBA, CR_COR, CR_PELE, CR_OLHOS, CR_COMECAR, N_CR };
static int cria_outro;                                   /* cabelo escolhido no outro sexo */
static float cria_k, cria_y;                             /* 0 = corpo inteiro, 1 = perto do rosto; faixa da linha */

/* a cor vizinha, na ordem em que aparecem na tela */
static int cor_lugar(const unsigned char *ordem, int n, int atual)
{
    int i;
    for (i = 0; i < n; i++) if (ordem[i] == atual) return i;
    return 0;
}
static int cor_vizinha(const unsigned char *ordem, int n, int atual, int d) { return ordem[(cor_lugar(ordem, n, atual) + n + d) % n]; }

static void update_create(const Input *in, unsigned pressed, float dt)
{
    int d, v = seta(in, pressed, &d);
    if (v) {
        create_row = (create_row + N_CR + v) % N_CR;
        if (create_row == CR_BARBA && hero_sex) create_row += v;
    }
    if (d) switch (create_row) {
    case CR_SEXO: { int outro = cria_outro; cria_outro = hero_hair; hero_hair = outro; hero_sex ^= 1; break; }      /* cada um guarda o seu cabelo */
    case CR_CABELO: hero_hair = (hero_hair + N_CABELO + d) % N_CABELO; break;
    case CR_BARBA: hero_beard = (hero_beard + N_BARBA + d) % N_BARBA; break;
    case CR_COR: hero_hcol = cor_vizinha(hcol_ordem, N_HCOL, hero_hcol, d); break;
    case CR_PELE: hero_skin = cor_vizinha(skin_ordem, N_SKIN, hero_skin, d); break;
    case CR_OLHOS: hero_iris = (hero_iris + N_IRIS + d) % N_IRIS; break;
    default: break;
    }
    gira_heroi(in, dt);
    cria_k = clampf(cria_k + (create_row >= CR_CABELO && create_row <= CR_OLHOS ? dt : -dt) / 0.55f, 0.0f, 1.0f);
    if ((pressed & BTN_START) || ((pressed & BTN_CROSS) && create_row == CR_COMECAR)) {
        cutscene_start();
    } else if (pressed & BTN_CROSS) create_row += create_row == CR_CABELO && hero_sex ? 2 : 1;
}

/* fileira de amostras de cor; a escolhida fica maior, com contorno */
static void amostras(float x, float y, const Col *c, const unsigned char *ordem, int n, int sel, Col mul)
{
    int i;
    float passo = 280.0f / (float)(n - 1);
    if (passo > 46.0f) passo = 46.0f;
    for (i = 0; i < n; i++) {
        int j = ordem ? ordem[i] : i;
        float px = x + (float)i * passo, r = j == sel ? 19.0f : 14.0f;
        Cor k = cor((int)clampf(c[j].r * mul.r, 0, 255), (int)clampf(c[j].g * mul.g, 0, 255), (int)clampf(c[j].b * mul.b, 0, 255), 255);
        ui_losango(px, y, r + 2.5f, cor(6, 8, 11, 255));
        if (j == sel) ui_losango(px, y, r + 1.5f, UC_OURO2);
        ui_losango(px, y, r - 1.5f, k);
    }
}

static void draw_create(void)
{
    static const char *const nome[N_CR] = { "SEXO", "CABELO", "BARBA", "COR DO CABELO", "TOM DE PELE", "COR DOS OLHOS", "COMEÇAR A AVENTURA" };
    static const char *const pe[] = { "D", "ESCOLHER E MUDAR", "X", "CONTINUAR", 0 };
    static const char *const pd[] = { "R3", "GIRAR", 0 };
    float k = suave(tela_t / 0.25f);
    int r;
    char b[40];
    ui_modo(k, 0, 0);
    emblema(110, 100, 40, UC_TINTA);
    ui_texto(168, 86, 40, "SEU PERSONAGEM", UC_TINTA, 0, 0.12f);
    ui_texto(168, 124, 22, "QUEM CHEGA A PEDRAFRIA?", C_FRACA, 0, 0.16f);
    ui_linha(64, 166, 590, cor_a(UC_TINTA, 0.6f), cor_a(UC_TINTA, 0.0f));
    cria_y = chega(cria_y, (float)create_row, 16.0f);
    linha_sel(64, 228.0f + cria_y * 84.0f, 590, 74);
    for (r = 0; r < N_CR; r++) {
        float y = 228.0f + 84.0f * (float)r;
        int sel = r == create_row, fora = r == CR_BARBA && hero_sex;
        const char *v = 0;
        Cor c = fora ? cor_a(UC_TINTA, 0.25f) : sel ? UC_BRANCO : C_MEIA;
        if (r == CR_COMECAR) { ui_losango(98, y, 8, UC_OURO2); ui_texto(124, y, 30, nome[r], sel ? UC_OURO : C_MEIA, 0, 0.09f); continue; }
        ui_texto(92, y, 23, nome[r], fora ? c : C_FRACA, 0, 0.09f);
        if (r == CR_COR) { amostras(346, y, hcol_vals, hcol_ordem, N_HCOL, hero_hcol, col(1.15f, 1.15f, 1.15f)); continue; }
        if (r == CR_PELE) { amostras(346, y, skin_vals, skin_ordem, N_SKIN, hero_skin, col(170.0f, 118.0f, 82.0f)); continue; }
        if (r == CR_OLHOS) { amostras(346, y, iris_vals, 0, N_IRIS, hero_iris, col(1.2f, 1.2f, 1.2f)); continue; }
        if (r == CR_SEXO) v = hero_sex ? "FEMININO" : "MASCULINO";
        else if (r == CR_CABELO) v = cabelo_nome[hero_sex][hero_hair];
        else v = hero_sex ? "–" : barba_nome[hero_beard];
        {   /* nome comprido: letra um pouco menor para caber entre as setas */
            float lw = ui_largura(29, v, 0.05f), s = lw > 250.0f ? 29.0f * 250.0f / lw : 29.0f;
            ui_texto(478, y, s, v, c, 1, 0.05f);
        }
        if (!fora) { ui_texto(330, y, 33, "‹", sel ? UC_OURO2 : C_FRACA, 1, 0); ui_texto(626, y, 33, "›", sel ? UC_OURO2 : C_FRACA, 1, 0); }
        if (sel && r != CR_SEXO) {
            sprintf(b, "%d / %d", (r == CR_CABELO ? hero_hair : hero_beard) + 1, r == CR_CABELO ? N_CABELO : N_BARBA);
            ui_texto(478, y + 25, 18, b, C_FRACA, 1, 0.06f);
        }
    }
    ui_linha(64, 796, 1150, cor_a(UC_TINTA, 0.5f), cor_a(UC_TINTA, 0.0f));
    ui_ajuda(72, 838, 0, pe);
    ui_ajuda(1208, 838, 1, pd);
    ui_modo(1, 0, 0);
}

/* ---------- conversa ---------- */
static void draw_dialog(void)
{
    static const char *const pd[] = { "X", "CONTINUAR", 0 };
    ui_modo(suave(dlg_blend * 2.0f), 0, 0);
    ui_grad(0, 620, 1280, 90, cor(7, 9, 13, 0), cor(7, 9, 13, 0), cor(7, 9, 13, 200), cor(7, 9, 13, 200));
    ui_grad(0, 710, 1280, 186, cor(7, 9, 13, 200), cor(7, 9, 13, 200), cor(7, 9, 13, 238), cor(7, 9, 13, 238));
    ui_texto(150, 690, 27, dlg_who >= 0 ? vil[dlg_who].name : "BJORN", UC_OURO, 0, 0.18f);
    ui_fio(150, 716, 980, cor_a(UC_TINTA, 0.5f), 0.0f, 0.4f);
    ui_losango(150, 716, 5, UC_OURO2);
    ui_paragrafo(150, 752, 980, 30, 38, dlg_lines[dlg_i], UC_TINTA, 0.02f, -1);
    ui_ajuda(1130, 852, 1, pd);
    ui_modo(1, 0, 0);
}

/* ---------- loja ---------- */
static int ware_icone(const Ware *w)
{
    return w->kind == W_POT ? IC_POC_CURA : w->kind == W_MPOT ? IC_POC_MAGIA : w->kind == W_SPOT ? IC_POC_VIGOR : w->kind == W_ARROWS ? IC_FLECHAS :
           w->kind == W_ITEM ? item_icone[w->arg] : -1;
}

static void draw_shop(void)
{
    static const char *const pe[] = { "X", "COMPRAR", "O", "SAIR", 0 };
    static float loja_y;
    int n, i;
    const Ware *w = shop_wares(&n);
    float x = 624, h = 54, y0 = 776.0f - 92.0f - h * (float)n, topo = y0 - 128.0f;
    char b[32];
    ui_modo(suave(shop_blend * 1.6f), 0, 0);
    ui_grad(520, 0, 150, 896, cor(8, 11, 16, 0), cor(8, 11, 16, 190), cor(8, 11, 16, 0), cor(8, 11, 16, 190));
    ui_grad(670, 0, 610, 896, cor(8, 11, 16, 190), cor(8, 11, 16, 222), cor(8, 11, 16, 190), cor(8, 11, 16, 222));
    ui_texto(x + 16, topo, 32, shop_title(), UC_TINTA, 0, 0.07f);
    sprintf(b, "%d", pl.gold);
    { float g = ui_texto(1216, topo + 48, 27, b, UC_OURO, 2, 0.03f); ui_texto(1204 - g, topo + 48, 22, "OURO", C_FRACA, 2, 0.09f); }
    ui_fio(x, topo + 78, 600, cor_a(UC_TINTA, 0.5f), 0.0f, 0.6f);
    ui_losango(x, topo + 78, 5, UC_TINTA);
    loja_y = chega(loja_y, (float)shop_row, 18.0f);
    linha_sel(x, y0 + loja_y * h, 600, h);
    for (i = 0; i < n; i++) {
        int sel = i == shop_row, tem = w[i].kind == W_ITEM && owned[w[i].arg], ic = ware_icone(&w[i]);
        float y = y0 + (float)i * h;
        Cor c = tem ? cor_a(UC_TINTA, 0.42f) : sel ? UC_BRANCO : C_MEIA;
        if (ic >= 0) ui_icone_q(ic, x + 42, y, 46, tem ? 0.5f : 1.0f, tem);
        ui_texto(x + (ic >= 0 ? 80.0f : 22.0f), y, 28, w[i].name, c, 0, 0.04f);
        if (tem) ui_masc_q(UM_CERTO, 1188, y - 12, 26, 22, cor(159, 191, 138, 190), 0);
        else { sprintf(b, "%d", w[i].price); ui_texto(1216, y, 28, b, pl.gold >= w[i].price ? UC_OURO : UC_FALTA, 2, 0.02f); }
    }
    ui_linha(x, 712, 600, cor_a(UC_TINTA, 0.4f), cor_a(UC_TINTA, 0.0f));
    if (shop_msg_t > 0.0f) ui_texto(x + 16, 748, 26, shop_msg, UC_OURO, 0, 0.03f);
    else ui_paragrafo(x + 16, 748, 585, 25, 30, w[shop_row].desc, C_MEIA, 0.02f, -1);
    ui_ajuda(x + 16, 838, 0, pe);
    ui_modo(1, 0, 0);
}

/* ---------- titulo, morte e fim ---------- */
static int titulo_row;

static void draw_title(void)
{
    int i, n = save_exists ? 2 : 1;
    ui_modo(suave(tela_t / 0.8f), 0, 0);
    ui_grad(0, 0, 1280, 430, cor(6, 9, 14, 150), cor(6, 9, 14, 150), cor(6, 9, 14, 40), cor(6, 9, 14, 40));
    ui_grad(0, 430, 1280, 466, cor(6, 9, 14, 40), cor(6, 9, 14, 40), cor(6, 9, 14, 190), cor(6, 9, 14, 190));
    emblema(640, 168, 74, UC_TINTA);
    ui_texto(640, 292, 74, "LENDAS DO NORTE", UC_TINTA, 1, 0.20f);
    ui_fio(340, 346, 600, cor_a(UC_TINTA, 0.8f), 0.4f, 0.6f);
    ui_losango(640, 346, 6, UC_OURO2);
    ui_texto(640, 384, 24, "UMA AVENTURA PARA PLAYSTATION 2", C_MEIA, 1, 0.22f);
    for (i = 0; i < n; i++) {
        static const char *const t[2] = { "CONTINUAR", "NOVO JOGO" };
        const char *s = save_exists ? t[i] : t[1];
        float y = 640.0f + 62.0f * (float)i, w;
        int sel = i == titulo_row || n == 1;
        w = ui_largura(sel ? 37 : 32, s, 0.12f);
        if (sel) {
            ui_faixa(640 - w * 0.5f - 130, y - 27, w + 260, 54, cor_a(UC_TINTA, 0.15f), 0.4f, 0.6f);
            ui_losango(640 - w * 0.5f - 34, y, 7, UC_OURO2); ui_losango(640 + w * 0.5f + 34, y, 7, UC_OURO2);
        }
        ui_texto(640, y, sel ? 37 : 32, s, sel ? UC_BRANCO : C_FRACA, 1, 0.12f);
    }
    {
        static const char *const pe[] = { "X", "ESCOLHER", 0 }, *const p1[] = { "START", "COMEÇAR", 0 };
        const char *const *p = save_exists ? pe : p1;
        ui_ajuda(640.0f - (save_exists ? 74.0f : 92.0f), 838, 0, p);
    }
    ui_modo(1, 0, 0);
}

static void draw_dead(void)
{
    if (dead_el < 1.3f) return;
    ui_modo(suave((dead_el - 1.3f) / 0.6f), 0, 0);
    ui_faixa(0, 108, 1280, 150, cor(5, 5, 7, 196), 0.24f, 0.76f);
    ui_fio(160, 108, 960, cor(196, 72, 60, 190), 0.4f, 0.6f); ui_fio(160, 258, 960, cor(196, 72, 60, 190), 0.4f, 0.6f);
    ui_texto(640, 166, 60, "VOCÊ MORREU", cor(226, 92, 78, 255), 1, 0.22f);
    if (dead_el > 1.6f) {
        static const char *const p[] = { "X", "DESPERTAR NA VILA", 0 };
        ui_ajuda(640.0f - 142.0f, 224, 0, p);
    }
    ui_modo(1, 0, 0);
}

static void draw_end(void)
{
    static const char *const p[] = { "X", "CONTINUAR EXPLORANDO", 0 };
    ui_modo(suave(tela_t / 0.5f), 0, 0);
    ui_ret(0, 0, 1280, 896, cor(6, 9, 13, 150));
    ui_faixa(0, 230, 1280, 360, cor(6, 9, 13, 150), 0.2f, 0.8f);
    emblema(640, 286, 44, UC_OURO2);
    ui_texto(640, 372, 46, "MISSÃO CONCLUÍDA", UC_OURO, 1, 0.18f);
    ui_fio(340, 414, 600, cor_a(UC_TINTA, 0.7f), 0.4f, 0.6f);
    ui_texto(640, 458, 29, "Pedrafria está a salvo.", UC_TINTA, 1, 0.03f);
    ui_texto(640, 498, 29, "Obrigado por jogar esta demo!", UC_TINTA, 1, 0.03f);
    ui_ajuda(640.0f - 164.0f, 560, 0, p);
    ui_modo(1, 0, 0);
}
/* cutscene de chegada: faixas de cinema e aviso para pular (sem dialogos).
   No plano final as faixas se recolhem e o HUD entra suave, para a passagem
   ao jogo ser continua, sem corte, com a camera ja no ombro do heroi. */
static void draw_cut(void)
{
    float k = suave((cut_t - 15.0f) / 2.5f);            /* faixas recolhendo */
    float h = 72.0f * (1.0f - k);
    ui_modo(1, 0, 0);
    if (h > 0.5f) {
        ui_ret(0, 0, 1280, h, cor(0, 0, 0, 255));
        ui_ret(0, 896.0f - h, 1280, h, cor(0, 0, 0, 255));
    }
    if (cut_t < 16.0f)
        ui_texto(1240, 862, 22, "START: PULAR",
                 cor_a(cor(220, 214, 196, 200), 1.0f - suave((cut_t - 15.0f) / 1.0f)), 2, 0.10f);
    if (cut_t >= 16.8f) draw_hud(suave((cut_t - 16.8f) / 1.2f));
}
