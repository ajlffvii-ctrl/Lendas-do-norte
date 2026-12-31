/* Lendas do Norte - criador de personagem: corpo, rosto, olhos, nariz e boca, cabelo e marcas. Parte de telas.h.
   Abre num jogo novo e pelo menu de pausa (APARENCIA) */

enum { CT_TITULO, CT_SEXO, CT_PELE, CT_CORPO, CT_LINHO, CT_PRONTO, CT_ROSTO, CT_IRIS, CT_CABELO, CT_CORCAB, CT_BARBA, CT_MARCA, CT_TINTA };
typedef struct { const char *nome; unsigned char tipo, idx, lado; } CrLinha;      /* lado: 1 = o rosto vira para mostrar o que muda */
typedef struct { const char *nome; const CrLinha *l; int n; float perto; } CrAba;   /* perto: 0 corpo inteiro, 1 cabeca e ombros, 2 rosto */

static const CrLinha cl_corpo[] = {
    { "SEXO", CT_SEXO, 0, 0 }, { "TOM DE PELE", CT_PELE, 0, 0 }, { "MÚSCULOS", CT_CORPO, CO_MUSCULO, 0 }, { "PESO", CT_CORPO, CO_PESO, 0 },
    { "ALTURA", CT_CORPO, CO_ALTURA, 0 }, { "ROUPA DE BAIXO", CT_LINHO, 0, 0 } };
static const CrLinha cl_rosto[] = {
    { "ROSTO PRONTO", CT_PRONTO, 0, 0 }, { "LARGURA", CT_ROSTO, RO_LARGURA, 0 }, { "TESTA", CT_ROSTO, RO_TESTA, 1 }, { "MAÇÃS DO ROSTO", CT_ROSTO, RO_MACAS, 0 },
    { "BOCHECHAS", CT_ROSTO, RO_BOCHECHA, 0 }, { "MANDÍBULA", CT_ROSTO, RO_MANDIBULA, 0 }, { "QUEIXO", CT_TITULO, 0, 0 }, { "ALTURA", CT_ROSTO, RO_QUEIXO_ALT, 0 },
    { "LARGURA", CT_ROSTO, RO_QUEIXO_LARG, 0 }, { "PARA A FRENTE", CT_ROSTO, RO_QUEIXO_PROJ, 1 }, { "ORELHAS", CT_TITULO, 0, 0 }, { "TAMANHO", CT_ROSTO, RO_ORELHA_TAM, 0 },
    { "PONTA", CT_ROSTO, RO_ORELHA_PONTA, 0 } };
static const CrLinha cl_olhos[] = {
    { "COR DOS OLHOS", CT_IRIS, 0, 0 }, { "TAMANHO", CT_ROSTO, RO_OLHO_TAM, 0 }, { "DISTÂNCIA", CT_ROSTO, RO_OLHO_DIST, 0 }, { "ALTURA", CT_ROSTO, RO_OLHO_ALT, 0 },
    { "INCLINAÇÃO", CT_ROSTO, RO_OLHO_INC, 0 }, { "SOBRANCELHAS", CT_TITULO, 0, 0 }, { "ALTURA", CT_ROSTO, RO_SOB_ALT, 0 }, { "INCLINAÇÃO", CT_ROSTO, RO_SOB_INC, 0 },
    { "GROSSURA", CT_ROSTO, RO_SOB_ESP, 0 } };
static const CrLinha cl_nariz[] = {
    { "NARIZ", CT_TITULO, 0, 0 }, { "LARGURA", CT_ROSTO, RO_NARIZ_LARG, 0 }, { "COMPRIMENTO", CT_ROSTO, RO_NARIZ_COMP, 0 }, { "PARA A FRENTE", CT_ROSTO, RO_NARIZ_PROJ, 1 },
    { "PERFIL", CT_ROSTO, RO_NARIZ_PERFIL, 1 }, { "PONTA", CT_ROSTO, RO_NARIZ_PONTA, 1 }, { "BOCA", CT_TITULO, 0, 0 }, { "LARGURA", CT_ROSTO, RO_BOCA_LARG, 0 },
    { "LÁBIOS", CT_ROSTO, RO_BOCA_LABIO, 0 }, { "ALTURA", CT_ROSTO, RO_BOCA_ALT, 0 }, { "CANTOS", CT_ROSTO, RO_BOCA_CANTO, 0 } };
