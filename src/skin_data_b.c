/* GERADO: continuacao de skin_data.c (tools/split_skin_data.py). */
#include "skin.h"
#include "cabeca.h"
extern const float skin_jpos_m[], skin_jpos_f[], skin_leg_f[];   /* clip_data.c */
extern const SkinClip hero_m_clips[], hero_f_clips[], draugr_clips[];
/* poses do arco (tools/build_bow.py) */
extern const SkinClip draugr_clips[];
extern const SkinModel skin_draugr;
extern const unsigned char draugr_lower[];
extern const unsigned char hero_f_e11_col[];
extern const unsigned char hero_f_e11_flg[];
extern const signed char hero_f_e11_nrm[];
extern const unsigned short hero_f_e11_tri[];
extern const unsigned char hero_f_e11_wb[];
extern const unsigned char hero_f_e11_ww[];
extern const unsigned char hero_f_e12_col[];
extern const unsigned char hero_f_e12_flg[];
extern const signed char hero_f_e12_nrm[];
extern const unsigned short hero_f_e12_tri[];
extern const unsigned char hero_f_e12_wb[];
extern const unsigned char hero_f_e12_ww[];
extern const unsigned char hero_f_e13_col[];
extern const unsigned char hero_f_e13_flg[];
extern const signed char hero_f_e13_nrm[];
extern const unsigned short hero_f_e13_tri[];
extern const unsigned char hero_f_e13_wb[];
extern const unsigned char hero_f_e13_ww[];
extern const unsigned char hero_f_e14_col[];
extern const unsigned char hero_f_e14_flg[];
extern const signed char hero_f_e14_nrm[];
extern const unsigned short hero_f_e14_tri[];
extern const unsigned char hero_f_e14_wb[];
extern const unsigned char hero_f_e14_ww[];
extern const unsigned char hero_f_e15_col[];
extern const unsigned char hero_f_e15_flg[];
extern const signed char hero_f_e15_nrm[];
extern const unsigned short hero_f_e15_tri[];
extern const unsigned char hero_f_e15_wb[];
extern const unsigned char hero_f_e15_ww[];
extern const unsigned char hero_f_e16_col[];
extern const unsigned char hero_f_e16_flg[];
extern const signed char hero_f_e16_nrm[];
extern const unsigned short hero_f_e16_tri[];
extern const unsigned char hero_f_e16_wb[];
extern const unsigned char hero_f_e16_ww[];
extern const unsigned char hero_f_e17_col[];
extern const unsigned char hero_f_e17_flg[];
extern const signed char hero_f_e17_nrm[];
extern const unsigned short hero_f_e17_tri[];
extern const unsigned char hero_f_e17_wb[];
extern const unsigned char hero_f_e17_ww[];
extern const unsigned char hero_f_e18_col[];
extern const unsigned char hero_f_e18_flg[];
extern const signed char hero_f_e18_nrm[];
extern const unsigned short hero_f_e18_tri[];
extern const unsigned char hero_f_e18_wb[];
extern const unsigned char hero_f_e18_ww[];
extern const unsigned char hero_f_e3_col[];
extern const unsigned char hero_f_e3_flg[];
extern const signed char hero_f_e3_nrm[];
extern const unsigned short hero_f_e3_tri[];
extern const unsigned char hero_f_e3_wb[];
extern const unsigned char hero_f_e3_ww[];
extern const unsigned char hero_f_e4_col[];
extern const unsigned char hero_f_e4_flg[];
extern const signed char hero_f_e4_nrm[];
extern const unsigned short hero_f_e4_tri[];
extern const unsigned char hero_f_e4_wb[];
extern const unsigned char hero_f_e4_ww[];
extern const unsigned char hero_f_e5_col[];
extern const unsigned char hero_f_e5_flg[];
extern const signed char hero_f_e5_nrm[];
extern const unsigned short hero_f_e5_tri[];
extern const unsigned char hero_f_e5_wb[];
extern const unsigned char hero_f_e5_ww[];
extern const unsigned char hero_f_e6_col[];
extern const unsigned char hero_f_e6_flg[];
extern const signed char hero_f_e6_nrm[];
extern const unsigned short hero_f_e6_tri[];
extern const unsigned char hero_f_e6_wb[];
extern const unsigned char hero_f_e6_ww[];
extern const unsigned char hero_f_e7_col[];
extern const unsigned char hero_f_e7_flg[];
extern const signed char hero_f_e7_nrm[];
extern const unsigned short hero_f_e7_tri[];
extern const unsigned char hero_f_e7_wb[];
extern const unsigned char hero_f_e7_ww[];
extern const unsigned char hero_f_e8_col[];
extern const unsigned char hero_f_e8_flg[];
extern const signed char hero_f_e8_nrm[];
extern const unsigned short hero_f_e8_tri[];
extern const unsigned char hero_f_e8_wb[];
extern const unsigned char hero_f_e8_ww[];
extern const signed char hero_f_e9_l0_anrm[];
extern const unsigned char hero_f_e9_l0_aoff[];
extern const unsigned short hero_f_e9_l0_att[];
extern const unsigned char hero_f_e9_l0_attw[];
extern const unsigned char hero_f_e9_l0_awb[];
extern const unsigned char hero_f_e9_l0_aww[];
extern const unsigned char hero_f_e9_l0_col[];
extern const unsigned char hero_f_e9_l0_flg[];
extern const unsigned char hero_f_e9_l0_mod[];
extern const signed char hero_f_e9_l0_nrm[];
extern const unsigned short hero_f_e9_l0_tri[];
extern const unsigned char hero_f_e9_l0_wb[];
extern const unsigned char hero_f_e9_l0_ww[];
extern const signed char hero_f_e9_l1_anrm[];
extern const unsigned char hero_f_e9_l1_aoff[];
extern const unsigned short hero_f_e9_l1_att[];
extern const unsigned char hero_f_e9_l1_attw[];
extern const unsigned char hero_f_e9_l1_awb[];
extern const unsigned char hero_f_e9_l1_aww[];
extern const unsigned char hero_f_e9_l1_col[];
extern const unsigned char hero_f_e9_l1_flg[];
extern const unsigned char hero_f_e9_l1_mod[];
extern const signed char hero_f_e9_l1_nrm[];
extern const unsigned short hero_f_e9_l1_tri[];
extern const unsigned char hero_f_e9_l1_wb[];
extern const unsigned char hero_f_e9_l1_ww[];
extern const unsigned char hero_m_e11_col[];
extern const unsigned char hero_m_e11_flg[];
extern const signed char hero_m_e11_nrm[];
extern const unsigned short hero_m_e11_tri[];
extern const unsigned char hero_m_e11_wb[];
extern const unsigned char hero_m_e11_ww[];
extern const unsigned char hero_m_e12_col[];
extern const unsigned char hero_m_e12_flg[];
extern const signed char hero_m_e12_nrm[];
extern const unsigned short hero_m_e12_tri[];
extern const unsigned char hero_m_e12_wb[];
extern const unsigned char hero_m_e12_ww[];
extern const unsigned char hero_m_e13_col[];
extern const unsigned char hero_m_e13_flg[];
extern const signed char hero_m_e13_nrm[];
extern const unsigned short hero_m_e13_tri[];
extern const unsigned char hero_m_e13_wb[];
extern const unsigned char hero_m_e13_ww[];
extern const unsigned char hero_m_e14_col[];
extern const unsigned char hero_m_e14_flg[];
extern const signed char hero_m_e14_nrm[];
extern const unsigned short hero_m_e14_tri[];
extern const unsigned char hero_m_e14_wb[];
extern const unsigned char hero_m_e14_ww[];
extern const unsigned char hero_m_e15_col[];
extern const unsigned char hero_m_e15_flg[];
extern const signed char hero_m_e15_nrm[];
extern const unsigned short hero_m_e15_tri[];
extern const unsigned char hero_m_e15_wb[];
extern const unsigned char hero_m_e15_ww[];
extern const unsigned char hero_m_e16_col[];
extern const unsigned char hero_m_e16_flg[];
extern const signed char hero_m_e16_nrm[];
extern const unsigned short hero_m_e16_tri[];
extern const unsigned char hero_m_e16_wb[];
extern const unsigned char hero_m_e16_ww[];
extern const unsigned char hero_m_e17_col[];
extern const unsigned char hero_m_e17_flg[];
extern const signed char hero_m_e17_nrm[];
extern const unsigned short hero_m_e17_tri[];
extern const unsigned char hero_m_e17_wb[];
extern const unsigned char hero_m_e17_ww[];
extern const unsigned char hero_m_e18_col[];
extern const unsigned char hero_m_e18_flg[];
extern const signed char hero_m_e18_nrm[];
extern const unsigned short hero_m_e18_tri[];
extern const unsigned char hero_m_e18_wb[];
extern const unsigned char hero_m_e18_ww[];
extern const unsigned char hero_m_e3_col[];
extern const unsigned char hero_m_e3_flg[];
extern const signed char hero_m_e3_nrm[];
extern const unsigned short hero_m_e3_tri[];
extern const unsigned char hero_m_e3_wb[];
extern const unsigned char hero_m_e3_ww[];
extern const unsigned char hero_m_e4_col[];
extern const unsigned char hero_m_e4_flg[];
extern const signed char hero_m_e4_nrm[];
extern const unsigned short hero_m_e4_tri[];
extern const unsigned char hero_m_e4_wb[];
extern const unsigned char hero_m_e4_ww[];
extern const unsigned char hero_m_e5_col[];
extern const unsigned char hero_m_e5_flg[];
extern const signed char hero_m_e5_nrm[];
extern const unsigned short hero_m_e5_tri[];
extern const unsigned char hero_m_e5_wb[];
extern const unsigned char hero_m_e5_ww[];
extern const unsigned char hero_m_e6_col[];
extern const unsigned char hero_m_e6_flg[];
extern const signed char hero_m_e6_nrm[];
extern const unsigned short hero_m_e6_tri[];
extern const unsigned char hero_m_e6_wb[];
extern const unsigned char hero_m_e6_ww[];
extern const unsigned char hero_m_e7_col[];
extern const unsigned char hero_m_e7_flg[];
extern const signed char hero_m_e7_nrm[];
extern const unsigned short hero_m_e7_tri[];
extern const unsigned char hero_m_e7_wb[];
extern const unsigned char hero_m_e7_ww[];
extern const unsigned char hero_m_e8_col[];
extern const unsigned char hero_m_e8_flg[];
extern const signed char hero_m_e8_nrm[];
extern const unsigned short hero_m_e8_tri[];
extern const unsigned char hero_m_e8_wb[];
extern const unsigned char hero_m_e8_ww[];
extern const signed char hero_m_e9_l0_anrm[];
extern const unsigned char hero_m_e9_l0_aoff[];
extern const unsigned short hero_m_e9_l0_att[];
extern const unsigned char hero_m_e9_l0_attw[];
extern const unsigned char hero_m_e9_l0_awb[];
extern const unsigned char hero_m_e9_l0_aww[];
extern const unsigned char hero_m_e9_l0_col[];
extern const unsigned char hero_m_e9_l0_flg[];
extern const unsigned char hero_m_e9_l0_mod[];
extern const signed char hero_m_e9_l0_nrm[];
extern const unsigned short hero_m_e9_l0_tri[];
extern const unsigned char hero_m_e9_l0_wb[];
extern const unsigned char hero_m_e9_l0_ww[];
extern const signed char hero_m_e9_l1_anrm[];
extern const unsigned char hero_m_e9_l1_aoff[];
extern const unsigned short hero_m_e9_l1_att[];
extern const unsigned char hero_m_e9_l1_attw[];
extern const unsigned char hero_m_e9_l1_awb[];
extern const unsigned char hero_m_e9_l1_aww[];
extern const unsigned char hero_m_e9_l1_col[];
extern const unsigned char hero_m_e9_l1_flg[];
extern const unsigned char hero_m_e9_l1_mod[];
extern const signed char hero_m_e9_l1_nrm[];
extern const unsigned short hero_m_e9_l1_tri[];
extern const unsigned char hero_m_e9_l1_wb[];
extern const unsigned char hero_m_e9_l1_ww[];

/* clipes do UAL2 (tools/build_ual2.py) */
extern const SkinAnchor draugr_anchors[];
extern const unsigned char draugr_lower[];
extern const SkinAnchor hero_f_anchors[];
extern const SkinClip hero_f_clips[];
extern const SkinMesh hero_f_e11;
extern const unsigned char hero_f_e11_col[];
extern const unsigned char hero_f_e11_flg[];
extern const signed char hero_f_e11_nrm[];
extern const unsigned short hero_f_e11_tri[];
extern const unsigned char hero_f_e11_wb[];
extern const unsigned char hero_f_e11_ww[];
extern const SkinMesh hero_f_e12;
extern const unsigned char hero_f_e12_col[];
extern const unsigned char hero_f_e12_flg[];
extern const signed char hero_f_e12_nrm[];
extern const unsigned short hero_f_e12_tri[];
extern const unsigned char hero_f_e12_wb[];
extern const unsigned char hero_f_e12_ww[];
extern const SkinMesh hero_f_e13;
extern const unsigned char hero_f_e13_col[];
extern const unsigned char hero_f_e13_flg[];
extern const signed char hero_f_e13_nrm[];
extern const unsigned short hero_f_e13_tri[];
extern const unsigned char hero_f_e13_wb[];
extern const unsigned char hero_f_e13_ww[];
extern const SkinMesh hero_f_e14;
extern const unsigned char hero_f_e14_col[];
extern const unsigned char hero_f_e14_flg[];
extern const signed char hero_f_e14_nrm[];
extern const unsigned short hero_f_e14_tri[];
extern const unsigned char hero_f_e14_wb[];
extern const unsigned char hero_f_e14_ww[];
extern const SkinMesh hero_f_e15;
extern const unsigned char hero_f_e15_col[];
extern const unsigned char hero_f_e15_flg[];
extern const signed char hero_f_e15_nrm[];
extern const unsigned short hero_f_e15_tri[];
extern const unsigned char hero_f_e15_wb[];
extern const unsigned char hero_f_e15_ww[];
extern const SkinMesh hero_f_e16;
extern const unsigned char hero_f_e16_col[];
extern const unsigned char hero_f_e16_flg[];
extern const signed char hero_f_e16_nrm[];
extern const unsigned short hero_f_e16_tri[];
extern const unsigned char hero_f_e16_wb[];
extern const unsigned char hero_f_e16_ww[];
extern const SkinMesh hero_f_e17;
extern const unsigned char hero_f_e17_col[];
extern const unsigned char hero_f_e17_flg[];
extern const signed char hero_f_e17_nrm[];
extern const unsigned short hero_f_e17_tri[];
extern const unsigned char hero_f_e17_wb[];
extern const unsigned char hero_f_e17_ww[];
extern const SkinMesh hero_f_e18;
extern const unsigned char hero_f_e18_col[];
extern const unsigned char hero_f_e18_flg[];
extern const signed char hero_f_e18_nrm[];
extern const unsigned short hero_f_e18_tri[];
extern const unsigned char hero_f_e18_wb[];
extern const unsigned char hero_f_e18_ww[];
extern const SkinMesh hero_f_e21_l0;
extern const SkinMesh hero_f_e21_l1;
extern const SkinMesh hero_f_e3;
extern const unsigned char hero_f_e3_col[];
extern const unsigned char hero_f_e3_flg[];
extern const signed char hero_f_e3_nrm[];
extern const unsigned short hero_f_e3_tri[];
extern const unsigned char hero_f_e3_wb[];
extern const unsigned char hero_f_e3_ww[];
extern const SkinMesh hero_f_e4;
extern const unsigned char hero_f_e4_col[];
extern const unsigned char hero_f_e4_flg[];
extern const signed char hero_f_e4_nrm[];
extern const unsigned short hero_f_e4_tri[];
extern const unsigned char hero_f_e4_wb[];
extern const unsigned char hero_f_e4_ww[];
extern const SkinMesh hero_f_e5;
extern const unsigned char hero_f_e5_col[];
extern const unsigned char hero_f_e5_flg[];
extern const signed char hero_f_e5_nrm[];
extern const unsigned short hero_f_e5_tri[];
extern const unsigned char hero_f_e5_wb[];
extern const unsigned char hero_f_e5_ww[];
extern const SkinMesh hero_f_e6;
extern const unsigned char hero_f_e6_col[];
extern const unsigned char hero_f_e6_flg[];
extern const signed char hero_f_e6_nrm[];
extern const unsigned short hero_f_e6_tri[];
extern const unsigned char hero_f_e6_wb[];
extern const unsigned char hero_f_e6_ww[];
extern const SkinMesh hero_f_e7;
extern const unsigned char hero_f_e7_col[];
extern const unsigned char hero_f_e7_flg[];
extern const signed char hero_f_e7_nrm[];
extern const unsigned short hero_f_e7_tri[];
extern const unsigned char hero_f_e7_wb[];
extern const unsigned char hero_f_e7_ww[];
extern const SkinMesh hero_f_e8;
extern const unsigned char hero_f_e8_col[];
extern const unsigned char hero_f_e8_flg[];
extern const signed char hero_f_e8_nrm[];
extern const unsigned short hero_f_e8_tri[];
extern const unsigned char hero_f_e8_wb[];
extern const unsigned char hero_f_e8_ww[];
extern const SkinMesh hero_f_e9_l0;
extern const signed char hero_f_e9_l0_anrm[];
extern const unsigned char hero_f_e9_l0_aoff[];
extern const float hero_f_e9_l0_apos[];
extern const unsigned short hero_f_e9_l0_att[];
extern const unsigned char hero_f_e9_l0_attw[];
extern const unsigned char hero_f_e9_l0_awb[];
extern const unsigned char hero_f_e9_l0_aww[];
extern const unsigned char hero_f_e9_l0_col[];
extern const unsigned char hero_f_e9_l0_flg[];
extern const unsigned char hero_f_e9_l0_mod[];
extern const signed char hero_f_e9_l0_nrm[];
extern const float hero_f_e9_l0_pos[];
extern const unsigned short hero_f_e9_l0_tri[];
extern const unsigned char hero_f_e9_l0_wb[];
extern const unsigned char hero_f_e9_l0_ww[];
extern const SkinMesh hero_f_e9_l1;
extern const signed char hero_f_e9_l1_anrm[];
extern const unsigned char hero_f_e9_l1_aoff[];
extern const float hero_f_e9_l1_apos[];
extern const unsigned short hero_f_e9_l1_att[];
extern const unsigned char hero_f_e9_l1_attw[];
extern const unsigned char hero_f_e9_l1_awb[];
extern const unsigned char hero_f_e9_l1_aww[];
extern const unsigned char hero_f_e9_l1_col[];
extern const unsigned char hero_f_e9_l1_flg[];
extern const unsigned char hero_f_e9_l1_mod[];
extern const signed char hero_f_e9_l1_nrm[];
extern const float hero_f_e9_l1_pos[];
extern const unsigned short hero_f_e9_l1_tri[];
extern const unsigned char hero_f_e9_l1_wb[];
extern const unsigned char hero_f_e9_l1_ww[];
extern const SkinMesh hero_f_p0_l1;
extern const SkinMesh hero_m_e11;
extern const unsigned char hero_m_e11_col[];
extern const unsigned char hero_m_e11_flg[];
extern const signed char hero_m_e11_nrm[];
extern const unsigned short hero_m_e11_tri[];
extern const unsigned char hero_m_e11_wb[];
extern const unsigned char hero_m_e11_ww[];
extern const SkinMesh hero_m_e12;
extern const unsigned char hero_m_e12_col[];
extern const unsigned char hero_m_e12_flg[];
extern const signed char hero_m_e12_nrm[];
extern const unsigned short hero_m_e12_tri[];
extern const unsigned char hero_m_e12_wb[];
extern const unsigned char hero_m_e12_ww[];
extern const SkinMesh hero_m_e13;
extern const unsigned char hero_m_e13_col[];
extern const unsigned char hero_m_e13_flg[];
extern const signed char hero_m_e13_nrm[];
extern const unsigned short hero_m_e13_tri[];
extern const unsigned char hero_m_e13_wb[];
extern const unsigned char hero_m_e13_ww[];
extern const SkinMesh hero_m_e14;
extern const unsigned char hero_m_e14_col[];
extern const unsigned char hero_m_e14_flg[];
extern const signed char hero_m_e14_nrm[];
extern const unsigned short hero_m_e14_tri[];
extern const unsigned char hero_m_e14_wb[];
extern const unsigned char hero_m_e14_ww[];
extern const SkinMesh hero_m_e15;
extern const unsigned char hero_m_e15_col[];
extern const unsigned char hero_m_e15_flg[];
extern const signed char hero_m_e15_nrm[];
extern const unsigned short hero_m_e15_tri[];
extern const unsigned char hero_m_e15_wb[];
extern const unsigned char hero_m_e15_ww[];
extern const SkinMesh hero_m_e16;
extern const unsigned char hero_m_e16_col[];
extern const unsigned char hero_m_e16_flg[];
extern const signed char hero_m_e16_nrm[];
extern const unsigned short hero_m_e16_tri[];
extern const unsigned char hero_m_e16_wb[];
extern const unsigned char hero_m_e16_ww[];
extern const SkinMesh hero_m_e17;
extern const unsigned char hero_m_e17_col[];
extern const unsigned char hero_m_e17_flg[];
extern const signed char hero_m_e17_nrm[];
extern const unsigned short hero_m_e17_tri[];
extern const unsigned char hero_m_e17_wb[];
extern const unsigned char hero_m_e17_ww[];
extern const SkinMesh hero_m_e18;
extern const unsigned char hero_m_e18_col[];
extern const unsigned char hero_m_e18_flg[];
extern const signed char hero_m_e18_nrm[];
extern const unsigned short hero_m_e18_tri[];
extern const unsigned char hero_m_e18_wb[];
extern const unsigned char hero_m_e18_ww[];
extern const SkinMesh hero_m_e21_l0;
extern const SkinMesh hero_m_e21_l1;
extern const SkinMesh hero_m_e3;
extern const unsigned char hero_m_e3_col[];
extern const unsigned char hero_m_e3_flg[];
extern const signed char hero_m_e3_nrm[];
extern const unsigned short hero_m_e3_tri[];
extern const unsigned char hero_m_e3_wb[];
extern const unsigned char hero_m_e3_ww[];
extern const SkinMesh hero_m_e4;
extern const unsigned char hero_m_e4_col[];
extern const unsigned char hero_m_e4_flg[];
extern const signed char hero_m_e4_nrm[];
extern const unsigned short hero_m_e4_tri[];
extern const unsigned char hero_m_e4_wb[];
extern const unsigned char hero_m_e4_ww[];
extern const SkinMesh hero_m_e5;
extern const unsigned char hero_m_e5_col[];
extern const unsigned char hero_m_e5_flg[];
extern const signed char hero_m_e5_nrm[];
extern const unsigned short hero_m_e5_tri[];
extern const unsigned char hero_m_e5_wb[];
extern const unsigned char hero_m_e5_ww[];
extern const SkinMesh hero_m_e6;
extern const unsigned char hero_m_e6_col[];
extern const unsigned char hero_m_e6_flg[];
extern const signed char hero_m_e6_nrm[];
extern const unsigned short hero_m_e6_tri[];
extern const unsigned char hero_m_e6_wb[];
extern const unsigned char hero_m_e6_ww[];
extern const SkinMesh hero_m_e7;
extern const unsigned char hero_m_e7_col[];
extern const unsigned char hero_m_e7_flg[];
extern const signed char hero_m_e7_nrm[];
extern const unsigned short hero_m_e7_tri[];
extern const unsigned char hero_m_e7_wb[];
extern const unsigned char hero_m_e7_ww[];
extern const SkinMesh hero_m_e8;
extern const unsigned char hero_m_e8_col[];
extern const unsigned char hero_m_e8_flg[];
extern const signed char hero_m_e8_nrm[];
extern const unsigned short hero_m_e8_tri[];
extern const unsigned char hero_m_e8_wb[];
extern const unsigned char hero_m_e8_ww[];
extern const SkinMesh hero_m_e9_l0;
extern const signed char hero_m_e9_l0_anrm[];
extern const unsigned char hero_m_e9_l0_aoff[];
extern const float hero_m_e9_l0_apos[];
extern const unsigned short hero_m_e9_l0_att[];
extern const unsigned char hero_m_e9_l0_attw[];
extern const unsigned char hero_m_e9_l0_awb[];
extern const unsigned char hero_m_e9_l0_aww[];
extern const unsigned char hero_m_e9_l0_col[];
extern const unsigned char hero_m_e9_l0_flg[];
extern const unsigned char hero_m_e9_l0_mod[];
extern const signed char hero_m_e9_l0_nrm[];
extern const float hero_m_e9_l0_pos[];
extern const unsigned short hero_m_e9_l0_tri[];
extern const unsigned char hero_m_e9_l0_wb[];
extern const unsigned char hero_m_e9_l0_ww[];
extern const SkinMesh hero_m_e9_l1;
extern const signed char hero_m_e9_l1_anrm[];
extern const unsigned char hero_m_e9_l1_aoff[];
extern const float hero_m_e9_l1_apos[];
extern const unsigned short hero_m_e9_l1_att[];
extern const unsigned char hero_m_e9_l1_attw[];
extern const unsigned char hero_m_e9_l1_awb[];
extern const unsigned char hero_m_e9_l1_aww[];
extern const unsigned char hero_m_e9_l1_col[];
extern const unsigned char hero_m_e9_l1_flg[];
extern const unsigned char hero_m_e9_l1_mod[];
extern const signed char hero_m_e9_l1_nrm[];
extern const float hero_m_e9_l1_pos[];
extern const unsigned short hero_m_e9_l1_tri[];
extern const unsigned char hero_m_e9_l1_wb[];
extern const unsigned char hero_m_e9_l1_ww[];
extern const SkinMesh hero_m_p0_l0;
extern const SkinMesh hero_m_p0_l1;










SkinPart hero_m_parts[32] = { { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &cabelo_malha[0][0][0], &cabelo_malha[0][0][1] } }, { { &barba_malha[1][0], &barba_malha[1][1] } }, { { &hero_m_e21_l1, &hero_m_e21_l1 } }, { { &hero_m_e21_l1, &hero_m_e21_l1 } }, { { &cabeca_cilios[0], &hero_m_e21_l1 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e3, &hero_m_e3 } }, { { &hero_m_e4, &hero_m_e4 } }, { { &hero_m_e5, &hero_m_e5 } }, { { &hero_m_e6, &hero_m_e6 } }, { { &hero_m_e7, &hero_m_e7 } }, { { &hero_m_e8, &hero_m_e8 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e11, &hero_m_e11 } }, { { &hero_m_e12, &hero_m_e12 } }, { { &hero_m_e13, &hero_m_e13 } }, { { &hero_m_e14, &hero_m_e14 } }, { { &hero_m_e15, &hero_m_e15 } }, { { &hero_m_e16, &hero_m_e16 } }, { { &hero_m_e17, &hero_m_e17 } }, { { &hero_m_e18, &hero_m_e18 } }, { { &cabeca_malha[0][0], &cabeca_malha[0][1] } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &cabeca_palpebras[0], &hero_m_e21_l1 } }, { { &cabeca_boca[0], &hero_m_e21_l1 } } };

/* Superhero_Male_FullBody.gltf Swing(guard) */
/* Superhero_Male_FullBody.gltf Walk_Loop */
/* Superhero_Male_FullBody.gltf Jog_Fwd_Loop */
/* Superhero_Male_FullBody.gltf Death01 */
/* Superhero_Male_FullBody.gltf Hit_Chest */

/* Superhero_Male_FullBody.gltf Spell_Simple_Shoot */
/* Superhero_Male_FullBody.gltf Sprint_Loop */
/* Superhero_Male_FullBody.gltf Sword_Idle */
/* Superhero_Male_FullBody.gltf Seg(Jump_Start,0.19,0.6,1,1) */
/* Superhero_Male_FullBody.gltf Seg(Jump_Loop,0,1,1,1) */
/* Superhero_Male_FullBody.gltf Seg(Jump_Land,0,0.8,1,0) */
/* Superhero_Male_FullBody.gltf Keys(box_idle) */
/* Superhero_Male_FullBody.gltf Punch_Jab */
/* Superhero_Male_FullBody.gltf Punch_Cross */
/* Superhero_Male_FullBody.gltf Keys(haymaker) */
/* Superhero_Male_FullBody.gltf StrideWalk(walk_back,Walk_Loop,1.25,1) */
/* Superhero_Male_FullBody.gltf SideStep(side_l,1,2,0.5) */
/* Superhero_Male_FullBody.gltf SideStep(side_r,-1,2,0.5) */
/* Superhero_Male_FullBody.gltf StrideWalk(walk_fwd,Walk_Loop,1.4,0) */
/* Superhero_Male_FullBody.gltf Idle_Loop */
/* Superhero_Male_FullBody.gltf Strike(draw) */

/* Superhero_Male_FullBody.gltf Strike(sheathe) */

/* Superhero_Male_FullBody.gltf Strike(draw_s) */

/* Superhero_Male_FullBody.gltf Strike(sheathe_s) */

/* Superhero_Male_FullBody.gltf Keys(wave) */
/* Superhero_Male_FullBody.gltf Idle_Talking_Loop */
const SkinAnchor hero_m_anchors[17] = { { 6, { -0.033776f, 1.6985f, 0.069586f } }, { 6, { 0.033776f, 1.6985f, 0.069586f } }, { 10, { 0.78649f, 1.4555f, -0.0454f } }, { 34, { -0.78649f, 1.4555f, -0.0454f } }, { 6, { 0.0f, 1.9498f, -0.0274f } }, { 4, { 0.19001f, 1.4609f, -0.19345f } }, { 4, { -0.19001f, 1.4609f, -0.19345f } }, { 3, { 0.0f, 1.1978f, -0.0061f } }, { 1, { 0.0f, 0.9291f, -0.043f } }, { 55, { 0.11431f, 0.7568f, -0.03605f } }, { 60, { -0.11431f, 0.7568f, -0.03605f } }, { 56, { 0.11431f, 0.31445f, -0.0618f } }, { 61, { -0.11431f, 0.31445f, -0.0618f } }, { 1, { 0.085f, 1.012f, 0.12091f } }, { 1, { -0.085f, 1.012f, 0.12091f } }, { 56, { 0.11431f, 0.5424f, -0.0161f } }, { 61, { -0.11431f, 0.5424f, -0.0161f } } };

const unsigned char hero_m_lower[65] = { 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };

const float hero_m_jaw[4] = { 0.00000f, 1.66023f, -0.00906f, 59 };
extern const float outfit_joints_m[24];
const SkinModel skin_hero_m = { 65, 32, hero_m_parts, hero_m_clips, hero_m_anchors, hero_m_lower, hero_m_jaw, outfit_joints_m, skin_jpos_m, 0 };

/* ---- hero_f ---- */










#ifdef CORPO_ANTIGO      /* fora do jogo; as ferramentas de roupa ainda leem (tools/pecas.py, game_mesh) */
const float hero_f_c0_l0_pos[3192] = {
    -0.83440f, 1.41970f, -0.04032f, -0.83199f, 1.41640f, -0.04997f, -0.82164f, 1.41800f, -0.06233f, -0.82060f, 1.41560f, -0.07333f,
    -0.81952f, 1.42070f, -0.03780f, -0.81895f, 1.42190f, -0.04865f, -0.81655f, 1.41680f, -0.01823f, -0.81474f, 1.41020f, -0.01200f,
    -0.80780f, 1.42200f, -0.06191f, -0.80703f, 1.40510f, -0.06278f, -0.80702f, 1.42110f, -0.07273f, -0.80442f, 1.41150f, -0.01049f,
    -0.80344f, 1.40900f, -0.04846f, -0.80339f, 1.40680f, -0.04053f, -0.80218f, 1.41850f, -0.02087f, -0.80136f, 1.40400f, -0.02462f,
    -0.80056f, 1.41840f, -0.08702f, -0.80035f, 1.41540f, -0.09805f, -0.79230f, 1.41160f, -0.05672f, -0.79193f, 1.42070f, -0.08753f,
    -0.78814f, 1.41830f, -0.09804f, -0.78640f, 1.40890f, -0.09763f, -0.78456f, 1.41320f, -0.00889f, -0.78327f, 1.40100f, -0.01825f,
    -0.77729f, 1.41400f, -0.08120f, -0.77384f, 1.42040f, -0.03250f, -0.77310f, 1.40490f, -0.04018f, -0.76972f, 1.42080f, -0.05110f,
    -0.76425f, 1.41770f, -0.02491f, -0.76111f, 1.41290f, -0.05451f, -0.76018f, 1.42150f, -0.07555f, -0.75937f, 1.40250f, -0.01631f,
    -0.75728f, 1.42300f, -0.05541f, -0.75466f, 1.41040f, -0.09614f, -0.75245f, 1.40880f, -0.08211f, -0.74913f, 1.42560f, -0.08656f,
    -0.73984f, 1.41520f, -0.00815f, -0.73599f, 1.42130f, -0.07444f, -0.73164f, 1.40510f, -0.02538f, -0.73162f, 1.40790f, -0.03854f,
    -0.72995f, 1.41390f, -0.07199f, -0.72967f, 1.41110f, -0.05424f, -0.72944f, 1.41760f, -0.02661f, -0.72865f, 1.42290f, -0.05130f,
    -0.72864f, 1.42800f, -0.03568f, -0.72764f, 1.42250f, -0.05402f, -0.72518f, 1.42220f, -0.03113f, -0.72514f, 1.40700f, -0.07882f,
    -0.72447f, 1.36780f, 0.01077f, -0.72373f, 1.42040f, -0.07334f, -0.72298f, 1.42820f, -0.08309f, -0.72166f, 1.35740f, 0.02338f,
    -0.72096f, 1.36530f, 0.01836f, -0.72024f, 1.41160f, -0.09215f, -0.71997f, 1.35420f, 0.00591f, -0.71700f, 1.35250f, 0.01506f,
    -0.71673f, 1.36730f, 0.01594f, -0.71151f, 1.43540f, -0.06121f, -0.71093f, 1.35740f, 0.01452f, -0.70706f, 1.43270f, -0.08373f,
    -0.70450f, 1.43110f, -0.02130f, -0.70418f, 1.42240f, -0.00795f, -0.69901f, 1.40330f, -0.01268f, -0.69505f, 1.40260f, -0.03492f,
    -0.69147f, 1.38310f, -0.01000f, -0.69095f, 1.39490f, -0.00721f, -0.68420f, 1.39950f, -0.04522f, -0.67723f, 1.42110f, -0.00709f,
    -0.66796f, 1.38510f, 0.01130f, -0.66762f, 1.38300f, -0.02417f, -0.66488f, 1.37550f, -0.01216f, -0.65321f, 1.43220f, -0.08052f,
    -0.65095f, 1.39930f, -0.06693f, -0.65073f, 1.43540f, -0.06877f, -0.65067f, 1.40370f, -0.08363f, -0.64948f, 1.43940f, -0.04486f,
    -0.64893f, 1.39900f, -0.06003f, -0.64858f, 1.43550f, -0.03315f, -0.64725f, 1.41220f, -0.08791f, -0.64671f, 1.42970f, -0.02317f,
    -0.64369f, 1.42300f, -0.08826f, -0.64256f, 1.39800f, -0.07476f, -0.64216f, 1.39750f, -0.06578f, -0.64059f, 1.43070f, -0.07981f,
    -0.64033f, 1.40230f, -0.08233f, -0.63926f, 1.39590f, -0.05299f, -0.63852f, 1.39510f, -0.04862f, -0.63831f, 1.43510f, -0.06910f,
    -0.63714f, 1.43830f, -0.05625f, -0.63658f, 1.43940f, -0.04508f, -0.63571f, 1.43600f, -0.03411f, -0.63498f, 1.41190f, -0.08424f,
    -0.63439f, 1.43020f, -0.02406f, -0.63304f, 1.39680f, -0.03855f, -0.62997f, 1.40290f, -0.02277f, -0.62989f, 1.39850f, -0.04428f,
    -0.62263f, 1.39930f, -0.03522f, -0.62159f, 1.42250f, -0.02180f, -0.62154f, 1.40330f, -0.02731f, -0.62149f, 1.43050f, -0.02704f,
    -0.62138f, 1.41170f, -0.02266f, -0.61345f, 1.40360f, -0.07913f, -0.61187f, 1.42200f, -0.02558f, -0.59116f, 1.39690f, -0.05251f,
    -0.58516f, 1.43020f, -0.08257f, -0.58309f, 1.43770f, -0.07434f, -0.55796f, 1.40760f, -0.02517f, -0.55790f, 1.43130f, -0.02890f,
    -0.55652f, 1.44280f, -0.04480f, -0.54045f, 1.39310f, -0.07942f, -0.53234f, 1.44500f, -0.07202f, -0.47835f, 1.39730f, -0.09286f,
    -0.47297f, 1.37130f, -0.06251f, -0.47018f, 1.37040f, -0.04645f, -0.46815f, 1.37720f, -0.03035f, -0.46517f, 1.39490f, -0.01902f,
    -0.46507f, 1.45230f, -0.02180f, -0.46434f, 1.43600f, -0.01355f, -0.45043f, 1.40600f, -0.09687f, -0.44994f, 1.42650f, -0.09541f,
    -0.44771f, 1.39020f, -0.09159f, -0.44566f, 1.44550f, -0.08290f, -0.44395f, 1.37830f, -0.08173f, -0.43756f, 1.46330f, -0.05144f,
    -0.43624f, 1.46410f, -0.03707f, -0.43486f, 1.45700f, -0.02211f, -0.43425f, 1.36760f, -0.05636f, -0.42941f, 1.37540f, -0.02983f,
    -0.41378f, 1.45540f, -0.06968f, -0.40902f, 1.39520f, -0.01834f, -0.39826f, 1.39930f, -0.09639f, -0.39483f, 1.42340f, -0.09578f,
    -0.39395f, 1.38290f, -0.02721f, -0.39347f, 1.37770f, -0.06102f, -0.39225f, 1.42400f, -0.01026f, -0.39053f, 1.37890f, -0.03918f,
    -0.38847f, 1.45050f, -0.07487f, -0.38550f, 1.44590f, -0.02105f, -0.38491f, 1.46000f, -0.06072f, -0.38245f, 1.39750f, -0.09100f,
    -0.37398f, 1.39860f, -0.00705f, -0.36993f, 1.42280f, -0.00718f, -0.36756f, 1.42570f, -0.09118f, -0.36433f, 1.44150f, -0.02122f,
    -0.33230f, 1.44890f, -0.05330f, -0.31804f, 1.37520f, -0.06449f, -0.31475f, 1.38260f, -0.01634f, -0.31445f, 1.40140f, -0.00835f,
    -0.31353f, 1.38640f, -0.08485f, -0.28933f, 1.37310f, -0.08126f, -0.28865f, 1.37010f, -0.05135f, -0.27931f, 1.43950f, -0.02389f,
    -0.27291f, 1.43560f, -0.08721f, -0.26305f, 1.38020f, -0.09537f, -0.25853f, 1.42460f, -0.00922f, -0.24371f, 1.36200f, -0.06935f,
    -0.23407f, 1.42380f, -0.09913f, -0.23185f, 1.44230f, -0.02407f, -0.22862f, 1.44300f, -0.07468f, -0.22694f, 1.44930f, -0.04265f,
    -0.22219f, 1.36570f, -0.08637f, -0.22127f, 1.37000f, -0.03093f, -0.22041f, 1.38210f, -0.01362f, -0.21457f, 1.42730f, -0.00925f,
    -0.20542f, 0.84653f, 0.01494f, -0.20081f, 0.80751f, -0.02700f, -0.19594f, 0.71474f, 0.00416f, -0.18913f, 1.35930f, -0.06941f,
    -0.18909f, 1.43800f, -0.09073f, -0.18884f, 0.79585f, 0.05149f, -0.18817f, 1.46656f, -0.04039f, -0.18770f, 0.68266f, -0.03422f,
    -0.18759f, 0.67395f, -0.00276f, -0.18639f, 1.46366f, -0.06143f, -0.18615f, 0.80544f, -0.05875f, -0.18187f, 0.68158f, -0.06253f,
    -0.18135f, 0.01542f, 0.04418f, -0.18104f, 0.35175f, -0.10388f, -0.18070f, 0.38378f, -0.07769f, -0.18012f, 0.01060f, 0.02595f,
    -0.17726f, 0.41680f, -0.09404f, -0.17627f, 1.37030f, -0.02944f, -0.17430f, 0.66613f, 0.02725f, -0.17377f, 0.35140f, -0.12996f,
    -0.17325f, 0.00721f, -0.01732f, -0.17323f, 0.38292f, -0.05461f, -0.17312f, 1.40570f, -0.00831f, -0.17300f, 1.00320f, 0.01236f,
    -0.17190f, 1.40920f, -0.10095f, -0.17134f, 0.30842f, -0.06160f, -0.17103f, 0.41629f, -0.12154f, -0.16967f, 0.59462f, -0.04416f,
    -0.16958f, 0.59647f, -0.06607f, -0.16786f, 0.68016f, -0.08674f, -0.16773f, 0.26354f, -0.08324f, -0.16699f, 1.45953f, -0.01936f,
    -0.16677f, 0.03592f, -0.00501f, -0.16636f, 0.26357f, -0.10203f, -0.16415f, -0.00186f, 0.07366f, -0.16407f, 0.59240f, -0.02028f,
    -0.16327f, 0.00127f, 0.04328f, -0.16300f, 0.34964f, -0.03942f, -0.16276f, 0.49523f, -0.05839f, -0.16234f, 0.88968f, -0.08651f,
    -0.16228f, 0.49805f, -0.07675f, -0.16161f, 1.00120f, 0.04161f, -0.16068f, 0.04120f, -0.05742f, -0.16057f, 0.00668f, -0.08800f,
    -0.16016f, 0.02450f, 0.05608f, -0.15981f, 0.06324f, -0.07806f, -0.15800f, 0.02845f, 0.03227f, -0.15742f, 0.04171f, -0.09118f,
    -0.15719f, -0.00729f, 0.02120f, -0.15638f, 1.35100f, -0.06850f, -0.15598f, 0.51957f, -0.03515f, -0.15589f, 0.55581f, -0.08304f,
    -0.15479f, 1.35490f, -0.04685f, -0.15463f, -0.00157f, -0.00268f, -0.15455f, 1.35850f, -0.08194f, -0.15416f, 0.06069f, -0.09197f,
    -0.15402f, 1.37770f, -0.09165f, -0.15395f, 0.58990f, -0.00065f, -0.15385f, 0.04831f, -0.00061f, -0.15385f, 0.34994f, -0.15096f,
    -0.15380f, 1.04660f, -0.02219f, -0.15328f, 1.41024f, -0.00652f, -0.15320f, 0.83813f, 0.07963f, -0.15312f, 0.07994f, -0.07848f,
    -0.15309f, -0.00126f, -0.07565f, -0.15305f, 1.39410f, -0.01314f, -0.15284f, 0.06671f, -0.05076f, -0.15186f, 1.42696f, -0.00811f,
    -0.15202f, 0.00745f, 0.08699f, -0.15101f, 0.41401f, -0.14438f, -0.15085f, 0.70269f, 0.05681f, -0.15041f, 0.46829f, -0.03231f,
    -0.15029f, 0.00023f, -0.10018f, -0.14833f, 1.33670f, -0.06170f, -0.14817f, 0.00194f, 0.09867f, -0.14796f, 0.21369f, -0.05677f,
    -0.14693f, 0.16357f, -0.07099f, -0.14647f, 0.34817f, -0.02894f, -0.14562f, 1.43849f, -0.09565f, -0.14561f, 0.51658f, -0.02144f,
    -0.14467f, 0.10336f, -0.06067f, -0.14464f, 0.67654f, -0.10141f, -0.14450f, 0.01899f, -0.12299f, -0.14348f, 0.62223f, 0.03073f,
    -0.14307f, 1.34380f, -0.07963f, -0.14263f, 0.16374f, -0.06091f, -0.14249f, 0.26208f, -0.13402f, -0.14204f, 1.34540f, -0.02821f,
    -0.14095f, 0.16345f, -0.10585f, -0.14082f, 0.59688f, -0.09451f, -0.13978f, 0.07480f, -0.10298f, -0.13947f, 0.50141f, -0.10907f,
    -0.13876f, 1.01130f, -0.09472f, -0.13874f, 1.29820f, -0.04711f, -0.13729f, 1.34200f, 0.07154f, -0.13717f, 0.03119f, 0.04199f,
    -0.13653f, 0.00870f, 0.10554f, -0.13600f, 1.33920f, 0.04928f, -0.13540f, 0.56305f, 0.00175f, -0.13536f, 1.36730f, -0.00329f,
    -0.13526f, 1.32400f, 0.05233f, -0.13499f, 1.38279f, 0.02647f, -0.13496f, 1.35350f, 0.05035f, -0.13437f, 1.32770f, 0.09826f,
    -0.13358f, 1.30480f, -0.01152f, -0.13348f, 0.87789f, -0.11114f, -0.13294f, 1.35520f, 0.06851f, -0.13287f, 1.30800f, 0.05906f,
    -0.13283f, 1.29830f, -0.07068f, -0.13275f, 0.08990f, -0.04486f, -0.13211f, 0.02686f, 0.07780f, -0.13124f, 0.00234f, -0.12539f,
    -0.13113f, 1.26500f, -0.03620f, -0.12949f, 1.36217f, 0.06696f, -0.12938f, 1.07120f, -0.04975f, -0.12914f, 1.26350f, 0.00178f,
    -0.12884f, 0.00140f, 0.10430f, -0.12863f, 1.06930f, 0.03450f, -0.12714f, 1.35910f, 0.00564f, -0.12703f, 0.34781f, -0.16087f,
    -0.12678f, 0.45754f, -0.02167f, -0.12598f, 0.01825f, -0.13141f, -0.12543f, 0.41121f, -0.15397f, -0.12507f, 0.05602f, -0.12334f,
    -0.12493f, 1.26710f, -0.06083f, -0.12378f, 0.26078f, -0.14118f, -0.12341f, 1.30630f, 0.01617f, -0.12307f, 1.36069f, 0.08361f,
    -0.12320f, 0.02848f, 0.08166f, -0.12153f, 1.42643f, 0.01106f, -0.12310f, 0.16230f, -0.12452f, -0.12300f, 0.21141f, -0.04736f,
    -0.12199f, 1.36270f, -0.10748f, -0.12124f, 1.41530f, -0.10308f, -0.12151f, 1.28950f, 0.02956f, -0.12144f, 1.31010f, 0.03773f,
    -0.12118f, 1.32100f, -0.09889f, -0.12090f, 0.03090f, 0.05022f, -0.11985f, 1.03040f, 0.05658f, -0.11914f, 1.33020f, 0.12349f,
    -0.11910f, 1.30450f, -0.09216f, -0.11887f, 0.55469f, -0.10587f, -0.11738f, 1.36939f, 0.07514f, -0.11797f, 1.11760f, -0.01461f,
    -0.11770f, 0.71237f, -0.10962f, -0.11762f, 0.50090f, -0.11731f, -0.11672f, -0.00169f, 0.07873f, -0.11642f, 0.50961f, 0.00441f,
    -0.11538f, 0.74158f, 0.07285f, -0.11535f, 1.27040f, -0.07741f, -0.11491f, 1.23090f, 0.04848f, -0.11456f, -0.00817f, 0.03542f,
    -0.11300f, 1.11370f, 0.03422f, -0.11275f, 1.07330f, -0.07245f, -0.11211f, 0.83230f, 0.08559f, -0.11203f, 1.14010f, 0.01072f,
    -0.11131f, 1.06470f, 0.05094f, -0.11045f, 0.34519f, -0.02997f, -0.11014f, 1.24530f, -0.06794f, -0.10796f, 1.41543f, -0.10373f,
    -0.10898f, 0.00645f, -0.04076f, -0.10877f, 1.16190f, 0.03654f, -0.10755f, 1.36352f, 0.10038f, -0.10856f, 0.25901f, -0.04472f,
    -0.10855f, 0.05294f, -0.11817f, -0.10847f, 1.13810f, 0.03519f, -0.10808f, 0.08875f, -0.04083f, -0.10788f, 1.19130f, -0.01431f,
    -0.10765f, 0.86575f, -0.11525f, -0.10744f, 0.01845f, -0.12879f, -0.10710f, 0.16113f, -0.05242f, -0.10657f, 0.11984f, -0.05105f,
    -0.10584f, 0.21172f, -0.13121f, -0.10282f, 1.43483f, -0.09441f, -0.10465f, 0.00714f, 0.11436f, -0.10202f, 0.03349f, 0.05736f,
    -0.10177f, 1.14320f, -0.03280f, -0.09987f, 0.00220f, -0.11623f, -0.09977f, 0.50860f, 0.00213f, -0.09931f, 0.34550f, -0.15988f,
    -0.09913f, 1.16810f, -0.03122f, -0.09864f, 0.58278f, 0.02547f, -0.09846f, -0.00018f, -0.09476f, -0.09793f, 1.05030f, -0.10572f,
    -0.09685f, 1.16170f, 0.05667f, -0.09685f, 0.43030f, -0.02864f, -0.09683f, 1.30670f, -0.10589f, -0.09656f, 0.40762f, -0.15386f,
    -0.09593f, 1.27100f, -0.09164f, -0.09559f, 0.08269f, -0.04642f, -0.09558f, 1.29100f, -0.09953f, -0.09512f, 0.05726f, 0.00589f,
    -0.09500f, 0.47777f, -0.12410f, -0.09445f, 1.33451f, 0.13714f, -0.09426f, 0.02359f, 0.12522f, -0.09339f, 0.54406f, 0.00789f,
    -0.09332f, 0.52373f, -0.10798f, -0.09329f, 0.59344f, -0.10065f, -0.09325f, 0.55289f, -0.10122f, -0.09303f, 0.21053f, -0.12473f,
    -0.09274f, 0.66779f, -0.10847f, -0.09272f, 1.19340f, -0.05093f, -0.09207f, 1.24500f, -0.08259f, -0.09177f, 1.14410f, -0.04949f,
    -0.09058f, 0.02068f, -0.02252f, -0.08995f, -0.00140f, 0.08228f, -0.08963f, 1.21750f, 0.09364f, -0.08892f, 0.65356f, 0.04504f,
    -0.08860f, 0.09611f, -0.06551f, -0.08843f, 0.00653f, -0.09427f, -0.08839f, -0.00051f, 0.11990f, -0.08817f, 0.16024f, -0.06744f,
    -0.08570f, 0.01942f, -0.00036f, -0.08496f, 0.04244f, 0.02765f, -0.08492f, 1.01030f, 0.06356f, -0.08378f, 0.08813f, -0.09477f,
    -0.08372f, 0.15939f, -0.09781f, -0.08354f, 1.09470f, -0.07736f, -0.08342f, 0.82668f, -0.11094f, -0.08306f, 0.02181f, -0.09519f,
    -0.08292f, 0.20944f, -0.11182f, -0.08203f, 1.10880f, 0.06478f, -0.08191f, 0.25721f, -0.06150f, -0.08142f, 0.42856f, -0.03500f,
    -0.08137f, 0.05261f, -0.06427f, -0.08033f, 0.04142f, -0.00018f, -0.07780f, 0.58138f, 0.02265f, -0.07637f, 1.23190f, 0.10610f,
    -0.07634f, 0.02834f, 0.09215f, -0.07609f, 0.00016f, 0.10923f, -0.07554f, 1.14370f, -0.05940f, -0.07532f, 1.16840f, -0.05854f,
    -0.07501f, 0.34337f, -0.14820f, -0.07463f, 0.78219f, 0.07386f, -0.07461f, 0.06601f, -0.08303f, -0.07278f, 0.01956f, 0.12226f,
    -0.07182f, -0.00043f, 0.05609f, -0.07170f, 1.30820f, -0.10841f, -0.07162f, 0.40479f, -0.14144f, -0.07142f, 0.59135f, -0.09463f,
    -0.07059f, 1.00840f, 0.06768f, -0.07049f, 1.29060f, -0.10275f, -0.07025f, 0.86696f, 0.07698f, -0.07000f, 1.26890f, -0.09557f,
    -0.06942f, 0.29947f, -0.06816f, -0.06916f, 0.66350f, -0.10141f, -0.06910f, 0.61250f, 0.02547f, -0.06897f, 1.05040f, -0.11319f,
    -0.06841f, 0.40407f, -0.05456f, -0.06781f, 1.24360f, -0.08714f, -0.06723f, 0.01192f, 0.05569f, -0.06698f, 0.54705f, -0.00051f,
    -0.06522f, 0.51777f, -0.08374f, -0.06508f, 1.33886f, 0.13275f, -0.06318f, 1.29261f, 0.13147f, -0.06264f, 0.54978f, -0.08033f,
    -0.06141f, 1.19920f, 0.09753f, -0.06114f, 0.34202f, -0.12713f, -0.06113f, 0.50996f, -0.03115f, -0.05988f, 0.40361f, -0.11815f,
    -0.05981f, 0.34148f, -0.08300f, -0.05878f, 0.42546f, -0.08733f, -0.05806f, 0.58142f, 0.00549f, -0.05754f, 0.34150f, -0.10398f,
    -0.05578f, 0.46507f, -0.05570f, -0.05303f, 0.51150f, -0.04715f, -0.05167f, 1.08320f, 0.08463f, -0.05151f, 0.54585f, -0.02354f,
    -0.05075f, 1.23060f, 0.10728f, -0.04910f, 0.73455f, 0.04698f, -0.04803f, 0.61846f, -0.06244f, -0.04743f, 1.34830f, -0.12338f,
    -0.04722f, 1.30910f, -0.10847f, -0.04615f, 0.85683f, -0.10092f, -0.04582f, 1.39219f, -0.13028f, -0.04463f, 0.61596f, -0.04091f,
    -0.04416f, 0.78047f, 0.05318f, -0.03875f, 1.43196f, -0.11034f, -0.04135f, 0.85377f, 0.05715f, -0.04121f, 0.77779f, -0.08989f,
    -0.04078f, 0.65000f, -0.02136f, -0.03906f, 1.16880f, -0.06693f, -0.03880f, 0.68674f, 0.00822f, -0.03745f, 1.14260f, -0.06648f,
    -0.03614f, 1.11560f, -0.07224f, -0.03467f, 1.05900f, 0.08841f, -0.03138f, 1.10760f, 0.08775f, -0.02917f, 1.18710f, 0.10598f,
    -0.02860f, 0.85297f, -0.07618f, -0.02415f, 0.77339f, 0.02204f, -0.02388f, 1.30970f, -0.10560f, -0.02375f, 1.29040f, -0.09563f,
    -0.02365f, 0.77265f, -0.06856f, -0.02353f, 1.34930f, -0.12295f, -0.02322f, 1.26930f, -0.08697f, -0.02279f, 0.72776f, -0.01358f,
    -0.02237f, 1.24630f, -0.07965f, -0.02166f, 0.72991f, -0.04040f, -0.02065f, 0.84284f, 0.02734f, -0.02030f, 1.28647f, 0.11246f,
    -0.01965f, 1.06550f, -0.09555f, -0.01928f, 1.02070f, -0.12509f, -0.01623f, 1.01840f, 0.08568f, -0.01430f, 1.24460f, 0.10766f,
    -0.01124f, 0.83166f, -0.04398f, -0.01087f, 0.84022f, -0.00587f, 0.00000f, 1.05010f, -0.10481f, 0.00000f, 1.08630f, -0.07915f,
    0.00000f, 1.10820f, 0.07674f, 0.00000f, 1.11390f, -0.06603f, 0.00000f, 1.17110f, -0.06248f, 0.00000f, 1.19040f, 0.10432f,
    0.00000f, 1.24780f, -0.07181f, 0.00000f, 1.27060f, -0.07953f, 0.00000f, 1.29170f, -0.08963f, 0.00000f, 1.33030f, -0.11121f,
    0.00000f, 1.41410f, -0.11796f, 0.01087f, 0.84022f, -0.00587f, 0.01124f, 0.83166f, -0.04398f, 0.01430f, 1.24460f, 0.10766f,
    0.01928f, 1.02070f, -0.12509f, 0.01965f, 1.06550f, -0.09555f, 0.02008f, 1.28644f, 0.11245f, 0.02065f, 0.84284f, 0.02734f,
    0.02166f, 0.72991f, -0.04040f, 0.02237f, 1.24630f, -0.07965f, 0.02279f, 0.72776f, -0.01358f, 0.02322f, 1.26930f, -0.08697f,
    0.02353f, 1.34930f, -0.12295f, 0.02365f, 0.77265f, -0.06856f, 0.02375f, 1.29040f, -0.09563f, 0.02388f, 1.30970f, -0.10560f,
    0.02415f, 0.77339f, 0.02204f, 0.02860f, 0.85297f, -0.07618f, 0.02917f, 1.18710f, 0.10598f, 0.03138f, 1.10760f, 0.08775f,
    0.03467f, 1.05900f, 0.08841f, 0.03614f, 1.11560f, -0.07224f, 0.03745f, 1.14260f, -0.06648f, 0.03880f, 0.68674f, 0.00822f,
    0.03906f, 1.16880f, -0.06693f, 0.04078f, 0.65000f, -0.02136f, 0.04121f, 0.77779f, -0.08989f, 0.04135f, 0.85377f, 0.05715f,
    0.03875f, 1.43196f, -0.11034f, 0.04416f, 0.78047f, 0.05318f, 0.04463f, 0.61596f, -0.04091f, 0.04583f, 1.39219f, -0.13028f,
    0.04615f, 0.85683f, -0.10092f, 0.04722f, 1.30910f, -0.10847f, 0.04743f, 1.34830f, -0.12338f, 0.04803f, 0.61846f, -0.06244f,
    0.04910f, 0.73455f, 0.04698f, 0.05075f, 1.23060f, 0.10728f, 0.05091f, 1.27939f, 0.11569f, 0.05151f, 0.54585f, -0.02354f,
    0.05167f, 1.08320f, 0.08463f, 0.05303f, 0.51150f, -0.04715f, 0.05578f, 0.46507f, -0.05570f, 0.05754f, 0.34150f, -0.10398f,
    0.05806f, 0.58142f, 0.00549f, 0.05878f, 0.42546f, -0.08733f, 0.05981f, 0.34148f, -0.08300f, 0.05988f, 0.40361f, -0.11815f,
    0.06113f, 0.50996f, -0.03115f, 0.06114f, 0.34202f, -0.12713f, 0.06141f, 1.19920f, 0.09753f, 0.06264f, 0.54978f, -0.08033f,
    0.06319f, 1.29267f, 0.13150f, 0.06461f, 1.33804f, 0.13304f, 0.06522f, 1.32093f, 0.13756f, 0.06522f, 0.51777f, -0.08374f,
    0.06698f, 0.54705f, -0.00051f, 0.06723f, 0.01192f, 0.05569f, 0.06781f, 1.24360f, -0.08714f, 0.06841f, 0.40407f, -0.05456f,
    0.06897f, 1.05040f, -0.11319f, 0.06910f, 0.61250f, 0.02547f, 0.06916f, 0.66350f, -0.10141f, 0.06942f, 0.29947f, -0.06816f,
    0.07000f, 1.26890f, -0.09557f, 0.07025f, 0.86696f, 0.07698f, 0.07049f, 1.29060f, -0.10275f, 0.07059f, 1.00840f, 0.06768f,
    0.07142f, 0.59135f, -0.09463f, 0.07162f, 0.40479f, -0.14144f, 0.07170f, 1.30820f, -0.10841f, 0.07182f, -0.00043f, 0.05609f,
    0.07278f, 0.01956f, 0.12226f, 0.07461f, 0.06601f, -0.08303f, 0.07463f, 0.78219f, 0.07386f, 0.07501f, 0.34337f, -0.14820f,
    0.07532f, 1.16840f, -0.05854f, 0.07554f, 1.14370f, -0.05940f, 0.07609f, 0.00016f, 0.10923f, 0.07634f, 0.02834f, 0.09215f,
    0.07637f, 1.23190f, 0.10610f, 0.07780f, 0.58138f, 0.02265f, 0.08033f, 0.04142f, -0.00018f, 0.08137f, 0.05261f, -0.06427f,
    0.08142f, 0.42856f, -0.03500f, 0.08191f, 0.25721f, -0.06150f, 0.08203f, 1.10880f, 0.06478f, 0.08292f, 0.20944f, -0.11182f,
    0.08306f, 0.02181f, -0.09519f, 0.08323f, 0.00325f, 0.02672f, 0.08342f, 0.82668f, -0.11094f, 0.08354f, 1.09470f, -0.07736f,
    0.08372f, 0.15939f, -0.09781f, 0.08378f, 0.08813f, -0.09477f, 0.08492f, 1.01030f, 0.06356f, 0.08496f, 0.04244f, 0.02765f,
    0.08570f, 0.01942f, -0.00036f, 0.08817f, 0.16024f, -0.06744f, 0.08839f, -0.00051f, 0.11990f, 0.08843f, 0.00653f, -0.09427f,
    0.08860f, 0.09611f, -0.06551f, 0.08892f, 0.65356f, 0.04504f, 0.08963f, 1.21750f, 0.09364f, 0.09058f, 0.02068f, -0.02252f,
    0.09177f, 1.14410f, -0.04949f, 0.09207f, 1.24500f, -0.08259f, 0.09272f, 1.19340f, -0.05093f, 0.09274f, 0.66779f, -0.10847f,
    0.09303f, 0.21053f, -0.12473f, 0.09325f, 0.55289f, -0.10122f, 0.09329f, 0.59344f, -0.10065f, 0.09332f, 0.52373f, -0.10798f,
    0.09339f, 0.54406f, 0.00789f, 0.09426f, 0.02359f, 0.12522f, 0.09445f, 1.33451f, 0.13714f, 0.09500f, 0.47777f, -0.12410f,
    0.09512f, 0.05726f, 0.00589f, 0.09558f, 1.29100f, -0.09953f, 0.09559f, 0.08269f, -0.04642f, 0.09578f, -0.00670f, 0.05539f,
    0.09593f, 1.27100f, -0.09163f, 0.09656f, 0.40762f, -0.15386f, 0.09683f, 1.30670f, -0.10589f, 0.09685f, 0.43030f, -0.02864f,
    0.09685f, 1.16170f, 0.05667f, 0.09793f, 1.05030f, -0.10572f, 0.09846f, -0.00018f, -0.09476f, 0.09864f, 0.58278f, 0.02547f,
    0.09913f, 1.16810f, -0.03122f, 0.09931f, 0.34550f, -0.15988f, 0.09977f, 0.50860f, 0.00213f, 0.09987f, 0.00220f, -0.11623f,
    0.10177f, 1.14320f, -0.03280f, 0.10202f, 0.03349f, 0.05736f, 0.10465f, 0.00714f, 0.11436f, 0.10282f, 1.43483f, -0.09441f,
    0.10584f, 0.21172f, -0.13121f, 0.10657f, 0.11984f, -0.05105f, 0.10710f, 0.16113f, -0.05242f, 0.10744f, 0.01845f, -0.12879f,
    0.10765f, 0.86575f, -0.11525f, 0.10788f, 1.19130f, -0.01431f, 0.10808f, 0.08875f, -0.04083f, 0.10847f, 1.13810f, 0.03519f,
    0.10855f, 0.05294f, -0.11817f, 0.10856f, 0.25901f, -0.04472f, 0.10739f, 1.36374f, 0.10024f, 0.10877f, 1.16190f, 0.03654f,
    0.10898f, 0.00645f, -0.04076f, 0.10796f, 1.41543f, -0.10373f, 0.10968f, 0.02732f, 0.08860f, 0.11014f, 1.24530f, -0.06794f,
    0.11045f, 0.34519f, -0.02997f, 0.11131f, 1.06470f, 0.05094f, 0.11211f, 0.83230f, 0.08559f, 0.11275f, 1.07330f, -0.07245f,
    0.11300f, 1.11370f, 0.03422f, 0.11491f, 1.23090f, 0.04848f, 0.11535f, 1.27040f, -0.07741f, 0.11538f, 0.74158f, 0.07285f,
    0.11642f, 0.50961f, 0.00441f, 0.11672f, -0.00169f, 0.07873f, 0.11762f, 0.50090f, -0.11731f, 0.11770f, 0.71237f, -0.10962f,
    0.11797f, 1.11760f, -0.01461f, 0.11753f, 1.36932f, 0.07512f, 0.11887f, 0.55469f, -0.10587f, 0.11910f, 1.30450f, -0.09216f,
    0.11914f, 1.33020f, 0.12349f, 0.11946f, -0.00391f, 0.10895f, 0.11985f, 1.03040f, 0.05658f, 0.12010f, 1.11660f, 0.00990f,
    0.12090f, 0.03090f, 0.05022f, 0.12118f, 1.32100f, -0.09889f, 0.12144f, 1.31010f, 0.03773f, 0.12151f, 1.28950f, 0.02956f,
    0.12124f, 1.41530f, -0.10308f, 0.12199f, 1.36270f, -0.10748f, 0.12300f, 0.21141f, -0.04736f, 0.12310f, 0.16230f, -0.12452f,
    0.12320f, 0.02848f, 0.08166f, 0.12153f, 1.42643f, 0.01106f, 0.12341f, 1.30630f, 0.01617f, 0.12307f, 1.36069f, 0.08361f,
    0.12378f, 0.26078f, -0.14118f, 0.12493f, 1.26710f, -0.06083f, 0.12507f, 0.05602f, -0.12334f, 0.12543f, 0.41121f, -0.15397f,
    0.12544f, 0.00981f, 0.11497f, 0.12598f, 0.01825f, -0.13141f, 0.12678f, 0.45754f, -0.02167f, 0.12703f, 0.34781f, -0.16087f,
    0.12714f, 1.35910f, 0.00564f, 0.12863f, 1.06930f, 0.03450f, 0.12914f, 1.26350f, 0.00178f, 0.12938f, 1.07120f, -0.04975f,
    0.12949f, 1.36217f, 0.06696f, 0.13113f, 1.26500f, -0.03620f, 0.13124f, 0.00234f, -0.12539f, 0.13275f, 0.08990f, -0.04486f,
    0.13283f, 1.29830f, -0.07068f, 0.13287f, 1.30800f, 0.05906f, 0.13294f, 1.35520f, 0.06851f, 0.13348f, 0.87789f, -0.11114f,
    0.13358f, 1.30480f, -0.01152f, 0.13437f, 1.32770f, 0.09826f, 0.13496f, 1.35350f, 0.05035f, 0.13499f, 1.38279f, 0.02647f,
    0.13526f, 1.32400f, 0.05233f, 0.13536f, 1.36730f, -0.00329f, 0.13540f, 0.56305f, 0.00175f, 0.13600f, 1.33920f, 0.04928f,
    0.13717f, 0.03119f, 0.04199f, 0.13729f, 1.34200f, 0.07154f, 0.13874f, 1.29820f, -0.04711f, 0.13876f, 1.01130f, -0.09472f,
    0.13947f, 0.50141f, -0.10907f, 0.13978f, 0.07480f, -0.10298f, 0.14082f, 0.59688f, -0.09451f, 0.14095f, 0.16345f, -0.10585f,
    0.14204f, 1.34540f, -0.02821f, 0.14212f, 1.07170f, -0.02109f, 0.14249f, 0.26208f, -0.13402f, 0.14263f, 0.16374f, -0.06091f,
    0.14307f, 1.34380f, -0.07963f, 0.14348f, 0.62223f, 0.03073f, 0.14450f, 0.01899f, -0.12299f, 0.14464f, 0.67654f, -0.10141f,
    0.14467f, 0.10336f, -0.06067f, 0.14474f, 0.02278f, 0.07915f, 0.14561f, 0.51658f, -0.02144f, 0.14562f, 1.43849f, -0.09565f,
    0.14644f, 0.99260f, -0.09861f, 0.14647f, 0.34817f, -0.02894f, 0.14693f, 0.16357f, -0.07099f, 0.14796f, 0.21369f, -0.05677f,
    0.14817f, 0.00194f, 0.09867f, 0.14833f, 1.33670f, -0.06170f, 0.15029f, 0.00023f, -0.10018f, 0.15041f, 0.46829f, -0.03231f,
    0.15085f, 0.70269f, 0.05681f, 0.15101f, 0.41401f, -0.14438f, 0.15202f, 0.00745f, 0.08699f, 0.15186f, 1.42696f, -0.00811f,
    0.15284f, 0.06671f, -0.05076f, 0.15305f, 1.39420f, -0.01314f, 0.15309f, -0.00126f, -0.07565f, 0.15312f, 0.07994f, -0.07848f,
    0.15320f, 0.83813f, 0.07963f, 0.15328f, 1.41024f, -0.00652f, 0.15385f, 0.04831f, -0.00061f, 0.15385f, 0.34994f, -0.15096f,
    0.15395f, 0.58990f, -0.00065f, 0.15402f, 1.37770f, -0.09165f, 0.15416f, 0.06069f, -0.09197f, 0.15455f, 1.35850f, -0.08194f,
    0.15463f, -0.00157f, -0.00268f, 0.15479f, 1.35490f, -0.04685f, 0.15589f, 0.55581f, -0.08304f, 0.15598f, 0.51957f, -0.03515f,
    0.15638f, 1.35100f, -0.06850f, 0.15719f, -0.00729f, 0.02120f, 0.15742f, 0.04171f, -0.09118f, 0.15800f, 0.02845f, 0.03227f,
    0.15981f, 0.06324f, -0.07806f, 0.16016f, 0.02450f, 0.05608f, 0.16057f, 0.00668f, -0.08800f, 0.16068f, 0.04120f, -0.05742f,
    0.16161f, 1.00120f, 0.04161f, 0.16228f, 0.49805f, -0.07675f, 0.16234f, 0.88968f, -0.08651f, 0.16276f, 0.49523f, -0.05839f,
    0.16300f, 0.34964f, -0.03942f, 0.16327f, 0.00127f, 0.04328f, 0.16407f, 0.59240f, -0.02028f, 0.16415f, -0.00186f, 0.07366f,
    0.16636f, 0.26357f, -0.10203f, 0.16677f, 0.03592f, -0.00501f, 0.16699f, 1.45953f, -0.01936f, 0.16773f, 0.26354f, -0.08324f,
    0.16786f, 0.68016f, -0.08674f, 0.16958f, 0.59647f, -0.06607f, 0.16967f, 0.59462f, -0.04416f, 0.17067f, 0.99926f, -0.02526f,
    0.17103f, 0.41629f, -0.12154f, 0.17134f, 0.30842f, -0.06160f, 0.17190f, 1.40920f, -0.10095f, 0.17300f, 1.00320f, 0.01236f,
    0.17312f, 1.40570f, -0.00831f, 0.17323f, 0.38292f, -0.05461f, 0.17325f, 0.00721f, -0.01732f, 0.17377f, 0.35140f, -0.12996f,
    0.17430f, 0.66613f, 0.02725f, 0.17627f, 1.37030f, -0.02944f, 0.17726f, 0.41680f, -0.09404f, 0.18012f, 0.01060f, 0.02595f,
    0.18070f, 0.38378f, -0.07769f, 0.18104f, 0.35175f, -0.10388f, 0.18135f, 0.01542f, 0.04418f, 0.18187f, 0.68158f, -0.06253f,
    0.18615f, 0.80544f, -0.05875f, 0.18640f, 1.46366f, -0.06143f, 0.18759f, 0.67395f, -0.00276f, 0.18770f, 0.68266f, -0.03422f,
    0.18817f, 1.46656f, -0.04039f, 0.18884f, 0.79585f, 0.05149f, 0.18909f, 1.43800f, -0.09073f, 0.18913f, 1.35930f, -0.06941f,
    0.19594f, 0.71474f, 0.00416f, 0.20081f, 0.80751f, -0.02700f, 0.20542f, 0.84653f, 0.01494f, 0.21457f, 1.42730f, -0.00925f,
    0.22041f, 1.38210f, -0.01362f, 0.22127f, 1.37000f, -0.03093f, 0.22219f, 1.36570f, -0.08637f, 0.22694f, 1.44930f, -0.04265f,
    0.22862f, 1.44300f, -0.07468f, 0.23185f, 1.44230f, -0.02407f, 0.23407f, 1.42380f, -0.09913f, 0.24371f, 1.36200f, -0.06935f,
    0.25853f, 1.42460f, -0.00922f, 0.26305f, 1.38020f, -0.09537f, 0.27291f, 1.43560f, -0.08721f, 0.27931f, 1.43950f, -0.02389f,
    0.28865f, 1.37010f, -0.05135f, 0.28933f, 1.37310f, -0.08126f, 0.31353f, 1.38640f, -0.08485f, 0.31445f, 1.40140f, -0.00835f,
    0.31475f, 1.38260f, -0.01634f, 0.31804f, 1.37520f, -0.06449f, 0.33230f, 1.44890f, -0.05330f, 0.36433f, 1.44150f, -0.02122f,
    0.36756f, 1.42570f, -0.09118f, 0.36992f, 1.42280f, -0.00718f, 0.37398f, 1.39860f, -0.00705f, 0.38245f, 1.39750f, -0.09100f,
    0.38491f, 1.46000f, -0.06072f, 0.38550f, 1.44590f, -0.02105f, 0.38847f, 1.45050f, -0.07487f, 0.39053f, 1.37890f, -0.03918f,
    0.39225f, 1.42400f, -0.01026f, 0.39347f, 1.37770f, -0.06102f, 0.39395f, 1.38290f, -0.02721f, 0.39483f, 1.42340f, -0.09578f,
    0.39826f, 1.39930f, -0.09639f, 0.40902f, 1.39520f, -0.01834f, 0.41378f, 1.45540f, -0.06968f, 0.42941f, 1.37540f, -0.02983f,
    0.43425f, 1.36760f, -0.05636f, 0.43486f, 1.45700f, -0.02211f, 0.43624f, 1.46410f, -0.03707f, 0.43756f, 1.46330f, -0.05144f,
    0.44395f, 1.37830f, -0.08173f, 0.44566f, 1.44550f, -0.08290f, 0.44771f, 1.39020f, -0.09159f, 0.44994f, 1.42650f, -0.09541f,
    0.45043f, 1.40600f, -0.09687f, 0.46434f, 1.43600f, -0.01355f, 0.46507f, 1.45230f, -0.02180f, 0.46517f, 1.39490f, -0.01902f,
    0.46815f, 1.37720f, -0.03035f, 0.47018f, 1.37040f, -0.04645f, 0.47297f, 1.37130f, -0.06251f, 0.47835f, 1.39730f, -0.09286f,
    0.53234f, 1.44500f, -0.07202f, 0.54045f, 1.39310f, -0.07942f, 0.55652f, 1.44280f, -0.04480f, 0.55790f, 1.43130f, -0.02890f,
    0.55796f, 1.40760f, -0.02517f, 0.58309f, 1.43770f, -0.07434f, 0.58516f, 1.43020f, -0.08257f, 0.59116f, 1.39690f, -0.05251f,
    0.61187f, 1.42200f, -0.02558f, 0.61345f, 1.40360f, -0.07913f, 0.62138f, 1.41170f, -0.02266f, 0.62149f, 1.43050f, -0.02704f,
    0.62154f, 1.40330f, -0.02731f, 0.62159f, 1.42250f, -0.02180f, 0.62263f, 1.39930f, -0.03522f, 0.62989f, 1.39850f, -0.04428f,
    0.62997f, 1.40290f, -0.02277f, 0.63304f, 1.39680f, -0.03855f, 0.63439f, 1.43020f, -0.02406f, 0.63498f, 1.41190f, -0.08424f,
    0.63571f, 1.43600f, -0.03411f, 0.63658f, 1.43940f, -0.04508f, 0.63714f, 1.43830f, -0.05625f, 0.63831f, 1.43510f, -0.06910f,
    0.63852f, 1.39510f, -0.04862f, 0.63926f, 1.39590f, -0.05299f, 0.64033f, 1.40230f, -0.08233f, 0.64059f, 1.43070f, -0.07981f,
    0.64216f, 1.39750f, -0.06578f, 0.64256f, 1.39800f, -0.07476f, 0.64369f, 1.42300f, -0.08826f, 0.64671f, 1.42970f, -0.02317f,
    0.64725f, 1.41220f, -0.08791f, 0.64858f, 1.43550f, -0.03315f, 0.64893f, 1.39900f, -0.06003f, 0.64948f, 1.43940f, -0.04486f,
    0.65067f, 1.40370f, -0.08363f, 0.65073f, 1.43540f, -0.06877f, 0.65095f, 1.39930f, -0.06693f, 0.65321f, 1.43220f, -0.08052f,
    0.66488f, 1.37550f, -0.01216f, 0.66586f, 1.37900f, 0.00649f, 0.66762f, 1.38300f, -0.02417f, 0.66796f, 1.38510f, 0.01130f,
    0.67723f, 1.42110f, -0.00709f, 0.68420f, 1.39950f, -0.04522f, 0.68474f, 1.38060f, -0.01382f, 0.69044f, 1.36970f, 0.01252f,
    0.69095f, 1.39490f, -0.00721f, 0.69505f, 1.40260f, -0.03492f, 0.69901f, 1.40330f, -0.01268f, 0.70418f, 1.42240f, -0.00795f,
    0.70450f, 1.43110f, -0.02130f, 0.70706f, 1.43270f, -0.08373f, 0.70885f, 1.36690f, -0.00371f, 0.71093f, 1.35740f, 0.01452f,
    0.71151f, 1.43540f, -0.06121f, 0.71198f, 1.36810f, 0.01630f, 0.71885f, 1.35280f, 0.01946f, 0.72024f, 1.41160f, -0.09215f,
    0.72096f, 1.36530f, 0.01836f, 0.72166f, 1.35740f, 0.02338f, 0.72298f, 1.42820f, -0.08309f, 0.72514f, 1.40700f, -0.07882f,
    0.72518f, 1.42220f, -0.03113f, 0.72764f, 1.42250f, -0.05402f, 0.72864f, 1.42800f, -0.03568f, 0.72865f, 1.42290f, -0.05130f,
    0.72884f, 1.40810f, -0.06592f, 0.72944f, 1.41760f, -0.02661f, 0.73162f, 1.40790f, -0.03853f, 0.73164f, 1.40510f, -0.02538f,
    0.73599f, 1.42130f, -0.07444f, 0.73984f, 1.41520f, -0.00815f, 0.74172f, 1.41400f, -0.05237f, 0.74913f, 1.42560f, -0.08656f,
    0.75245f, 1.40880f, -0.08211f, 0.75465f, 1.41040f, -0.09614f, 0.75728f, 1.42300f, -0.05541f, 0.76018f, 1.42150f, -0.07555f,
    0.76425f, 1.41770f, -0.02491f, 0.76528f, 1.40650f, -0.06015f, 0.76972f, 1.42080f, -0.05110f, 0.77310f, 1.40490f, -0.04018f,
    0.77384f, 1.42040f, -0.03250f, 0.77729f, 1.41400f, -0.08120f, 0.78327f, 1.40100f, -0.01825f, 0.78456f, 1.41320f, -0.00889f,
    0.78640f, 1.40890f, -0.09763f, 0.78671f, 1.41200f, -0.07449f, 0.78804f, 1.42160f, -0.09070f, 0.79193f, 1.42070f, -0.08753f,
    0.79892f, 1.40720f, -0.04875f, 0.80035f, 1.41540f, -0.09805f, 0.80056f, 1.41840f, -0.08702f, 0.80151f, 1.40090f, -0.01800f,
    0.80218f, 1.41850f, -0.02087f, 0.80339f, 1.40680f, -0.04053f, 0.80702f, 1.42110f, -0.07273f, 0.80703f, 1.40510f, -0.06278f,
    0.80779f, 1.42200f, -0.06191f, 0.81123f, 1.41600f, -0.02269f, 0.81474f, 1.41020f, -0.01200f, 0.81522f, 1.41610f, -0.02189f,
    0.81650f, 1.41920f, -0.06090f, 0.81895f, 1.42190f, -0.04865f, 0.82109f, 1.41780f, -0.07339f, 0.82341f, 1.41900f, -0.03690f,
    0.82662f, 1.41560f, -0.03585f, 0.83199f, 1.41640f, -0.04997f, 0.83415f, 1.41700f, -0.04066f, 0.03891f, 1.43410f, -0.10906f,
    0.04523f, 1.43373f, -0.10660f, 0.10047f, 1.43820f, -0.09158f, 0.12147f, 1.43384f, -0.00056f, 0.12587f, 1.44110f, -0.01488f,
    0.01226f, 1.30014f, 0.11068f, 0.00942f, 1.29905f, 0.11097f, 0.03130f, 1.43244f, -0.11083f, 0.03782f, 1.43741f, -0.10776f,
    0.11087f, 1.40885f, 0.02953f, 0.11320f, 1.41570f, 0.02357f, 0.11867f, 1.42755f, 0.01066f, 0.11814f, 1.42528f, 0.01303f,
    0.02230f, 1.43027f, -0.11273f, 0.10811f, 1.40513f, 0.03338f, 0.06509f, 1.34713f, 0.12536f, 0.05968f, 1.34229f, 0.12759f,
    0.08020f, 1.35844f, 0.11524f, 0.02356f, 1.30742f, 0.11186f, 0.02691f, 1.31142f, 0.11435f, 0.08787f, 1.36397f, 0.11037f,
    0.08923f, 1.36495f, 0.10834f, 0.05127f, 1.33340f, 0.12605f, 0.05570f, 1.33880f, 0.12764f, 0.04031f, 1.32469f, 0.12194f,
    0.04692f, 1.33024f, 0.12357f, 0.08822f, 1.36738f, 0.09354f, 0.09122f, 1.36767f, 0.10273f, 0.09055f, 1.36682f, 0.10594f,
    0.10770f, 1.40363f, 0.03635f, 0.10130f, 1.37885f, 0.06710f, 0.01637f, 1.30288f, 0.11034f, 0.02238f, 1.30557f, 0.11012f,
    0.10752f, 1.40243f, 0.03857f, 0.11927f, 1.45263f, -0.07879f, 0.11364f, 1.44448f, -0.08777f, 0.13702f, 1.46284f, -0.05825f,
    0.13809f, 1.46438f, -0.05125f, 0.13785f, 1.46119f, -0.03885f, 0.12712f, 1.44276f, -0.01532f, 0.12856f, 1.44586f, -0.01644f,
    0.13665f, 1.45883f, -0.02985f, 0.01683f, 1.42992f, -0.11272f, 0.00000f, 1.44486f, -0.10278f, -0.04523f, 1.43373f, -0.10660f,
    -0.10047f, 1.43820f, -0.09158f, -0.03891f, 1.43410f, -0.10906f, -0.12587f, 1.44110f, -0.01488f, -0.12147f, 1.43384f, -0.00056f,
    -0.00953f, 1.29907f, 0.11098f, -0.03782f, 1.43741f, -0.10776f, -0.03130f, 1.43244f, -0.11083f, -0.11325f, 1.41564f, 0.02360f,
    -0.11094f, 1.40875f, 0.02957f, -0.11815f, 1.42528f, 0.01302f, -0.11867f, 1.42755f, 0.01066f, -0.01683f, 1.42992f, -0.11272f,
    -0.02229f, 1.43026f, -0.11273f, -0.10818f, 1.40502f, 0.03342f, -0.03524f, 1.31977f, 0.11749f, -0.04955f, 1.33430f, 0.12476f,
    -0.02341f, 1.30703f, 0.11174f, -0.08923f, 1.36500f, 0.10828f, -0.08787f, 1.36402f, 0.11031f, -0.05590f, 1.33925f, 0.12749f,
    -0.09937f, 1.37611f, 0.07257f, -0.09569f, 1.37099f, 0.09080f, -0.09060f, 1.36681f, 0.10594f, -0.06564f, 1.34781f, 0.12502f,
    -0.08037f, 1.35871f, 0.11498f, -0.10777f, 1.40352f, 0.03639f, -0.01862f, 1.30305f, 0.11027f, -0.11364f, 1.44448f, -0.08777f,
    -0.11927f, 1.45263f, -0.07879f, -0.13702f, 1.46284f, -0.05825f, -0.10755f, 1.40236f, 0.03862f, -0.13809f, 1.46438f, -0.05125f,
    -0.13785f, 1.46119f, -0.03885f, -0.12856f, 1.44586f, -0.01644f, -0.12712f, 1.44276f, -0.01532f, -0.13665f, 1.45883f, -0.02985f,
    0.09338f, 1.37445f, 0.08686f, 0.09592f, 1.37897f, 0.07688f, 0.11271f, 1.42504f, 0.01529f, 0.12907f, 1.45273f, -0.02780f,
    0.13275f, 1.46184f, -0.05989f, 0.11697f, 1.44821f, -0.08028f, 0.10827f, 1.44370f, -0.08739f, 0.05861f, 1.43832f, -0.10289f,
    0.02028f, 1.43527f, -0.11137f, -0.00000f, 1.43126f, -0.10937f, -0.02028f, 1.43527f, -0.11137f, -0.04415f, 1.43711f, -0.10657f,
    -0.08571f, 1.43886f, -0.09283f, -0.10827f, 1.44370f, -0.08739f, -0.11697f, 1.44821f, -0.08028f, -0.13275f, 1.46184f, -0.05989f,
    -0.13502f, 1.46218f, -0.03863f, -0.12627f, 1.44987f, -0.02331f, -0.11271f, 1.42504f, 0.01529f, -0.09592f, 1.37897f, 0.07688f,
    -0.08643f, 1.36852f, 0.10576f, -0.06689f, 1.35654f, 0.12165f, -0.05112f, 1.33967f, 0.12495f, -0.01931f, 1.30706f, 0.10986f,
    0.01931f, 1.30706f, 0.10986f, 0.05112f, 1.33967f, 0.12495f, 0.06689f, 1.35654f, 0.12165f, 0.08643f, 1.36852f, 0.10576f,
};
const signed char hero_f_c0_l0_nrm[3192] = {
    -76, -87, 54, -47, -58, -103, -65, -9, 109, -74, 2, -103, -8, 102, 76, -7, 87, -93, -88, 72, -57, -68, -100, 38,
    -13, 122, 34, 2, -117, -50, -5, 6, -127, 1, 73, 104, -8, -80, -98, -20, -81, 96, -10, 111, -61, -26, -90, -86,
    -50, -59, 101, -80, 40, -90, -17, 1, 126, -29, 119, -33, -1, 110, -63, -20, -125, -9, -13, 71, 105, -8, -126, -11,
    -30, 25, 121, -13, 58, 112, 6, -122, 36, -1, 65, -109, -5, 61, -111, 11, -122, 35, 2, -46, -118, -3, -118, 46,
    -5, 117, 50, 14, -27, -123, -21, -81, 96, -19, 122, 30, -10, 17, 125, -33, 118, -35, -25, -71, -102, -12, -106, -68,
    -41, -119, -19, -35, -121, 14, -36, 122, 4, -60, -13, -111, -31, 123, 11, -34, 103, 66, -21, -14, 124, -15, -126, -11,
    -96, 50, -66, -52, 39, 109, -3, 74, -103, 40, -8, 120, -122, -20, 29, 2, -26, -124, -40, -62, -104, 50, -113, 31,
    -14, 75, 101, -20, 125, -5, 32, -8, 123, -14, 111, -60, -14, 119, 42, -26, 60, 109, -15, -102, 74, -29, -123, -16,
    -64, -48, -99, -85, 44, 83, -32, -120, -25, 3, 70, 106, 42, 3, 120, -10, -114, -54, 54, -114, -14, 3, 119, -44,
    -22, -123, -22, -3, 124, -29, -8, -119, -43, -8, 126, 13, -15, -117, -47, 1, 116, 51, 11, -33, -122, 8, 103, 73,
    7, 46, -118, 4, -125, -22, -31, -123, -4, 2, 80, -98, 15, -74, -102, 16, -125, -17, 23, -121, -32, -5, 121, -38,
    -4, 125, -22, -5, 127, -1, 0, 110, 64, -2, -3, -127, 10, 91, 88, 53, -115, -11, 81, -79, 57, 12, -126, 14,
    14, -123, 30, 44, 45, 110, 9, -54, 115, 8, 74, 103, 51, -32, 112, -18, -117, -46, 7, 9, 126, -20, -122, 31,
    -9, 39, -121, -9, 123, -30, -14, -54, 114, -14, 64, 109, -17, 124, 20, -16, -97, -80, -14, 111, -61, -12, -38, -121,
    -17, -121, -33, -23, -124, 12, -20, -93, 84, -8, -34, 122, -24, 97, 79, -5, 9, 127, -9, -5, -127, -7, 49, -117,
    10, -84, -95, -4, 94, -85, -3, -101, -77, -13, 121, -35, -11, 124, 27, 17, 102, 74, 11, -126, -7, 4, -113, 58,
    5, 92, -87, -8, -24, 124, 4, -74, -103, 11, 52, -115, -6, -101, 77, 6, -118, -46, -37, 43, 114, -2, -123, 30,
    7, 104, -73, 0, 21, 125, 22, 124, 16, 10, -46, -118, -11, -52, 115, 1, 35, 122, -5, 21, -125, 9, 113, 58,
    6, 126, -11, -14, -116, -51, -5, -86, 93, 2, 2, 127, -16, -66, -107, -25, -109, -60, -9, -126, 16, 1, 76, 101,
    0, 104, -73, -9, -31, -123, -7, 41, 120, -16, -125, -14, -7, 23, -125, -15, 99, 78, -13, 116, -50, -13, 126, 12,
    -4, -80, -99, -6, -120, 42, 2, -71, 106, -14, 53, 115, -125, -10, 18, -124, -10, -24, -125, -16, 19, -14, -125, 17,
    -10, 101, -77, -98, -21, 78, -23, 119, 37, -124, -14, -25, -119, -36, 24, -24, 111, -58, -112, -2, -60, -121, -10, -39,
    -95, 77, 36, -126, -7, -14, -125, 0, 20, -123, -32, -10, -125, 19, -11, -2, -106, 71, -97, -35, 74, -106, -18, -68,
    -114, -53, -19, -113, 5, 58, -1, -19, 126, -111, 51, 34, -4, -16, -126, -117, -17, 46, -109, 25, -60, -125, -25, 1,
    -124, -14, -26, -92, -4, -87, -125, -21, 12, -13, 91, 87, -105, 71, 9, -122, -26, -23, -103, -44, 59, -115, -32, 44,
    -24, -124, 15, -90, -10, 89, -121, 12, 38, -86, 1, -94, -118, 22, -42, -87, 48, 78, -124, 26, -11, -123, -11, -28,
    -52, 102, 55, -125, 19, -6, -53, 110, 36, -111, 18, -59, -40, -121, 1, -66, -107, -20, -123, -16, 29, -86, 1, -93,
    -63, -91, 63, 20, -125, -15, -34, -85, -88, -103, 34, -67, -22, -34, -120, -99, -44, 66, -68, 95, 51, -72, -9, -104,
    -112, 55, -25, -90, -15, 88, -41, -19, 119, -125, 17, -10, -8, -127, 2, -50, -69, 94, -108, 63, 20, -53, 39, 108,
    -68, 89, 60, -74, 36, -97, -45, -30, 115, -88, 3, 92, -29, -121, -26, -121, -36, 17, -55, -108, 37, -52, -20, 114,
    -127, -8, 2, -27, -15, 123, -16, 72, -104, -93, -25, 83, -74, 16, 102, -56, -3, -114, -96, 11, -82, -54, -48, 104,
    -100, -41, -66, -96, -17, 82, -78, -26, -96, -120, -9, 41, -109, -15, -63, -35, -8, -122, -104, 14, -72, -73, 36, -98,
    -95, 58, -61, -123, -32, -10, -126, 12, 15, -34, 115, 42, -43, 84, 85, -120, 6, -42, -55, -40, 107, -106, -51, 48,
    -124, -16, -25, -113, 7, 57, -126, -3, -16, -119, 30, 34, -123, -9, 31, -60, -2, -112, -116, 47, 22, -126, -18, 4,
    -107, -39, -56, -58, 94, 63, -58, 108, 34, -19, -95, -82, -120, -39, -17, -115, 44, 30, -103, 54, -50, -125, -23, 7,
    -2, -119, 45, -90, 41, 79, -125, -12, 18, -21, -11, -125, -27, -17, 123, -5, 14, -126, -14, 37, -121, -63, 9, -110,
    -110, -47, -42, -30, -26, -121, -126, -11, 10, -99, 62, 51, -2, 116, 51, -42, 85, 84, -44, -14, -118, -28, -8, 124,
    -45, -14, -118, -27, -5, -124, -123, 2, 33, -123, -26, -19, -60, -25, -109, -22, 110, 59, -37, 29, 118, -78, 69, 73,
    -75, -46, -92, -32, 20, -121, -59, 93, 63, -110, 56, -32, -10, -6, -126, -7, 40, -120, -8, -126, 16, -44, -32, 115,
    -4, -28, 124, -84, -46, -83, -119, -18, 42, 16, -125, -17, -100, 36, 69, -80, 59, -79, 8, -14, 126, -118, 46, 5,
    -62, 16, 110, 26, -13, 124, -86, -52, -77, -36, 17, -121, 33, -121, 17, -125, -18, 17, -63, 93, 59, 32, -17, 122,
    72, -2, -105, -109, -1, 65, 4, 97, 82, -120, -35, -24, -15, -4, -126, 75, 0, -102, 62, -7, 111, 9, 8, 126,
    23, -22, -123, -23, 42, -118, -65, 7, 109, -29, 117, 39, -113, 43, -38, 47, -107, -50, 63, -41, 103, 29, -9, -123,
    -120, 2, -43, -11, -42, 119, 15, -126, 6, -37, 77, -94, -90, -27, 86, 40, -29, 117, -33, -28, -119, 31, 31, -119,
    -46, -45, -109, 107, 53, 43, -30, -44, -115, 40, 108, 54, 46, 45, -109, -34, 79, 93, -38, 110, 50, 0, -36, 122,
    62, 26, -108, 8, -3, -127, 44, 9, -119, 90, -19, -88, 14, -7, -126, -103, -46, -58, -61, -47, -101, -84, 45, -84,
    90, -89, 10, 0, -126, 13, -93, -37, 78, 39, -32, 117, 115, 17, 52, 108, -65, 13, -11, -101, 76, 114, -8, 56,
    76, -93, -42, 27, 121, 27, -48, -1, 118, 119, 4, -45, 124, -15, -20, -24, 58, -110, 19, -4, -125, 110, -5, -63,
    111, -24, -57, -84, -1, 95, 76, -13, 101, 75, -16, 101, 126, -9, 11, 120, 41, 2, 49, -42, 109, -27, -43, 117,
    99, 78, 15, 110, -61, 17, -27, 32, -120, -52, -28, -112, 80, -20, -96, 43, -21, 118, 126, 12, 13, 100, 28, 73,
    56, -112, -24, -6, -42, -120, 85, 26, -91, 92, -14, -86, -43, -16, 118, -7, -40, -120, 56, -7, 114, 10, -43, -119,
    114, -15, 53, 55, -9, -114, 78, -29, 96, 8, 84, -95, 112, -15, 58, -5, -37, -121, 127, 7, -7, 74, -47, 91,
    110, 16, -61, 36, 36, 116, 53, -3, 115, 87, -1, -92, -70, -27, 103, 117, -13, -48, 88, -34, 86, 123, 10, -31,
    123, -11, 28, 127, 1, -1, 101, -26, 73, 126, -12, -12, 120, -20, 35, 126, -7, -18, -52, -11, 115, 122, -21, 30,
    -15, -17, 125, 84, -29, 91, 117, -16, -47, -15, -23, -124, 11, -47, -117, 56, -5, -114, -21, 3, -125, 126, -17, -4,
    88, -12, 91, -30, 40, -117, 88, -8, 92, 92, -9, -87, 124, -23, 17, 9, -24, -124, 113, -24, 52, -3, 10, -127,
    2, 47, -118, 6, -2, 127, 9, -23, 125, -10, -21, 125, 105, -1, -71, 116, -20, 47, 21, -55, -113, 24, -50, -114,
    111, -14, -61, 20, -30, -122, 28, -43, -116, 125, -19, 15, 29, -31, -120, 124, -21, -15, 111, -9, 62, 23, 12, 124,
    5, 68, -107, 12, 70, -105, 0, 13, 126, 1, -8, 127, 125, -10, -18, 125, -13, 18, 0, 73, -104, 0, 64, -110,
    0, -10, 127, 0, 25, -125, -6, -8, -127, 0, -22, 125, 6, -22, -125, 0, -44, -119, 0, -57, -114, 0, -40, -121,
    0, 0, -127, -125, -13, 18, -125, -10, -18, -1, -8, 127, -12, 70, -105, -5, 68, -107, -2, 15, 126, -111, -9, 62,
    -124, -21, -15, -25, -27, -122, -125, -19, 15, -28, -43, -116, -21, -28, -122, -111, -14, -61, -24, -50, -114, -21, -55, -113,
    -116, -20, 47, -105, -1, -71, 10, -21, 125, -9, -23, 125, -4, 5, 127, -2, 47, -118, 3, 10, -127, -113, -24, 52,
    -3, -26, -124, -124, -23, 17, -92, -9, -87, -88, -8, 92, 30, 40, -117, -88, -12, 91, -126, -17, -4, 19, 2, -126,
    -56, -5, -114, -11, -47, -117, 22, -25, -123, -117, -16, -47, -84, -29, 91, 15, -17, 125, -39, -26, 118, -122, -21, 30,
    52, -11, 115, -126, -7, -18, -120, -20, 35, -126, -12, -12, -101, -26, 73, -127, 1, -1, -123, -11, 28, -123, 10, -31,
    -88, -34, 86, -117, -13, -48, 70, -27, 103, -87, -1, -92, -60, -38, 105, -16, 71, 104, -61, -2, 111, -110, 16, -61,
    -74, -47, 91, -127, 7, -7, 5, -37, -121, -112, -15, 58, -8, 84, -95, -78, -29, 96, -55, -9, -114, -114, -15, 53,
    -10, -43, -119, -56, -7, 114, 7, -40, -120, 43, -16, 118, -92, -14, -86, -85, 26, -91, 6, -42, -120, -69, -106, -13,
    -100, 28, 73, -126, 12, 13, -43, -21, 118, -80, -20, -96, 52, -28, -112, 27, 32, -120, -120, -38, 19, -99, 78, 15,
    27, -43, 117, -49, -42, 109, -120, 41, 2, -126, -9, 11, -75, -16, 101, -76, -13, 101, 84, -1, 95, -111, -24, -57,
    -110, -5, -63, -35, -113, -47, -19, -4, -125, 24, 58, -110, -124, -15, -20, -119, 4, -45, 48, -1, 118, -27, 121, 27,
    -89, -81, -41, -114, -8, 56, 0, -119, 45, -108, -65, 13, -115, 17, 52, -39, -32, 117, 93, -37, 78, -90, -89, 10,
    84, 45, -84, 61, -47, -101, 103, -46, -58, -14, -7, -126, -90, -19, -88, -44, 9, -119, -8, -3, -127, -62, 26, -108,
    0, -36, 122, 24, 113, 52, 34, 79, 93, -46, 45, -109, -40, 108, 54, 30, -44, -115, -107, 53, 43, -2, -127, 0,
    46, -45, -109, -31, 31, -119, 33, -28, -119, -40, -29, 117, 90, -27, 86, 37, 77, -94, -15, -126, 6, 11, -42, 119,
    120, 9, -39, -29, -9, -123, -63, -41, 103, -47, -107, -50, 112, 43, -40, 15, 122, 31, 47, -72, 93, 23, 42, -118,
    -23, -22, -123, -9, 8, 126, -62, -7, 111, -75, 0, -102, 15, -4, -126, 120, -35, -24, -4, 97, 82, 106, -2, 71,
    -72, -2, -105, -32, -17, 122, 72, 81, 67, 125, -13, 16, -33, -121, 17, 36, 17, -121, 52, 106, 47, 86, -52, -77,
    -26, -13, 124, 62, 16, 110, -8, -14, 126, 80, 59, -79, 101, 37, 68, 119, -18, 42, 84, -46, -83, 4, -28, 124,
    44, -32, 115, 11, -126, 10, 7, 40, -120, 10, -6, -126, 110, 58, -27, 48, 98, 65, 32, 20, -121, 75, -46, -92,
    78, 69, 73, -1, -121, 39, 37, 29, 118, 119, 45, 6, 23, 111, 57, 60, -25, -109, 123, -26, -19, 123, 2, 33,
    27, -5, -124, 45, -14, -118, 28, -8, 124, 44, -14, -118, 18, 119, 41, 42, 85, 84, 126, -11, 10, 99, 62, 51,
    30, -26, -121, 110, -47, -42, 63, 9, -110, 14, 37, -121, 40, 77, 92, 5, 14, -126, 27, -17, 123, 21, -11, -125,
    125, -12, 18, 90, 41, 79, 125, -23, 7, 102, 54, -52, 115, 44, 30, 120, -39, -17, 19, -95, -82, 58, 94, 63,
    107, -39, -56, 126, -18, 4, 116, 47, 22, 60, -2, -112, 123, -9, 31, 119, 30, 34, 126, -3, -16, 113, 7, 57,
    124, -16, -25, 106, -51, 48, 55, -40, 107, 120, 6, -42, 34, 115, 42, 126, 12, 15, 123, -32, -10, 89, 60, -68,
    73, 36, -98, 104, 14, -72, 35, -8, -122, 109, -15, -63, 120, -9, 41, 113, 52, -26, 78, -26, -96, 96, -17, 82,
    100, -41, -66, 54, -48, 104, 96, 11, -82, 56, -3, -114, 74, 16, 102, 59, 106, 39, 93, -25, 83, 16, 72, -104,
    109, 49, -43, 27, -15, 123, 127, -8, 2, 52, -20, 114, 88, -76, 52, 121, -36, 17, 29, -121, -26, 88, 3, 92,
    45, -30, 115, 74, 36, -97, 87, -70, 61, 53, 39, 108, 108, 63, 20, 50, -69, 94, 8, -127, 2, 125, 17, -10,
    41, -19, 119, 90, -15, 88, 68, 95, 51, 72, -9, -104, 99, -44, 66, 22, -34, -120, 103, 34, -67, 34, -85, -88,
    -20, -124, -18, 63, -91, 63, 86, 1, -93, 123, -16, 29, 66, -107, -20, 32, -123, 2, 111, 18, -59, 53, 110, 36,
    125, 19, -6, 52, 102, 55, 123, -11, -28, 124, 26, -11, 87, 48, 78, 118, 22, -42, 86, 1, -94, 121, 12, 38,
    90, -10, 89, 22, -123, 20, 115, -32, 44, 103, -44, 59, 122, -26, -23, 105, 71, 9, 13, 91, 87, 125, -21, 12,
    92, -4, -87, 124, -14, -26, 125, -25, 1, 114, 47, -32, 109, 25, -60, 117, -17, 46, 4, -16, -126, 113, 52, 24,
    1, -19, 126, 113, 5, 58, 114, -53, -19, 106, -18, -68, 97, -35, 74, 2, -106, 71, 125, 19, -11, 123, -32, -10,
    125, 0, 20, 126, -7, -14, 95, 77, 36, 121, -10, -39, 112, -2, -60, 24, 111, -58, 119, -36, 24, 124, -14, -25,
    23, 119, 37, 98, -21, 78, 10, 101, -77, 14, -125, 17, 125, -16, 19, 124, -10, -24, 125, -10, 18, 14, 53, 115,
    -2, -71, 106, 6, -120, 42, 4, -80, -99, 13, 126, 12, 13, 116, -50, 15, 99, 78, 7, 23, -125, 16, -125, -14,
    7, 41, 120, 9, -31, -123, 0, 104, -73, -1, 76, 101, 9, -126, 16, 25, -109, -60, 16, -66, -107, -2, 2, 127,
    5, -86, 93, 14, -116, -51, -6, 126, -11, -9, 113, 58, 5, 21, -125, -1, 35, 122, 11, -52, 115, -10, -46, -118,
    -22, 124, 16, 0, 21, 125, -7, 104, -73, 2, -123, 30, 37, 43, 114, -6, -118, -46, 6, -101, 77, -11, 52, -115,
    -4, -74, -103, 8, -24, 124, -5, 92, -87, -4, -113, 58, -11, -126, -7, -17, 102, 74, 11, 124, 27, 13, 121, -35,
    3, -101, -77, 4, 94, -85, -10, -84, -95, 7, 49, -117, 9, -5, -127, 5, 9, 127, 24, 97, 79, 8, -34, 122,
    20, -93, 84, 23, -124, 12, 17, -121, -33, 12, -38, -121, 14, 111, -61, 16, -97, -80, 17, 124, 20, 14, 64, 109,
    14, -54, 114, 9, 123, -30, 9, 39, -121, 20, -122, 31, -7, 9, 126, 18, -117, -46, -51, -32, 112, -8, 74, 103,
    -9, -54, 115, -44, 45, 110, -14, -123, 30, -12, -126, 14, -84, -77, 56, -53, -115, -11, -10, 91, 88, 2, -3, -127,
    0, 110, 64, 5, 127, -1, 4, 125, -22, 5, 121, -38, -23, -121, -32, -16, -125, -17, -15, -74, -102, -2, 80, -98,
    31, -123, -4, -4, -125, -22, -7, 46, -118, -8, 103, 73, -11, -33, -122, -1, 116, 51, 17, -115, -51, 8, 126, 13,
    8, -119, -43, 3, 124, -29, 22, -123, -22, -3, 119, -44, -47, -116, -24, -71, -89, 57, -9, -117, -49, -21, 42, 118,
    -3, 70, 106, 29, -121, -26, 51, -84, -80, -30, -17, 122, 104, 39, 62, 30, -123, -6, 29, -106, 64, 26, 60, 109,
    14, 119, 42, 20, 108, -63, 60, -45, -102, -48, -117, 14, 20, 125, -5, 0, 56, 114, 82, -73, -64, -2, -26, -124,
    110, 57, -28, -47, 3, 118, 4, 80, -99, 21, -125, -5, 21, -14, 124, 28, 51, 113, 31, 123, 11, 39, 98, -71,
    30, -122, -15, 36, 122, 4, 25, -121, -29, 17, -125, -18, 50, 101, -58, 8, -33, 122, 39, -110, -50, 9, 106, 69,
    8, -90, 89, -9, -10, -126, 8, 86, 93, -3, 56, -114, 7, 44, -119, -8, -123, 30, 7, 79, -99, -8, -119, 44,
    14, 58, 112, 27, -31, 120, -2, -123, -30, 3, 79, 99, 16, -116, -49, -4, -79, -99, 0, 105, -72, 20, 120, 37,
    6, -77, -101, 79, -99, -3, 67, -65, 86, 29, -120, 31, 7, 120, 40, 15, -88, 90, 12, 98, -80, 25, -93, 83,
    10, 110, 63, 17, -38, -120, 55, 13, 114, 40, 111, 47, 85, 50, 80, 9, 87, -92, 58, -60, -96, 6, 105, 71,
    23, -69, 104, 40, -53, -108, 77, -101, 2, 31, 40, -116, 31, 46, -114, 26, 54, -112, 36, 88, 85, 31, 84, 90,
    -4, 16, 126, 0, 18, 126, 13, 39, -120, 28, 41, -117, 65, 69, 84, 56, 78, 83, 42, 86, 84, 41, 85, 84,
    -10, 34, -122, 71, 68, 80, -10, 81, 97, -22, 72, 102, 17, 87, 91, -57, -25, 111, -58, -19, 111, 32, 90, 83,
    35, 91, 82, -60, 29, 108, -34, 61, 106, -63, 5, 110, -65, 15, 108, 24, 101, 73, 34, 93, 80, 39, 91, 80,
    70, 71, 78, 41, 97, 72, -12, 8, 126, -55, -23, 112, 64, 75, 80, 32, 94, -79, 28, 82, -93, 25, 119, -36,
    25, 124, 5, 17, 117, 45, 26, 89, 87, 25, 91, 85, 14, 106, 69, -10, 30, -123, 0, 19, -126, -31, 46, -114,
    -26, 54, -112, -31, 40, -116, -31, 84, 90, -36, 88, 85, 11, 16, 125, -28, 41, -117, -13, 39, -120, -54, 80, 82,
    -63, 72, 83, -41, 85, 85, -42, 86, 84, 10, 30, -123, 10, 34, -122, -69, 71, 80, 44, 13, 118, 46, 25, 116,
    48, -1, 117, -35, 89, 84, -32, 89, 85, 42, 44, 111, -47, 98, 66, -52, 97, 63, -38, 91, 80, 31, 56, 110,
    -12, 78, 100, -68, 74, 77, 42, 2, 120, -28, 82, -93, -32, 94, -79, -25, 119, -36, -64, 77, 78, -25, 124, 5,
    -17, 117, 45, -25, 91, 85, -26, 89, 87, -14, 106, 69, 45, 104, 57, 48, 102, 58, 45, 84, 84, 8, 105, 72,
    5, 123, -32, 17, 100, -77, 23, 86, -91, 37, 44, -113, -12, 38, -121, 0, 36, -122, 12, 38, -121, -22, 42, -118,
    -43, 62, -102, -23, 86, -91, -17, 100, -77, -5, 123, -32, 5, 120, 41, -22, 96, 80, -45, 84, 84, -48, 102, 58,
    -27, 104, 68, 19, 80, 97, 46, 43, 110, 38, 1, 121, -38, 1, 121, -46, 43, 110, -19, 80, 97, 27, 104, 68,
};
const unsigned char hero_f_c0_l0_wb[2128] = {
    41, 41, 41, 41, 49, 49, 49, 49, 41, 41, 41, 41, 37, 37, 37, 37, 49, 48, 49, 49, 49, 49, 37, 36,
    41, 41, 41, 41, 37, 36, 37, 36, 45, 44, 45, 45, 49, 49, 45, 45, 45, 44, 45, 45, 36, 37, 36, 35,
    45, 45, 40, 41, 40, 39, 40, 39, 37, 36, 48, 47, 48, 47, 35, 36, 48, 47, 44, 45, 44, 45, 44, 43,
    35, 35, 47, 48, 35, 39, 39, 35, 47, 43, 47, 34, 35, 39, 39, 47, 39, 34, 47, 39, 39, 34, 43, 47,
    53, 52, 43, 47, 43, 44, 53, 52, 53, 53, 43, 43, 53, 53, 53, 53, 53, 52, 34, 34, 53, 53, 34, 34,
    34, 51, 34, 51, 34, 52, 34, 52, 52, 53, 34, 52, 34, 51, 51, 34, 52, 51, 51, 52, 52, 51, 34, 33,
    34, 33, 34, 33, 34, 33, 34, 33, 34, 33, 34, 51, 34, 33, 51, 34, 34, 33, 33, 34, 33, 34, 33, 34,
    33, 34, 33, 34, 33, 34, 33, 34, 33, 34, 33, 34, 33, 51, 33, 34, 51, 33, 51, 33, 51, 33, 33, 51,
    33, 51, 51, 33, 33, 51, 33, 51, 51, 33, 33, 34, 33, 51, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33,
    33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33,
    33, 33, 33, 33, 33, 33, 33, 32, 33, 32, 33, 32, 33, 33, 33, 33, 33, 32, 33, 32, 33, 32, 33, 32,
    33, 32, 32, 33, 33, 32, 32, 33, 32, 33, 33, 32, 32, 33, 32, 33, 32, 33, 32, 33, 32, 33, 32, 33,
    32, 33, 32, 32, 32, 33, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32,
    32, 32, 32, 32, 32, 32, 32, 32, 32, 4, 32, 32, 32, 31, 32, 31, 60, 60, 60, 60, 60, 60, 32, 4,
    32, 32, 60, 1, 32, 31, 60, 60, 60, 60, 32, 31, 60, 60, 60, 60, 62, 63, 61, 61, 61, 61, 62, 63,
    61, 61, 32, 31, 60, 60, 61, 61, 62, 61, 61, 61, 32, 31, 1, 60, 32, 31, 61, 61, 61, 61, 60, 61,
    60, 61, 60, 60, 61, 61, 32, 31, 62, 61, 61, 61, 62, 63, 60, 60, 62, 63, 61, 61, 61, 60, 60, 60,
    61, 60, 1, 60, 62, 61, 62, 61, 62, 63, 62, 61, 62, 63, 62, 61, 62, 63, 32, 4, 60, 61, 60, 61,
    32, 31, 62, 63, 32, 4, 61, 62, 32, 4, 60, 60, 62, 62, 61, 61, 1, 2, 31, 32, 60, 1, 61, 62,
    62, 61, 32, 31, 62, 61, 31, 32, 63, 62, 61, 61, 60, 60, 61, 61, 62, 61, 4, 31, 63, 62, 61, 61,
    61, 61, 61, 61, 32, 31, 61, 60, 61, 62, 60, 60, 62, 61, 60, 60, 4, 31, 61, 61, 61, 61, 4, 31,
    61, 61, 60, 61, 61, 62, 61, 60, 1, 2, 4, 3, 4, 3, 62, 63, 63, 62, 4, 3, 60, 60, 31, 4,
    4, 3, 31, 4, 4, 3, 4, 3, 4, 3, 60, 1, 4, 3, 4, 3, 4, 3, 62, 61, 63, 62, 62, 61,
    3, 4, 4, 3, 2, 1, 3, 4, 63, 62, 1, 2, 4, 31, 61, 61, 61, 61, 62, 61, 61, 61, 61, 62,
    3, 4, 61, 61, 4, 3, 4, 3, 63, 62, 31, 4, 61, 61, 61, 61, 4, 31, 31, 4, 3, 4, 4, 3,
    4, 3, 62, 63, 1, 2, 4, 3, 4, 3, 60, 61, 4, 3, 2, 3, 60, 60, 61, 60, 63, 62, 61, 60,
    60, 60, 4, 3, 3, 4, 62, 63, 2, 3, 2, 1, 60, 60, 2, 3, 2, 1, 61, 61, 3, 4, 4, 31,
    62, 61, 3, 2, 4, 3, 61, 61, 61, 62, 2, 3, 62, 61, 3, 2, 60, 1, 62, 61, 61, 61, 61, 62,
    61, 61, 31, 4, 63, 63, 62, 63, 2, 3, 62, 61, 61, 60, 61, 61, 3, 2, 60, 60, 62, 61, 1, 2,
    3, 2, 61, 61, 4, 3, 61, 61, 4, 3, 62, 61, 4, 3, 62, 62, 61, 60, 4, 3, 63, 62, 60, 61,
    61, 60, 60, 61, 60, 61, 61, 61, 60, 60, 3, 2, 3, 4, 2, 3, 62, 62, 63, 62, 3, 4, 60, 60,
    61, 62, 62, 61, 63, 62, 61, 61, 62, 62, 62, 63, 1, 2, 61, 62, 61, 61, 2, 3, 60, 1, 62, 61,
    61, 61, 2, 3, 61, 61, 61, 61, 62, 61, 62, 62, 60, 60, 3, 4, 63, 62, 63, 62, 2, 3, 3, 2,
    61, 61, 60, 60, 62, 61, 63, 62, 62, 63, 4, 3, 61, 61, 60, 61, 1, 2, 4, 3, 60, 60, 4, 3,
    61, 61, 60, 60, 60, 60, 1, 2, 61, 61, 3, 4, 62, 63, 60, 60, 61, 60, 4, 3, 4, 3, 60, 61,
    3, 2, 61, 61, 61, 60, 61, 61, 61, 61, 61, 61, 60, 60, 61, 61, 61, 60, 61, 60, 2, 1, 60, 61,
    3, 4, 60, 60, 60, 61, 4, 3, 4, 3, 60, 1, 4, 31, 60, 61, 60, 60, 4, 31, 60, 60, 60, 60,
    60, 60, 3, 2, 60, 60, 2, 3, 2, 3, 2, 1, 2, 3, 3, 2, 60, 1, 60, 60, 4, 3, 4, 3,
    60, 60, 4, 3, 4, 3, 60, 60, 3, 4, 60, 60, 60, 60, 3, 4, 2, 1, 1, 2, 1, 2, 3, 4,
    60, 1, 60, 60, 1, 2, 2, 3, 2, 3, 2, 3, 3, 2, 3, 2, 3, 4, 4, 3, 4, 3, 4, 3,
    4, 5, 55, 55, 55, 1, 3, 4, 1, 2, 2, 1, 3, 4, 55, 55, 55, 55, 3, 4, 55, 55, 4, 3,
    4, 3, 55, 55, 4, 3, 4, 3, 55, 55, 55, 1, 3, 2, 2, 3, 2, 1, 2, 3, 2, 3, 55, 55,
    3, 2, 55, 55, 55, 55, 55, 55, 4, 7, 55, 55, 55, 55, 4, 7, 55, 1, 4, 3, 4, 3, 55, 56,
    55, 55, 3, 4, 3, 4, 55, 56, 2, 1, 56, 55, 56, 56, 56, 56, 55, 55, 56, 56, 56, 56, 56, 56,
    56, 55, 56, 56, 3, 2, 55, 56, 4, 3, 4, 3, 4, 3, 56, 55, 55, 55, 57, 58, 3, 4, 56, 56,
    1, 2, 55, 55, 55, 55, 56, 56, 4, 3, 55, 55, 4, 3, 1, 2, 55, 56, 56, 56, 4, 3, 57, 58,
    58, 57, 57, 56, 55, 55, 56, 56, 3, 2, 2, 3, 58, 57, 58, 57, 3, 4, 55, 55, 57, 57, 57, 56,
    56, 56, 56, 56, 2, 3, 56, 56, 57, 56, 57, 58, 55, 1, 2, 3, 56, 56, 56, 57, 1, 2, 57, 58,
    57, 57, 56, 56, 58, 57, 57, 56, 56, 57, 55, 55, 3, 4, 57, 57, 2, 3, 3, 4, 3, 2, 55, 55,
    56, 56, 55, 56, 55, 56, 56, 55, 55, 56, 58, 57, 4, 3, 56, 55, 57, 57, 4, 3, 57, 56, 57, 58,
    4, 3, 56, 56, 4, 3, 56, 56, 3, 2, 1, 2, 57, 56, 55, 55, 3, 2, 56, 56, 56, 55, 57, 56,
    2, 3, 57, 58, 58, 58, 7, 4, 56, 56, 56, 57, 56, 56, 57, 56, 55, 1, 3, 2, 57, 56, 2, 3,
    56, 57, 56, 56, 4, 3, 3, 2, 57, 56, 4, 7, 58, 58, 3, 4, 56, 56, 2, 1, 55, 55, 2, 1,
    2, 3, 3, 4, 4, 3, 55, 55, 56, 55, 58, 57, 56, 55, 55, 55, 2, 3, 4, 3, 55, 56, 4, 3,
    4, 3, 58, 58, 1, 2, 2, 3, 57, 58, 4, 3, 4, 3, 3, 4, 7, 4, 4, 7, 56, 56, 56, 56,
    58, 57, 7, 4, 4, 3, 4, 3, 56, 56, 3, 4, 56, 57, 56, 56, 58, 58, 57, 56, 56, 56, 56, 56,
    4, 7, 1, 2, 3, 4, 2, 1, 4, 3, 3, 4, 57, 56, 57, 56, 4, 3, 4, 3, 4, 3, 55, 1,
    4, 3, 4, 3, 4, 3, 7, 4, 4, 3, 7, 4, 55, 55, 4, 3, 57, 58, 4, 3, 4, 3, 1, 2,
    56, 55, 56, 57, 55, 56, 56, 56, 4, 7, 1, 2, 56, 56, 56, 56, 4, 7, 55, 55, 57, 56, 55, 55,
    56, 57, 58, 57, 56, 55, 8, 7, 1, 2, 56, 56, 56, 56, 56, 56, 58, 57, 4, 7, 57, 56, 56, 56,
    55, 55, 56, 56, 58, 57, 7, 8, 57, 56, 8, 7, 57, 56, 56, 57, 55, 1, 7, 8, 57, 57, 56, 56,
    55, 55, 8, 4, 56, 57, 8, 4, 57, 58, 8, 7, 55, 56, 55, 56, 8, 4, 57, 58, 57, 56, 57, 58,
    57, 56, 57, 58, 57, 56, 57, 56, 1, 55, 56, 55, 55, 55, 56, 55, 56, 56, 57, 58, 55, 55, 57, 58,
    56, 56, 57, 56, 8, 7, 56, 56, 55, 55, 55, 56, 55, 56, 1, 55, 56, 56, 56, 56, 8, 7, 1, 55,
    8, 7, 56, 56, 57, 56, 56, 56, 55, 55, 8, 7, 56, 56, 57, 58, 56, 56, 56, 56, 57, 58, 55, 55,
    55, 55, 8, 7, 55, 55, 55, 55, 8, 7, 55, 1, 8, 8, 8, 4, 55, 55, 55, 55, 55, 55, 8, 7,
    8, 8, 8, 8, 8, 4, 8, 8, 8, 8, 8, 7, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 9, 8, 9, 8, 9, 8, 9, 8, 9, 8, 9, 8, 9, 8, 9,
    8, 9, 9, 8, 8, 9, 8, 9, 9, 8, 8, 9, 9, 8, 9, 8, 9, 8, 9, 8, 9, 8, 9, 9,
    9, 8, 9, 8, 9, 8, 9, 8, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
    9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
    9, 27, 9, 10, 27, 9, 9, 27, 9, 27, 27, 9, 9, 27, 9, 27, 27, 9, 27, 9, 27, 9, 9, 10,
    9, 27, 9, 10, 9, 10, 9, 10, 10, 9, 9, 10, 9, 10, 9, 10, 9, 10, 9, 10, 10, 9, 27, 10,
    10, 9, 10, 27, 10, 9, 10, 9, 10, 9, 10, 9, 10, 9, 10, 9, 28, 27, 28, 29, 27, 28, 28, 27,
    27, 10, 10, 28, 28, 27, 29, 28, 28, 27, 10, 15, 10, 28, 10, 27, 10, 27, 10, 10, 29, 28, 29, 28,
    10, 10, 29, 28, 29, 29, 19, 19, 29, 29, 29, 29, 19, 20, 19, 23, 15, 10, 23, 15, 15, 10, 15, 23,
    23, 19, 11, 15, 15, 11, 11, 15, 23, 24, 11, 11, 15, 16, 20, 19, 20, 21, 20, 21, 24, 23, 24, 25,
    12, 13, 24, 25, 16, 15, 16, 15, 16, 17, 21, 21, 12, 13, 12, 13, 21, 21, 25, 24, 21, 20, 21, 20,
    17, 16, 21, 20, 21, 21, 13, 12, 13, 12, 17, 17, 25, 24, 25, 25, 25, 25, 13, 13, 13, 13, 13, 12,
    25, 25, 17, 16, 25, 25, 17, 16, 17, 17, 17, 17, 17, 16, 4, 7, 4, 7, 7, 4, 7, 8, 7, 8,
    4, 3, 4, 3, 4, 7, 4, 7, 7, 4, 7, 4, 7, 4, 7, 4, 4, 7, 7, 4, 4, 3, 4, 3,
    4, 3, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3,
    7, 4, 4, 7, 4, 3, 4, 3, 7, 4, 7, 8, 7, 8, 7, 8, 7, 8, 7, 8, 7, 8, 7, 8,
    7, 8, 4, 7, 4, 5, 4, 31, 31, 4, 4, 31, 31, 32, 31, 32, 4, 3, 4, 31, 4, 31, 31, 4,
    31, 4, 31, 4, 31, 4, 4, 31, 4, 31, 31, 4, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3,
    4, 31, 4, 3, 4, 3, 4, 3, 4, 3, 31, 4, 4, 3, 31, 32, 31, 32, 31, 32, 31, 4, 31, 32,
    31, 32, 31, 32, 31, 32, 31, 32, 4, 3, 4, 7, 7, 4, 7, 8, 7, 8, 7, 8, 7, 4, 4, 7,
    4, 7, 4, 5, 4, 31, 4, 31, 4, 31, 31, 4, 31, 32, 31, 32, 31, 32, 31, 32, 31, 4, 4, 31,
    4, 3, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3,
};
const unsigned char hero_f_c0_l0_ww[1064] = {
    255, 255, 255, 255, 255, 255, 255, 255, 202, 255, 255, 187, 255, 255, 242, 179, 247, 255, 255, 255, 202, 255, 222, 154,
    255, 240, 236, 248, 133, 221, 184, 165, 222, 238, 246, 236, 255, 246, 224, 230, 231, 177, 133, 164, 236, 154, 225, 164,
    197, 168, 247, 242, 255, 255, 255, 255, 198, 255, 255, 255, 227, 183, 135, 217, 238, 131, 229, 171, 229, 175, 182, 188,
    185, 185, 179, 192, 185, 181, 166, 183, 145, 142, 146, 155, 131, 128, 137, 178, 143, 193, 172, 176, 145, 147, 159, 187,
    175, 140, 138, 175, 130, 239, 182, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
    255, 255, 255, 250, 239, 237, 255, 255, 162, 190, 132, 134, 150, 142, 158, 139, 157, 163, 152, 129, 146, 150, 190, 158,
    218, 255, 212, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 230, 255, 225, 173, 255, 255, 255, 222,
    255, 249, 225, 255, 255, 186, 255, 255, 206, 255, 255, 224, 255, 210, 255, 255, 245, 255, 191, 148, 195, 255, 255, 247,
    196, 255, 255, 162, 248, 255, 136, 255, 200, 255, 220, 255, 184, 141, 213, 184, 186, 159, 226, 153, 231, 140, 143, 156,
    171, 246, 139, 128, 149, 255, 255, 255, 191, 137, 244, 171, 202, 144, 205, 152, 161, 255, 255, 255, 155, 168, 204, 255,
    255, 255, 174, 129, 203, 255, 138, 255, 175, 255, 255, 138, 255, 218, 184, 181, 221, 156, 191, 230, 221, 188, 255, 161,
    179, 178, 196, 186, 155, 241, 198, 166, 166, 170, 190, 138, 152, 201, 132, 166, 239, 138, 130, 255, 255, 134, 255, 137,
    129, 255, 151, 202, 239, 244, 255, 255, 178, 141, 135, 158, 192, 225, 162, 188, 180, 138, 205, 183, 255, 173, 228, 202,
    255, 139, 199, 232, 185, 159, 255, 155, 130, 255, 167, 136, 238, 144, 204, 255, 134, 156, 186, 193, 216, 134, 255, 247,
    255, 136, 255, 203, 152, 139, 177, 255, 163, 255, 148, 161, 154, 255, 190, 255, 147, 202, 174, 255, 206, 189, 244, 246,
    141, 209, 157, 255, 255, 201, 162, 153, 255, 221, 206, 255, 211, 151, 249, 255, 255, 248, 157, 213, 255, 210, 245, 161,
    255, 192, 255, 255, 210, 255, 255, 196, 216, 240, 156, 166, 255, 255, 136, 242, 145, 198, 255, 218, 155, 180, 255, 148,
    255, 255, 255, 163, 255, 163, 174, 255, 150, 191, 150, 189, 204, 255, 129, 255, 255, 255, 255, 255, 213, 128, 194, 225,
    205, 255, 201, 228, 203, 217, 222, 227, 255, 216, 255, 255, 255, 169, 255, 168, 208, 167, 199, 196, 228, 255, 207, 186,
    255, 231, 151, 255, 167, 255, 255, 145, 168, 204, 163, 206, 250, 255, 164, 229, 203, 216, 178, 201, 171, 152, 188, 222,
    235, 255, 250, 206, 204, 168, 145, 255, 255, 167, 255, 151, 231, 255, 186, 207, 255, 228, 196, 199, 167, 208, 168, 255,
    169, 255, 255, 255, 216, 255, 255, 222, 217, 203, 228, 214, 255, 205, 140, 225, 194, 128, 255, 255, 255, 255, 255, 255,
    129, 255, 204, 189, 150, 191, 178, 150, 255, 174, 163, 255, 163, 255, 255, 255, 148, 255, 180, 155, 221, 255, 198, 145,
    242, 136, 255, 255, 166, 156, 240, 216, 196, 255, 255, 210, 255, 255, 192, 255, 161, 233, 245, 210, 255, 213, 157, 248,
    255, 255, 249, 151, 211, 255, 206, 255, 153, 162, 201, 255, 255, 157, 213, 142, 246, 244, 189, 206, 255, 174, 202, 146,
    147, 255, 190, 255, 154, 161, 148, 255, 163, 255, 177, 139, 152, 203, 255, 136, 255, 247, 255, 134, 216, 193, 186, 156,
    134, 255, 204, 144, 238, 136, 255, 167, 255, 130, 255, 159, 185, 199, 139, 255, 202, 228, 168, 255, 183, 205, 138, 180,
    188, 255, 162, 183, 225, 192, 158, 135, 141, 178, 255, 255, 239, 244, 151, 202, 255, 129, 137, 255, 255, 134, 255, 255,
    130, 138, 166, 132, 201, 152, 138, 170, 166, 166, 198, 241, 155, 186, 196, 178, 179, 161, 255, 188, 230, 191, 156, 221,
    180, 184, 218, 255, 138, 150, 255, 255, 175, 255, 138, 255, 203, 165, 129, 174, 202, 255, 255, 255, 204, 168, 155, 255,
    255, 255, 132, 152, 205, 144, 202, 171, 244, 137, 255, 255, 255, 150, 128, 139, 246, 171, 156, 143, 140, 231, 153, 226,
    159, 186, 184, 213, 141, 184, 255, 220, 255, 200, 255, 136, 255, 248, 162, 255, 255, 196, 247, 161, 255, 255, 205, 148,
    198, 255, 245, 255, 255, 223, 255, 224, 255, 255, 206, 255, 255, 189, 255, 255, 225, 249, 255, 222, 255, 255, 255, 158,
    255, 255, 230, 255, 255, 237, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 212, 219, 218, 158, 195, 150, 146, 172,
    152, 163, 157, 141, 164, 142, 146, 134, 132, 192, 151, 255, 215, 237, 239, 198, 255, 255, 255, 255, 255, 255, 255, 255,
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 198, 239, 154, 168, 138, 140, 175, 187, 220, 147, 170, 174,
    167, 179, 193, 178, 135, 128, 131, 155, 146, 142, 145, 183, 166, 181, 185, 180, 179, 185, 185, 188, 144, 164, 175, 229,
    171, 184, 235, 160, 216, 156, 135, 183, 227, 255, 239, 192, 255, 166, 255, 255, 255, 255, 247, 164, 225, 154, 236, 176,
    245, 133, 230, 224, 246, 255, 243, 236, 246, 238, 222, 137, 157, 233, 248, 236, 163, 255, 228, 222, 255, 248, 179, 240,
    244, 242, 255, 235, 242, 255, 227, 255, 255, 255, 255, 252, 255, 218, 255, 199, 255, 255, 242, 217, 202, 140, 247, 225,
    132, 130, 218, 219, 218, 228, 244, 241, 220, 212, 196, 194, 201, 151, 156, 204, 205, 187, 191, 177, 185, 217, 206, 206,
    203, 191, 140, 146, 195, 140, 177, 144, 149, 161, 224, 216, 168, 226, 191, 202, 140, 217, 225, 247, 130, 219, 218, 228,
    218, 241, 244, 226, 220, 212, 165, 186, 151, 205, 204, 191, 216, 215, 206, 196, 201, 203, 140, 165, 160, 144, 195, 149,
    161, 167, 171, 168, 210, 202, 242, 213, 168, 187, 175, 200, 220, 224, 220, 211, 142, 175, 187, 168, 188, 220, 242, 202,
    207, 201, 192, 148, 148, 192, 201, 207,
};
const unsigned short hero_f_c0_l0_tri[6366] = {
    513, 495, 492, 513, 492, 514, 674, 684, 655, 544, 513, 546, 600, 597, 647, 600, 647, 638, 556, 585, 586, 556, 586, 608,
    504, 538, 556, 571, 557, 584, 571, 584, 635, 653, 514, 657, 627, 637, 582, 627, 582, 604, 704, 653, 657, 608, 586, 621,
    665, 680, 694, 665, 694, 677, 485, 540, 484, 474, 504, 502, 494, 495, 513, 571, 501, 557, 556, 538, 585, 544, 546, 597,
    544, 597, 600, 540, 485, 605, 511, 514, 492, 712, 675, 701, 605, 571, 635, 605, 635, 695, 767, 673, 748, 748, 673, 633,
    748, 633, 650, 627, 604, 623, 627, 623, 651, 556, 608, 584, 556, 584, 557, 608, 612, 584, 586, 665, 677, 586, 677, 621,
    585, 631, 586, 502, 504, 556, 494, 513, 544, 494, 544, 491, 586, 631, 665, 608, 627, 651, 608, 651, 612, 695, 635, 675,
    695, 675, 712, 638, 647, 680, 638, 680, 665, 635, 584, 675, 631, 638, 665, 538, 544, 600, 538, 600, 585, 585, 600, 638,
    585, 638, 631, 627, 674, 637, 489, 544, 538, 621, 674, 627, 621, 677, 674, 672, 684, 700, 608, 621, 627, 677, 694, 684,
    677, 684, 674, 657, 511, 629, 504, 489, 538, 511, 508, 629, 489, 504, 474, 514, 511, 657, 629, 508, 615, 701, 644, 651,
    701, 651, 767, 491, 544, 489, 675, 644, 701, 767, 651, 636, 767, 636, 673, 673, 636, 566, 673, 566, 633, 644, 612, 651,
    584, 612, 675, 485, 501, 571, 651, 623, 636, 636, 623, 566, 675, 612, 644, 501, 502, 557, 655, 684, 662, 647, 597, 602,
    597, 546, 550, 597, 550, 602, 546, 513, 550, 500, 472, 466, 623, 604, 566, 650, 633, 574, 582, 530, 604, 556, 557, 502,
    475, 472, 499, 530, 517, 520, 530, 520, 566, 499, 472, 500, 560, 517, 530, 517, 498, 499, 517, 499, 520, 520, 499, 500,
    657, 629, 656, 717, 737, 700, 517, 483, 475, 517, 475, 498, 498, 475, 499, 477, 491, 489, 477, 489, 476, 473, 501, 471,
    471, 501, 485, 476, 489, 474, 478, 494, 491, 478, 491, 477, 480, 511, 492, 480, 492, 479, 478, 479, 495, 478, 495, 494,
    694, 704, 717, 474, 502, 473, 471, 485, 484, 471, 484, 470, 473, 502, 501, 633, 566, 520, 604, 530, 566, 574, 633, 520,
    582, 560, 530, 684, 694, 717, 684, 717, 700, 550, 513, 514, 680, 647, 653, 680, 653, 704, 495, 479, 492, 647, 602, 653,
    694, 680, 704, 682, 676, 645, 682, 645, 663, 663, 645, 626, 663, 648, 685, 693, 663, 685, 693, 685, 681, 686, 676, 682,
    691, 686, 682, 691, 682, 693, 672, 700, 689, 672, 689, 687, 629, 615, 656, 688, 691, 693, 688, 693, 681, 682, 663, 693,
    663, 626, 648, 662, 684, 672, 602, 550, 514, 602, 514, 653, 662, 672, 686, 662, 686, 654, 672, 687, 676, 672, 676, 686,
    655, 662, 654, 859, 858, 851, 852, 848, 856, 809, 815, 821, 808, 819, 822, 725, 773, 792, 812, 818, 826, 793, 804, 808,
    795, 811, 810, 711, 786, 798, 795, 803, 811, 851, 873, 859, 829, 817, 837, 833, 826, 831, 833, 835, 823, 812, 802, 818,
    817, 820, 837, 819, 808, 821, 808, 804, 821, 803, 813, 811, 811, 813, 820, 811, 820, 817, 813, 814, 825, 813, 825, 820,
    848, 851, 856, 808, 807, 792, 807, 768, 792, 800, 807, 803, 797, 800, 803, 804, 799, 809, 796, 795, 810, 795, 797, 803,
    813, 803, 814, 805, 801, 806, 805, 806, 809, 801, 798, 812, 801, 812, 806, 802, 812, 798, 787, 794, 799, 792, 773, 793,
    784, 758, 791, 828, 832, 842, 842, 832, 845, 845, 832, 843, 837, 825, 839, 837, 839, 848, 842, 845, 853, 836, 835, 850,
    831, 830, 846, 827, 841, 840, 840, 841, 851, 832, 834, 843, 829, 837, 838, 838, 837, 847, 847, 837, 848, 833, 831, 844,
    844, 846, 849, 821, 832, 828, 820, 825, 837, 826, 833, 823, 811, 817, 829, 821, 824, 834, 821, 834, 832, 819, 828, 822,
    816, 830, 831, 806, 812, 815, 819, 821, 828, 828, 827, 822, 841, 853, 851, 841, 842, 853, 827, 828, 842, 827, 842, 841,
    773, 787, 793, 799, 805, 809, 806, 815, 809, 843, 836, 850, 834, 836, 843, 810, 816, 818, 810, 818, 802, 851, 853, 873,
    733, 766, 735, 815, 824, 821, 850, 844, 849, 835, 833, 844, 835, 844, 850, 804, 809, 821, 766, 711, 798, 812, 826, 823,
    803, 807, 814, 818, 816, 831, 818, 831, 826, 844, 831, 846, 796, 786, 781, 786, 711, 781, 816, 811, 829, 816, 829, 830,
    846, 838, 847, 830, 838, 846, 830, 829, 838, 808, 814, 807, 802, 796, 810, 810, 811, 816, 825, 822, 827, 848, 840, 851,
    839, 840, 848, 825, 827, 840, 825, 840, 839, 768, 725, 792, 814, 808, 822, 814, 822, 825, 615, 711, 766, 615, 766, 656,
    656, 733, 657, 737, 689, 700, 717, 740, 737, 656, 766, 733, 689, 737, 725, 689, 725, 687, 687, 725, 729, 723, 969, 729,
    735, 704, 657, 735, 657, 733, 850, 849, 871, 846, 864, 865, 846, 865, 849, 847, 855, 864, 847, 864, 846, 847, 852, 855,
    863, 850, 871, 740, 717, 704, 740, 704, 735, 800, 768, 807, 794, 801, 805, 792, 793, 808, 798, 786, 802, 799, 794, 805,
    786, 796, 802, 815, 823, 824, 824, 823, 835, 824, 835, 836, 824, 836, 834, 815, 812, 823, 787, 740, 735, 787, 735, 794,
    766, 794, 735, 847, 848, 852, 843, 850, 853, 851, 858, 856, 845, 843, 853, 850, 863, 853, 862, 864, 855, 877, 896, 879,
    854, 860, 857, 874, 876, 863, 877, 879, 865, 877, 865, 864, 878, 889, 890, 878, 890, 886, 884, 886, 890, 857, 860, 887,
    860, 861, 884, 861, 886, 884, 938, 937, 935, 934, 935, 937, 919, 916, 920, 938, 935, 929, 929, 935, 934, 932, 921, 937,
    925, 922, 909, 925, 909, 912, 929, 932, 937, 929, 937, 938, 926, 918, 911, 898, 892, 902, 921, 907, 903, 921, 920, 907,
    947, 945, 940, 945, 946, 939, 946, 945, 947, 892, 904, 902, 892, 898, 890, 895, 894, 917, 918, 914, 911, 893, 894, 892,
    889, 893, 892, 889, 892, 890, 894, 915, 917, 849, 865, 866, 849, 866, 867, 874, 883, 897, 871, 874, 863, 874, 871, 883,
    881, 867, 866, 866, 879, 881, 879, 896, 900, 879, 900, 881, 879, 866, 865, 897, 883, 900, 883, 881, 900, 883, 871, 867,
    883, 867, 881, 849, 867, 871, 899, 901, 891, 898, 902, 899, 948, 943, 950, 944, 943, 948, 942, 944, 948, 942, 948, 950,
    943, 933, 950, 933, 942, 950, 949, 954, 953, 902, 905, 899, 930, 924, 945, 930, 945, 939, 951, 949, 926, 951, 926, 928,
    916, 900, 909, 895, 917, 896, 917, 913, 896, 885, 891, 901, 885, 901, 887, 888, 875, 887, 888, 887, 892, 916, 907, 920,
    916, 897, 900, 911, 909, 900, 911, 893, 909, 913, 924, 914, 908, 896, 914, 874, 897, 903, 897, 906, 903, 910, 911, 900,
    910, 900, 896, 908, 910, 896, 896, 913, 914, 906, 897, 916, 903, 876, 874, 877, 875, 896, 864, 862, 875, 864, 875, 877,
    896, 888, 895, 895, 888, 892, 895, 892, 894, 875, 857, 887, 875, 888, 896, 862, 857, 875, 903, 907, 880, 903, 880, 876,
    893, 889, 909, 914, 893, 911, 907, 916, 912, 889, 912, 909, 915, 894, 893, 915, 893, 914, 907, 912, 889, 907, 889, 880,
    860, 884, 885, 887, 860, 885, 870, 873, 853, 876, 880, 870, 876, 870, 863, 880, 889, 882, 880, 882, 873, 880, 873, 870,
    868, 878, 886, 886, 861, 868, 861, 859, 868, 868, 869, 878, 859, 869, 868, 858, 861, 860, 860, 856, 858, 854, 856, 860,
    862, 855, 857, 872, 882, 878, 872, 878, 869, 882, 872, 873, 889, 878, 882, 859, 873, 869, 872, 869, 873, 855, 852, 857,
    852, 856, 854, 852, 854, 857, 859, 861, 858, 941, 951, 928, 941, 928, 927, 921, 903, 906, 919, 906, 916, 922, 923, 916,
    922, 916, 909, 949, 936, 926, 899, 885, 898, 885, 884, 898, 885, 899, 891, 904, 892, 901, 901, 892, 887, 898, 884, 890,
    951, 954, 949, 936, 949, 953, 936, 953, 954, 941, 936, 954, 941, 954, 952, 952, 954, 951, 902, 904, 905, 905, 904, 901,
    905, 901, 899, 951, 941, 952, 940, 946, 947, 934, 921, 919, 932, 929, 920, 932, 920, 921, 929, 919, 920, 929, 934, 919,
    921, 934, 937, 919, 921, 906, 933, 925, 923, 943, 944, 922, 943, 922, 925, 944, 942, 923, 944, 923, 922, 942, 933, 923,
    933, 943, 925, 928, 926, 910, 928, 910, 908, 926, 911, 910, 926, 914, 918, 927, 928, 908, 914, 927, 908, 936, 941, 927,
    936, 927, 926, 931, 946, 940, 924, 940, 945, 931, 930, 939, 931, 939, 946, 912, 916, 923, 912, 923, 925, 914, 926, 927,
    940, 924, 931, 930, 931, 917, 930, 917, 915, 913, 917, 924, 917, 931, 924, 924, 930, 915, 924, 915, 914, 863, 870, 853,
    654, 686, 691, 654, 691, 688, 729, 725, 768, 737, 740, 773, 723, 729, 768, 723, 768, 791, 740, 787, 773, 725, 737, 773,
    781, 784, 795, 781, 795, 796, 794, 766, 801, 793, 787, 804, 797, 795, 791, 795, 784, 791, 766, 798, 801, 787, 799, 804,
    791, 800, 797, 791, 768, 800, 436, 435, 457, 436, 457, 454, 279, 298, 268, 407, 405, 436, 352, 313, 304, 352, 304, 354,
    395, 344, 365, 395, 365, 366, 445, 395, 413, 381, 317, 367, 381, 367, 394, 300, 296, 435, 325, 348, 370, 325, 370, 314,
    248, 296, 300, 344, 331, 365, 288, 276, 257, 288, 257, 272, 464, 465, 411, 455, 436, 454, 381, 394, 448, 395, 366, 413,
    407, 352, 354, 407, 354, 405, 411, 347, 464, 480, 457, 435, 480, 435, 438, 347, 256, 317, 347, 317, 381, 187, 205, 281,
    205, 302, 320, 205, 320, 281, 325, 329, 348, 325, 319, 329, 395, 394, 367, 395, 367, 344, 344, 367, 340, 365, 331, 276,
    365, 276, 288, 366, 365, 322, 447, 395, 445, 455, 458, 407, 455, 407, 436, 365, 288, 322, 344, 340, 319, 344, 319, 325,
    256, 224, 278, 256, 278, 317, 313, 288, 272, 313, 272, 304, 317, 278, 367, 322, 288, 313, 413, 366, 352, 413, 352, 407,
    366, 322, 313, 366, 313, 352, 325, 314, 279, 460, 413, 407, 331, 325, 279, 331, 279, 276, 282, 251, 268, 344, 325, 331,
    276, 279, 268, 276, 268, 257, 296, 323, 438, 445, 413, 460, 438, 323, 441, 435, 296, 438, 323, 337, 441, 224, 187, 319,
    224, 319, 307, 458, 460, 407, 278, 224, 307, 187, 281, 316, 187, 316, 319, 281, 320, 385, 281, 385, 316, 307, 319, 340,
    367, 278, 340, 464, 381, 448, 319, 316, 329, 316, 385, 329, 278, 307, 340, 448, 394, 447, 298, 290, 268, 304, 350, 354,
    354, 350, 401, 354, 401, 405, 405, 401, 436, 449, 466, 472, 329, 385, 348, 302, 378, 320, 370, 348, 420, 395, 447, 394,
    475, 450, 472, 420, 385, 430, 430, 450, 420, 450, 449, 472, 391, 420, 432, 467, 475, 483, 450, 432, 420, 432, 450, 451,
    430, 449, 450, 296, 220, 323, 263, 216, 251, 432, 451, 475, 432, 475, 467, 451, 450, 475, 477, 476, 460, 477, 460, 458,
    473, 471, 448, 471, 464, 448, 476, 445, 460, 478, 477, 458, 478, 458, 455, 476, 474, 445, 480, 479, 457, 478, 455, 454,
    478, 454, 479, 257, 237, 248, 474, 473, 447, 474, 447, 445, 471, 470, 465, 471, 465, 464, 473, 448, 447, 320, 430, 385,
    348, 385, 420, 378, 430, 320, 370, 420, 391, 268, 251, 237, 268, 237, 257, 401, 435, 436, 272, 248, 300, 272, 300, 304,
    454, 457, 479, 304, 300, 350, 257, 248, 272, 270, 291, 306, 270, 306, 277, 291, 326, 306, 291, 267, 303, 258, 271, 267,
    258, 267, 291, 266, 270, 277, 261, 258, 270, 261, 270, 266, 282, 263, 251, 282, 265, 263, 323, 297, 337, 264, 271, 258,
    264, 258, 261, 270, 258, 291, 291, 303, 326, 290, 282, 268, 350, 300, 435, 350, 435, 401, 290, 299, 266, 290, 266, 282,
    282, 266, 277, 282, 277, 265, 298, 299, 290, 106, 96, 103, 102, 98, 106, 130, 139, 133, 146, 132, 135, 229, 162, 181,
    142, 128, 136, 146, 135, 161, 159, 144, 143, 242, 156, 168, 159, 143, 151, 95, 85, 103, 125, 117, 137, 121, 123, 128,
    121, 131, 119, 142, 136, 152, 129, 134, 117, 150, 161, 135, 150, 135, 133, 143, 134, 151, 143, 137, 134, 134, 141, 151,
    141, 134, 129, 141, 129, 140, 106, 98, 96, 186, 147, 146, 186, 146, 162, 154, 151, 147, 157, 151, 154, 150, 145, 155,
    158, 144, 159, 159, 151, 157, 141, 140, 147, 149, 145, 148, 149, 148, 153, 153, 148, 142, 153, 142, 156, 152, 156, 142,
    167, 155, 160, 162, 161, 181, 170, 163, 195, 126, 112, 122, 112, 109, 122, 109, 111, 122, 117, 115, 129, 117, 106, 115,
    112, 101, 109, 118, 104, 119, 123, 108, 124, 127, 114, 113, 114, 103, 113, 122, 111, 120, 125, 116, 117, 116, 107, 117,
    107, 106, 117, 121, 110, 123, 110, 105, 108, 133, 126, 122, 134, 137, 117, 128, 131, 121, 143, 125, 137, 133, 122, 120,
    133, 120, 130, 132, 127, 135, 138, 123, 124, 148, 139, 142, 135, 127, 126, 135, 126, 133, 113, 103, 101, 113, 101, 112,
    127, 113, 112, 127, 112, 126, 167, 213, 161, 155, 145, 149, 148, 145, 139, 111, 104, 118, 120, 111, 118, 144, 152, 136,
    144, 136, 138, 103, 81, 101, 220, 218, 160, 139, 145, 133, 104, 105, 110, 119, 104, 110, 119, 110, 121, 150, 133, 145,
    188, 156, 242, 142, 131, 128, 151, 141, 147, 136, 128, 123, 136, 123, 138, 110, 108, 123, 242, 168, 158, 242, 158, 173,
    138, 124, 125, 138, 125, 143, 108, 107, 116, 124, 108, 116, 124, 116, 125, 146, 147, 140, 152, 144, 158, 144, 138, 143,
    129, 127, 132, 106, 103, 114, 115, 106, 114, 114, 127, 115, 127, 129, 115, 186, 162, 229, 140, 129, 132, 140, 132, 146,
    337, 297, 188, 337, 188, 242, 220, 297, 323, 216, 237, 251, 237, 216, 213, 297, 220, 188, 263, 265, 229, 263, 229, 216,
    225, 229, 1008, 229, 265, 1008, 218, 220, 296, 218, 296, 248, 104, 83, 105, 108, 105, 89, 108, 89, 90, 90, 99, 108,
    99, 107, 108, 107, 99, 102, 91, 80, 104, 213, 218, 248, 213, 248, 237, 154, 147, 186, 160, 149, 153, 162, 146, 161,
    156, 152, 168, 155, 149, 160, 168, 152, 158, 139, 130, 131, 130, 118, 119, 130, 119, 131, 130, 120, 118, 139, 131, 142,
    167, 160, 218, 167, 218, 213, 188, 220, 160, 107, 102, 106, 91, 104, 101, 96, 95, 103, 109, 101, 111, 104, 111, 101,
    92, 99, 90, 77, 75, 60, 100, 97, 94, 80, 91, 78, 77, 90, 89, 77, 89, 75, 66, 76, 69, 66, 69, 64,
    70, 64, 69, 97, 79, 94, 94, 70, 93, 93, 70, 69, 16, 19, 17, 34, 47, 49, 34, 49, 35, 20, 17, 19,
    20, 19, 24, 19, 16, 24, 17, 20, 21, 29, 41, 45, 29, 45, 32, 21, 16, 17, 24, 16, 21, 54, 52, 48,
    55, 51, 54, 33, 53, 47, 33, 47, 34, 11, 7, 15, 7, 6, 15, 65, 64, 48, 61, 36, 62, 63, 65, 62,
    66, 64, 65, 66, 65, 63, 31, 38, 36, 105, 87, 88, 105, 88, 89, 80, 59, 71, 80, 83, 104, 80, 71, 83,
    57, 75, 73, 73, 88, 87, 75, 57, 60, 75, 89, 88, 75, 88, 73, 59, 57, 71, 71, 57, 73, 71, 73, 87,
    71, 87, 83, 105, 83, 87, 6, 14, 15, 2, 3, 9, 8, 2, 18, 8, 3, 2, 10, 3, 8, 18, 2, 9,
    9, 3, 10, 5, 1, 0, 55, 58, 51, 23, 15, 28, 4, 25, 27, 4, 27, 5, 37, 45, 57, 42, 36, 61,
    42, 61, 60, 68, 56, 58, 67, 68, 94, 67, 65, 68, 37, 57, 59, 49, 40, 59, 43, 57, 45, 41, 63, 45,
    42, 46, 39, 38, 28, 39, 80, 53, 59, 53, 50, 59, 44, 60, 57, 44, 57, 43, 46, 60, 44, 60, 46, 42,
    59, 50, 49, 53, 80, 78, 77, 60, 79, 90, 77, 79, 90, 79, 92, 60, 61, 67, 61, 62, 65, 61, 65, 67,
    79, 60, 67, 79, 67, 94, 92, 79, 97, 53, 78, 74, 53, 74, 47, 63, 43, 45, 39, 43, 63, 40, 37, 59,
    49, 47, 40, 41, 40, 66, 63, 41, 66, 63, 62, 38, 38, 62, 36, 38, 39, 63, 47, 74, 66, 47, 66, 40,
    94, 68, 70, 84, 101, 81, 78, 91, 84, 78, 84, 74, 74, 72, 66, 74, 84, 81, 74, 81, 72, 86, 69, 76,
    95, 93, 86, 93, 69, 86, 86, 76, 85, 95, 86, 85, 96, 94, 93, 94, 96, 98, 100, 94, 98, 92, 97, 99,
    82, 85, 76, 82, 76, 72, 72, 81, 82, 66, 72, 76, 85, 81, 103, 82, 81, 85, 99, 97, 102, 102, 97, 100,
    102, 100, 98, 95, 96, 93, 13, 26, 25, 13, 25, 4, 33, 50, 53, 35, 49, 50, 32, 45, 37, 32, 37, 30,
    5, 27, 12, 55, 54, 70, 68, 58, 55, 68, 55, 70, 48, 56, 65, 56, 68, 65, 64, 70, 48, 70, 54, 48,
    4, 5, 0, 12, 1, 5, 12, 0, 1, 13, 0, 12, 51, 52, 54, 48, 52, 56, 51, 56, 52, 51, 58, 56,
    4, 0, 13, 11, 6, 7, 6, 11, 14, 20, 35, 33, 21, 33, 34, 21, 34, 24, 24, 34, 35, 24, 35, 20,
    20, 33, 21, 35, 50, 33, 10, 30, 9, 9, 29, 18, 18, 29, 32, 18, 32, 8, 8, 32, 30, 8, 30, 10,
    9, 30, 29, 25, 44, 27, 25, 46, 44, 27, 44, 43, 28, 15, 14, 27, 43, 39, 26, 46, 25, 39, 46, 26,
    12, 27, 26, 12, 26, 13, 28, 14, 11, 22, 11, 15, 22, 15, 23, 40, 30, 37, 41, 29, 30, 41, 30, 40,
    39, 26, 27, 11, 22, 28, 23, 31, 36, 23, 36, 22, 42, 28, 36, 28, 22, 36, 28, 42, 39, 38, 31, 28,
    31, 23, 28, 91, 101, 84, 299, 264, 261, 299, 261, 266, 225, 186, 229, 213, 216, 161, 231, 163, 186, 231, 186, 225,
    216, 181, 161, 229, 181, 216, 173, 158, 159, 173, 159, 170, 160, 153, 188, 161, 150, 167, 170, 159, 157, 157, 154, 170,
    188, 153, 156, 167, 150, 155, 154, 163, 170, 163, 154, 186, 624, 659, 666, 727, 708, 679, 619, 669, 678, 619, 678, 611,
    736, 726, 770, 528, 603, 610, 535, 521, 531, 521, 515, 531, 710, 739, 732, 739, 754, 732, 607, 561, 592, 589, 646, 642,
    589, 642, 591, 589, 531, 590, 531, 548, 590, 739, 710, 751, 595, 535, 642, 710, 732, 690, 696, 642, 738, 545, 507, 509,
    719, 752, 769, 670, 603, 632, 731, 721, 764, 731, 764, 771, 713, 752, 719, 523, 567, 572, 765, 715, 703, 750, 780, 760,
    776, 777, 774, 690, 607, 592, 603, 670, 640, 603, 640, 610, 634, 545, 554, 622, 598, 596, 741, 736, 770, 741, 770, 775,
    622, 596, 652, 617, 618, 577, 617, 577, 580, 658, 625, 618, 616, 664, 659, 756, 714, 699, 561, 541, 524, 543, 526, 572,
    543, 572, 577, 525, 526, 539, 601, 609, 549, 509, 507, 487, 509, 487, 496, 749, 739, 751, 761, 762, 739, 749, 738, 739,
    519, 510, 521, 519, 521, 528, 726, 746, 770, 606, 718, 726, 580, 573, 553, 583, 628, 736, 583, 736, 576, 732, 705, 690,
    555, 616, 588, 774, 777, 764, 531, 589, 591, 555, 609, 616, 777, 776, 759, 777, 759, 756, 609, 671, 616, 769, 752, 765,
    625, 632, 564, 625, 564, 565, 702, 771, 699, 618, 565, 577, 625, 565, 618, 702, 731, 771, 752, 713, 715, 616, 671, 664,
    765, 752, 715, 523, 529, 567, 590, 698, 646, 590, 646, 589, 659, 664, 702, 659, 702, 699, 671, 667, 721, 671, 721, 731,
    642, 646, 738, 607, 581, 541, 607, 541, 561, 628, 726, 736, 664, 671, 731, 664, 731, 702, 771, 777, 756, 611, 678, 718,
    611, 718, 606, 738, 761, 739, 738, 749, 696, 523, 526, 525, 771, 756, 699, 524, 519, 536, 526, 523, 572, 510, 515, 521,
    726, 718, 746, 706, 746, 718, 505, 503, 496, 505, 496, 490, 779, 760, 780, 720, 772, 785, 720, 785, 728, 542, 548, 506,
    542, 506, 512, 509, 496, 516, 516, 496, 503, 541, 503, 524, 707, 760, 698, 607, 720, 639, 639, 720, 728, 639, 728, 634,
    554, 509, 516, 554, 516, 581, 515, 510, 488, 515, 488, 493, 493, 488, 482, 782, 783, 788, 788, 783, 789, 788, 789, 790,
    643, 587, 570, 643, 570, 620, 620, 707, 643, 643, 707, 698, 643, 698, 587, 783, 779, 780, 783, 780, 789, 548, 515, 493,
    548, 493, 506, 667, 642, 696, 667, 696, 721, 667, 601, 595, 667, 595, 642, 721, 696, 749, 721, 749, 764, 521, 535, 525,
    751, 710, 719, 710, 670, 719, 522, 539, 521, 521, 525, 522, 482, 497, 493, 707, 683, 750, 707, 750, 760, 497, 512, 506,
    497, 506, 493, 620, 683, 707, 554, 545, 509, 764, 777, 771, 609, 667, 671, 539, 526, 543, 549, 609, 555, 564, 539, 543,
    487, 481, 496, 496, 481, 490, 785, 788, 790, 772, 788, 785, 772, 782, 788, 488, 490, 482, 488, 505, 490, 510, 505, 488,
    776, 769, 765, 776, 765, 759, 564, 543, 565, 606, 726, 628, 580, 553, 598, 536, 519, 528, 565, 543, 577, 756, 703, 714,
    759, 765, 703, 759, 703, 756, 762, 754, 739, 762, 782, 754, 590, 587, 698, 772, 705, 732, 561, 524, 536, 760, 761, 738,
    782, 772, 732, 782, 732, 754, 714, 708, 727, 588, 616, 624, 699, 714, 727, 577, 572, 573, 577, 573, 580, 714, 703, 708,
    658, 618, 617, 616, 659, 624, 622, 617, 598, 666, 699, 697, 598, 617, 580, 666, 659, 699, 697, 699, 727, 751, 769, 776,
    528, 539, 564, 528, 564, 603, 632, 603, 564, 549, 529, 527, 749, 774, 764, 595, 601, 549, 522, 525, 539, 539, 528, 521,
    751, 776, 774, 751, 774, 749, 609, 601, 667, 719, 769, 751, 535, 527, 525, 744, 724, 747, 697, 734, 742, 734, 744, 742,
    563, 553, 568, 624, 666, 669, 624, 669, 619, 775, 757, 778, 562, 537, 559, 593, 613, 575, 593, 575, 559, 746, 747, 770,
    652, 596, 613, 743, 730, 692, 563, 576, 562, 747, 757, 775, 724, 679, 730, 576, 569, 551, 576, 551, 537, 679, 652, 730,
    630, 660, 613, 630, 593, 614, 579, 628, 583, 563, 579, 583, 563, 583, 576, 770, 747, 775, 744, 747, 746, 742, 746, 706,
    742, 744, 746, 563, 568, 579, 630, 613, 593, 678, 669, 706, 678, 706, 718, 562, 576, 537, 613, 596, 575, 753, 741, 775,
    757, 730, 743, 747, 724, 757, 598, 563, 562, 598, 562, 596, 757, 743, 778, 727, 679, 724, 596, 562, 575, 727, 744, 734,
    697, 727, 734, 553, 573, 568, 598, 553, 563, 727, 724, 744, 669, 666, 706, 757, 724, 730, 706, 666, 697, 706, 697, 742,
    537, 558, 559, 573, 624, 568, 552, 558, 578, 593, 552, 578, 575, 562, 559, 709, 692, 652, 709, 652, 660, 745, 743, 692,
    660, 630, 614, 614, 593, 578, 722, 745, 692, 551, 558, 537, 652, 613, 660, 753, 775, 755, 614, 668, 660, 716, 722, 709,
    668, 716, 709, 722, 755, 745, 775, 778, 755, 716, 649, 641, 649, 614, 641, 722, 641, 755, 641, 599, 753, 778, 743, 745,
    778, 745, 755, 569, 599, 551, 641, 614, 599, 568, 624, 619, 527, 523, 525, 572, 588, 624, 579, 606, 628, 529, 549, 555,
    535, 595, 549, 535, 549, 527, 587, 512, 570, 587, 542, 512, 568, 619, 611, 568, 611, 579, 579, 611, 606, 572, 624, 573,
    531, 591, 535, 535, 591, 642, 567, 555, 588, 567, 588, 572, 551, 599, 578, 551, 578, 558, 736, 599, 569, 736, 569, 576,
    736, 741, 599, 614, 578, 599, 709, 722, 692, 660, 668, 709, 552, 559, 558, 640, 710, 592, 610, 592, 536, 710, 690, 592,
    640, 592, 610, 561, 536, 592, 536, 528, 610, 547, 520, 500, 574, 520, 547, 640, 670, 710, 679, 622, 652, 703, 658, 617,
    703, 617, 708, 646, 698, 738, 713, 670, 632, 719, 670, 713, 554, 639, 634, 581, 639, 554, 581, 607, 639, 529, 555, 567,
    715, 658, 703, 690, 705, 607, 715, 625, 658, 708, 617, 622, 708, 622, 679, 741, 753, 599, 652, 692, 730, 722, 716, 641,
    641, 753, 755, 649, 716, 668, 614, 649, 668, 490, 481, 482, 763, 712, 701, 767, 763, 701, 590, 548, 542, 590, 542, 587,
    510, 519, 505, 531, 515, 548, 762, 761, 779, 762, 779, 783, 782, 762, 783, 581, 516, 541, 607, 705, 720, 516, 503, 541,
    705, 772, 720, 761, 760, 779, 519, 524, 503, 519, 503, 505, 713, 632, 625, 713, 625, 715, 559, 552, 593, 698, 760, 738,
    527, 529, 523, 328, 287, 294, 227, 273, 244, 333, 341, 275, 333, 275, 285, 217, 184, 228, 422, 342, 349, 434, 431, 416,
    434, 416, 419, 199, 214, 243, 199, 243, 221, 345, 359, 390, 362, 360, 309, 362, 309, 305, 362, 361, 419, 361, 403, 419,
    214, 202, 243, 360, 416, 309, 243, 262, 221, 255, 204, 305, 406, 440, 442, 235, 185, 201, 284, 321, 349, 223, 183, 190,
    223, 190, 233, 241, 235, 201, 427, 380, 384, 189, 249, 239, 203, 193, 174, 178, 180, 177, 262, 359, 345, 349, 342, 311,
    349, 311, 284, 318, 397, 406, 330, 355, 353, 212, 179, 184, 212, 184, 217, 330, 301, 355, 335, 372, 375, 335, 375, 334,
    295, 334, 327, 336, 294, 289, 197, 252, 240, 390, 426, 410, 408, 375, 380, 408, 380, 424, 425, 412, 424, 351, 402, 343,
    440, 453, 462, 440, 462, 442, 204, 202, 214, 192, 215, 214, 192, 214, 191, 431, 422, 429, 431, 429, 416, 228, 184, 207,
    346, 228, 236, 372, 398, 379, 368, 376, 217, 368, 217, 324, 221, 262, 247, 396, 363, 336, 180, 190, 177, 419, 360, 362,
    396, 336, 343, 177, 197, 194, 177, 194, 178, 343, 336, 283, 185, 189, 201, 327, 386, 387, 327, 387, 321, 250, 252, 183,
    334, 375, 386, 327, 334, 386, 250, 183, 223, 201, 239, 241, 336, 289, 283, 189, 239, 201, 427, 384, 421, 361, 362, 305,
    253, 364, 305, 294, 252, 250, 294, 250, 289, 283, 223, 233, 283, 233, 286, 309, 255, 305, 345, 390, 410, 345, 410, 371,
    324, 217, 228, 289, 250, 223, 289, 223, 283, 183, 197, 177, 341, 346, 236, 341, 236, 275, 204, 215, 305, 215, 204, 214,
    427, 425, 424, 183, 252, 197, 426, 415, 431, 424, 380, 427, 434, 439, 431, 228, 207, 236, 246, 236, 207, 444, 459, 453,
    444, 453, 446, 175, 174, 193, 234, 169, 182, 234, 226, 169, 409, 437, 443, 409, 443, 403, 440, 433, 453, 433, 446, 453,
    410, 426, 446, 245, 253, 193, 345, 312, 234, 312, 318, 226, 312, 226, 234, 397, 433, 440, 397, 371, 433, 434, 461, 439,
    434, 456, 461, 456, 468, 461, 172, 166, 171, 166, 165, 171, 166, 164, 165, 308, 332, 382, 308, 382, 364, 332, 308, 245,
    308, 364, 253, 308, 253, 245, 171, 165, 174, 171, 174, 175, 403, 443, 456, 403, 456, 434, 286, 233, 255, 286, 255, 309,
    286, 309, 356, 286, 356, 351, 233, 190, 204, 233, 204, 255, 429, 425, 416, 202, 235, 243, 243, 235, 284, 422, 428, 429,
    429, 428, 425, 468, 456, 452, 245, 193, 203, 245, 203, 269, 452, 456, 443, 452, 443, 437, 332, 245, 269, 397, 440, 406,
    190, 183, 177, 343, 283, 286, 412, 408, 424, 402, 396, 343, 387, 408, 412, 462, 453, 469, 453, 459, 469, 169, 164, 166,
    182, 169, 166, 182, 166, 172, 461, 468, 459, 461, 459, 444, 439, 461, 444, 178, 194, 189, 178, 189, 185, 387, 386, 408,
    346, 324, 228, 372, 353, 398, 415, 422, 431, 386, 375, 408, 197, 240, 249, 194, 197, 249, 194, 249, 189, 191, 214, 199,
    191, 199, 172, 364, 361, 305, 182, 221, 247, 390, 415, 426, 193, 215, 192, 172, 199, 221, 172, 221, 182, 240, 227, 244,
    363, 328, 336, 252, 227, 240, 375, 372, 379, 375, 379, 380, 240, 244, 249, 295, 335, 334, 336, 328, 294, 330, 353, 335,
    287, 254, 252, 353, 372, 335, 287, 252, 294, 254, 227, 252, 202, 178, 185, 422, 349, 387, 422, 387, 412, 321, 387, 349,
    402, 423, 421, 204, 190, 180, 356, 402, 351, 428, 422, 412, 428, 412, 425, 202, 204, 180, 202, 180, 178, 343, 286, 351,
    235, 202, 185, 416, 425, 423, 209, 206, 230, 254, 211, 219, 219, 211, 209, 388, 383, 398, 328, 333, 285, 328, 285, 287,
    179, 176, 196, 389, 392, 414, 358, 392, 377, 358, 377, 339, 207, 184, 206, 301, 339, 355, 210, 259, 222, 388, 389, 376,
    206, 179, 196, 230, 222, 273, 376, 414, 400, 273, 222, 301, 339, 292, 338, 373, 368, 324, 388, 376, 368, 388, 368, 373,
    184, 179, 206, 209, 207, 206, 211, 246, 207, 211, 207, 209, 388, 373, 383, 338, 358, 339, 275, 236, 246, 275, 246, 285,
    389, 414, 376, 339, 377, 355, 200, 179, 212, 196, 210, 222, 206, 196, 230, 353, 355, 389, 353, 389, 388, 196, 176, 210,
    227, 230, 273, 355, 377, 389, 227, 219, 209, 254, 219, 227, 398, 383, 379, 353, 388, 398, 227, 209, 230, 285, 246, 287,
    196, 222, 230, 246, 211, 254, 246, 254, 287, 414, 392, 393, 379, 383, 328, 399, 374, 393, 358, 374, 399, 377, 392, 389,
    274, 292, 301, 274, 301, 259, 208, 259, 210, 338, 374, 358, 232, 259, 208, 400, 414, 393, 301, 292, 339, 200, 198, 179,
    338, 292, 260, 238, 274, 232, 260, 274, 238, 232, 208, 198, 179, 198, 176, 238, 310, 280, 232, 198, 238, 338, 280, 310,
    200, 310, 198, 310, 200, 315, 176, 208, 210, 176, 198, 208, 376, 400, 315, 383, 333, 328, 423, 425, 427, 380, 328, 363,
    373, 324, 346, 421, 396, 402, 416, 423, 402, 416, 402, 356, 364, 382, 437, 364, 437, 409, 383, 373, 341, 383, 341, 333,
    373, 346, 341, 380, 379, 328, 419, 416, 360, 416, 356, 309, 384, 363, 396, 384, 380, 363, 400, 393, 369, 400, 369, 315,
    217, 376, 315, 217, 315, 212, 310, 315, 369, 369, 374, 338, 369, 338, 310, 393, 374, 369, 274, 259, 232, 292, 274, 260,
    399, 393, 392, 262, 311, 359, 342, 415, 359, 262, 243, 311, 311, 342, 359, 390, 359, 415, 415, 342, 422, 404, 449, 430,
    378, 404, 430, 311, 243, 284, 273, 301, 330, 249, 244, 335, 249, 335, 295, 305, 215, 253, 241, 321, 284, 235, 241, 284,
    397, 318, 312, 371, 397, 312, 371, 312, 345, 421, 384, 396, 239, 249, 295, 262, 345, 247, 239, 295, 327, 244, 273, 330,
    244, 330, 335, 212, 315, 200, 301, 222, 259, 310, 238, 198, 280, 260, 238, 338, 260, 280, 459, 468, 469, 361, 364, 409,
    361, 409, 403, 439, 444, 431, 419, 403, 434, 191, 171, 175, 191, 175, 192, 172, 171, 191, 371, 410, 433, 345, 234, 247,
    433, 410, 446, 247, 234, 182, 192, 175, 193, 431, 444, 446, 431, 446, 426, 241, 239, 327, 241, 327, 321, 392, 358, 399,
    253, 215, 193, 423, 427, 421, 605, 485, 571, 464, 347, 381, 508, 955, 956, 957, 615, 508, 957, 508, 956, 958, 661, 723,
    958, 723, 959, 486, 960, 961, 508, 962, 963, 964, 723, 661, 964, 661, 965, 661, 966, 967, 661, 958, 966, 962, 508, 511,
    962, 511, 968, 508, 963, 955, 969, 687, 729, 969, 723, 964, 661, 967, 965, 533, 970, 971, 533, 972, 970, 973, 532, 534,
    973, 534, 974, 975, 594, 648, 975, 648, 976, 977, 534, 533, 977, 533, 978, 534, 979, 974, 534, 980, 979, 534, 977, 980,
    645, 981, 982, 983, 626, 645, 983, 645, 982, 976, 648, 626, 976, 626, 983, 972, 533, 594, 972, 594, 975, 533, 971, 978,
    984, 676, 687, 984, 687, 969, 645, 985, 981, 960, 486, 518, 960, 518, 986, 518, 987, 986, 645, 988, 985, 989, 781, 711,
    989, 711, 990, 781, 989, 991, 990, 711, 615, 990, 615, 957, 988, 645, 676, 988, 676, 984, 987, 518, 532, 987, 532, 973,
    784, 992, 993, 992, 784, 781, 992, 781, 991, 791, 994, 723, 994, 959, 723, 994, 791, 758, 994, 758, 995, 758, 996, 995,
    996, 758, 784, 996, 784, 993, 968, 511, 480, 968, 480, 997, 480, 998, 997, 999, 441, 337, 999, 337, 1000, 441, 999, 1001,
    1002, 231, 293, 1002, 293, 1003, 1004, 463, 486, 1004, 486, 961, 441, 1005, 1006, 231, 1008, 293, 1008, 1007, 293, 293, 1009, 1010,
    293, 1010, 1003, 1011, 480, 438, 1011, 438, 1012, 1012, 438, 441, 1012, 441, 1006, 441, 1001, 1005, 1008, 231, 225, 1008, 265, 1013,
    293, 1007, 1009, 417, 1014, 1015, 1014, 417, 418, 1014, 418, 1016, 1017, 303, 357, 1017, 357, 1018, 417, 1015, 1019, 1020, 306, 326,
    1020, 326, 1021, 326, 1022, 1021, 1022, 326, 303, 1022, 303, 1017, 417, 1023, 1024, 1018, 357, 417, 1018, 417, 1024, 417, 1019, 1023,
    1013, 265, 277, 1013, 277, 1025, 463, 1004, 1026, 1027, 242, 173, 1027, 173, 1028, 173, 1029, 1028, 1000, 337, 242, 1000, 242, 1027,
    1025, 277, 306, 1025, 306, 1030, 306, 1020, 1030, 1016, 418, 463, 1016, 463, 1026, 1029, 173, 170, 1029, 170, 1031, 170, 1032, 1031,
    1033, 195, 163, 1033, 163, 1034, 1034, 163, 231, 1034, 231, 1002, 1032, 170, 195, 1032, 195, 1035, 195, 1033, 1035, 480, 1011, 998,
    1052, 1032, 1035, 1052, 1035, 1053, 1053, 1035, 1033, 1053, 1033, 1034, 1053, 1034, 1002, 1053, 1002, 1003, 1053, 1003, 1054, 1054, 1003, 1010,
    1054, 1010, 1009, 1054, 1009, 1007, 1054, 1007, 1008, 1054, 1008, 1013, 1054, 1013, 1025, 1054, 1025, 1030, 1054, 1030, 1055, 1055, 1030, 1020,
    1055, 1020, 1021, 1055, 1021, 1056, 1056, 1021, 1022, 1056, 1022, 1017, 1056, 1017, 1018, 1056, 1018, 1024, 1056, 1024, 1057, 1057, 1024, 1023,
    1057, 1023, 1058, 1058, 1023, 1019, 1058, 1019, 1015, 1058, 1015, 1014, 1058, 1014, 1059, 1059, 1014, 1016, 1059, 1016, 1026, 1059, 1026, 1004,
    1059, 1004, 961, 1059, 961, 1060, 1060, 961, 960, 1060, 960, 986, 1060, 986, 987, 1060, 987, 973, 1060, 973, 974, 1060, 974, 979,
    1060, 979, 1061, 1061, 979, 980, 1061, 980, 977, 1061, 977, 978, 1061, 978, 971, 1061, 971, 970, 1061, 970, 1062, 1062, 970, 972,
    1062, 972, 1063, 1063, 972, 975, 1063, 975, 976, 1063, 976, 983, 1063, 983, 982, 1063, 982, 981, 1063, 981, 1036, 981, 985, 1036,
    985, 1037, 1036, 1037, 985, 988, 1037, 988, 1038, 1038, 988, 984, 1038, 984, 969, 1038, 969, 964, 1038, 964, 965, 1038, 965, 967,
    1038, 967, 966, 1038, 966, 958, 1038, 958, 1039, 1039, 958, 959, 1039, 959, 994, 1039, 994, 995, 1039, 995, 996, 1039, 996, 993,
    1039, 993, 1040, 1040, 993, 992, 1040, 992, 991, 1040, 991, 989, 1040, 989, 1041, 1041, 989, 990, 1041, 990, 1042, 1042, 990, 957,
    1042, 957, 1043, 1043, 957, 956, 1043, 956, 955, 1043, 955, 1044, 963, 962, 955, 962, 1044, 955, 1044, 962, 968, 1044, 968, 997,
    1044, 997, 1045, 1045, 997, 998, 1045, 998, 1011, 1045, 1011, 1046, 1046, 1011, 1012, 1046, 1012, 1006, 1046, 1006, 1047, 1047, 1006, 1005,
    1047, 1005, 1001, 1047, 1001, 999, 1047, 999, 1048, 1048, 999, 1000, 1048, 1000, 1049, 1049, 1000, 1027, 1049, 1027, 1050, 1050, 1027, 1028,
    1050, 1028, 1051, 1051, 1028, 1029, 1051, 1029, 1031, 1051, 1031, 1052, 1052, 1031, 1032, 717, 700, 737, 808, 822, 819, 812, 826, 818,
    811, 820, 813, 811, 817, 820, 813, 825, 814, 813, 820, 825, 811, 829, 817, 819, 828, 821, 818, 831, 816, 818, 826, 831,
    816, 829, 811, 814, 822, 808, 814, 825, 822, 615, 656, 766, 656, 657, 733, 737, 700, 689, 717, 737, 740, 656, 733, 766,
    689, 725, 737, 735, 657, 704, 735, 733, 657, 740, 704, 717, 740, 735, 704, 787, 735, 740, 862, 855, 864, 877, 864, 865,
    938, 935, 937, 946, 947, 945, 871, 863, 874, 879, 865, 866, 949, 953, 954, 864, 875, 862, 864, 877, 875, 862, 875, 857,
    862, 857, 855, 872, 873, 869, 855, 857, 852, 852, 854, 856, 263, 251, 216, 142, 136, 128, 143, 134, 137, 141, 129, 134,
    141, 140, 129, 143, 137, 125, 140, 132, 129, 337, 188, 297, 337, 242, 188, 216, 251, 237, 237, 213, 216, 263, 216, 229,
    218, 296, 220, 213, 248, 218, 213, 237, 248, 167, 213, 218, 92, 90, 99, 100, 94, 97, 77, 89, 90, 97, 94, 79,
    49, 59, 40, 90, 79, 77, 90, 92, 79, 92, 97, 79, 49, 40, 47, 95, 86, 93, 96, 93, 94, 94, 98, 96,
    100, 98, 94, 92, 99, 97, 99, 102, 97, 102, 100, 97, 102, 98, 100, 95, 93, 96, 22, 15, 11, 23, 36, 31,
    231, 225, 186, 535, 531, 521, 589, 642, 646, 589, 591, 642, 696, 738, 642, 531, 591, 589, 642, 738, 646, 531, 535, 591,
    535, 642, 591, 646, 738, 698, 434, 419, 416, 362, 309, 360, 362, 305, 309, 360, 309, 416, 192, 191, 214, 419, 362, 360,
    419, 360, 416, 305, 253, 215, 990, 615, 711, 791, 723, 994, 1000, 1027, 242, 1034, 231, 163, 1052, 1035, 1032, 1053, 1033, 1035,
    1053, 1034, 1033, 1053, 1002, 1034, 1054, 1030, 1025, 1060, 960, 961, 1063, 1036, 981, 981, 1036, 985, 985, 1036, 1037, 1037, 1038, 988,
    1038, 984, 988, 1039, 959, 958, 1040, 1041, 989, 1041, 990, 989, 963, 955, 962, 1045, 998, 997, 1045, 1011, 998, 1047, 1005, 1006,
    1050, 1028, 1027, 1050, 1051, 1028,
};
const unsigned char hero_f_c0_l0_col[6366] = {
    169, 117, 81, 171, 118, 82, 166, 115, 79, 170, 118, 81, 170, 117, 81, 171, 118, 82, 164, 114, 79, 165, 114, 79,
    167, 116, 80, 173, 120, 83, 173, 120, 83, 170, 118, 81, 165, 114, 79, 165, 114, 79, 167, 116, 80, 164, 113, 79,
    164, 114, 79, 165, 114, 79, 171, 118, 82, 170, 117, 81, 170, 117, 81, 172, 119, 82, 166, 115, 80, 171, 118, 82,
    172, 119, 83, 171, 118, 82, 170, 118, 81, 172, 119, 83, 171, 119, 82, 171, 119, 82, 171, 118, 82, 171, 118, 82,
    171, 118, 82, 167, 115, 80, 166, 115, 80, 169, 117, 81, 170, 118, 81, 169, 117, 81, 160, 111, 77, 160, 111, 77,
    164, 113, 79, 168, 117, 81, 169, 117, 81, 170, 118, 82, 162, 112, 78, 166, 115, 79, 167, 115, 80, 171, 118, 82,
    171, 118, 82, 170, 117, 81, 165, 114, 79, 172, 119, 82, 164, 114, 79, 168, 116, 81, 167, 116, 80, 166, 115, 80,
    165, 114, 79, 164, 113, 78, 168, 116, 80, 163, 113, 78, 160, 111, 77, 166, 115, 80, 164, 113, 78, 165, 114, 79,
    165, 114, 79, 172, 119, 83, 168, 116, 80, 170, 118, 82, 167, 116, 80, 170, 118, 82, 170, 118, 81, 172, 119, 82,
    170, 118, 82, 167, 115, 80, 170, 118, 81, 171, 119, 82, 171, 119, 82, 171, 119, 82, 172, 119, 82, 169, 117, 81,
    171, 118, 82, 172, 119, 83, 170, 118, 81, 171, 118, 82, 170, 118, 81, 170, 118, 82, 167, 115, 80, 171, 118, 82,
    172, 119, 83, 172, 119, 82, 172, 119, 82, 171, 119, 82, 169, 117, 81, 170, 118, 81, 163, 113, 78, 169, 117, 81,
    169, 117, 81, 170, 117, 81, 169, 117, 81, 172, 119, 83, 166, 115, 80, 170, 118, 82, 170, 118, 81, 172, 119, 83,
    171, 118, 82, 162, 112, 78, 167, 116, 80, 169, 117, 81, 169, 117, 81, 163, 113, 78, 162, 112, 78, 172, 119, 82,
    173, 119, 83, 166, 115, 79, 168, 116, 80, 167, 116, 80, 169, 117, 81, 168, 116, 81, 169, 117, 81, 169, 117, 81,
    163, 113, 78, 170, 117, 81, 171, 118, 82, 171, 118, 82, 171, 118, 82, 170, 118, 82, 168, 117, 81, 170, 118, 82,
    165, 114, 79, 168, 117, 81, 169, 117, 81, 170, 118, 81, 169, 117, 81, 168, 116, 81, 170, 118, 82, 170, 118, 82,
    165, 114, 79, 175, 121, 84, 176, 122, 84, 174, 121, 84, 178, 123, 85, 176, 122, 84, 174, 120, 83, 174, 121, 83,
    170, 118, 82, 174, 121, 83, 161, 111, 77, 160, 111, 77, 170, 118, 81, 170, 118, 82, 172, 119, 82, 176, 122, 84,
    176, 122, 85, 166, 115, 79, 168, 117, 81, 169, 117, 81, 166, 115, 79, 166, 115, 80, 164, 114, 79, 169, 117, 81,
    166, 115, 80, 163, 113, 78, 174, 121, 83, 163, 113, 78, 162, 112, 78, 166, 115, 80, 174, 120, 83, 160, 111, 77,
    176, 122, 84, 169, 117, 81, 175, 121, 84, 162, 112, 78, 176, 122, 84, 173, 120, 83, 173, 120, 83, 174, 120, 83,
    173, 120, 83, 161, 111, 77, 159, 110, 76, 176, 122, 84, 174, 120, 83, 175, 121, 84, 170, 118, 82, 171, 119, 82,
    171, 118, 82, 168, 117, 81, 169, 117, 81, 174, 120, 83, 175, 121, 84, 161, 112, 77, 175, 121, 84, 175, 121, 84,
    172, 119, 82, 163, 113, 78, 162, 112, 78, 170, 118, 81, 169, 117, 81, 171, 119, 82, 162, 112, 78, 164, 114, 79,
    171, 118, 82, 164, 113, 78, 164, 113, 78, 164, 114, 79, 173, 120, 83, 173, 120, 83, 163, 113, 78, 171, 119, 82,
    174, 120, 83, 165, 114, 79, 163, 113, 78, 166, 115, 79, 175, 121, 84, 174, 121, 84, 174, 121, 83, 173, 120, 83,
    174, 120, 83, 163, 113, 78, 174, 121, 83, 174, 120, 83, 177, 122, 85, 164, 114, 79, 165, 114, 79, 163, 113, 78,
    175, 121, 84, 170, 118, 81, 162, 112, 78, 163, 113, 78, 163, 113, 78, 163, 113, 78, 164, 113, 78, 164, 113, 78,
    162, 112, 78, 161, 112, 77, 165, 114, 79, 170, 117, 81, 168, 116, 81, 175, 121, 84, 174, 121, 83, 163, 113, 78,
    166, 115, 79, 166, 115, 80, 173, 120, 83, 173, 120, 83, 173, 120, 83, 160, 111, 77, 169, 117, 81, 174, 120, 83,
    174, 120, 83, 175, 121, 84, 174, 120, 83, 173, 120, 83, 173, 120, 83, 172, 119, 82, 177, 123, 85, 177, 122, 85,
    174, 121, 83, 174, 121, 83, 175, 121, 84, 168, 116, 80, 175, 121, 84, 178, 123, 85, 166, 115, 79, 163, 113, 78,
    167, 115, 80, 169, 117, 81, 171, 118, 82, 169, 117, 81, 164, 114, 79, 166, 115, 80, 171, 118, 82, 170, 118, 81,
    170, 117, 81, 163, 113, 78, 162, 112, 78, 167, 116, 80, 164, 113, 79, 163, 113, 78, 165, 114, 79, 165, 114, 79,
    167, 115, 80, 168, 116, 80, 173, 120, 83, 175, 121, 84, 175, 121, 84, 176, 122, 84, 175, 121, 84, 176, 122, 84,
    173, 120, 83, 164, 113, 79, 164, 113, 78, 172, 119, 83, 163, 113, 78, 164, 114, 79, 174, 121, 83, 162, 112, 78,
    174, 121, 83, 170, 118, 82, 170, 117, 81, 168, 117, 81, 165, 114, 79, 172, 119, 83, 163, 113, 78, 164, 114, 79,
    168, 116, 81, 175, 121, 84, 168, 117, 81, 168, 116, 80, 167, 116, 80, 170, 118, 82, 176, 122, 84, 177, 123, 85,
    175, 121, 84, 176, 122, 84, 177, 123, 85, 174, 120, 83, 165, 114, 79, 165, 114, 79, 166, 115, 79, 174, 121, 83,
    169, 117, 81, 167, 115, 80, 183, 127, 88, 179, 124, 86, 168, 117, 81, 165, 114, 79, 168, 116, 81, 173, 120, 83,
    166, 115, 79, 166, 115, 80, 167, 116, 80, 168, 116, 80, 165, 115, 79, 166, 115, 79, 171, 119, 82, 167, 115, 80,
    186, 129, 89, 164, 113, 78, 160, 111, 77, 164, 113, 79, 163, 113, 78, 172, 119, 82, 165, 114, 79, 162, 112, 78,
    164, 114, 79, 165, 114, 79, 168, 116, 81, 172, 119, 83, 171, 119, 82, 176, 122, 84, 172, 119, 83, 177, 122, 85,
    172, 119, 82, 176, 122, 84, 177, 123, 85, 176, 122, 84, 173, 120, 83, 177, 123, 85, 177, 122, 85, 172, 119, 82,
    176, 122, 84, 171, 118, 82, 176, 122, 84, 171, 118, 82, 164, 113, 78, 164, 114, 79, 184, 127, 88, 184, 127, 88,
    167, 115, 80, 171, 118, 82, 179, 124, 86, 191, 132, 92, 154, 107, 74, 155, 107, 74, 169, 117, 81, 169, 117, 81,
    173, 120, 83, 172, 119, 82, 174, 120, 83, 178, 123, 85, 177, 123, 85, 175, 121, 84, 172, 119, 82, 171, 118, 82,
    172, 119, 82, 164, 113, 79, 161, 111, 77, 160, 111, 77, 163, 113, 78, 176, 122, 84, 176, 122, 84, 171, 119, 82,
    172, 119, 83, 172, 119, 82, 168, 116, 80, 169, 117, 81, 175, 121, 84, 178, 123, 85, 178, 123, 85, 174, 121, 83,
    179, 124, 86, 173, 120, 83, 171, 119, 82, 180, 124, 86, 179, 124, 86, 179, 124, 86, 168, 116, 81, 170, 118, 82,
    163, 113, 78, 165, 114, 79, 164, 114, 79, 166, 115, 79, 163, 113, 78, 165, 114, 79, 166, 115, 80, 166, 115, 80,
    170, 118, 81, 174, 120, 83, 167, 116, 80, 172, 119, 83, 171, 119, 82, 167, 115, 80, 167, 116, 80, 166, 115, 80,
    166, 115, 80, 169, 117, 81, 169, 117, 81, 166, 115, 80, 165, 114, 79, 166, 115, 79, 166, 115, 80, 173, 120, 83,
    179, 124, 86, 165, 114, 79, 162, 112, 78, 162, 112, 78, 164, 113, 78, 162, 112, 77, 162, 112, 78, 176, 122, 84,
    174, 120, 83, 179, 124, 86, 163, 113, 78, 167, 116, 80, 166, 115, 80, 175, 121, 84, 169, 117, 81, 171, 118, 82,
    171, 118, 82, 162, 112, 78, 170, 117, 81, 171, 118, 82, 171, 119, 82, 170, 118, 81, 172, 119, 83, 169, 117, 81,
    175, 121, 84, 165, 114, 79, 163, 113, 78, 163, 113, 78, 165, 115, 79, 179, 124, 86, 166, 115, 79, 191, 132, 92,
    191, 132, 92, 167, 115, 80, 182, 126, 87, 167, 115, 80, 168, 116, 81, 168, 116, 80, 168, 116, 81, 165, 114, 79,
    172, 119, 83, 171, 119, 82, 163, 113, 78, 165, 114, 79, 164, 114, 79, 170, 118, 81, 169, 117, 81, 165, 114, 79,
    164, 113, 79, 172, 119, 82, 172, 119, 82, 170, 117, 81, 163, 113, 78, 169, 117, 81, 163, 113, 78, 162, 112, 78,
    163, 113, 78, 172, 119, 82, 161, 111, 77, 165, 114, 79, 167, 116, 80, 161, 111, 77, 160, 111, 77, 162, 112, 78,
    171, 118, 82, 168, 116, 80, 165, 114, 79, 170, 117, 81, 172, 119, 82, 157, 109, 75, 154, 107, 74, 170, 117, 81,
    168, 117, 81, 168, 116, 81, 168, 117, 81, 162, 112, 77, 170, 117, 81, 173, 120, 83, 162, 112, 78, 164, 113, 78,
    167, 116, 80, 168, 116, 81, 168, 117, 81, 162, 112, 78, 170, 118, 82, 171, 118, 82, 170, 118, 82, 162, 112, 78,
    174, 120, 83, 174, 120, 83, 171, 118, 82, 169, 117, 81, 166, 115, 79, 170, 118, 82, 171, 118, 82, 170, 117, 81,
    165, 114, 79, 164, 114, 79, 167, 116, 80, 173, 120, 83, 173, 120, 83, 170, 118, 81, 165, 114, 79, 165, 114, 79,
    167, 116, 80, 164, 113, 79, 164, 114, 79, 164, 114, 79, 171, 118, 82, 170, 117, 81, 172, 119, 82, 166, 115, 80,
    172, 119, 83, 171, 118, 82, 171, 118, 82, 170, 118, 81, 170, 118, 82, 171, 119, 82, 171, 119, 82, 171, 119, 82,
    171, 118, 82, 171, 118, 82, 167, 115, 80, 166, 115, 79, 170, 118, 81, 169, 117, 81, 169, 117, 81, 160, 111, 77,
    160, 111, 77, 164, 113, 78, 168, 117, 81, 171, 118, 82, 169, 117, 81, 162, 112, 77, 167, 115, 80, 164, 113, 79,
    171, 118, 82, 171, 118, 82, 165, 114, 79, 170, 117, 81, 172, 119, 82, 164, 113, 79, 167, 116, 80, 168, 116, 81,
    164, 114, 79, 166, 115, 80, 162, 112, 78, 168, 116, 80, 162, 112, 78, 160, 111, 77, 166, 115, 80, 164, 113, 78,
    165, 114, 79, 165, 114, 79, 172, 119, 83, 168, 116, 80, 170, 118, 82, 170, 118, 82, 170, 118, 81, 170, 118, 82,
    172, 119, 82, 167, 115, 80, 170, 118, 82, 171, 119, 82, 171, 119, 82, 172, 119, 82, 171, 118, 82, 169, 117, 81,
    170, 118, 82, 172, 119, 83, 170, 117, 81, 171, 118, 82, 170, 118, 81, 170, 118, 82, 166, 115, 80, 171, 118, 82,
    172, 119, 82, 172, 119, 83, 172, 119, 82, 171, 119, 82, 169, 117, 81, 170, 117, 81, 163, 113, 78, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 170, 117, 81, 172, 119, 83, 166, 115, 80, 167, 115, 80, 170, 118, 82, 170, 118, 82,
    172, 119, 83, 171, 118, 82, 162, 112, 78, 170, 118, 81, 167, 116, 80, 170, 117, 81, 162, 112, 78, 163, 113, 78,
    172, 119, 82, 172, 119, 83, 166, 115, 79, 168, 116, 80, 168, 116, 80, 169, 117, 81, 168, 116, 81, 169, 117, 81,
    169, 117, 81, 164, 113, 78, 170, 117, 81, 170, 118, 82, 171, 118, 82, 171, 118, 82, 171, 118, 82, 171, 118, 82,
    168, 117, 81, 170, 118, 81, 165, 114, 79, 169, 117, 81, 168, 116, 80, 170, 118, 81, 169, 117, 81, 169, 117, 81,
    170, 118, 82, 170, 118, 82, 166, 115, 80, 175, 121, 84, 175, 121, 84, 174, 121, 83, 178, 123, 85, 173, 120, 83,
    176, 122, 84, 174, 120, 83, 174, 120, 83, 170, 118, 82, 161, 112, 77, 160, 111, 77, 170, 118, 81, 171, 119, 82,
    170, 118, 82, 176, 122, 84, 176, 122, 85, 166, 115, 79, 169, 117, 81, 168, 117, 81, 166, 115, 80, 166, 115, 79,
    169, 117, 81, 164, 114, 79, 166, 115, 79, 163, 113, 78, 174, 120, 83, 163, 113, 78, 162, 112, 78, 166, 115, 80,
    174, 120, 83, 160, 111, 77, 176, 122, 84, 169, 117, 81, 175, 121, 84, 162, 112, 78, 176, 122, 84, 173, 120, 83,
    173, 120, 83, 174, 120, 83, 173, 120, 83, 159, 110, 76, 160, 111, 77, 176, 122, 84, 175, 121, 84, 174, 120, 83,
    171, 119, 82, 170, 118, 82, 171, 118, 82, 169, 117, 81, 168, 117, 81, 174, 121, 83, 175, 121, 84, 160, 111, 77,
    175, 121, 84, 175, 121, 84, 172, 119, 82, 162, 112, 78, 163, 113, 78, 169, 117, 81, 170, 118, 81, 171, 119, 82,
    162, 112, 78, 164, 114, 79, 171, 118, 82, 164, 113, 78, 164, 113, 78, 164, 114, 79, 173, 120, 83, 173, 120, 83,
    163, 113, 78, 171, 119, 82, 174, 120, 83, 165, 114, 79, 163, 113, 78, 166, 115, 80, 175, 121, 84, 174, 121, 84,
    174, 121, 83, 173, 120, 83, 174, 120, 83, 163, 113, 78, 174, 120, 83, 174, 120, 83, 176, 122, 84, 165, 114, 79,
    164, 114, 79, 163, 113, 78, 175, 121, 84, 170, 118, 82, 163, 113, 78, 162, 112, 78, 163, 113, 78, 163, 113, 78,
    164, 113, 78, 163, 113, 78, 162, 112, 78, 161, 112, 77, 165, 114, 79, 170, 117, 81, 168, 116, 81, 174, 121, 83,
    175, 121, 84, 163, 113, 78, 166, 115, 79, 166, 115, 80, 173, 120, 83, 173, 120, 83, 173, 120, 83, 160, 111, 77,
    169, 117, 81, 174, 120, 83, 174, 120, 83, 174, 120, 83, 174, 121, 84, 173, 120, 83, 172, 119, 82, 173, 120, 83,
    177, 122, 85, 177, 123, 85, 174, 121, 83, 174, 121, 83, 175, 121, 84, 168, 116, 80, 175, 121, 84, 177, 123, 85,
    165, 114, 79, 163, 113, 78, 167, 115, 80, 171, 118, 82, 168, 117, 81, 169, 117, 81, 166, 115, 80, 164, 114, 79,
    170, 118, 81, 171, 118, 82, 169, 117, 81, 163, 113, 78, 162, 112, 78, 167, 116, 80, 164, 113, 78, 164, 113, 79,
    165, 114, 79, 165, 114, 79, 167, 116, 80, 166, 115, 80, 173, 120, 83, 175, 121, 84, 175, 121, 84, 175, 121, 84,
    176, 122, 84, 176, 122, 84, 173, 120, 83, 164, 113, 78, 163, 113, 78, 172, 119, 83, 163, 113, 78, 164, 114, 79,
    174, 121, 83, 162, 112, 78, 174, 121, 84, 170, 118, 82, 168, 117, 81, 170, 117, 81, 165, 114, 79, 172, 119, 83,
    164, 114, 79, 163, 113, 78, 168, 116, 80, 175, 121, 84, 168, 117, 81, 168, 116, 80, 167, 116, 80, 170, 118, 82,
    176, 122, 84, 177, 123, 85, 176, 122, 84, 175, 121, 84, 174, 120, 83, 177, 123, 85, 166, 115, 79, 166, 115, 79,
    166, 115, 79, 174, 120, 83, 169, 117, 81, 167, 115, 80, 185, 128, 89, 169, 117, 81, 168, 116, 80, 181, 125, 87,
    165, 114, 79, 164, 114, 79, 172, 119, 82, 167, 115, 80, 166, 115, 80, 171, 118, 82, 167, 116, 80, 164, 114, 79,
    166, 115, 79, 171, 119, 82, 167, 115, 80, 165, 114, 79, 161, 111, 77, 162, 112, 78, 172, 119, 82, 162, 112, 78,
    165, 114, 79, 164, 114, 79, 169, 117, 81, 171, 119, 82, 172, 119, 83, 176, 122, 84, 172, 119, 83, 177, 122, 85,
    176, 122, 84, 172, 119, 82, 177, 123, 85, 173, 120, 83, 176, 122, 84, 177, 123, 85, 177, 122, 85, 176, 122, 84,
    172, 119, 82, 171, 118, 82, 165, 114, 79, 163, 113, 78, 164, 114, 79, 183, 127, 88, 184, 127, 88, 164, 114, 79,
    167, 115, 80, 179, 124, 86, 191, 132, 92, 155, 107, 74, 169, 117, 81, 169, 117, 81, 173, 120, 83, 174, 120, 83,
    172, 119, 82, 178, 123, 85, 175, 121, 84, 172, 119, 83, 172, 119, 82, 171, 118, 82, 164, 113, 79, 161, 111, 77,
    163, 113, 78, 162, 112, 78, 176, 122, 84, 176, 122, 84, 173, 120, 83, 171, 118, 82, 172, 119, 83, 169, 117, 81,
    169, 117, 81, 175, 121, 84, 178, 123, 85, 174, 121, 83, 178, 123, 85, 179, 124, 86, 172, 119, 82, 173, 120, 83,
    179, 124, 86, 180, 124, 86, 179, 124, 86, 170, 118, 82, 168, 116, 81, 163, 113, 78, 165, 114, 79, 166, 115, 79,
    164, 114, 79, 166, 115, 79, 165, 114, 79, 165, 114, 79, 163, 113, 78, 166, 115, 79, 166, 115, 80, 166, 115, 80,
    169, 117, 81, 166, 115, 80, 170, 118, 82, 172, 119, 83, 167, 115, 80, 166, 115, 80, 167, 116, 80, 166, 115, 80,
    169, 117, 81, 169, 117, 81, 166, 115, 80, 165, 114, 79, 165, 114, 79, 166, 115, 79, 174, 120, 83, 179, 124, 86,
    162, 112, 78, 165, 114, 79, 162, 112, 78, 164, 113, 78, 162, 112, 77, 162, 112, 78, 176, 122, 84, 178, 123, 85,
    173, 120, 83, 161, 112, 77, 167, 115, 80, 167, 116, 80, 175, 121, 84, 168, 117, 81, 171, 118, 82, 171, 119, 82,
    164, 113, 78, 170, 117, 81, 171, 119, 82, 171, 118, 82, 170, 117, 81, 173, 120, 83, 167, 116, 80, 168, 117, 81,
    171, 119, 82, 165, 114, 79, 163, 113, 78, 163, 113, 78, 166, 115, 79, 168, 116, 81, 191, 132, 92, 191, 132, 92,
    167, 116, 80, 184, 127, 88, 186, 129, 89, 167, 116, 80, 168, 116, 80, 168, 116, 81, 168, 117, 81, 165, 114, 79,
    172, 119, 83, 171, 119, 82, 163, 113, 78, 164, 113, 79, 165, 114, 79, 165, 114, 79, 169, 117, 81, 170, 118, 81,
    164, 113, 78, 172, 119, 82, 172, 119, 82, 170, 118, 81, 156, 108, 75, 164, 114, 79, 168, 116, 80, 164, 113, 78,
    163, 113, 78, 162, 112, 78, 169, 117, 81, 167, 116, 80, 165, 114, 79, 168, 116, 81, 164, 113, 78, 162, 112, 78,
    161, 111, 77, 171, 119, 82, 165, 114, 79, 168, 116, 80, 172, 119, 83, 171, 118, 82, 155, 107, 74, 157, 109, 75,
    162, 112, 78, 168, 117, 81, 168, 116, 81, 168, 117, 81, 169, 117, 81, 162, 112, 78, 172, 119, 83, 169, 117, 81,
    162, 112, 78, 164, 113, 78, 168, 116, 80, 167, 116, 80, 168, 117, 81, 162, 112, 78, 171, 118, 82, 170, 118, 82,
    170, 118, 82, 162, 112, 78, 174, 120, 83, 174, 120, 83, 164, 114, 79, 168, 116, 80, 168, 116, 81, 166, 115, 79,
    163, 113, 78, 162, 112, 78, 166, 115, 80, 166, 115, 80, 167, 116, 80, 167, 116, 80, 167, 116, 80, 167, 116, 80,
    168, 116, 80, 168, 116, 80, 167, 116, 80, 166, 115, 79, 168, 116, 81, 167, 116, 80, 168, 117, 81, 171, 118, 82,
    171, 118, 82, 172, 119, 82, 170, 118, 82, 169, 117, 81, 172, 119, 82, 165, 114, 79, 167, 115, 80, 170, 118, 81,
    169, 117, 81, 169, 117, 81, 165, 114, 79, 163, 113, 78, 172, 119, 82, 174, 120, 83, 163, 113, 78, 163, 113, 78,
    175, 121, 84, 170, 118, 82, 169, 117, 81, 171, 119, 82, 170, 118, 81, 165, 114, 79, 168, 116, 80, 164, 114, 79,
    165, 114, 79, 166, 115, 80, 172, 119, 83, 170, 118, 81, 169, 117, 81, 166, 115, 80, 165, 114, 79, 166, 115, 79,
    163, 113, 78, 164, 113, 78, 163, 113, 78, 164, 113, 78, 170, 117, 81, 163, 113, 78, 162, 112, 78, 167, 115, 80,
    169, 117, 81, 169, 117, 81, 166, 115, 79, 169, 117, 81, 166, 115, 79, 165, 114, 79, 169, 117, 81, 167, 116, 80,
    170, 118, 82, 170, 118, 82, 167, 116, 80, 170, 118, 81, 171, 118, 82, 167, 116, 80, 170, 118, 81, 168, 117, 81,
    167, 116, 80, 163, 113, 78, 169, 117, 81, 168, 116, 80, 169, 117, 81, 168, 116, 81, 172, 119, 82, 170, 118, 82,
    168, 116, 80, 169, 117, 81, 169, 117, 81, 164, 113, 78, 168, 117, 81, 168, 117, 81, 166, 115, 79, 163, 113, 78,
    163, 113, 78, 167, 116, 80, 168, 117, 81, 163, 113, 78, 166, 115, 80, 165, 114, 79, 164, 113, 79, 165, 114, 79,
    163, 113, 78, 165, 114, 79, 165, 114, 79, 165, 114, 79, 168, 117, 81, 169, 117, 81, 170, 118, 81, 168, 117, 81,
    169, 117, 81, 168, 116, 81, 167, 115, 80, 167, 116, 80, 170, 118, 81, 170, 118, 81, 171, 118, 82, 171, 118, 82,
    170, 117, 81, 168, 117, 81, 164, 113, 79, 166, 115, 79, 165, 114, 79, 165, 114, 79, 166, 115, 79, 166, 115, 80,
    171, 119, 82, 171, 119, 82, 171, 119, 82, 170, 118, 82, 170, 118, 81, 167, 116, 80, 167, 116, 80, 167, 116, 80,
    167, 116, 80, 173, 120, 83, 174, 120, 83, 174, 121, 83, 173, 120, 83, 172, 119, 82, 172, 119, 82, 165, 114, 79,
    167, 116, 80, 167, 115, 80, 163, 113, 78, 161, 111, 77, 168, 116, 80, 171, 118, 82, 170, 118, 82, 167, 115, 80,
    168, 117, 81, 171, 118, 82, 171, 118, 82, 167, 116, 80, 172, 119, 82, 168, 116, 80, 169, 117, 81, 168, 117, 81,
    167, 116, 80, 166, 115, 80, 166, 115, 80, 167, 116, 80, 165, 114, 79, 165, 114, 79, 164, 114, 79, 164, 113, 79,
    167, 116, 80, 166, 115, 79, 169, 117, 81, 163, 113, 78, 170, 118, 82, 165, 114, 79, 167, 116, 80, 165, 114, 79,
    166, 115, 79, 165, 114, 79, 166, 115, 80, 165, 114, 79, 170, 118, 82, 165, 114, 79, 166, 115, 80, 167, 116, 80,
    165, 114, 79, 165, 114, 79, 167, 115, 80, 168, 117, 81, 166, 115, 79, 165, 115, 79, 165, 115, 79, 168, 116, 80,
    171, 119, 82, 167, 116, 80, 173, 119, 83, 164, 114, 79, 171, 119, 82, 166, 115, 79, 168, 116, 80, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 171, 119, 82, 166, 115, 79, 170, 118, 81, 173, 120, 83, 164, 113, 78, 166, 115, 79,
    169, 117, 81, 169, 117, 81, 173, 120, 83, 170, 118, 82, 165, 114, 79, 169, 117, 81, 170, 118, 82, 169, 117, 81,
    164, 113, 78, 169, 117, 81, 170, 118, 81, 167, 115, 80, 171, 119, 82, 173, 120, 83, 172, 119, 82, 168, 117, 81,
    174, 121, 83, 174, 121, 83, 168, 117, 81, 169, 117, 81, 169, 117, 81, 163, 113, 78, 165, 114, 79, 171, 118, 82,
    173, 119, 83, 165, 115, 79, 162, 112, 78, 163, 113, 78, 163, 113, 78, 168, 117, 81, 169, 117, 81, 171, 119, 82,
    167, 116, 80, 165, 114, 79, 168, 117, 81, 168, 117, 81, 166, 115, 80, 168, 116, 80, 176, 122, 84, 163, 113, 78,
    172, 119, 82, 168, 117, 81, 170, 118, 82, 172, 119, 83, 169, 117, 81, 168, 117, 81, 174, 120, 83, 171, 119, 82,
    169, 117, 81, 167, 116, 80, 170, 118, 81, 170, 118, 81, 170, 118, 82, 170, 118, 81, 170, 118, 81, 171, 118, 82,
    169, 117, 81, 168, 116, 80, 166, 115, 79, 167, 116, 80, 174, 120, 83, 173, 120, 83, 172, 119, 82, 174, 121, 83,
    168, 116, 80, 161, 111, 77, 167, 116, 80, 165, 114, 79, 174, 120, 83, 160, 111, 77, 169, 117, 81, 164, 114, 79,
    175, 121, 84, 166, 115, 79, 161, 111, 77, 159, 110, 76, 161, 111, 77, 160, 111, 77, 162, 112, 78, 168, 116, 81,
    169, 117, 81, 163, 113, 78, 161, 112, 77, 169, 117, 81, 162, 112, 78, 167, 116, 80, 163, 113, 78, 167, 116, 80,
    170, 118, 81, 168, 116, 80, 171, 118, 82, 170, 118, 82, 167, 115, 80, 164, 114, 79, 163, 113, 78, 169, 117, 81,
    168, 117, 81, 170, 118, 81, 167, 116, 80, 167, 116, 80, 162, 112, 78, 162, 112, 78, 163, 113, 78, 162, 112, 78,
    164, 113, 78, 161, 112, 77, 165, 115, 79, 169, 117, 81, 164, 113, 79, 170, 118, 82, 167, 116, 80, 166, 115, 80,
    167, 116, 80, 167, 115, 80, 163, 113, 78, 171, 118, 82, 169, 117, 81, 162, 112, 78, 173, 120, 83, 171, 118, 82,
    170, 118, 82, 169, 117, 81, 172, 119, 83, 171, 119, 82, 170, 118, 82, 170, 117, 81, 170, 118, 81, 166, 115, 80,
    171, 119, 82, 166, 115, 79, 171, 119, 82, 172, 119, 82, 172, 119, 82, 164, 113, 78, 174, 120, 83, 160, 111, 77,
    159, 110, 76, 165, 114, 79, 170, 118, 81, 165, 115, 79, 171, 119, 82, 173, 120, 83, 170, 117, 81, 170, 118, 81,
    164, 114, 79, 167, 116, 80, 165, 114, 79, 165, 114, 79, 165, 114, 79, 168, 116, 80, 168, 116, 81, 167, 115, 80,
    168, 116, 80, 167, 116, 80, 166, 115, 80, 165, 114, 79, 171, 118, 82, 171, 118, 82, 178, 123, 85, 169, 117, 81,
    163, 113, 78, 166, 115, 79, 168, 116, 80, 166, 115, 80, 168, 117, 81, 164, 113, 78, 163, 113, 78, 166, 115, 80,
    166, 115, 80, 167, 115, 80, 167, 116, 80, 167, 116, 80, 168, 116, 80, 167, 116, 80, 167, 116, 80, 168, 117, 81,
    166, 115, 79, 168, 116, 81, 167, 116, 80, 168, 117, 81, 171, 118, 82, 171, 118, 82, 172, 119, 82, 168, 117, 81,
    170, 118, 82, 172, 119, 82, 165, 114, 79, 167, 115, 80, 170, 118, 81, 169, 117, 81, 169, 117, 81, 163, 113, 78,
    165, 114, 79, 172, 119, 82, 174, 120, 83, 163, 113, 78, 163, 113, 78, 175, 121, 84, 169, 117, 81, 170, 118, 82,
    171, 119, 82, 170, 118, 81, 165, 114, 79, 168, 116, 80, 165, 114, 79, 165, 114, 79, 166, 115, 80, 172, 119, 83,
    169, 117, 81, 170, 118, 81, 166, 115, 79, 166, 115, 79, 165, 114, 79, 164, 113, 78, 163, 113, 78, 164, 113, 78,
    164, 113, 78, 170, 118, 81, 162, 112, 78, 163, 113, 78, 167, 115, 80, 169, 117, 81, 169, 117, 81, 166, 115, 79,
    169, 117, 81, 165, 114, 79, 166, 115, 79, 169, 117, 81, 167, 116, 80, 170, 118, 82, 170, 118, 82, 167, 116, 80,
    169, 117, 81, 171, 118, 82, 167, 116, 80, 170, 118, 81, 168, 117, 81, 167, 116, 80, 163, 113, 78, 168, 116, 81,
    169, 117, 81, 168, 116, 81, 170, 117, 81, 171, 118, 82, 172, 119, 82, 168, 116, 80, 169, 117, 81, 169, 117, 81,
    164, 113, 78, 168, 117, 81, 168, 117, 81, 166, 115, 79, 164, 113, 78, 163, 113, 78, 169, 117, 81, 167, 116, 80,
    163, 113, 78, 166, 115, 79, 165, 114, 79, 164, 113, 79, 165, 114, 79, 163, 113, 78, 165, 114, 79, 165, 114, 79,
    165, 114, 79, 168, 117, 81, 169, 117, 81, 170, 118, 81, 169, 117, 81, 168, 117, 81, 168, 116, 81, 167, 115, 80,
    167, 116, 80, 170, 118, 81, 170, 118, 81, 171, 118, 82, 171, 118, 82, 170, 117, 81, 168, 117, 81, 164, 113, 79,
    166, 115, 79, 165, 114, 79, 165, 114, 79, 166, 115, 79, 166, 115, 79, 171, 119, 82, 171, 119, 82, 171, 119, 82,
    170, 118, 81, 170, 118, 82, 167, 116, 80, 167, 116, 80, 167, 116, 80, 167, 115, 80, 174, 120, 83, 173, 120, 83,
    173, 120, 83, 174, 121, 83, 172, 119, 82, 172, 119, 82, 165, 114, 79, 167, 116, 80, 166, 115, 80, 163, 113, 78,
    161, 111, 77, 168, 116, 80, 170, 118, 82, 171, 118, 82, 168, 117, 81, 166, 115, 80, 170, 118, 82, 171, 118, 82,
    167, 116, 80, 172, 119, 82, 168, 116, 80, 169, 117, 81, 168, 117, 81, 167, 116, 80, 166, 115, 80, 166, 115, 80,
    167, 116, 80, 165, 114, 79, 165, 114, 79, 164, 114, 79, 164, 113, 78, 166, 115, 79, 167, 116, 80, 169, 117, 81,
    163, 113, 78, 171, 118, 82, 165, 114, 79, 167, 116, 80, 165, 114, 79, 165, 114, 79, 166, 115, 79, 166, 115, 80,
    165, 114, 79, 170, 118, 82, 165, 114, 79, 166, 115, 80, 167, 116, 80, 165, 114, 79, 164, 114, 79, 167, 115, 80,
    168, 117, 81, 166, 115, 79, 166, 115, 80, 165, 115, 79, 168, 116, 80, 171, 119, 82, 167, 116, 80, 173, 119, 83,
    165, 114, 79, 172, 119, 82, 166, 115, 79, 167, 116, 80, 169, 117, 81, 168, 117, 81, 168, 117, 81, 171, 119, 82,
    165, 115, 79, 170, 118, 81, 173, 120, 83, 166, 115, 79, 164, 113, 78, 168, 117, 81, 169, 117, 81, 173, 120, 83,
    170, 118, 82, 165, 114, 79, 169, 117, 81, 170, 118, 82, 170, 118, 81, 164, 113, 78, 170, 118, 81, 169, 117, 81,
    167, 115, 80, 171, 118, 82, 173, 119, 83, 172, 119, 83, 168, 117, 81, 175, 121, 84, 174, 120, 83, 168, 117, 81,
    169, 117, 81, 169, 117, 81, 165, 114, 79, 171, 118, 82, 168, 117, 81, 162, 112, 78, 163, 113, 78, 163, 113, 78,
    168, 117, 81, 169, 117, 81, 171, 119, 82, 167, 116, 80, 165, 114, 79, 169, 117, 81, 166, 115, 79, 168, 117, 81,
    167, 116, 80, 176, 122, 84, 163, 113, 78, 172, 119, 83, 169, 117, 81, 172, 119, 83, 170, 118, 82, 169, 117, 81,
    168, 117, 81, 174, 120, 83, 171, 119, 82, 169, 117, 81, 167, 116, 80, 170, 118, 81, 170, 118, 82, 170, 118, 81,
    170, 118, 82, 171, 118, 82, 169, 117, 81, 168, 116, 81, 168, 116, 80, 165, 114, 79, 167, 116, 80, 173, 120, 83,
    170, 118, 82, 173, 119, 83, 175, 121, 84, 161, 111, 77, 168, 117, 81, 165, 114, 79, 174, 120, 83, 160, 111, 77,
    170, 117, 81, 165, 114, 79, 177, 122, 85, 166, 115, 80, 161, 112, 77, 160, 110, 76, 159, 110, 76, 162, 112, 77,
    160, 111, 77, 162, 112, 78, 168, 116, 81, 168, 116, 80, 162, 112, 78, 169, 117, 81, 162, 112, 78, 167, 116, 80,
    163, 113, 78, 167, 116, 80, 168, 116, 80, 170, 118, 81, 171, 118, 82, 170, 118, 82, 164, 114, 79, 166, 115, 80,
    163, 113, 78, 169, 117, 81, 168, 116, 81, 170, 118, 81, 167, 116, 80, 167, 116, 80, 162, 112, 78, 162, 112, 78,
    162, 112, 78, 164, 113, 78, 161, 112, 77, 160, 111, 77, 159, 110, 76, 162, 112, 78, 167, 115, 80, 168, 117, 81,
    164, 113, 78, 170, 118, 82, 167, 116, 80, 166, 115, 80, 167, 116, 80, 167, 115, 80, 164, 113, 79, 171, 118, 82,
    169, 117, 81, 162, 112, 78, 173, 120, 83, 170, 118, 82, 171, 119, 82, 169, 117, 81, 172, 119, 83, 171, 119, 82,
    170, 118, 82, 170, 117, 81, 170, 118, 81, 166, 115, 79, 171, 119, 82, 166, 115, 79, 171, 118, 82, 171, 119, 82,
    171, 119, 82, 164, 113, 78, 174, 120, 83, 159, 110, 76, 167, 116, 80, 170, 118, 81, 166, 115, 79, 170, 118, 81,
    170, 117, 81, 164, 114, 79, 167, 116, 80, 165, 114, 79, 165, 114, 79, 165, 114, 79, 168, 116, 80, 168, 116, 81,
    167, 115, 80, 168, 116, 80, 167, 116, 80, 165, 114, 79, 166, 115, 80, 171, 118, 82, 171, 118, 82, 171, 118, 82,
    169, 117, 81, 163, 113, 78, 171, 119, 82, 171, 119, 82, 169, 117, 81, 169, 117, 81, 169, 117, 81, 170, 118, 82,
    170, 118, 82, 169, 117, 81, 169, 117, 81, 170, 118, 82, 170, 118, 82, 169, 117, 81, 169, 117, 81, 170, 118, 82,
    170, 118, 82, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 175, 121, 84, 175, 121, 84, 170, 118, 82, 170, 118, 82, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 172, 119, 82, 172, 119, 82, 174, 120, 83, 174, 120, 83, 172, 119, 82, 172, 119, 82, 169, 117, 81,
    170, 118, 82, 170, 118, 82, 169, 117, 81, 170, 118, 81, 170, 118, 81, 169, 117, 81, 169, 117, 81, 171, 118, 82,
    171, 118, 82, 169, 117, 81, 169, 117, 81, 169, 117, 81, 173, 120, 83, 173, 120, 83, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 171, 119, 82, 171, 119, 82, 172, 119, 82, 172, 119, 82, 173, 120, 83, 173, 120, 83, 169, 117, 81,
    171, 118, 82, 171, 118, 82, 170, 118, 81, 170, 118, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    170, 118, 82, 170, 118, 82, 170, 117, 81, 170, 117, 81, 169, 117, 81, 170, 118, 81, 170, 118, 81, 169, 117, 81,
    169, 117, 81, 170, 118, 82, 170, 118, 82, 170, 118, 82, 170, 118, 82, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 175, 121, 84, 175, 121, 84, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 174, 120, 83, 174, 120, 83, 169, 117, 81, 172, 119, 82, 172, 119, 82, 169, 117, 81,
    170, 118, 82, 170, 118, 82, 169, 117, 81, 171, 118, 82, 171, 118, 82, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    172, 119, 83, 172, 119, 83, 169, 117, 81, 169, 117, 81, 169, 117, 81, 171, 118, 82, 171, 118, 82, 169, 117, 81,
    173, 120, 83, 173, 120, 83, 172, 119, 82, 172, 119, 82, 171, 118, 82, 171, 118, 82, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 162, 112, 78, 162, 112, 78, 174, 120, 83,
    174, 120, 83, 175, 121, 84, 170, 118, 82, 171, 119, 82, 177, 122, 85, 162, 112, 78, 175, 121, 84, 174, 120, 83,
    177, 123, 85, 164, 114, 79, 166, 115, 80, 170, 118, 81, 170, 117, 81, 163, 113, 78, 162, 112, 78, 167, 116, 80,
    164, 113, 79, 167, 115, 80, 168, 116, 80, 164, 113, 79, 164, 113, 78, 163, 113, 78, 176, 122, 84, 174, 120, 83,
    183, 127, 88, 160, 111, 77, 172, 119, 83, 173, 120, 83, 179, 124, 86, 178, 123, 85, 174, 121, 83, 179, 124, 86,
    179, 124, 86, 162, 112, 78, 176, 122, 84, 174, 120, 83, 162, 112, 78, 174, 120, 83, 175, 121, 84, 171, 119, 82,
    170, 118, 82, 176, 122, 84, 166, 115, 80, 170, 118, 81, 171, 118, 82, 163, 113, 78, 162, 112, 78, 164, 113, 79,
    167, 116, 80, 164, 113, 78, 163, 113, 78, 163, 113, 78, 176, 122, 84, 176, 122, 84, 174, 120, 83, 174, 120, 83,
    171, 118, 82, 174, 121, 83, 178, 123, 85, 179, 124, 86, 164, 114, 79, 169, 117, 81, 165, 114, 79, 166, 115, 79,
    174, 120, 83, 179, 124, 86, 176, 122, 84, 178, 123, 85, 173, 120, 83, 161, 112, 77, 167, 116, 80, 165, 114, 79,
    169, 117, 81, 166, 115, 80, 167, 116, 80, 168, 116, 80, 168, 117, 81, 166, 115, 79, 168, 116, 80, 168, 117, 81,
    170, 118, 81, 169, 117, 81, 166, 115, 80, 168, 116, 80, 167, 116, 80, 168, 116, 81, 165, 114, 79, 166, 115, 79,
    168, 116, 81, 169, 117, 81, 169, 117, 81, 172, 119, 82, 169, 117, 81, 172, 119, 82, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81,
    169, 117, 81, 169, 117, 81,
};
const unsigned char hero_f_c0_l0_flg[2122] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 8, 8, 8, 0, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 0, 0, 8, 0, 8,
    0, 8, 8, 8, 0, 8, 8, 0, 8, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 0, 8, 0, 8, 8, 0, 8, 8, 8, 8, 0, 8, 0, 8, 8, 8, 0, 0, 8, 0, 0, 0, 0, 8, 0, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 8, 8, 8, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 0, 0, 8, 0, 8, 8, 0, 8, 0, 8, 8, 8, 8, 0, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 0, 0, 8, 8, 0, 8, 8, 8, 8, 8, 0, 8, 0, 8, 8, 0, 8, 0, 8, 0, 0, 0, 8,
    0, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 8, 0, 0, 8, 8, 0, 8, 8, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 0, 8, 8, 0, 8, 8, 8, 8, 8, 0, 8, 8, 0, 8, 0, 0, 8, 8,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
};
const unsigned char hero_f_c0_l0_reg[2122] = {
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 4, 5, 5, 5, 5, 5, 5, 4, 5, 4, 4, 4, 4, 4,
    4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 3, 5, 5, 5, 3, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 4, 5, 4, 5, 5,
    5, 5, 5, 4, 5, 5, 5, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 4, 4, 5, 5, 5, 4,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 7, 7, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 6, 7, 6, 6, 6, 6, 7, 6, 7, 7, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 6, 6, 7, 7, 7, 7, 7, 6, 6, 6, 7, 7, 6, 6, 7, 6, 6, 7, 7, 7, 6, 6, 7, 6, 6, 7, 7, 6, 6, 6, 7,
    7, 7, 7, 6, 6, 6, 7, 7, 7, 7, 7, 6, 6, 7, 6, 5, 5, 5, 6, 6, 6, 5, 5, 5, 5, 5, 7, 7, 7, 7, 7, 7,
    7, 5, 5, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 0, 0, 0, 0, 7, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 7, 0, 7, 0,
    7, 0, 0, 0, 7, 0, 0, 7, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 7, 0, 7, 0, 0, 7, 0, 0, 0, 0, 7, 0, 7, 0, 0, 0, 7, 7, 0, 7, 7, 7, 7, 0, 7, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 5, 5, 6, 6, 5, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 4, 5, 5, 5,
    5, 5, 4, 5, 5, 4, 4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 4, 4, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 3, 5, 5, 5, 3, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 4, 5, 4, 5, 5, 5, 5, 5, 4, 5, 5, 5, 5, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 4, 4, 5, 5, 5, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 7, 7, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 6, 7, 6, 6, 6, 7, 6,
    7, 6, 7, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 6, 7, 6, 7, 7, 7, 7, 6, 6, 6, 7, 7, 6, 6, 7, 6, 6, 7, 7, 7, 6,
    6, 7, 6, 7, 6, 7, 6, 6, 7, 6, 7, 7, 7, 6, 6, 6, 7, 7, 7, 7, 7, 6, 7, 6, 5, 6, 5, 5, 6, 6, 5, 6,
    5, 5, 5, 5, 7, 7, 7, 7, 7, 7, 7, 5, 5, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 6, 6, 6, 6, 7, 7, 7, 7, 7,
    7, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 7, 7, 0, 7, 0, 0, 7, 0, 7, 0, 0, 0, 0, 7, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 7, 0, 0, 7, 0, 0, 0, 0, 0, 7, 0, 7, 0, 0, 7, 0, 7, 0, 7, 7, 7, 0,
    7, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 7, 5, 5, 6, 6, 6, 5, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 1, 2, 1, 1, 1, 1, 1, 3, 1, 3, 2, 2, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 1,
    1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 3, 1, 1, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 3, 3, 1, 1, 1, 1, 3, 3, 3, 1, 1, 1, 1, 1, 1, 3, 3, 1, 1, 3, 1, 3, 1, 1, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 3, 1, 1,
    1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1, 2, 2, 2, 2,
    2, 2, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 2, 2, 3, 3, 1, 1, 1, 1,
    3, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 4, 4, 3, 1, 1, 1, 3, 1, 2, 3, 3, 3, 1,
    1, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 4, 4, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 3,
    1, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1, 2, 1, 1, 1, 1, 1, 3, 1, 3, 2,
    2, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 3, 1, 1, 3,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 3, 1, 1, 1, 1, 3, 3, 3, 1, 1, 1, 1, 1, 1, 3, 3,
    1, 1, 3, 1, 3, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 3, 3, 3,
    3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 3, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 2, 2, 2, 1, 1, 2, 2, 2, 2, 2, 2, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1,
    1, 1, 2, 2, 3, 3, 1, 1, 1, 1, 3, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 4,
    4, 3, 1, 1, 1, 3, 1, 2, 3, 3, 3, 1, 1, 3, 1, 1, 1, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 1, 1, 1, 3, 1, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 5, 5, 5, 5, 5, 5, 5,
    5, 6, 6, 5, 5, 6, 6, 5, 6, 6, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 5,
    6, 6, 5, 5, 6, 6, 5, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 6, 6, 6, 7, 6, 7, 7, 6, 6, 7,
    6, 6, 7, 5, 5, 5, 6, 6, 6, 5, 5, 5, 5, 6, 7, 7, 0, 0, 7, 7, 0, 0, 7, 0, 0, 7, 7, 7, 5, 6, 7, 7,
    6, 7, 7, 5, 6, 5, 6, 6, 5, 5, 5, 6, 7, 0, 7, 0, 0, 7, 0, 0, 0, 0, 0, 7, 0, 0, 7, 0, 7, 7, 0, 0,
    5, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 5, 5, 5, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
const unsigned char hero_f_c0_l0_mod[2122] = {
    98, 87, 81, 93, 97, 87, 79, 80, 82, 87, 87, 84, 80, 79, 82, 79, 79, 79, 90, 84, 109, 86, 81, 93, 88, 91, 84, 88, 87, 92, 90, 86,
    86, 81, 81, 83, 84, 84, 75, 75, 79, 83, 93, 86, 77, 81, 81, 87, 94, 86, 80, 86, 79, 82, 82, 81, 80, 79, 83, 78, 75, 103, 79, 80,
    80, 87, 82, 86, 82, 85, 87, 86, 85, 81, 85, 86, 86, 86, 86, 84, 85, 86, 84, 85, 84, 85, 103, 109, 109, 109, 109, 86, 83, 84, 78, 83,
    83, 84, 84, 87, 81, 85, 84, 87, 86, 78, 82, 84, 84, 78, 77, 86, 86, 81, 90, 83, 84, 83, 109, 109, 79, 84, 86, 89, 85, 85, 83, 84,
    79, 85, 85, 102, 103, 103, 86, 86, 109, 109, 109, 109, 109, 109, 109, 109, 109, 109, 77, 76, 86, 109, 109, 109, 109, 109, 83, 84, 109, 109, 79, 85,
    103, 78, 88, 78, 78, 81, 88, 75, 90, 84, 89, 77, 90, 87, 87, 88, 87, 76, 75, 90, 88, 89, 85, 86, 85, 83, 84, 88, 89, 76, 89, 89,
    86, 78, 77, 84, 84, 86, 77, 79, 85, 78, 79, 79, 87, 87, 78, 86, 88, 79, 78, 81, 89, 88, 88, 87, 88, 79, 88, 88, 90, 79, 80, 79,
    89, 85, 78, 78, 78, 78, 78, 78, 78, 76, 80, 84, 83, 89, 89, 78, 80, 81, 87, 87, 87, 75, 84, 88, 88, 89, 88, 88, 87, 86, 91, 91,
    88, 88, 89, 82, 88, 91, 80, 79, 81, 83, 85, 84, 79, 80, 86, 85, 84, 79, 78, 82, 79, 79, 79, 79, 82, 83, 87, 89, 89, 90, 89, 90,
    87, 79, 79, 86, 78, 79, 88, 77, 89, 85, 84, 83, 80, 87, 78, 79, 83, 89, 83, 83, 82, 85, 90, 88, 86, 87, 88, 88, 77, 77, 77, 85,
    81, 78, 96, 92, 80, 77, 81, 85, 78, 78, 79, 79, 77, 77, 83, 79, 98, 76, 73, 76, 76, 83, 77, 74, 76, 77, 80, 87, 86, 87, 87, 87,
    86, 87, 88, 87, 87, 88, 87, 86, 87, 85, 87, 82, 76, 76, 97, 97, 79, 83, 92, 103, 67, 68, 81, 81, 84, 83, 85, 89, 88, 86, 83, 82,
    83, 76, 73, 72, 74, 87, 87, 83, 84, 83, 80, 80, 86, 89, 89, 88, 89, 84, 83, 90, 89, 89, 80, 81, 75, 77, 76, 77, 75, 77, 78, 78,
    82, 85, 82, 84, 86, 78, 79, 81, 78, 80, 80, 78, 79, 78, 81, 84, 90, 77, 77, 78, 76, 77, 77, 90, 88, 89, 78, 79, 78, 86, 81, 83,
    82, 74, 81, 83, 83, 81, 84, 80, 88, 77, 75, 75, 78, 92, 78, 103, 103, 79, 95, 79, 80, 80, 80, 77, 84, 83, 75, 77, 76, 82, 81, 77,
    76, 83, 83, 81, 75, 80, 75, 75, 75, 83, 73, 77, 79, 73, 73, 74, 83, 80, 77, 82, 83, 69, 66, 84, 109, 109, 83, 77, 84, 87, 77, 79,
    82, 83, 83, 77, 85, 85, 85, 77, 88, 88, 87, 100, 81, 93, 87, 102, 80, 79, 82, 87, 87, 84, 80, 80, 82, 79, 79, 79, 90, 109, 86, 81,
    88, 93, 91, 84, 85, 92, 87, 90, 86, 87, 81, 80, 84, 83, 83, 75, 75, 79, 83, 86, 93, 77, 81, 79, 94, 87, 80, 86, 86, 79, 82, 82,
    79, 81, 78, 83, 78, 75, 103, 79, 80, 80, 87, 82, 86, 85, 87, 85, 86, 81, 85, 86, 86, 86, 86, 84, 85, 86, 84, 85, 85, 85, 103, 109,
    109, 109, 109, 86, 83, 84, 78, 83, 83, 84, 84, 87, 81, 81, 85, 85, 87, 85, 78, 84, 82, 84, 77, 78, 86, 86, 81, 84, 91, 83, 83, 109,
    109, 79, 84, 84, 89, 86, 85, 85, 83, 84, 80, 85, 84, 97, 103, 103, 86, 86, 109, 109, 109, 109, 109, 109, 109, 109, 109, 109, 77, 76, 86, 109,
    109, 109, 109, 109, 84, 83, 109, 109, 85, 80, 103, 78, 88, 78, 78, 81, 88, 75, 89, 84, 89, 77, 90, 87, 87, 88, 87, 75, 76, 90, 89, 88,
    86, 85, 85, 84, 83, 88, 89, 75, 89, 89, 86, 77, 79, 84, 84, 86, 77, 79, 85, 78, 79, 79, 87, 87, 78, 86, 88, 80, 78, 81, 89, 88,
    88, 87, 88, 79, 88, 88, 90, 80, 79, 78, 89, 85, 78, 78, 78, 78, 78, 78, 77, 76, 80, 84, 82, 88, 89, 78, 80, 81, 87, 87, 87, 75,
    84, 88, 88, 88, 89, 88, 86, 87, 91, 91, 88, 88, 89, 82, 88, 91, 80, 79, 81, 85, 83, 84, 81, 79, 85, 86, 84, 79, 77, 82, 79, 79,
    79, 79, 82, 81, 87, 89, 89, 89, 90, 90, 87, 79, 78, 86, 79, 79, 88, 77, 89, 85, 83, 84, 80, 87, 79, 78, 83, 89, 83, 83, 82, 85,
    90, 88, 86, 86, 88, 88, 78, 77, 77, 85, 81, 78, 98, 81, 80, 94, 77, 76, 83, 78, 78, 82, 79, 76, 77, 83, 79, 77, 73, 74, 83, 75,
    77, 76, 80, 86, 87, 87, 87, 87, 87, 86, 88, 87, 87, 88, 87, 87, 86, 85, 78, 76, 76, 96, 96, 76, 79, 92, 103, 68, 81, 81, 84, 85,
    83, 89, 86, 83, 83, 82, 76, 73, 75, 74, 87, 87, 84, 82, 83, 81, 80, 86, 89, 88, 89, 89, 83, 84, 89, 90, 89, 81, 80, 75, 77, 78,
    76, 77, 77, 77, 76, 78, 78, 78, 81, 81, 85, 84, 78, 81, 79, 78, 80, 81, 78, 79, 77, 80, 85, 90, 77, 77, 78, 75, 77, 77, 90, 89,
    88, 77, 78, 79, 86, 80, 83, 83, 75, 81, 83, 82, 81, 84, 79, 80, 84, 77, 75, 76, 78, 80, 103, 103, 79, 96, 99, 79, 80, 80, 80, 77,
    84, 83, 75, 76, 76, 77, 81, 82, 76, 83, 83, 82, 68, 76, 79, 76, 75, 75, 80, 79, 77, 80, 76, 75, 73, 83, 78, 80, 84, 82, 68, 70,
    74, 83, 109, 109, 83, 77, 86, 84, 77, 79, 82, 81, 83, 77, 85, 85, 85, 77, 88, 88, 79, 83, 83, 80, 79, 78, 81, 81, 82, 82, 82, 82,
    82, 83, 82, 81, 83, 82, 83, 85, 85, 86, 85, 83, 86, 80, 82, 84, 83, 83, 80, 79, 86, 88, 78, 78, 89, 85, 84, 86, 84, 80, 83, 80,
    80, 81, 87, 84, 83, 81, 80, 81, 79, 79, 79, 78, 84, 78, 77, 82, 83, 83, 81, 84, 80, 80, 84, 82, 85, 85, 82, 84, 85, 82, 84, 83,
    82, 79, 84, 83, 84, 83, 86, 85, 83, 84, 83, 78, 83, 83, 81, 78, 78, 82, 83, 78, 81, 80, 79, 80, 78, 80, 80, 80, 83, 84, 84, 83,
    84, 83, 81, 82, 85, 84, 85, 85, 84, 83, 79, 81, 80, 80, 81, 81, 86, 86, 86, 85, 84, 82, 82, 82, 82, 87, 88, 88, 87, 86, 86, 80,
    82, 82, 79, 76, 82, 85, 85, 81, 83, 85, 85, 82, 86, 83, 84, 83, 82, 81, 81, 82, 80, 80, 79, 79, 82, 81, 84, 78, 85, 80, 82, 80,
    80, 80, 81, 80, 85, 80, 81, 82, 79, 80, 82, 83, 81, 81, 81, 83, 86, 82, 87, 80, 86, 81, 82, 84, 83, 83, 86, 80, 84, 88, 79, 81,
    83, 84, 88, 85, 80, 84, 85, 84, 79, 83, 84, 82, 86, 87, 87, 83, 88, 88, 83, 84, 84, 78, 80, 86, 87, 81, 77, 79, 79, 83, 84, 86,
    82, 80, 83, 83, 81, 82, 90, 78, 86, 84, 85, 87, 84, 83, 88, 85, 84, 82, 84, 84, 85, 85, 84, 85, 84, 83, 81, 82, 88, 87, 86, 88,
    83, 76, 82, 80, 88, 76, 84, 80, 91, 91, 76, 75, 76, 76, 78, 83, 85, 78, 76, 83, 77, 82, 78, 82, 85, 82, 85, 85, 82, 79, 78, 83,
    83, 84, 82, 82, 78, 77, 78, 77, 78, 76, 81, 84, 79, 85, 82, 81, 82, 82, 79, 85, 85, 78, 87, 85, 85, 84, 86, 86, 85, 84, 84, 81,
    86, 80, 85, 86, 86, 78, 88, 76, 75, 80, 85, 80, 93, 89, 84, 85, 80, 82, 80, 80, 80, 83, 83, 82, 82, 82, 81, 80, 85, 85, 94, 84,
    78, 81, 83, 81, 83, 79, 78, 81, 81, 82, 82, 82, 82, 82, 82, 83, 81, 83, 82, 83, 85, 85, 86, 83, 85, 86, 80, 82, 84, 83, 83, 79,
    80, 86, 88, 78, 78, 89, 84, 85, 86, 84, 80, 83, 80, 80, 81, 86, 83, 84, 81, 81, 80, 79, 79, 79, 78, 84, 77, 78, 82, 83, 83, 81,
    84, 80, 80, 84, 82, 85, 85, 82, 84, 85, 82, 84, 83, 82, 78, 83, 84, 83, 84, 85, 86, 83, 83, 84, 78, 83, 83, 81, 78, 78, 83, 82,
    78, 81, 80, 79, 80, 78, 80, 80, 80, 83, 83, 84, 84, 83, 83, 81, 82, 85, 84, 85, 85, 84, 83, 79, 81, 80, 80, 81, 81, 86, 86, 86,
    84, 85, 82, 82, 82, 82, 88, 87, 87, 88, 86, 86, 79, 82, 81, 78, 76, 83, 85, 85, 83, 81, 85, 85, 82, 86, 83, 84, 83, 82, 81, 81,
    82, 80, 80, 79, 79, 81, 82, 84, 78, 85, 80, 82, 80, 80, 80, 81, 80, 85, 80, 81, 82, 80, 79, 82, 83, 81, 81, 81, 82, 86, 82, 87,
    80, 86, 81, 82, 84, 83, 83, 86, 80, 84, 88, 80, 79, 83, 83, 88, 85, 80, 84, 85, 84, 79, 84, 84, 82, 85, 87, 87, 83, 88, 88, 83,
    84, 84, 80, 86, 83, 77, 79, 79, 83, 84, 86, 82, 80, 84, 80, 83, 82, 90, 78, 87, 84, 86, 85, 84, 83, 88, 86, 84, 82, 84, 85, 85,
    85, 85, 84, 83, 83, 80, 82, 88, 85, 87, 89, 76, 83, 80, 88, 76, 84, 80, 93, 93, 77, 75, 74, 77, 76, 78, 83, 84, 77, 83, 77, 82,
    78, 82, 82, 84, 85, 85, 79, 81, 78, 84, 83, 84, 82, 82, 77, 78, 77, 78, 76, 86, 75, 77, 82, 83, 79, 84, 82, 81, 82, 82, 79, 85,
    85, 78, 87, 85, 86, 84, 86, 86, 85, 84, 84, 81, 86, 80, 85, 86, 85, 78, 88, 75, 83, 85, 80, 85, 84, 80, 82, 80, 80, 80, 82, 83,
    82, 82, 82, 80, 81, 85, 85, 94, 84, 78, 87, 87, 88, 88, 88, 90, 90, 104, 88, 89, 89, 88, 89, 87, 87, 88, 84, 84, 90, 109, 109, 108,
    108, 109, 109, 108, 108, 107, 107, 108, 95, 105, 105, 109, 109, 109, 109, 109, 85, 85, 91, 88, 88, 101, 90, 89, 89, 89, 88, 88, 92, 92, 103, 103,
    90, 89, 89, 87, 87, 88, 88, 90, 89, 89, 86, 86, 85, 88, 88, 88, 89, 89, 90, 90, 88, 87, 87, 88, 89, 87, 87, 87, 87, 88, 83, 83,
    90, 108, 108, 108, 109, 109, 108, 105, 105, 105, 109, 109, 109, 109, 109, 109, 85, 85, 101, 88, 88, 89, 87, 87, 92, 92, 94, 103, 103, 89, 89, 90,
    88, 88, 87, 87, 90, 90, 90, 85, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 78, 78, 88, 88, 89, 85, 86, 90, 78, 89, 88,
    91, 79, 80, 85, 84, 79, 78, 82, 79, 82, 83, 79, 79, 78, 90, 88, 96, 73, 87, 87, 92, 89, 88, 89, 90, 77, 90, 88, 78, 88, 89, 86,
    85, 90, 81, 85, 86, 79, 77, 79, 82, 79, 78, 78, 90, 86, 88, 85, 82, 88, 89, 89, 76, 80, 77, 80, 85, 90, 90, 89, 88, 77, 79, 78,
    84, 81, 82, 82, 83, 81, 83, 83, 84, 84, 81, 82, 82, 83, 80, 81, 83, 84, 88, 87, 87, 87, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
};
const SkinMesh hero_f_p0_l0 = { 1064, 2122, hero_f_c0_l0_pos, hero_f_c0_l0_nrm, hero_f_c0_l0_wb, hero_f_c0_l0_ww, hero_f_c0_l0_tri, hero_f_c0_l0_col, hero_f_c0_l0_flg, hero_f_c0_l0_reg, hero_f_c0_l0_mod, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
#endif



