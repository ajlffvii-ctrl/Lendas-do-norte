/* Tempos dos golpes (gerado por tools/build_combat.py; nao editar) */
#ifndef COMBAT_DATA_H
#define COMBAT_DATA_H

enum { AT_SW1, AT_SW2, AT_SW3, AT_SWP, AT_SWD, AT_SWT, AT_AX1, AT_AX2, AT_AX3, AT_AXP, AT_MC1, AT_MC2, AT_MC3, AT_MCP, AT_FT1, AT_FT2, AT_FT3, AT_FTP, AT_KICK, AT_BASH, AT_DG1, AT_DG2, AT_DG3, AT_TW1, AT_TW2, AT_TW3, AT_TWP, AT_TWD, AT_TWT, AT_TWK, AT_TH1, AT_TH2, AT_TH3, AT_THP, AT_CL1, AT_CL2, AT_CL3, AT_COUNT };
/* em segundos do clipe: duracao, a lamina acerta de hit0 a hit1 (e de hit2 a hit3), emenda no proximo golpe, som da arma cortando
   o ar, e onde o corpo espera armado enquanto o botao esta apertado (0 = nao espera) */
typedef struct { short clip; float len, hit0, hit1, hit2, hit3, chain, swing, swing2, wind; } AtkData;
static const AtkData atk_data[AT_COUNT] = {
    { CLIP_ATTACK, 0.950f, 0.235f, 0.370f, 9.000f, 9.000f, 0.460f, 0.200f, 9.000f, 0.170f },   /* SW1 */
    { CLIP_ATTACK2, 0.880f, 0.180f, 0.320f, 9.000f, 9.000f, 0.420f, 0.140f, 9.000f, 0.090f },   /* SW2 */
    { CLIP_ATTACK3, 1.120f, 0.285f, 0.410f, 9.000f, 9.000f, 0.620f, 0.240f, 9.000f, 0.190f },   /* SW3 */
    { CLIP_POWER, 1.420f, 0.520f, 0.710f, 9.000f, 9.000f, 9.000f, 0.470f, 9.000f, 0.000f },   /* SWP */
    { CLIP_SWDASH, 1.120f, 0.290f, 0.430f, 9.000f, 9.000f, 9.000f, 0.240f, 9.000f, 0.000f },   /* SWD */
    { CLIP_SWTHRUST, 0.800f, 0.130f, 0.270f, 9.000f, 9.000f, 0.340f, 0.100f, 9.000f, 0.000f },   /* SWT */
    { CLIP_AX1, 1.080f, 0.285f, 0.420f, 9.000f, 9.000f, 0.540f, 0.240f, 9.000f, 0.220f },   /* AX1 */
    { CLIP_AX2, 1.000f, 0.215f, 0.370f, 9.000f, 9.000f, 0.500f, 0.170f, 9.000f, 0.110f },   /* AX2 */
    { CLIP_AX3, 1.240f, 0.345f, 0.470f, 9.000f, 9.000f, 0.740f, 0.290f, 9.000f, 0.240f },   /* AX3 */
    { CLIP_AXPOWER, 1.520f, 0.585f, 0.700f, 9.000f, 9.000f, 9.000f, 0.520f, 9.000f, 0.000f },   /* AXP */
    { CLIP_MC1, 1.120f, 0.285f, 0.440f, 9.000f, 9.000f, 0.560f, 0.240f, 9.000f, 0.200f },   /* MC1 */
    { CLIP_MC2, 1.060f, 0.235f, 0.390f, 9.000f, 9.000f, 0.520f, 0.190f, 9.000f, 0.130f },   /* MC2 */
    { CLIP_MC3, 1.360f, 0.375f, 0.510f, 9.000f, 9.000f, 0.820f, 0.320f, 9.000f, 0.270f },   /* MC3 */
    { CLIP_MCPOWER, 1.640f, 0.645f, 0.780f, 9.000f, 9.000f, 9.000f, 0.580f, 9.000f, 0.000f },   /* MCP */
    { CLIP_UATK1, 0.520f, 0.100f, 0.200f, 9.000f, 9.000f, 0.240f, 0.050f, 9.000f, 0.050f },   /* FT1 */
    { CLIP_UATK2, 0.620f, 0.120f, 0.220f, 9.000f, 9.000f, 0.280f, 0.070f, 9.000f, 0.060f },   /* FT2 */
    { CLIP_UATK3, 0.740f, 0.155f, 0.280f, 9.000f, 9.000f, 0.400f, 0.090f, 9.000f, 0.090f },   /* FT3 */
    { CLIP_UPOWER, 1.100f, 0.400f, 0.550f, 9.000f, 9.000f, 9.000f, 0.360f, 9.000f, 0.000f },   /* FTP */
    { CLIP_KICK, 0.860f, 0.170f, 0.310f, 9.000f, 9.000f, 9.000f, 0.120f, 9.000f, 0.000f },   /* KICK */
    { CLIP_SHBASH, 0.780f, 0.130f, 0.280f, 9.000f, 9.000f, 0.380f, 0.090f, 9.000f, 0.000f },   /* BASH */
    { CLIP_DG1, 0.800f, 0.240f, 0.380f, 9.000f, 9.000f, 0.480f, 0.200f, 9.000f, 0.000f },   /* DG1 */
    { CLIP_DG2, 0.960f, 0.170f, 0.270f, 0.320f, 0.460f, 9.000f, 0.140f, 0.300f, 0.000f },   /* DG2 */
    { CLIP_DG3, 1.050f, 0.310f, 0.500f, 9.000f, 9.000f, 9.000f, 0.270f, 9.000f, 0.000f },   /* DG3 */
    { CLIP_TW1, 1.020f, 0.250f, 0.400f, 9.000f, 9.000f, 0.490f, 0.210f, 9.000f, 0.190f },   /* TW1 */
    { CLIP_TW2, 0.980f, 0.190f, 0.350f, 9.000f, 9.000f, 0.460f, 0.150f, 9.000f, 0.100f },   /* TW2 */
    { CLIP_TW3, 1.220f, 0.315f, 0.450f, 9.000f, 9.000f, 0.680f, 0.270f, 9.000f, 0.220f },   /* TW3 */
    { CLIP_TWPOWER, 1.560f, 0.530f, 0.730f, 9.000f, 9.000f, 9.000f, 0.480f, 9.000f, 0.000f },   /* TWP */
    { CLIP_TWDASH, 1.200f, 0.310f, 0.470f, 9.000f, 9.000f, 9.000f, 0.270f, 9.000f, 0.000f },   /* TWD */
    { CLIP_TWTHRUST, 0.880f, 0.150f, 0.300f, 9.000f, 9.000f, 0.380f, 0.110f, 9.000f, 0.000f },   /* TWT */
    { CLIP_TW_KICK, 0.860f, 0.170f, 0.310f, 9.000f, 9.000f, 9.000f, 0.120f, 9.000f, 0.000f },   /* TWK */
    { CLIP_TH1, 1.160f, 0.310f, 0.450f, 9.000f, 9.000f, 0.580f, 0.260f, 9.000f, 0.250f },   /* TH1 */
    { CLIP_TH2, 1.100f, 0.230f, 0.400f, 9.000f, 9.000f, 0.520f, 0.180f, 9.000f, 0.120f },   /* TH2 */
    { CLIP_TH3, 1.400f, 0.390f, 0.530f, 9.000f, 9.000f, 0.840f, 0.330f, 9.000f, 0.290f },   /* TH3 */
    { CLIP_THPOWER, 1.720f, 0.640f, 0.760f, 9.000f, 9.000f, 9.000f, 0.570f, 9.000f, 0.000f },   /* THP */
    { CLIP_ATTACK, 1.020f, 0.390f, 0.560f, 9.000f, 9.000f, 0.620f, 0.350f, 9.000f, 0.000f },   /* CL1 */
    { CLIP_ATTACK2, 0.980f, 0.290f, 0.460f, 9.000f, 9.000f, 9.000f, 0.250f, 9.000f, 0.000f },   /* CL2 */
    { CLIP_ATTACK3, 1.280f, 0.500f, 0.630f, 9.000f, 9.000f, 9.000f, 0.450f, 9.000f, 0.000f },   /* CL3 */
};
/* 2o golpe do machado nas duas maos: quanto o cabo gira dentro delas (graus, a cada GIRA_DT s), para o fio ir na frente */
#define GIRA_DT 0.040f
#define GIRA_N 29
static const short gira_th2[GIRA_N] = { 0, -2, -8, -18, -32, -51, -76, -105, -136, -163, -183, -194, -198, -196, -190, -179, -164, -148, -130, -110, -91, -72, -55, -38, -24, -13, -5, -1, 0 };
#define CAST_AT 0.240f      /* a bola de fogo sai da mao */
/* arco: duracao de sacar e de guardar, e quando ele passa das costas para a mao (e de volta) */
static const float bw_saca[2] = { 0.860f, 0.280f }, bw_guarda[2] = { 0.840f, 0.400f };

#endif