static const CrLinha cl_cabelo[] = { { "CABELO", CT_CABELO, 0, 0 }, { "COR DO CABELO", CT_CORCAB, 0, 0 }, { "BARBA", CT_BARBA, 0, 0 } };
static const CrLinha cl_marcas[] = {
    { "IDADE", CT_MARCA, LM_IDADE, 0 }, { "SARDAS", CT_MARCA, LM_SARDAS, 0 }, { "MAQUIAGEM", CT_MARCA, LM_MAQUIAGEM, 0 }, { "CICATRIZ", CT_MARCA, LM_CICATRIZ, 0 },
    { "PINTURA DE GUERRA", CT_MARCA, LM_PINTURA, 0 }, { "COR DA PINTURA", CT_TINTA, 0, 0 } };
#define ABA(t) t, (int)(sizeof t / sizeof t[0])
static const CrAba cr_aba[] = {
    { "CORPO", ABA(cl_corpo), 0.0f }, { "ROSTO", ABA(cl_rosto), 2.0f }, { "OLHOS", ABA(cl_olhos), 2.0f }, { "NARIZ E BOCA", ABA(cl_nariz), 2.0f },
    { "CABELO", ABA(cl_cabelo), 1.0f }, { "MARCAS", ABA(cl_marcas), 2.0f } };
#define N_ABA ((int)(sizeof cr_aba / sizeof cr_aba[0]))

static int cria_aba, cria_outro;                         /* aba; cabelo escolhido no outro sexo */
static int cria_pronto[2];                               /* rosto pronto escolhido em cada sexo */
static RostoV cria_rosto;                                /* rosto do outro sexo */
static unsigned char cria_marca[LM_N];                   /* e as marcas dele */
static int cria_volta;                                   /* aberto pela pausa: volta para la */
static float cria_k, cria_y, cria_vira, cria_giro;       /* aproximacao; faixa da linha; o rosto de lado; giro escolhido na mao */
static float cria_yaw_antes;

static int cr_primeira(void) { int i = 0; while (cr_aba[cria_aba].l[i].tipo == CT_TITULO) i++; return i; }

static void cria_abre(int pausa)
{
    cria_volta = pausa;
    cria_veste = pausa;                                  /* num jogo novo comeca com a roupa de baixo, para ver o corpo */
    cria_aba = pausa ? 1 : 0;
    create_row = cr_primeira();
    cria_k = cria_vira = cria_giro = 0.0f; cria_y = -1.0f;
    cria_yaw_antes = pl.yaw;
    tela_t = 0.0f;
    state = ST_CREATE;
    preview_yaw = PI_F - 0.18f;
}

/* a cor vizinha, na ordem em que aparecem na tela */
static int cor_lugar(const unsigned char *ordem, int n, int atual)
{
    int i;
    for (i = 0; i < n; i++) if (ordem[i] == atual) return i;
    return 0;
}
static int cor_vizinha(const unsigned char *ordem, int n, int atual, int d) { return ordem[(cor_lugar(ordem, n, atual) + n + d) % n]; }

/* linha que nao vale para esta aparencia: barba na mulher, cor sem pintura, maquiagem so nela */
static int cr_fora(const CrLinha *l)
{
    return l->tipo == CT_TITULO || (l->tipo == CT_BARBA && hero_sex) || (l->tipo == CT_TINTA && !hero_marca[LM_PINTURA]);
}

static int marca_max(int i) { return i == LM_IDADE || i == LM_SARDAS ? 3 : i == LM_MAQUIAGEM ? 4 : i == LM_CICATRIZ ? N_CICATRIZ : i == LM_PINTURA ? N_PINTURA : N_TINTA; }
static int ro_min(int i) { return i == RO_ORELHA_PONTA ? 0 : -ROSTO_MAX; }

static void cria_troca_sexo(void)
{
    int outro = cria_outro;
    RostoV r = cria_rosto;
    unsigned char m[LM_N];
    cria_outro = hero_hair; hero_hair = outro;           /* cada um guarda o seu cabelo, o seu rosto e as suas marcas */
    cria_rosto = hero_rosto; hero_rosto = r;
    memcpy(m, cria_marca, sizeof m); memcpy(cria_marca, hero_marca, sizeof m); memcpy(hero_marca, m, sizeof m);
    hero_sex ^= 1;
    vestidos_dela();
    hero_rosto_muda();
}

static void cria_muda(const CrLinha *l, int d)
{
    switch (l->tipo) {
    case CT_SEXO: cria_troca_sexo(); break;
    case CT_PELE: hero_skin = cor_vizinha(skin_ordem, N_SKIN, hero_skin, d); break;
    case CT_CORPO: hero_corpo[l->idx] = (signed char)clampf((float)(hero_corpo[l->idx] + d), -5.0f, 5.0f); break;
    case CT_LINHO: hero_linho = (hero_linho + N_LINHO + d) % N_LINHO; cria_veste = 0; break;
    case CT_PRONTO: {
        int *k = &cria_pronto[hero_sex];
        *k = (*k + N_PRONTO + d) % N_PRONTO;
        memcpy(hero_rosto.v, rosto_pronto[hero_sex][*k].v, N_ROSTO);
        hero_marca[LM_IDADE] = rosto_pronto[hero_sex][*k].idade;
        hero_rosto_muda();
        break; }
    case CT_ROSTO: hero_rosto.v[l->idx] = (signed char)clampf((float)(hero_rosto.v[l->idx] + d), (float)ro_min(l->idx), (float)ROSTO_MAX); hero_rosto_muda(); break;
    case CT_IRIS: hero_iris = (hero_iris + N_IRIS + d) % N_IRIS; break;
    case CT_CABELO: hero_hair = (hero_hair + N_CABELO + d) % N_CABELO; break;
    case CT_CORCAB: hero_hcol = cor_vizinha(hcol_ordem, N_HCOL, hero_hcol, d); break;
    case CT_BARBA: hero_beard = (hero_beard + N_BARBA + d) % N_BARBA; break;
    case CT_MARCA: { int n = marca_max(l->idx); hero_marca[l->idx] = (unsigned char)((hero_marca[l->idx] + n + d) % n); break; }
    case CT_TINTA: hero_marca[LM_TINTA] = (unsigned char)((hero_marca[LM_TINTA] + N_TINTA + d) % N_TINTA); break;
    }
}

/* numero sorteado de 0 a n - 1 */
static int sorte(int n) { return (int)(srnd() * (float)n) % n; }

/* sorteia o que esta na aba: no rosto, a mistura de dois rostos prontos com um pouco de acaso */
static void cria_sorteia(void)
{
    const CrAba *a = &cr_aba[cria_aba];
    const signed char *p = rosto_pronto[hero_sex][sorte(N_PRONTO - 1)].v, *q = rosto_pronto[hero_sex][sorte(N_PRONTO - 1)].v;      /* o ultimo, de orelha pontuda, fica de fora */
    float t = 0.25f + 0.5f * srnd();
    int i;
    for (i = 0; i < a->n; i++) {
        const CrLinha *l = &a->l[i];
        switch (l->tipo) {
        case CT_PELE: hero_skin = sorte(N_SKIN); break;
        case CT_CORPO: hero_corpo[l->idx] = (signed char)(sorte(4) + sorte(4) + sorte(4) - 4); if (hero_corpo[l->idx] > 5) hero_corpo[l->idx] = 5; break;
        case CT_LINHO: hero_linho = sorte(N_LINHO); break;
        case CT_ROSTO: {
            float v = lerpf((float)p[l->idx], (float)q[l->idx], t) * 1.5f + srnd() * 2.6f - 1.3f;      /* a media dos dois apaga os tracos: reforca */
            int k = (int)floorf(v + 0.5f);
            if (l->idx == RO_ORELHA_PONTA) k = 0;
            hero_rosto.v[l->idx] = (signed char)(k < ro_min(l->idx) ? ro_min(l->idx) : k > ROSTO_MAX ? ROSTO_MAX : k);
            break; }
        case CT_IRIS: hero_iris = sorte(N_IRIS); break;
        case CT_CABELO: hero_hair = sorte(N_CABELO); break;
        case CT_CORCAB: hero_hcol = sorte(N_HCOL); break;
        case CT_BARBA: hero_beard = sorte(N_BARBA); break;
        case CT_MARCA: hero_marca[l->idx] = (unsigned char)(sorte(100) < 45 ? 0 : sorte(marca_max(l->idx))); break;
        case CT_TINTA: hero_marca[LM_TINTA] = (unsigned char)sorte(N_TINTA); break;
        default: break;
        }
    }
    hero_rosto_muda();
}

/* volta a aba ao ponto de partida */
static void cria_zera(void)
{
    const CrAba *a = &cr_aba[cria_aba];
    int i;
    for (i = 0; i < a->n; i++) {
        const CrLinha *l = &a->l[i];
        if (l->tipo == CT_CORPO) hero_corpo[l->idx] = 0;
        else if (l->tipo == CT_ROSTO) hero_rosto.v[l->idx] = 0;
        else if (l->tipo == CT_MARCA) hero_marca[l->idx] = 0;
        else if (l->tipo == CT_PRONTO) cria_pronto[hero_sex] = 0;
        else if (l->tipo == CT_LINHO) hero_linho = 0;
    }
    hero_rosto_muda();
}

static void cria_vai_aba(int d)
{
    cria_aba = (cria_aba + N_ABA + d) % N_ABA;
    create_row = cr_primeira(); cria_y = -1.0f;
}

static void update_create(const Input *in, unsigned pressed, float dt)
{
    const CrAba *a = &cr_aba[cria_aba];
    int d, v = seta(in, pressed, &d), i;
    static float rep;                                    /* direcional segurado: o ajuste continua andando */
    if (v) for (i = 0; i < a->n; i++) { create_row = (create_row + a->n + v) % a->n; if (!cr_fora(&a->l[create_row])) break; }
    if (cr_fora(&a->l[create_row])) create_row = cr_primeira();
    if (in->buttons & (BTN_LEFT | BTN_RIGHT)) { rep += dt; if (rep > 0.45f) { rep -= 0.09f; d = (in->buttons & BTN_RIGHT) ? 1 : -1; if (a->l[create_row].tipo != CT_ROSTO && a->l[create_row].tipo != CT_CORPO) d = 0; } }
    else rep = 0.0f;
    if (d) cria_muda(&a->l[create_row], d);
    if (pressed & BTN_L1) cria_vai_aba(-1);
    if (pressed & BTN_R1) cria_vai_aba(1);
    if (pressed & BTN_SQUARE) cria_sorteia();
    if (pressed & BTN_TRIANGLE) cria_zera();
    if (pressed & BTN_SELECT) {                          /* roupa de baixo, de viajante e, num jogo novo com a heroina, os vestidos */
        int t = equipped[EQ_ARMOR];
        if (!cria_veste) { cria_veste = 1; if (!cria_volta) equip_item(IT_TRAVEL); }
        else if (cria_volta || !hero_sex || t == IT_VESTIDO_CAMPO) cria_veste = 0;
        else equip_item(t == IT_VESTIDO_AZUL ? IT_VESTIDO_CAMPO : IT_VESTIDO_AZUL);
    }
    a = &cr_aba[cria_aba];
    /* o rosto vira sozinho nos ajustes que so aparecem de lado; o giro da mao soma */
    {
        float antes = preview_yaw, alvo = a->perto > 1.5f && a->l[create_row].lado ? 0.95f : 0.0f;
        gira_heroi(in, dt);
        cria_giro += preview_yaw - antes;
        cria_vira += (alvo - cria_vira) * clampf(6.0f * dt, 0.0f, 1.0f);
        pl.yaw = preview_yaw + cria_vira;
    }
    cria_k += clampf(a->perto - cria_k, -dt / 0.45f, dt / 0.45f);
    corpo_poe(&pl_sa, hero_corpo);
    if (cria_volta) {
        if (pressed & (BTN_START | BTN_CIRCLE | BTN_CROSS)) {
            cria_veste = 1; pl.yaw = cria_yaw_antes;
            state = (pressed & BTN_START) ? ST_PLAY : ST_PAUSE; tela_t = 0.0f;
        }
    } else if ((pressed & BTN_START) || ((pressed & BTN_CROSS) && cria_aba == N_ABA - 1)) {
        cria_veste = 1;
        cutscene_start();
    } else if (pressed & BTN_CROSS) cria_vai_aba(1);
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

/* ajuste: regua com o meio marcado; o losango mostra onde esta */
static void regua(float x, float y, float w, int v, int mn, int mx, int sel, Cor c)
{
    float z = x + w * (float)(0 - mn) / (float)(mx - mn), p = x + w * (float)(v - mn) / (float)(mx - mn);
    int i;
    ui_ret(x, y - 1.0f, w, 2.0f, cor_a(UC_TINTA, sel ? 0.42f : 0.26f));
    for (i = mn; i <= mx; i++) if (i != 0) ui_ret(x + w * (float)(i - mn) / (float)(mx - mn) - 1.0f, y - 3.0f, 2.0f, 6.0f, cor_a(UC_TINTA, sel ? 0.42f : 0.24f));
    ui_ret(z - 1.0f, y - 8.0f, 2.0f, 16.0f, cor_a(UC_TINTA, sel ? 0.75f : 0.45f));
    if (p > z) ui_ret(z, y - 2.0f, p - z, 4.0f, cor_a(UC_OURO2, sel ? 1.0f : 0.65f)); else if (p < z) ui_ret(p, y - 2.0f, z - p, 4.0f, cor_a(UC_OURO2, sel ? 1.0f : 0.65f));
    ui_losango(p, y, sel ? 13.0f : 10.0f, cor(6, 8, 11, 255));
    ui_losango(p, y, sel ? 10.5f : 7.5f, c);
}

static const char *cr_valor(const CrLinha *l, char *b)
{
    static const char *const idade[3] = { "JOVEM", "MADURA", "AVANÇADA" }, *const sardas[3] = { "NENHUMA", "POUCAS", "MUITAS" }, *const maq[4] = { "NENHUMA", "OLHOS", "BOCA", "OLHOS E BOCA" };
    int v = l->tipo == CT_MARCA ? hero_marca[l->idx] : 0;
    b[0] = 0;
    switch (l->tipo) {
    case CT_SEXO: return hero_sex ? "FEMININO" : "MASCULINO";
    case CT_CABELO: sprintf(b, "%d / %d", hero_hair + 1, N_CABELO); return cabelo_nome[hero_sex][hero_hair];
    case CT_BARBA: if (hero_sex) return "–"; sprintf(b, "%d / %d", hero_beard + 1, N_BARBA); return barba_nome[hero_beard];
    case CT_PRONTO:
        if (memcmp(hero_rosto.v, rosto_pronto[hero_sex][cria_pronto[hero_sex]].v, N_ROSTO)) return "PERSONALIZADO";
        sprintf(b, "%d / %d", cria_pronto[hero_sex] + 1, N_PRONTO);
        return rosto_pronto[hero_sex][cria_pronto[hero_sex]].nome;
    case CT_MARCA: return l->idx == LM_IDADE ? idade[v] : l->idx == LM_SARDAS ? sardas[v] : l->idx == LM_MAQUIAGEM ? maq[v] : l->idx == LM_CICATRIZ ? cicatriz_nome[v] : pintura_nome[v];
    default: return 0;
    }
}

static void draw_create(void)
{
    static const char *const pn[] = { "X", "PRÓXIMA", "Q", "SORTEAR", "T", "PADRÃO", "SELECT", "ROUPA", 0 }, *const pf[] = { "X", "COMEÇAR", "Q", "SORTEAR", "T", "PADRÃO", "SELECT", "ROUPA", 0 };
    static const char *const pp[] = { "O", "PRONTO", "Q", "SORTEAR", "T", "PADRÃO", "SELECT", "ROUPA", 0 };
    static const char *const pd[] = { "R3", "GIRAR", 0 }, *const ps[] = { "R3", "GIRAR", "START", "COMEÇAR", 0 };
    const CrAba *a = &cr_aba[cria_aba];
    float k = suave(tela_t / 0.25f), h = 0.0f, yy, x, w[N_ABA], soma = 0.0f, vao, perto = suave(cria_k);
    float py[16];
    char b[40];
    int r, i;
    for (r = 0; r < a->n; r++) h += a->l[r].tipo == CT_TITULO ? 0.72f : 1.0f;
    h = 566.0f / h;
    if (h > 74.0f) h = 74.0f;
    for (r = 0, yy = 232.0f; r < a->n; r++) { float q = a->l[r].tipo == CT_TITULO ? 0.72f * h : h; py[r] = yy + q * (a->l[r].tipo == CT_TITULO ? 0.62f : 0.5f); yy += q; }
    ui_modo(k, 0, 0);
    if (perto > 0.0f) {                                  /* o ombro some no escuro atras da lista e do rodape */
        Cor e = cor(8, 11, 16, (int)(236.0f * perto)), z = cor(8, 11, 16, 0);
        ui_grad(0, 0, 560, 896, e, e, e, e); ui_grad(560, 0, 230, 896, e, z, e, z);
        ui_grad(560, 760, 720, 136, z, z, cor(8, 11, 16, (int)(200.0f * perto)), e);
    }
    emblema(110, 92, 38, UC_TINTA);
    ui_texto(166, 80, 38, cria_volta ? "APARÊNCIA" : "SEU PERSONAGEM", UC_TINTA, 0, 0.12f);
    ui_texto(166, 116, 21, cria_volta ? "MUDE O QUE QUISER" : "QUEM CHEGA A PEDRAFRIA?", C_FRACA, 0, 0.16f);
    /* abas */
    ui_botao("L1", 64, 176);
    for (i = 0; i < N_ABA; i++) { w[i] = ui_largura(20, cr_aba[i].nome, 0.03f); soma += w[i]; }
    vao = (580.0f - soma) / (float)(N_ABA - 1);
    for (i = 0, x = 120.0f; i < N_ABA; x += w[i] + vao, i++) {
        ui_texto(x, 176, 20, cr_aba[i].nome, i == cria_aba ? UC_OURO : C_FRACA, 0, 0.03f);
        if (i == cria_aba) { ui_ret(x - 5, 200, w[i] + 10, 3, UC_OURO2); ui_losango(x + w[i] * 0.5f, 201.5f, 6, UC_OURO2); }
    }
    ui_botao("R1", 716, 176);
    ui_linha(64, 212, 700, cor_a(UC_TINTA, 0.4f), cor_a(UC_TINTA, 0.1f));
    cria_y = cria_y < 0.0f ? py[create_row] : chega(cria_y, py[create_row], 16.0f);
    linha_sel(64, cria_y, 590, h - 4.0f);
    for (r = 0; r < a->n; r++) {
        const CrLinha *l = &a->l[r];
        float y = py[r];
        int sel = r == create_row, fora = cr_fora(l);
        const char *v;
        Cor c = fora ? cor_a(UC_TINTA, 0.25f) : sel ? UC_BRANCO : C_MEIA;
        if (l->tipo == CT_TITULO) { float t = ui_texto(74, y, 19, l->nome, cor_a(UC_OURO2, 0.9f), 0, 0.16f); ui_linha(88 + t, y, 566 - t, cor_a(UC_TINTA, 0.28f), cor_a(UC_TINTA, 0.0f)); continue; }
        {   /* nome comprido: letra um pouco menor */
            float lw = ui_largura(22, l->nome, 0.07f), s = lw > 232.0f ? 22.0f * 232.0f / lw : 22.0f;
            ui_texto(88, y, s, l->nome, fora ? c : sel ? UC_TINTA : C_FRACA, 0, 0.07f);
        }
        if (l->tipo == CT_CORCAB) { amostras(346, y, hcol_vals, hcol_ordem, N_HCOL, hero_hcol, col(1.15f, 1.15f, 1.15f)); continue; }
        if (l->tipo == CT_PELE) { amostras(346, y, skin_vals, skin_ordem, N_SKIN, hero_skin, col(170.0f, 118.0f, 82.0f)); continue; }
        if (l->tipo == CT_IRIS) { amostras(346, y, iris_vals, 0, N_IRIS, hero_iris, col(1.2f, 1.2f, 1.2f)); continue; }
        if (l->tipo == CT_LINHO) { amostras(346, y, linho_vals, 0, N_LINHO, hero_linho, col(1.50f, 1.40f, 1.23f)); continue; }
        if (l->tipo == CT_TINTA) { if (!fora) amostras(346, y, tinta_cor, 0, N_TINTA, hero_marca[LM_TINTA], col(1, 1, 1)); else ui_texto(478, y, 26, "–", c, 1, 0); continue; }
        if (l->tipo == CT_ROSTO || l->tipo == CT_CORPO) {
            int n = l->tipo == CT_ROSTO ? hero_rosto.v[l->idx] : hero_corpo[l->idx], mn = l->tipo == CT_ROSTO ? ro_min(l->idx) : -5;
            regua(340, y, 236, n, mn, 5, sel, sel ? UC_OURO : C_MEIA);
            sprintf(b, n > 0 ? "+%d" : "%d", n);
            ui_texto(622, y, 24, b, n ? c : C_FRACA, 1, 0.02f);
            continue;
        }
        v = cr_valor(l, b);
        {
            float lw = ui_largura(28, v, 0.05f), s = lw > 250.0f ? 28.0f * 250.0f / lw : 28.0f;
            ui_texto(478, b[0] && sel && h > 60.0f ? y - 6 : y, s, v, c, 1, 0.05f);
        }
        if (!fora) { ui_texto(334, y, 33, "‹", sel ? UC_OURO2 : C_FRACA, 1, 0); ui_texto(626, y, 33, "›", sel ? UC_OURO2 : C_FRACA, 1, 0); }
        if (sel && b[0] && h > 60.0f) ui_texto(478, y + 21, 18, b, C_FRACA, 1, 0.06f);
    }
    ui_linha(64, 812, 1150, cor_a(UC_TINTA, 0.5f), cor_a(UC_TINTA, 0.0f));
    ui_ajuda(72, 848, 0, cria_volta ? pp : cria_aba == N_ABA - 1 ? pf : pn);
    ui_ajuda(1208, 848, 1, cria_volta ? pd : ps);
    ui_modo(1, 0, 0);
}
