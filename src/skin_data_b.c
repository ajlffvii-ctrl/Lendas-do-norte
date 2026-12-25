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










SkinPart hero_m_parts[32] = { { { &hero_m_p0_l0, &hero_m_p0_l1 } }, { { &cabelo_malha[0][0][0], &cabelo_malha[0][0][1] } }, { { &barba_malha[1][0], &barba_malha[1][1] } }, { { &hero_m_e21_l1, &hero_m_e21_l1 } }, { { &hero_m_e21_l1, &hero_m_e21_l1 } }, { { &cabeca_cilios[0], &hero_m_e21_l1 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e3, &hero_m_e3 } }, { { &hero_m_e4, &hero_m_e4 } }, { { &hero_m_e5, &hero_m_e5 } }, { { &hero_m_e6, &hero_m_e6 } }, { { &hero_m_e7, &hero_m_e7 } }, { { &hero_m_e8, &hero_m_e8 } }, { { &hero_m_e9_l0, &hero_m_e9_l1 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e11, &hero_m_e11 } }, { { &hero_m_e12, &hero_m_e12 } }, { { &hero_m_e13, &hero_m_e13 } }, { { &hero_m_e14, &hero_m_e14 } }, { { &hero_m_e15, &hero_m_e15 } }, { { &hero_m_e16, &hero_m_e16 } }, { { &hero_m_e17, &hero_m_e17 } }, { { &hero_m_e18, &hero_m_e18 } }, { { &cabeca_malha[0][0], &cabeca_malha[0][1] } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &hero_m_e21_l0, &hero_m_e21_l1 } }, { { &cabeca_palpebras[0], &hero_m_e21_l1 } }, { { &cabeca_boca[0], &hero_m_e21_l1 } } };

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










const float hero_f_c0_l0_pos[3183] = {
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
    -0.18909f, 1.43800f, -0.09073f, -0.18884f, 0.79585f, 0.05149f, -0.18818f, 1.46660f, -0.04037f, -0.18770f, 0.68266f, -0.03422f,
    -0.18759f, 0.67395f, -0.00276f, -0.18640f, 1.46370f, -0.06145f, -0.18615f, 0.80544f, -0.05875f, -0.18187f, 0.68158f, -0.06253f,
    -0.18135f, 0.01542f, 0.04418f, -0.18104f, 0.35175f, -0.10388f, -0.18070f, 0.38378f, -0.07769f, -0.18012f, 0.01060f, 0.02595f,
    -0.17726f, 0.41680f, -0.09404f, -0.17627f, 1.37030f, -0.02944f, -0.17430f, 0.66613f, 0.02725f, -0.17377f, 0.35140f, -0.12996f,
    -0.17325f, 0.00721f, -0.01732f, -0.17323f, 0.38292f, -0.05461f, -0.17312f, 1.40570f, -0.00831f, -0.17300f, 1.00320f, 0.01236f,
    -0.17190f, 1.40920f, -0.10095f, -0.17134f, 0.30842f, -0.06160f, -0.17103f, 0.41629f, -0.12154f, -0.16967f, 0.59462f, -0.04416f,
    -0.16958f, 0.59647f, -0.06607f, -0.16786f, 0.68016f, -0.08674f, -0.16773f, 0.26354f, -0.08324f, -0.16714f, 1.46060f, -0.01834f,
    -0.16677f, 0.03592f, -0.00501f, -0.16636f, 0.26357f, -0.10203f, -0.16415f, -0.00186f, 0.07366f, -0.16407f, 0.59240f, -0.02028f,
    -0.16327f, 0.00127f, 0.04328f, -0.16300f, 0.34964f, -0.03942f, -0.16276f, 0.49523f, -0.05839f, -0.16234f, 0.88968f, -0.08651f,
    -0.16228f, 0.49805f, -0.07675f, -0.16161f, 1.00120f, 0.04161f, -0.16068f, 0.04120f, -0.05742f, -0.16057f, 0.00668f, -0.08800f,
    -0.16016f, 0.02450f, 0.05608f, -0.15981f, 0.06324f, -0.07806f, -0.15800f, 0.02845f, 0.03227f, -0.15742f, 0.04171f, -0.09118f,
    -0.15719f, -0.00729f, 0.02120f, -0.15638f, 1.35100f, -0.06850f, -0.15598f, 0.51957f, -0.03515f, -0.15589f, 0.55581f, -0.08304f,
    -0.15479f, 1.35490f, -0.04685f, -0.15463f, -0.00157f, -0.00268f, -0.15455f, 1.35850f, -0.08194f, -0.15416f, 0.06069f, -0.09197f,
    -0.15402f, 1.37770f, -0.09165f, -0.15395f, 0.58990f, -0.00065f, -0.15385f, 0.04831f, -0.00061f, -0.15385f, 0.34994f, -0.15096f,
    -0.15380f, 1.04660f, -0.02219f, -0.15353f, 1.41020f, -0.00628f, -0.15320f, 0.83813f, 0.07963f, -0.15312f, 0.07994f, -0.07848f,
    -0.15309f, -0.00126f, -0.07565f, -0.15305f, 1.39410f, -0.01314f, -0.15284f, 0.06671f, -0.05076f, -0.15245f, 1.42740f, -0.00690f,
    -0.15202f, 0.00745f, 0.08699f, -0.15101f, 0.41401f, -0.14438f, -0.15085f, 0.70269f, 0.05681f, -0.15041f, 0.46829f, -0.03231f,
    -0.15029f, 0.00023f, -0.10018f, -0.14833f, 1.33670f, -0.06170f, -0.14817f, 0.00194f, 0.09867f, -0.14796f, 0.21369f, -0.05677f,
    -0.14693f, 0.16357f, -0.07099f, -0.14647f, 0.34817f, -0.02894f, -0.14600f, 1.44020f, -0.09812f, -0.14561f, 0.51658f, -0.02144f,
    -0.14467f, 0.10336f, -0.06067f, -0.14464f, 0.67654f, -0.10141f, -0.14450f, 0.01899f, -0.12299f, -0.14348f, 0.62223f, 0.03073f,
    -0.14307f, 1.34380f, -0.07963f, -0.14263f, 0.16374f, -0.06091f, -0.14249f, 0.26208f, -0.13402f, -0.14204f, 1.34540f, -0.02821f,
    -0.14095f, 0.16345f, -0.10585f, -0.14082f, 0.59688f, -0.09451f, -0.13978f, 0.07480f, -0.10298f, -0.13947f, 0.50141f, -0.10907f,
    -0.13876f, 1.01130f, -0.09472f, -0.13874f, 1.29820f, -0.04711f, -0.13729f, 1.34200f, 0.07154f, -0.13717f, 0.03119f, 0.04199f,
    -0.13653f, 0.00870f, 0.10554f, -0.13600f, 1.33920f, 0.04928f, -0.13540f, 0.56305f, 0.00175f, -0.13536f, 1.36730f, -0.00329f,
    -0.13526f, 1.32400f, 0.05233f, -0.13510f, 1.38280f, 0.02653f, -0.13496f, 1.35350f, 0.05035f, -0.13437f, 1.32770f, 0.09826f,
    -0.13358f, 1.30480f, -0.01152f, -0.13348f, 0.87789f, -0.11114f, -0.13294f, 1.35520f, 0.06851f, -0.13287f, 1.30800f, 0.05906f,
    -0.13283f, 1.29830f, -0.07068f, -0.13275f, 0.08990f, -0.04486f, -0.13211f, 0.02686f, 0.07780f, -0.13124f, 0.00234f, -0.12539f,
    -0.13113f, 1.26500f, -0.03620f, -0.12956f, 1.36220f, 0.06698f, -0.12938f, 1.07120f, -0.04975f, -0.12914f, 1.26350f, 0.00178f,
    -0.12884f, 0.00140f, 0.10430f, -0.12863f, 1.06930f, 0.03450f, -0.12714f, 1.35910f, 0.00564f, -0.12703f, 0.34781f, -0.16087f,
    -0.12678f, 0.45754f, -0.02167f, -0.12598f, 0.01825f, -0.13141f, -0.12543f, 0.41121f, -0.15397f, -0.12507f, 0.05602f, -0.12334f,
    -0.12493f, 1.26710f, -0.06083f, -0.12378f, 0.26078f, -0.14118f, -0.12341f, 1.30630f, 0.01617f, -0.12341f, 1.36090f, 0.08379f,
    -0.12320f, 0.02848f, 0.08166f, -0.12320f, 1.42980f, 0.01439f, -0.12310f, 0.16230f, -0.12452f, -0.12300f, 0.21141f, -0.04736f,
    -0.12280f, 1.44800f, -0.01155f, -0.12199f, 1.36270f, -0.10748f, -0.12179f, 1.41520f, -0.10563f, -0.12151f, 1.28950f, 0.02956f,
    -0.12144f, 1.31010f, 0.03773f, -0.12118f, 1.32100f, -0.09889f, -0.12090f, 0.03090f, 0.05022f, -0.11985f, 1.03040f, 0.05658f,
    -0.11914f, 1.33020f, 0.12349f, -0.11910f, 1.30450f, -0.09216f, -0.11887f, 0.55469f, -0.10587f, -0.11815f, 1.37060f, 0.07597f,
    -0.11797f, 1.11760f, -0.01461f, -0.11770f, 0.71237f, -0.10962f, -0.11762f, 0.50090f, -0.11731f, -0.11672f, -0.00169f, 0.07873f,
    -0.11642f, 0.50961f, 0.00441f, -0.11538f, 0.74158f, 0.07285f, -0.11535f, 1.27040f, -0.07741f, -0.11491f, 1.23090f, 0.04848f,
    -0.11456f, -0.00817f, 0.03542f, -0.11300f, 1.11370f, 0.03422f, -0.11275f, 1.07330f, -0.07245f, -0.11211f, 0.83230f, 0.08559f,
    -0.11203f, 1.14010f, 0.01072f, -0.11131f, 1.06470f, 0.05094f, -0.11045f, 0.34519f, -0.02997f, -0.11014f, 1.24530f, -0.06794f,
    -0.10917f, 1.41600f, -0.10779f, -0.10912f, 1.46620f, -0.03478f, -0.10898f, 0.00645f, -0.04076f, -0.10894f, 1.40970f, 0.03726f,
    -0.10877f, 1.16190f, 0.03654f, -0.10869f, 1.36520f, 0.10145f, -0.10856f, 0.25901f, -0.04472f, -0.10855f, 0.05294f, -0.11817f,
    -0.10847f, 1.13810f, 0.03519f, -0.10808f, 0.08875f, -0.04083f, -0.10788f, 1.19130f, -0.01431f, -0.10765f, 0.86575f, -0.11525f,
    -0.10744f, 0.01845f, -0.12879f, -0.10710f, 0.16113f, -0.05242f, -0.10657f, 0.11984f, -0.05105f, -0.10584f, 0.21172f, -0.13121f,
    -0.10466f, 1.43820f, -0.10387f, -0.10465f, 0.00714f, 0.11436f, -0.10202f, 0.03349f, 0.05736f, -0.10186f, 1.47300f, -0.05911f,
    -0.10177f, 1.14320f, -0.03280f, -0.09987f, 0.00220f, -0.11623f, -0.09977f, 0.50860f, 0.00213f, -0.09931f, 0.34550f, -0.15988f,
    -0.09913f, 1.16810f, -0.03122f, -0.09864f, 0.58278f, 0.02547f, -0.09846f, -0.00018f, -0.09476f, -0.09793f, 1.05030f, -0.10572f,
    -0.09685f, 1.16170f, 0.05667f, -0.09685f, 0.43030f, -0.02864f, -0.09683f, 1.30670f, -0.10589f, -0.09670f, 1.45730f, -0.09284f,
    -0.09656f, 0.40762f, -0.15386f, -0.09593f, 1.27100f, -0.09164f, -0.09559f, 0.08269f, -0.04642f, -0.09558f, 1.29100f, -0.09953f,
    -0.09512f, 0.05726f, 0.00589f, -0.09500f, 0.47777f, -0.12410f, -0.09462f, 1.33490f, 0.13760f, -0.09426f, 0.02359f, 0.12522f,
    -0.09339f, 0.54406f, 0.00789f, -0.09332f, 0.52373f, -0.10798f, -0.09329f, 0.59344f, -0.10065f, -0.09325f, 0.55289f, -0.10122f,
    -0.09303f, 0.21053f, -0.12473f, -0.09274f, 0.66779f, -0.10847f, -0.09272f, 1.19340f, -0.05093f, -0.09207f, 1.24500f, -0.08259f,
    -0.09177f, 1.14410f, -0.04949f, -0.09058f, 0.02068f, -0.02252f, -0.08995f, -0.00140f, 0.08228f, -0.08963f, 1.21750f, 0.09364f,
    -0.08892f, 0.65356f, 0.04504f, -0.08860f, 0.09611f, -0.06551f, -0.08843f, 0.00653f, -0.09427f, -0.08839f, -0.00051f, 0.11990f,
    -0.08817f, 0.16024f, -0.06744f, -0.08813f, 1.37050f, 0.10984f, -0.08570f, 0.01942f, -0.00036f, -0.08496f, 0.04244f, 0.02765f,
    -0.08492f, 1.01030f, 0.06356f, -0.08378f, 0.08813f, -0.09477f, -0.08372f, 0.15939f, -0.09781f, -0.08354f, 1.09470f, -0.07736f,
    -0.08342f, 0.82668f, -0.11094f, -0.08306f, 0.02181f, -0.09519f, -0.08292f, 0.20944f, -0.11182f, -0.08203f, 1.10880f, 0.06478f,
    -0.08191f, 0.25721f, -0.06150f, -0.08142f, 0.42856f, -0.03500f, -0.08137f, 0.05261f, -0.06427f, -0.08033f, 0.04142f, -0.00018f,
    -0.07780f, 0.58138f, 0.02265f, -0.07723f, 1.48790f, -0.06552f, -0.07637f, 1.23190f, 0.10610f, -0.07634f, 0.02834f, 0.09215f,
    -0.07609f, 0.00016f, 0.10923f, -0.07554f, 1.14370f, -0.05940f, -0.07532f, 1.16840f, -0.05854f, -0.07501f, 0.34337f, -0.14820f,
    -0.07463f, 0.78219f, 0.07386f, -0.07461f, 0.06601f, -0.08303f, -0.07278f, 0.01956f, 0.12226f, -0.07227f, 1.48540f, -0.07878f,
    -0.07182f, -0.00043f, 0.05609f, -0.07170f, 1.30820f, -0.10841f, -0.07162f, 0.40479f, -0.14144f, -0.07142f, 0.59135f, -0.09463f,
    -0.07089f, 1.39450f, 0.07263f, -0.07059f, 1.00840f, 0.06768f, -0.07049f, 1.29060f, -0.10275f, -0.07025f, 0.86696f, 0.07698f,
    -0.07000f, 1.26890f, -0.09557f, -0.06942f, 0.29947f, -0.06816f, -0.06916f, 0.66350f, -0.10141f, -0.06910f, 0.61250f, 0.02547f,
    -0.06897f, 1.05040f, -0.11319f, -0.06842f, 1.49580f, -0.06159f, -0.06841f, 0.40407f, -0.05456f, -0.06821f, 1.48870f, -0.04852f,
    -0.06781f, 1.24360f, -0.08714f, -0.06723f, 0.01192f, 0.05569f, -0.06698f, 0.54705f, -0.00051f, -0.06616f, 1.37050f, 0.11132f,
    -0.06522f, 0.51777f, -0.08374f, -0.06472f, 1.49570f, -0.07375f, -0.06423f, 1.33970f, 0.13547f, -0.06308f, 1.29260f, 0.13167f,
    -0.06264f, 0.54978f, -0.08033f, -0.06252f, 1.41180f, 0.05269f, -0.06217f, 1.48300f, -0.03752f, -0.06192f, 1.48630f, -0.09130f,
    -0.06141f, 1.19920f, 0.09753f, -0.06114f, 0.34202f, -0.12713f, -0.06113f, 0.50996f, -0.03115f, -0.05988f, 0.40361f, -0.11815f,
    -0.05981f, 0.34148f, -0.08300f, -0.05878f, 0.42546f, -0.08733f, -0.05806f, 0.58142f, 0.00549f, -0.05800f, 1.46150f, 0.00954f,
    -0.05754f, 0.34150f, -0.10398f, -0.05709f, 1.49810f, -0.08482f, -0.05578f, 0.46507f, -0.05570f, -0.05319f, 1.49160f, -0.03678f,
    -0.05303f, 0.51150f, -0.04715f, -0.05264f, 1.47490f, -0.01718f, -0.05209f, 1.48080f, -0.02597f, -0.05167f, 1.08320f, 0.08463f,
    -0.05151f, 0.54585f, -0.02354f, -0.05076f, 1.52780f, -0.06159f, -0.05075f, 1.23060f, 0.10728f, -0.04910f, 0.73455f, 0.04698f,
    -0.04857f, 1.48770f, -0.09933f, -0.04809f, 1.47960f, -0.01837f, -0.04803f, 0.61846f, -0.06244f, -0.04748f, 1.57060f, -0.00823f,
    -0.04743f, 1.34830f, -0.12338f, -0.04722f, 1.30910f, -0.10847f, -0.04681f, 1.48960f, -0.02600f, -0.04615f, 0.85683f, -0.10092f,
    -0.04588f, 1.39220f, -0.13065f, -0.04492f, 1.51540f, -0.03580f, -0.04491f, 1.50040f, -0.09404f, -0.04463f, 0.61596f, -0.04091f,
    -0.04426f, 1.35710f, 0.11531f, -0.04416f, 0.78047f, 0.05318f, -0.04395f, 1.48910f, -0.01860f, -0.04193f, 1.43620f, -0.12273f,
    -0.04166f, 1.34140f, 0.12336f, -0.04163f, 1.47890f, -0.01197f, -0.04135f, 0.85377f, 0.05715f, -0.04121f, 0.77779f, -0.08989f,
    -0.04078f, 0.65000f, -0.02136f, -0.03926f, 1.48800f, -0.01212f, -0.03906f, 1.16880f, -0.06693f, -0.03880f, 0.68674f, 0.00822f,
    -0.03745f, 1.14260f, -0.06648f, -0.03614f, 1.11560f, -0.07224f, -0.03471f, 1.60160f, -0.07578f, -0.03467f, 1.05900f, 0.08841f,
    -0.03266f, 1.47870f, -0.00685f, -0.03215f, 1.48740f, -0.10271f, -0.03138f, 1.10760f, 0.08775f, -0.02968f, 1.50020f, -0.09809f,
    -0.02917f, 1.18710f, 0.10598f, -0.02860f, 0.85297f, -0.07618f, -0.02503f, 1.48590f, -0.00217f, -0.02415f, 0.77339f, 0.02204f,
    -0.02388f, 1.30970f, -0.10560f, -0.02375f, 1.29040f, -0.09563f, -0.02365f, 0.77265f, -0.06856f, -0.02353f, 1.34930f, -0.12295f,
    -0.02322f, 1.26930f, -0.08697f, -0.02279f, 0.72776f, -0.01358f, -0.02265f, 1.32730f, 0.11534f, -0.02237f, 1.24630f, -0.07965f,
    -0.02166f, 0.72991f, -0.04040f, -0.02114f, 1.59360f, -0.08328f, -0.02097f, 1.34290f, 0.11040f, -0.02077f, 1.39220f, 0.07350f,
    -0.02065f, 0.84284f, 0.02734f, -0.02005f, 1.28660f, 0.11380f, -0.01965f, 1.06550f, -0.09555f, -0.01941f, 1.43680f, -0.12398f,
    -0.01928f, 1.02070f, -0.12509f, -0.01732f, 1.30890f, 0.11132f, -0.01683f, 1.53250f, 0.00808f, -0.01623f, 1.01840f, 0.08568f,
    -0.01503f, 1.47640f, 0.00061f, -0.01483f, 1.48320f, 0.00011f, -0.01458f, 1.48700f, -0.10242f, -0.01430f, 1.24460f, 0.10767f,
    -0.01351f, 1.45530f, 0.01994f, -0.01325f, 1.49920f, -0.09765f, -0.01124f, 0.83166f, -0.04398f, -0.01087f, 0.84022f, -0.00587f,
    -0.01036f, 1.32560f, 0.10711f, 0.00000f, 1.05010f, -0.10481f, 0.00000f, 1.08630f, -0.07915f, 0.00000f, 1.10820f, 0.07674f,
    0.00000f, 1.11390f, -0.06603f, 0.00000f, 1.17110f, -0.06248f, 0.00000f, 1.19040f, 0.10432f, 0.00000f, 1.24780f, -0.07181f,
    0.00000f, 1.27060f, -0.07953f, 0.00000f, 1.29170f, -0.08963f, 0.00000f, 1.31040f, 0.11068f, 0.00000f, 1.33030f, -0.11121f,
    0.00000f, 1.41410f, -0.12534f, 0.00000f, 1.47300f, -0.00206f, 0.00000f, 1.48680f, -0.09913f, 0.00714f, 1.30920f, 0.11093f,
    0.01006f, 1.37680f, 0.08497f, 0.01036f, 1.32560f, 0.10711f, 0.01087f, 0.84022f, -0.00587f, 0.01124f, 0.83166f, -0.04398f,
    0.01325f, 1.49920f, -0.09765f, 0.01351f, 1.45530f, 0.01994f, 0.01430f, 1.24460f, 0.10767f, 0.01458f, 1.48700f, -0.10242f,
    0.01483f, 1.48320f, 0.00011f, 0.01503f, 1.47640f, 0.00061f, 0.01732f, 1.30890f, 0.11132f, 0.01928f, 1.02070f, -0.12509f,
    0.01941f, 1.43680f, -0.12398f, 0.01965f, 1.06550f, -0.09555f, 0.02005f, 1.28660f, 0.11380f, 0.02065f, 0.84284f, 0.02734f,
    0.02097f, 1.34290f, 0.11040f, 0.02166f, 0.72991f, -0.04040f, 0.02237f, 1.24630f, -0.07965f, 0.02265f, 1.32730f, 0.11534f,
    0.02271f, 1.60570f, -0.08359f, 0.02279f, 0.72776f, -0.01358f, 0.02322f, 1.26930f, -0.08697f, 0.02353f, 1.34930f, -0.12295f,
    0.02363f, 1.53390f, 0.00459f, 0.02365f, 0.77265f, -0.06856f, 0.02375f, 1.29040f, -0.09563f, 0.02388f, 1.30970f, -0.10560f,
    0.02415f, 0.77339f, 0.02204f, 0.02503f, 1.48590f, -0.00217f, 0.02860f, 0.85297f, -0.07618f, 0.02917f, 1.18710f, 0.10598f,
    0.02968f, 1.50020f, -0.09809f, 0.03138f, 1.10760f, 0.08775f, 0.03215f, 1.48740f, -0.10271f, 0.03266f, 1.47870f, -0.00685f,
    0.03467f, 1.05900f, 0.08841f, 0.03471f, 1.60160f, -0.07578f, 0.03614f, 1.11560f, -0.07224f, 0.03745f, 1.14260f, -0.06648f,
    0.03880f, 0.68674f, 0.00822f, 0.03906f, 1.16880f, -0.06693f, 0.03926f, 1.48800f, -0.01212f, 0.04078f, 0.65000f, -0.02136f,
    0.04121f, 0.77779f, -0.08989f, 0.04135f, 0.85377f, 0.05715f, 0.04163f, 1.47890f, -0.01197f, 0.04166f, 1.34140f, 0.12336f,
    0.04193f, 1.43620f, -0.12273f, 0.04389f, 1.39940f, 0.06864f, 0.04395f, 1.48910f, -0.01860f, 0.04416f, 0.78047f, 0.05318f,
    0.04426f, 1.35710f, 0.11531f, 0.04463f, 0.61596f, -0.04091f, 0.04491f, 1.50040f, -0.09404f, 0.04492f, 1.51540f, -0.03580f,
    0.04588f, 1.39220f, -0.13065f, 0.04615f, 0.85683f, -0.10092f, 0.04681f, 1.48960f, -0.02600f, 0.04722f, 1.30910f, -0.10847f,
    0.04743f, 1.34830f, -0.12338f, 0.04748f, 1.57060f, -0.00823f, 0.04803f, 0.61846f, -0.06244f, 0.04809f, 1.47960f, -0.01837f,
    0.04857f, 1.48770f, -0.09933f, 0.04910f, 0.73455f, 0.04698f, 0.05075f, 1.23060f, 0.10728f, 0.05076f, 1.52780f, -0.06159f,
    0.05078f, 1.27930f, 0.11609f, 0.05151f, 0.54585f, -0.02354f, 0.05167f, 1.08320f, 0.08463f, 0.05209f, 1.48080f, -0.02597f,
    0.05264f, 1.47490f, -0.01718f, 0.05303f, 0.51150f, -0.04715f, 0.05319f, 1.49160f, -0.03678f, 0.05578f, 0.46507f, -0.05570f,
    0.05709f, 1.49810f, -0.08482f, 0.05754f, 0.34150f, -0.10398f, 0.05800f, 1.46150f, 0.00954f, 0.05806f, 0.58142f, 0.00549f,
    0.05878f, 0.42546f, -0.08733f, 0.05981f, 0.34148f, -0.08300f, 0.05988f, 0.40361f, -0.11815f, 0.06113f, 0.50996f, -0.03115f,
    0.06114f, 0.34202f, -0.12713f, 0.06141f, 1.19920f, 0.09753f, 0.06192f, 1.48630f, -0.09130f, 0.06217f, 1.48300f, -0.03752f,
    0.06252f, 1.41180f, 0.05269f, 0.06264f, 0.54978f, -0.08033f, 0.06308f, 1.29260f, 0.13168f, 0.06423f, 1.33970f, 0.13547f,
    0.06444f, 1.32090f, 0.13899f, 0.06472f, 1.49570f, -0.07375f, 0.06522f, 0.51777f, -0.08374f, 0.06616f, 1.37050f, 0.11132f,
    0.06698f, 0.54705f, -0.00051f, 0.06723f, 0.01192f, 0.05569f, 0.06781f, 1.24360f, -0.08714f, 0.06821f, 1.48870f, -0.04852f,
    0.06841f, 0.40407f, -0.05456f, 0.06842f, 1.49580f, -0.06159f, 0.06897f, 1.05040f, -0.11319f, 0.06910f, 0.61250f, 0.02547f,
    0.06916f, 0.66350f, -0.10141f, 0.06942f, 0.29947f, -0.06816f, 0.07000f, 1.26890f, -0.09557f, 0.07025f, 0.86696f, 0.07698f,
    0.07049f, 1.29060f, -0.10275f, 0.07059f, 1.00840f, 0.06768f, 0.07142f, 0.59135f, -0.09463f, 0.07162f, 0.40479f, -0.14144f,
    0.07170f, 1.30820f, -0.10841f, 0.07182f, -0.00043f, 0.05609f, 0.07227f, 1.48540f, -0.07878f, 0.07278f, 0.01956f, 0.12226f,
    0.07461f, 0.06601f, -0.08303f, 0.07463f, 0.78219f, 0.07386f, 0.07501f, 0.34337f, -0.14820f, 0.07532f, 1.16840f, -0.05854f,
    0.07554f, 1.14370f, -0.05940f, 0.07609f, 0.00016f, 0.10923f, 0.07634f, 0.02834f, 0.09215f, 0.07637f, 1.23190f, 0.10610f,
    0.07723f, 1.48790f, -0.06552f, 0.07780f, 0.58138f, 0.02265f, 0.08033f, 0.04142f, -0.00018f, 0.08137f, 0.05261f, -0.06427f,
    0.08142f, 0.42856f, -0.03500f, 0.08191f, 0.25721f, -0.06150f, 0.08203f, 1.10880f, 0.06478f, 0.08292f, 0.20944f, -0.11182f,
    0.08306f, 0.02181f, -0.09519f, 0.08323f, 0.00325f, 0.02672f, 0.08342f, 0.82668f, -0.11094f, 0.08354f, 1.09470f, -0.07736f,
    0.08372f, 0.15939f, -0.09781f, 0.08378f, 0.08813f, -0.09477f, 0.08492f, 1.01030f, 0.06356f, 0.08496f, 0.04244f, 0.02765f,
    0.08570f, 0.01942f, -0.00036f, 0.08813f, 1.37050f, 0.10984f, 0.08817f, 0.16024f, -0.06744f, 0.08839f, -0.00051f, 0.11990f,
    0.08843f, 0.00653f, -0.09427f, 0.08860f, 0.09611f, -0.06551f, 0.08892f, 0.65356f, 0.04504f, 0.08963f, 1.21750f, 0.09364f,
    0.09058f, 0.02068f, -0.02252f, 0.09177f, 1.14410f, -0.04949f, 0.09207f, 1.24500f, -0.08259f, 0.09272f, 1.19340f, -0.05093f,
    0.09274f, 0.66779f, -0.10847f, 0.09303f, 0.21053f, -0.12473f, 0.09325f, 0.55289f, -0.10122f, 0.09329f, 0.59344f, -0.10065f,
    0.09332f, 0.52373f, -0.10798f, 0.09339f, 0.54406f, 0.00789f, 0.09426f, 0.02359f, 0.12522f, 0.09462f, 1.33490f, 0.13760f,
    0.09500f, 0.47777f, -0.12410f, 0.09512f, 0.05726f, 0.00589f, 0.09558f, 1.29100f, -0.09953f, 0.09559f, 0.08269f, -0.04642f,
    0.09578f, -0.00670f, 0.05539f, 0.09593f, 1.27100f, -0.09163f, 0.09656f, 0.40762f, -0.15386f, 0.09670f, 1.45730f, -0.09284f,
    0.09683f, 1.30670f, -0.10589f, 0.09685f, 0.43030f, -0.02864f, 0.09685f, 1.16170f, 0.05667f, 0.09793f, 1.05030f, -0.10572f,
    0.09846f, -0.00018f, -0.09476f, 0.09864f, 0.58278f, 0.02547f, 0.09913f, 1.16810f, -0.03122f, 0.09931f, 0.34550f, -0.15988f,
    0.09977f, 0.50860f, 0.00213f, 0.09987f, 0.00220f, -0.11623f, 0.10177f, 1.14320f, -0.03280f, 0.10186f, 1.47300f, -0.05911f,
    0.10202f, 0.03349f, 0.05736f, 0.10465f, 0.00714f, 0.11436f, 0.10466f, 1.43820f, -0.10387f, 0.10584f, 0.21172f, -0.13121f,
    0.10657f, 0.11984f, -0.05105f, 0.10710f, 0.16113f, -0.05242f, 0.10744f, 0.01845f, -0.12879f, 0.10765f, 0.86575f, -0.11525f,
    0.10788f, 1.19130f, -0.01431f, 0.10808f, 0.08875f, -0.04083f, 0.10847f, 1.13810f, 0.03519f, 0.10855f, 0.05294f, -0.11817f,
    0.10856f, 0.25901f, -0.04472f, 0.10869f, 1.36520f, 0.10145f, 0.10877f, 1.16190f, 0.03654f, 0.10894f, 1.40970f, 0.03726f,
    0.10898f, 0.00645f, -0.04076f, 0.10912f, 1.46620f, -0.03478f, 0.10917f, 1.41600f, -0.10779f, 0.10968f, 0.02732f, 0.08860f,
    0.11014f, 1.24530f, -0.06794f, 0.11045f, 0.34519f, -0.02997f, 0.11131f, 1.06470f, 0.05094f, 0.11211f, 0.83230f, 0.08559f,
    0.11275f, 1.07330f, -0.07245f, 0.11300f, 1.11370f, 0.03422f, 0.11491f, 1.23090f, 0.04848f, 0.11535f, 1.27040f, -0.07741f,
    0.11538f, 0.74158f, 0.07285f, 0.11642f, 0.50961f, 0.00441f, 0.11672f, -0.00169f, 0.07873f, 0.11762f, 0.50090f, -0.11731f,
    0.11770f, 0.71237f, -0.10962f, 0.11797f, 1.11760f, -0.01461f, 0.11815f, 1.37060f, 0.07597f, 0.11887f, 0.55469f, -0.10587f,
    0.11910f, 1.30450f, -0.09216f, 0.11914f, 1.33020f, 0.12349f, 0.11946f, -0.00391f, 0.10895f, 0.11985f, 1.03040f, 0.05658f,
    0.12010f, 1.11660f, 0.00990f, 0.12090f, 0.03090f, 0.05022f, 0.12118f, 1.32100f, -0.09889f, 0.12144f, 1.31010f, 0.03773f,
    0.12151f, 1.28950f, 0.02956f, 0.12179f, 1.41520f, -0.10563f, 0.12199f, 1.36270f, -0.10748f, 0.12280f, 1.44800f, -0.01155f,
    0.12300f, 0.21141f, -0.04736f, 0.12310f, 0.16230f, -0.12452f, 0.12320f, 0.02848f, 0.08166f, 0.12320f, 1.42980f, 0.01439f,
    0.12341f, 1.30630f, 0.01617f, 0.12341f, 1.36090f, 0.08379f, 0.12378f, 0.26078f, -0.14118f, 0.12493f, 1.26710f, -0.06083f,
    0.12507f, 0.05602f, -0.12334f, 0.12543f, 0.41121f, -0.15397f, 0.12544f, 0.00981f, 0.11497f, 0.12598f, 0.01825f, -0.13141f,
    0.12678f, 0.45754f, -0.02167f, 0.12703f, 0.34781f, -0.16087f, 0.12714f, 1.35910f, 0.00564f, 0.12863f, 1.06930f, 0.03450f,
    0.12914f, 1.26350f, 0.00178f, 0.12938f, 1.07120f, -0.04975f, 0.12956f, 1.36220f, 0.06698f, 0.13113f, 1.26500f, -0.03620f,
    0.13124f, 0.00234f, -0.12539f, 0.13275f, 0.08990f, -0.04486f, 0.13283f, 1.29830f, -0.07068f, 0.13287f, 1.30800f, 0.05906f,
    0.13294f, 1.35520f, 0.06851f, 0.13348f, 0.87789f, -0.11114f, 0.13358f, 1.30480f, -0.01152f, 0.13437f, 1.32770f, 0.09826f,
    0.13496f, 1.35350f, 0.05035f, 0.13510f, 1.38280f, 0.02653f, 0.13526f, 1.32400f, 0.05233f, 0.13536f, 1.36730f, -0.00329f,
    0.13540f, 0.56305f, 0.00175f, 0.13600f, 1.33920f, 0.04928f, 0.13717f, 0.03119f, 0.04199f, 0.13729f, 1.34200f, 0.07154f,
    0.13874f, 1.29820f, -0.04711f, 0.13876f, 1.01130f, -0.09472f, 0.13947f, 0.50141f, -0.10907f, 0.13978f, 0.07480f, -0.10298f,
    0.14082f, 0.59688f, -0.09451f, 0.14095f, 0.16345f, -0.10585f, 0.14204f, 1.34540f, -0.02821f, 0.14212f, 1.07170f, -0.02109f,
    0.14249f, 0.26208f, -0.13402f, 0.14263f, 0.16374f, -0.06091f, 0.14307f, 1.34380f, -0.07963f, 0.14348f, 0.62223f, 0.03073f,
    0.14450f, 0.01899f, -0.12299f, 0.14464f, 0.67654f, -0.10141f, 0.14467f, 0.10336f, -0.06067f, 0.14474f, 0.02278f, 0.07915f,
    0.14561f, 0.51658f, -0.02144f, 0.14600f, 1.44020f, -0.09812f, 0.14644f, 0.99260f, -0.09861f, 0.14647f, 0.34817f, -0.02894f,
    0.14693f, 0.16357f, -0.07099f, 0.14796f, 0.21369f, -0.05677f, 0.14817f, 0.00194f, 0.09867f, 0.14833f, 1.33670f, -0.06170f,
    0.15029f, 0.00023f, -0.10018f, 0.15041f, 0.46829f, -0.03231f, 0.15085f, 0.70269f, 0.05681f, 0.15101f, 0.41401f, -0.14438f,
    0.15202f, 0.00745f, 0.08699f, 0.15245f, 1.42740f, -0.00690f, 0.15284f, 0.06671f, -0.05076f, 0.15305f, 1.39420f, -0.01314f,
    0.15309f, -0.00126f, -0.07565f, 0.15312f, 0.07994f, -0.07848f, 0.15320f, 0.83813f, 0.07963f, 0.15353f, 1.41020f, -0.00628f,
    0.15385f, 0.04831f, -0.00061f, 0.15385f, 0.34994f, -0.15096f, 0.15395f, 0.58990f, -0.00065f, 0.15402f, 1.37770f, -0.09165f,
    0.15416f, 0.06069f, -0.09197f, 0.15455f, 1.35850f, -0.08194f, 0.15463f, -0.00157f, -0.00268f, 0.15479f, 1.35490f, -0.04685f,
    0.15589f, 0.55581f, -0.08304f, 0.15598f, 0.51957f, -0.03515f, 0.15638f, 1.35100f, -0.06850f, 0.15719f, -0.00729f, 0.02120f,
    0.15742f, 0.04171f, -0.09118f, 0.15800f, 0.02845f, 0.03227f, 0.15981f, 0.06324f, -0.07806f, 0.16016f, 0.02450f, 0.05608f,
    0.16057f, 0.00668f, -0.08800f, 0.16068f, 0.04120f, -0.05742f, 0.16161f, 1.00120f, 0.04161f, 0.16228f, 0.49805f, -0.07675f,
    0.16234f, 0.88968f, -0.08651f, 0.16276f, 0.49523f, -0.05839f, 0.16300f, 0.34964f, -0.03942f, 0.16327f, 0.00127f, 0.04328f,
    0.16407f, 0.59240f, -0.02028f, 0.16415f, -0.00186f, 0.07366f, 0.16636f, 0.26357f, -0.10203f, 0.16677f, 0.03592f, -0.00501f,
    0.16714f, 1.46060f, -0.01834f, 0.16773f, 0.26354f, -0.08324f, 0.16786f, 0.68016f, -0.08674f, 0.16958f, 0.59647f, -0.06607f,
    0.16967f, 0.59462f, -0.04416f, 0.17067f, 0.99926f, -0.02526f, 0.17103f, 0.41629f, -0.12154f, 0.17134f, 0.30842f, -0.06160f,
    0.17190f, 1.40920f, -0.10095f, 0.17300f, 1.00320f, 0.01236f, 0.17312f, 1.40570f, -0.00831f, 0.17323f, 0.38292f, -0.05461f,
    0.17325f, 0.00721f, -0.01732f, 0.17377f, 0.35140f, -0.12996f, 0.17430f, 0.66613f, 0.02725f, 0.17627f, 1.37030f, -0.02944f,
    0.17726f, 0.41680f, -0.09404f, 0.18012f, 0.01060f, 0.02595f, 0.18070f, 0.38378f, -0.07769f, 0.18104f, 0.35175f, -0.10388f,
    0.18135f, 0.01542f, 0.04418f, 0.18187f, 0.68158f, -0.06253f, 0.18615f, 0.80544f, -0.05875f, 0.18641f, 1.46370f, -0.06145f,
    0.18759f, 0.67395f, -0.00276f, 0.18770f, 0.68266f, -0.03422f, 0.18818f, 1.46660f, -0.04037f, 0.18884f, 0.79585f, 0.05149f,
    0.18909f, 1.43800f, -0.09073f, 0.18913f, 1.35930f, -0.06941f, 0.19594f, 0.71474f, 0.00416f, 0.20081f, 0.80751f, -0.02700f,
    0.20542f, 0.84653f, 0.01494f, 0.21457f, 1.42730f, -0.00925f, 0.22041f, 1.38210f, -0.01362f, 0.22127f, 1.37000f, -0.03093f,
    0.22219f, 1.36570f, -0.08637f, 0.22694f, 1.44930f, -0.04265f, 0.22862f, 1.44300f, -0.07468f, 0.23185f, 1.44230f, -0.02407f,
    0.23407f, 1.42380f, -0.09913f, 0.24371f, 1.36200f, -0.06935f, 0.25853f, 1.42460f, -0.00922f, 0.26305f, 1.38020f, -0.09537f,
    0.27291f, 1.43560f, -0.08721f, 0.27931f, 1.43950f, -0.02389f, 0.28865f, 1.37010f, -0.05135f, 0.28933f, 1.37310f, -0.08126f,
    0.31353f, 1.38640f, -0.08485f, 0.31445f, 1.40140f, -0.00835f, 0.31475f, 1.38260f, -0.01634f, 0.31804f, 1.37520f, -0.06449f,
    0.33230f, 1.44890f, -0.05330f, 0.36433f, 1.44150f, -0.02122f, 0.36756f, 1.42570f, -0.09118f, 0.36992f, 1.42280f, -0.00718f,
    0.37398f, 1.39860f, -0.00705f, 0.38245f, 1.39750f, -0.09100f, 0.38491f, 1.46000f, -0.06072f, 0.38550f, 1.44590f, -0.02105f,
    0.38847f, 1.45050f, -0.07487f, 0.39053f, 1.37890f, -0.03918f, 0.39225f, 1.42400f, -0.01026f, 0.39347f, 1.37770f, -0.06102f,
    0.39395f, 1.38290f, -0.02721f, 0.39483f, 1.42340f, -0.09578f, 0.39826f, 1.39930f, -0.09639f, 0.40902f, 1.39520f, -0.01834f,
    0.41378f, 1.45540f, -0.06968f, 0.42941f, 1.37540f, -0.02983f, 0.43425f, 1.36760f, -0.05636f, 0.43486f, 1.45700f, -0.02211f,
    0.43624f, 1.46410f, -0.03707f, 0.43756f, 1.46330f, -0.05144f, 0.44395f, 1.37830f, -0.08173f, 0.44566f, 1.44550f, -0.08290f,
    0.44771f, 1.39020f, -0.09159f, 0.44994f, 1.42650f, -0.09541f, 0.45043f, 1.40600f, -0.09687f, 0.46434f, 1.43600f, -0.01355f,
    0.46507f, 1.45230f, -0.02180f, 0.46517f, 1.39490f, -0.01902f, 0.46815f, 1.37720f, -0.03035f, 0.47018f, 1.37040f, -0.04645f,
    0.47297f, 1.37130f, -0.06251f, 0.47835f, 1.39730f, -0.09286f, 0.53234f, 1.44500f, -0.07202f, 0.54045f, 1.39310f, -0.07942f,
    0.55652f, 1.44280f, -0.04480f, 0.55790f, 1.43130f, -0.02890f, 0.55796f, 1.40760f, -0.02517f, 0.58309f, 1.43770f, -0.07434f,
    0.58516f, 1.43020f, -0.08257f, 0.59116f, 1.39690f, -0.05251f, 0.61187f, 1.42200f, -0.02558f, 0.61345f, 1.40360f, -0.07913f,
    0.62138f, 1.41170f, -0.02266f, 0.62149f, 1.43050f, -0.02704f, 0.62154f, 1.40330f, -0.02731f, 0.62159f, 1.42250f, -0.02180f,
    0.62263f, 1.39930f, -0.03522f, 0.62989f, 1.39850f, -0.04428f, 0.62997f, 1.40290f, -0.02277f, 0.63304f, 1.39680f, -0.03855f,
    0.63439f, 1.43020f, -0.02406f, 0.63498f, 1.41190f, -0.08424f, 0.63571f, 1.43600f, -0.03411f, 0.63658f, 1.43940f, -0.04508f,
    0.63714f, 1.43830f, -0.05625f, 0.63831f, 1.43510f, -0.06910f, 0.63852f, 1.39510f, -0.04862f, 0.63926f, 1.39590f, -0.05299f,
    0.64033f, 1.40230f, -0.08233f, 0.64059f, 1.43070f, -0.07981f, 0.64216f, 1.39750f, -0.06578f, 0.64256f, 1.39800f, -0.07476f,
    0.64369f, 1.42300f, -0.08826f, 0.64671f, 1.42970f, -0.02317f, 0.64725f, 1.41220f, -0.08791f, 0.64858f, 1.43550f, -0.03315f,
    0.64893f, 1.39900f, -0.06003f, 0.64948f, 1.43940f, -0.04486f, 0.65067f, 1.40370f, -0.08363f, 0.65073f, 1.43540f, -0.06877f,
    0.65095f, 1.39930f, -0.06693f, 0.65321f, 1.43220f, -0.08052f, 0.66488f, 1.37550f, -0.01216f, 0.66586f, 1.37900f, 0.00649f,
    0.66762f, 1.38300f, -0.02417f, 0.66796f, 1.38510f, 0.01130f, 0.67723f, 1.42110f, -0.00709f, 0.68420f, 1.39950f, -0.04522f,
    0.68474f, 1.38060f, -0.01382f, 0.69044f, 1.36970f, 0.01252f, 0.69095f, 1.39490f, -0.00721f, 0.69505f, 1.40260f, -0.03492f,
    0.69901f, 1.40330f, -0.01268f, 0.70418f, 1.42240f, -0.00795f, 0.70450f, 1.43110f, -0.02130f, 0.70706f, 1.43270f, -0.08373f,
    0.70885f, 1.36690f, -0.00371f, 0.71093f, 1.35740f, 0.01452f, 0.71151f, 1.43540f, -0.06121f, 0.71198f, 1.36810f, 0.01630f,
    0.71885f, 1.35280f, 0.01946f, 0.72024f, 1.41160f, -0.09215f, 0.72096f, 1.36530f, 0.01836f, 0.72166f, 1.35740f, 0.02338f,
    0.72298f, 1.42820f, -0.08309f, 0.72514f, 1.40700f, -0.07882f, 0.72518f, 1.42220f, -0.03113f, 0.72764f, 1.42250f, -0.05402f,
    0.72864f, 1.42800f, -0.03568f, 0.72865f, 1.42290f, -0.05130f, 0.72884f, 1.40810f, -0.06592f, 0.72944f, 1.41760f, -0.02661f,
    0.73162f, 1.40790f, -0.03853f, 0.73164f, 1.40510f, -0.02538f, 0.73599f, 1.42130f, -0.07444f, 0.73984f, 1.41520f, -0.00815f,
    0.74172f, 1.41400f, -0.05237f, 0.74913f, 1.42560f, -0.08656f, 0.75245f, 1.40880f, -0.08211f, 0.75465f, 1.41040f, -0.09614f,
    0.75728f, 1.42300f, -0.05541f, 0.76018f, 1.42150f, -0.07555f, 0.76425f, 1.41770f, -0.02491f, 0.76528f, 1.40650f, -0.06015f,
    0.76972f, 1.42080f, -0.05110f, 0.77310f, 1.40490f, -0.04018f, 0.77384f, 1.42040f, -0.03250f, 0.77729f, 1.41400f, -0.08120f,
    0.78327f, 1.40100f, -0.01825f, 0.78456f, 1.41320f, -0.00889f, 0.78640f, 1.40890f, -0.09763f, 0.78671f, 1.41200f, -0.07449f,
    0.78804f, 1.42160f, -0.09070f, 0.79193f, 1.42070f, -0.08753f, 0.79892f, 1.40720f, -0.04875f, 0.80035f, 1.41540f, -0.09805f,
    0.80056f, 1.41840f, -0.08702f, 0.80151f, 1.40090f, -0.01800f, 0.80218f, 1.41850f, -0.02087f, 0.80339f, 1.40680f, -0.04053f,
    0.80702f, 1.42110f, -0.07273f, 0.80703f, 1.40510f, -0.06278f, 0.80779f, 1.42200f, -0.06191f, 0.81123f, 1.41600f, -0.02269f,
    0.81474f, 1.41020f, -0.01200f, 0.81522f, 1.41610f, -0.02189f, 0.81650f, 1.41920f, -0.06090f, 0.81895f, 1.42190f, -0.04865f,
    0.82109f, 1.41780f, -0.07339f, 0.82341f, 1.41900f, -0.03690f, 0.82662f, 1.41560f, -0.03585f, 0.83199f, 1.41640f, -0.04997f,
    0.83415f, 1.41700f, -0.04066f,
};
const signed char hero_f_c0_l0_nrm[3183] = {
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
    14, -123, 30, 44, 45, 111, 9, -54, 115, 8, 74, 103, 51, -32, 112, -18, -117, -46, 7, 9, 127, -20, -122, 31,
    -9, 39, -121, -9, 123, -30, -14, -54, 114, -14, 64, 109, -17, 124, 20, -16, -97, -80, -14, 111, -61, -12, -38, -121,
    -17, -121, -33, -23, -124, 12, -20, -93, 84, -8, -34, 122, -24, 97, 79, -5, 9, 127, -9, -5, -127, -7, 49, -117,
    10, -84, -95, -4, 94, -85, -3, -101, -77, -13, 122, -35, -11, 124, 27, 17, 102, 74, 11, -126, -7, 4, -113, 58,
    5, 92, -87, -8, -24, 125, 4, -74, -103, 11, 52, -116, -6, -101, 77, 6, -118, -46, -37, 43, 114, -2, -123, 30,
    7, 104, -73, 0, 21, 125, 22, 124, 16, 10, -46, -118, -11, -52, 116, 1, 35, 122, -5, 21, -125, 9, 113, 58,
    6, 126, -11, -14, -116, -51, -5, -86, 93, 2, 2, 127, -16, -66, -107, -25, -109, -60, -9, -126, 16, 1, 76, 101,
    0, 104, -73, -9, -31, -123, -7, 41, 120, -16, -125, -14, -7, 23, -125, -15, 99, 78, -13, 116, -50, -13, 126, 12,
    -4, -80, -99, -6, -120, 42, 2, -71, 106, -14, 53, 115, -125, -10, 18, -124, -10, -24, -125, -16, 19, -14, -125, 17,
    -10, 101, -77, -98, -21, 78, -23, 119, 37, -124, -14, -25, -120, -36, 24, -24, 111, -58, -112, -2, -60, -121, -10, -39,
    -95, 77, 36, -126, -7, -14, -125, 0, 20, -123, -32, -10, -125, 19, -11, -2, -106, 71, -97, -35, 74, -106, -18, -68,
    -114, -53, -19, -113, 5, 58, -1, -19, 126, -111, 51, 34, -4, -16, -126, -117, -17, 46, -109, 25, -60, -125, -25, 1,
    -124, -14, -26, -92, -4, -87, -125, -21, 12, -13, 91, 87, -105, 71, 9, -122, -26, -23, -103, -44, 59, -115, -32, 44,
    -24, -124, 15, -90, -10, 89, -121, 12, 38, -86, 1, -94, -118, 22, -42, -87, 48, 78, -124, 26, -11, -123, -11, -28,
    -52, 102, 55, -125, 19, -6, -53, 110, 36, -111, 18, -59, -40, -121, 1, -66, -107, -20, -123, -16, 29, -86, 1, -93,
    -63, -91, 63, 20, -125, -15, -34, -85, -88, -103, 34, -67, -22, -34, -120, -99, -44, 66, -68, 95, 51, -72, -9, -105,
    -112, 55, -25, -90, -15, 88, -41, -19, 118, -125, 17, -10, -8, -127, 2, -50, -69, 94, -108, 63, 20, -53, 39, 108,
    -68, 89, 60, -74, 36, -97, -45, -30, 115, -88, 3, 92, -29, -121, -26, -121, -36, 17, -55, -108, 37, -52, -20, 114,
    -127, -8, 2, -27, -15, 123, -16, 72, -104, -93, -25, 83, -74, 16, 102, -56, -3, -114, -96, 11, -82, -54, -48, 104,
    -100, -41, -66, -96, -17, 82, -78, -26, -96, -120, -9, 41, -109, -15, -63, -35, -8, -122, -104, 14, -72, -73, 36, -98,
    -95, 58, -61, -123, -32, -10, -126, 12, 15, -34, 115, 42, -43, 84, 85, -120, 6, -42, -55, -40, 107, -106, -51, 48,
    -124, -16, -25, -114, 7, 57, -126, -3, -16, -118, 30, 34, -123, -9, 31, -60, -2, -112, -116, 47, 22, -126, -18, 4,
    -107, -39, -56, -58, 94, 63, -58, 107, 34, -19, -95, -82, -120, -39, -17, -115, 44, 30, -103, 54, -50, -125, -23, 7,
    -2, -119, 45, -90, 41, 79, -125, -12, 18, -21, -11, -125, -27, -17, 123, -5, 14, -126, -14, 37, -121, -63, 9, -110,
    -110, -47, -42, -30, -26, -121, -126, -11, 10, -99, 62, 51, -2, 116, 51, -42, 85, 84, -44, -14, -118, -28, -8, 124,
    -27, 91, 85, -45, -14, -118, -27, -5, -124, -123, 2, 33, -123, -26, -19, -60, -25, -109, -22, 110, 59, -37, 29, 118,
    -78, 69, 73, -75, -46, -92, -32, 20, -121, -59, 93, 63, -110, 56, -32, -10, -6, -126, -7, 40, -120, -8, -126, 16,
    -44, -32, 115, -4, -28, 124, -84, -46, -83, -119, -18, 42, 16, -125, -17, -100, 36, 69, -80, 59, -79, 8, -14, 126,
    -118, 46, 5, -62, 16, 110, 26, -13, 124, -86, -52, -77, -36, 17, -121, -14, 116, 50, 33, -121, 17, -64, 75, 80,
    -124, -18, 17, -63, 93, 59, 32, -17, 122, 72, -2, -105, -109, -1, 65, 4, 96, 82, -120, -35, -24, -15, -4, -126,
    75, 0, -102, 62, -7, 111, 9, 8, 126, 23, -22, -123, -23, 42, -118, -65, 7, 109, -29, 117, 39, -25, 123, -19,
    -113, 43, -38, 47, -107, -50, 63, -41, 103, 29, -9, -123, -120, 2, -43, -11, -42, 119, 15, -126, 6, -37, 77, -94,
    -90, -27, 86, 40, -29, 117, -33, -28, -119, -35, 87, -86, 31, 31, -119, -46, -45, -109, 107, 53, 43, -30, -44, -115,
    40, 108, 54, 46, 45, -109, -34, 79, 93, -38, 110, 50, 0, -36, 122, 62, 26, -108, 8, -3, -127, 44, 9, -119,
    90, -19, -88, 14, -7, -126, -103, -46, -58, -61, -47, -101, -84, 45, -84, 90, -89, 10, 0, -126, 13, -93, -37, 78,
    39, -32, 117, 115, 17, 52, 108, -65, 13, -11, -101, 76, 114, -8, 56, -32, 90, 84, 76, -93, -42, 27, 121, 27,
    -48, -1, 118, 119, 4, -45, 124, -15, -20, -24, 58, -110, 19, -4, -125, 110, -5, -63, 111, -24, -57, -84, -1, 95,
    76, -13, 101, 75, -16, 101, 126, -9, 11, 120, 41, 2, 49, -42, 109, -74, 99, -28, -27, -43, 117, 99, 78, 15,
    110, -61, 17, -27, 32, -120, -52, -28, -112, 80, -20, -96, 43, -21, 118, 126, 12, 13, 100, 28, 73, -76, 89, -48,
    56, -112, -24, -6, -42, -120, 85, 26, -91, 92, -14, -86, -24, 103, 70, -43, -16, 118, -7, -40, -120, 56, -7, 114,
    10, -43, -119, 114, -15, 53, 55, -9, -114, 78, -29, 96, 8, 84, -95, -104, 64, 34, 112, -15, 58, -57, 106, 40,
    -5, -37, -121, 127, 7, -7, 74, -47, 91, 15, 94, 84, 110, 16, -61, -97, 68, -45, 36, 36, 116, 53, -3, 116,
    87, -1, -92, -17, 85, 92, -40, 105, 59, -71, 81, -67, -70, -27, 103, 117, -13, -48, 88, -34, 86, 123, 10, -31,
    123, -11, 28, 127, 1, -1, 101, -26, 73, -28, 97, 77, 126, -12, -12, -81, 68, -70, 121, -20, 35, -97, 50, 66,
    125, -7, -18, -25, 99, 75, -83, 69, 66, -52, -11, 116, 122, -21, 30, -116, 34, -38, -15, -17, 125, 84, -29, 91,
    -43, 51, -108, -89, 53, 73, 117, -16, -47, -112, -54, 27, -15, -23, -124, 11, -47, -117, -90, 59, 68, 56, -5, -114,
    -21, 3, -125, -124, 5, 25, -45, 76, -91, 126, -17, -4, 46, 73, 93, 88, -12, 91, -103, 39, 63, -30, 40, -117,
    49, 55, 103, -72, 35, 99, 88, -8, 92, 92, -9, -87, 124, -23, 17, -99, -9, 79, 9, -24, -124, 114, -24, 52,
    -3, 10, -127, 2, 47, -118, -101, -8, -77, 6, -2, 127, -60, -6, 112, -10, 49, -117, 9, -23, 125, -66, 27, -105,
    -10, -21, 125, 105, -1, -71, -58, -12, 112, 116, -20, 47, 21, -55, -113, 24, -50, -114, 111, -14, -61, 20, -30, -122,
    28, -43, -116, 125, -19, 15, 61, 7, 111, 29, -31, -120, 124, -21, -15, -12, -4, -126, 43, 59, 104, 7, 86, 93,
    111, -9, 62, 23, 12, 124, 5, 68, -107, 12, 36, -121, 12, 70, -105, 48, -1, 118, -38, -24, 119, 0, 13, 126,
    -19, 76, 100, -7, -19, 125, 13, 47, -117, 1, -8, 127, -10, 89, 90, -1, 19, -126, 125, -10, -18, 125, -13, 18,
    33, 32, 118, 0, 73, -104, 0, 64, -110, 0, -10, 127, 0, 25, -125, -6, -8, -127, 0, -22, 125, 6, -22, -125,
    0, -44, -119, 0, -57, -114, 1, 20, 125, 0, -40, -121, 0, 0, -127, 0, 64, 110, 0, 43, -120, -5, 17, 126,
    -18, 72, 103, -37, 38, 115, -125, -13, 18, -125, -10, -18, -3, 19, -126, 4, 86, 94, -1, -8, 127, -13, 47, -117,
    9, -16, 126, 27, 65, 106, -57, -23, 111, -12, 70, -105, -12, 36, -121, -5, 68, -107, -2, 15, 126, -111, -9, 62,
    -69, 35, 101, -124, -21, -15, -25, -27, -122, -64, 10, 109, 18, 1, -126, -125, -19, 15, -28, -43, -116, -21, -28, -122,
    51, -46, 107, -111, -14, -61, -24, -50, -114, -21, -55, -113, -116, -20, 47, 67, -12, 107, -105, -1, -71, 10, -21, 125,
    12, 23, -124, -9, -23, 125, 10, 49, -117, 60, -6, 112, -4, 5, 127, 111, -4, -62, -2, 47, -118, 3, 10, -127,
    -114, -24, 52, -3, -26, -124, 111, -7, 62, -124, -23, 17, -92, -9, -87, -88, -8, 92, 72, 35, 99, -58, 45, 104,
    30, 40, -117, -12, 95, 83, 103, 39, 63, -88, -12, 91, -40, 73, 96, -126, -17, -4, 88, 31, -87, 124, 5, 26,
    19, 2, -126, -56, -5, -114, 90, 59, 68, -11, -47, -117, 22, -25, -123, 111, -39, 49, -117, -16, -47, 89, 53, 73,
    43, 51, -108, -84, -29, 91, 15, -17, 125, 121, 33, -18, -39, -26, 118, -122, -21, 30, 52, -11, 116, 83, 69, 66,
    25, 99, 75, -125, -7, -18, 97, 50, 66, -121, -20, 35, 81, 68, -70, -126, -12, -12, 28, 97, 77, -101, -26, 73,
    -127, 1, -1, -123, -11, 28, -123, 10, -31, -88, -34, 86, -117, -13, -48, 70, -27, 103, 71, 81, -67, 40, 105, 59,
    22, 89, 88, -87, -1, -92, -60, -38, 105, -16, 71, 104, -61, -2, 111, 97, 68, -45, -110, 16, -61, 5, 101, 77,
    -74, -47, 91, -127, 7, -7, 5, -37, -121, 57, 106, 40, -112, -15, 58, 104, 64, 34, -8, 84, -95, -78, -29, 96,
    -55, -9, -114, -114, -15, 53, -10, -43, -119, -56, -7, 114, 7, -40, -120, 43, -16, 118, -92, -14, -86, -85, 26, -91,
    6, -42, -120, -69, -106, -13, 76, 89, -48, -100, 28, 73, -126, 12, 13, -43, -21, 118, -80, -20, -96, 52, -28, -112,
    27, 32, -120, -120, -38, 19, -99, 78, 15, 27, -43, 117, 74, 99, -28, -49, -42, 109, -120, 41, 2, -126, -9, 11,
    -75, -16, 101, -76, -13, 101, 84, -1, 95, -111, -24, -57, -110, -5, -63, -35, -113, -47, -19, -4, -125, 24, 58, -110,
    -124, -15, -20, -119, 4, -45, 48, -1, 118, -27, 121, 27, -89, -81, -41, 32, 92, 82, -114, -8, 56, 0, -119, 45,
    -108, -65, 13, -115, 17, 52, -39, -32, 117, 93, -37, 78, -90, -89, 10, 84, 45, -84, 61, -47, -101, 103, -46, -58,
    -14, -7, -126, -90, -19, -88, -44, 9, -119, -8, -3, -127, -62, 26, -108, 0, -36, 122, 24, 113, 52, 34, 79, 93,
    -46, 45, -109, -40, 108, 54, 30, -44, -115, -107, 53, 43, -2, -127, 0, 46, -45, -109, -31, 31, -119, 35, 87, -86,
    33, -28, -119, -40, -29, 117, 90, -27, 86, 37, 77, -94, -15, -126, 6, 11, -42, 119, 120, 9, -39, -29, -9, -123,
    -63, -41, 103, -47, -107, -50, 112, 43, -40, 25, 123, -19, 15, 122, 31, 47, -72, 93, 23, 42, -118, -23, -22, -123,
    -9, 8, 126, -62, -7, 111, -75, 0, -102, 15, -4, -126, 120, -35, -24, -4, 96, 82, 106, -2, 71, -72, -2, -105,
    -32, -17, 122, 72, 81, 67, 125, -13, 16, 66, 72, 81, -33, -121, 17, 14, 116, 50, 36, 17, -121, 52, 106, 47,
    86, -52, -77, -26, -13, 124, 62, 16, 110, -8, -14, 126, 80, 59, -79, 101, 37, 68, 119, -18, 42, 84, -46, -83,
    4, -28, 124, 44, -32, 115, 11, -126, 10, 7, 40, -120, 10, -6, -126, 110, 58, -27, 48, 99, 65, 32, 20, -121,
    75, -46, -92, 78, 69, 73, -1, -121, 39, 37, 29, 118, 118, 45, 6, 23, 111, 57, 60, -25, -109, 123, -26, -19,
    123, 2, 33, 27, -5, -124, 45, -14, -118, 27, 91, 85, 28, -8, 124, 44, -14, -118, 18, 119, 41, 42, 85, 84,
    126, -11, 10, 99, 62, 51, 30, -26, -121, 110, -47, -42, 63, 9, -110, 14, 37, -121, 40, 77, 92, 5, 14, -126,
    27, -17, 123, 21, -11, -125, 125, -12, 18, 90, 41, 79, 125, -23, 7, 102, 54, -52, 115, 44, 30, 120, -39, -17,
    19, -95, -82, 58, 94, 63, 107, -39, -56, 126, -18, 4, 116, 47, 22, 60, -2, -112, 123, -9, 31, 118, 30, 34,
    126, -3, -16, 114, 7, 57, 124, -16, -25, 106, -51, 48, 55, -40, 107, 120, 6, -42, 34, 115, 42, 126, 12, 15,
    123, -32, -10, 89, 60, -68, 73, 36, -98, 104, 14, -72, 35, -8, -122, 109, -15, -63, 120, -9, 41, 113, 52, -26,
    78, -26, -96, 96, -17, 82, 100, -41, -66, 54, -48, 104, 96, 11, -82, 56, -3, -114, 74, 16, 102, 59, 106, 39,
    93, -25, 83, 16, 72, -104, 109, 49, -43, 27, -15, 123, 127, -8, 2, 52, -20, 114, 88, -76, 52, 121, -36, 17,
    29, -121, -26, 88, 3, 92, 45, -30, 115, 74, 36, -97, 87, -70, 61, 53, 39, 108, 108, 63, 20, 50, -69, 94,
    8, -127, 2, 125, 17, -10, 41, -19, 118, 90, -15, 88, 68, 95, 51, 72, -9, -105, 99, -44, 66, 22, -34, -120,
    103, 34, -67, 34, -85, -88, -20, -124, -18, 63, -91, 63, 86, 1, -93, 123, -16, 29, 66, -107, -20, 32, -123, 2,
    111, 18, -59, 53, 110, 36, 125, 19, -6, 52, 102, 55, 123, -11, -28, 124, 26, -11, 87, 48, 78, 118, 22, -42,
    86, 1, -94, 121, 12, 38, 90, -10, 89, 22, -124, 20, 115, -32, 44, 103, -44, 59, 122, -26, -23, 105, 71, 9,
    13, 91, 87, 125, -21, 12, 92, -4, -87, 124, -14, -26, 125, -25, 1, 114, 47, -32, 109, 25, -60, 117, -17, 46,
    4, -16, -126, 113, 52, 24, 1, -19, 126, 113, 5, 58, 114, -53, -19, 106, -18, -68, 97, -35, 74, 2, -106, 71,
    125, 19, -11, 123, -32, -10, 125, 0, 20, 126, -7, -14, 95, 77, 36, 121, -10, -39, 112, -2, -60, 24, 111, -58,
    120, -36, 24, 124, -14, -25, 23, 119, 37, 98, -21, 78, 10, 101, -77, 14, -125, 17, 125, -16, 19, 124, -10, -24,
    125, -10, 18, 14, 53, 115, -2, -71, 106, 6, -120, 42, 4, -80, -99, 13, 126, 12, 13, 116, -50, 15, 99, 78,
    7, 23, -125, 16, -125, -14, 7, 41, 120, 9, -31, -123, 0, 104, -73, -1, 76, 101, 9, -126, 16, 25, -109, -60,
    16, -66, -107, -2, 2, 127, 5, -86, 93, 14, -116, -51, -6, 126, -11, -9, 113, 58, 5, 21, -125, -1, 35, 122,
    11, -52, 116, -10, -46, -118, -22, 124, 16, 0, 21, 125, -7, 104, -73, 2, -123, 30, 37, 43, 114, -6, -118, -46,
    6, -101, 77, -11, 52, -116, -4, -74, -103, 8, -24, 125, -5, 92, -87, -4, -113, 58, -11, -126, -7, -17, 102, 74,
    11, 124, 27, 13, 122, -35, 3, -101, -77, 4, 94, -85, -10, -84, -95, 7, 49, -117, 9, -5, -127, 5, 9, 127,
    24, 97, 79, 8, -34, 122, 20, -93, 84, 23, -124, 12, 17, -121, -33, 12, -38, -121, 14, 111, -61, 16, -97, -80,
    17, 124, 20, 14, 64, 109, 14, -54, 114, 9, 123, -30, 9, 39, -121, 20, -122, 31, -7, 9, 127, 18, -117, -46,
    -51, -32, 112, -8, 74, 103, -9, -54, 115, -44, 45, 111, -14, -123, 30, -12, -126, 14, -84, -77, 56, -53, -115, -11,
    -10, 91, 88, 2, -3, -127, 0, 110, 64, 5, 127, -1, 4, 125, -22, 5, 121, -38, -23, -121, -32, -16, -125, -17,
    -15, -74, -102, -2, 80, -98, 31, -123, -4, -4, -125, -22, -7, 46, -118, -8, 103, 73, -11, -33, -122, -1, 116, 51,
    17, -115, -51, 8, 126, 13, 8, -119, -43, 3, 124, -29, 22, -123, -22, -3, 119, -44, -47, -116, -24, -71, -89, 57,
    -9, -117, -49, -21, 42, 118, -3, 70, 106, 29, -121, -26, 51, -84, -80, -30, -17, 122, 104, 39, 62, 30, -123, -6,
    29, -106, 64, 26, 60, 109, 14, 119, 42, 20, 108, -63, 60, -45, -102, -48, -117, 14, 20, 125, -5, 0, 56, 114,
    82, -73, -64, -2, -26, -124, 110, 57, -28, -47, 3, 118, 4, 80, -99, 21, -125, -5, 21, -14, 124, 28, 51, 113,
    31, 123, 11, 39, 98, -71, 30, -122, -15, 36, 122, 4, 25, -121, -29, 17, -125, -18, 50, 101, -58, 8, -33, 122,
    39, -110, -50, 9, 106, 69, 8, -90, 89, -9, -10, -126, 8, 86, 93, -3, 56, -114, 7, 44, -119, -8, -123, 30,
    7, 79, -99, -8, -119, 44, 14, 58, 112, 27, -31, 120, -2, -123, -30, 3, 79, 99, 16, -116, -49, -4, -79, -99,
    0, 105, -72, 20, 120, 37, 6, -77, -101, 79, -99, -3, 67, -65, 86, 29, -120, 31, 7, 120, 40, 15, -88, 90,
    12, 98, -80, 25, -93, 83, 10, 110, 63, 17, -38, -120, 55, 13, 114, 40, 111, 47, 85, 50, 80, 9, 87, -92,
    58, -60, -96, 6, 105, 71, 23, -69, 104, 40, -53, -108, 77, -101, 2,
};
const unsigned char hero_f_c0_l0_wb[2122] = {
    41, 41, 41, 41, 49, 49, 49, 49, 41, 41, 41, 41, 37, 37, 37, 37, 49, 49, 49, 49, 49, 49, 37, 37,
    41, 41, 41, 41, 37, 36, 37, 36, 45, 45, 45, 45, 49, 49, 45, 45, 45, 45, 45, 45, 36, 37, 36, 37,
    45, 45, 40, 41, 40, 39, 40, 39, 36, 35, 48, 47, 48, 47, 35, 36, 48, 47, 44, 45, 44, 45, 44, 43,
    35, 35, 47, 48, 35, 39, 39, 35, 47, 43, 47, 39, 35, 39, 39, 47, 39, 34, 47, 39, 39, 34, 43, 47,
    53, 53, 43, 47, 43, 44, 53, 53, 53, 53, 43, 43, 53, 53, 53, 53, 53, 53, 34, 34, 53, 53, 34, 34,
    34, 51, 34, 51, 34, 52, 34, 52, 52, 53, 52, 51, 34, 51, 51, 34, 52, 51, 51, 52, 52, 51, 34, 33,
    34, 33, 34, 33, 34, 33, 34, 33, 34, 33, 34, 51, 34, 33, 51, 34, 34, 33, 33, 34, 33, 34, 33, 34,
    33, 34, 33, 34, 34, 33, 33, 34, 33, 34, 33, 34, 33, 51, 33, 34, 51, 33, 51, 33, 51, 33, 33, 51,
    33, 51, 51, 33, 33, 51, 33, 51, 51, 33, 33, 34, 33, 51, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33,
    33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33,
    33, 33, 33, 33, 33, 33, 33, 32, 33, 32, 33, 32, 33, 33, 33, 33, 33, 32, 33, 32, 33, 32, 33, 32,
    33, 32, 32, 33, 33, 32, 32, 33, 32, 33, 33, 32, 32, 33, 32, 33, 32, 33, 32, 33, 32, 33, 32, 33,
    32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32,
    32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 60, 60, 60, 60, 60, 60, 32, 4,
    32, 32, 60, 1, 32, 31, 60, 60, 60, 60, 32, 31, 60, 60, 60, 60, 62, 63, 61, 61, 61, 61, 62, 63,
    61, 61, 32, 31, 60, 60, 61, 61, 62, 61, 61, 61, 32, 31, 1, 60, 32, 31, 61, 61, 61, 61, 60, 61,
    60, 61, 60, 60, 61, 61, 32, 31, 62, 61, 61, 61, 62, 63, 60, 60, 62, 63, 61, 61, 61, 60, 60, 60,
    61, 60, 1, 60, 62, 61, 62, 61, 62, 63, 62, 61, 62, 63, 62, 61, 62, 63, 32, 4, 60, 61, 60, 61,
    32, 31, 62, 63, 4, 32, 61, 62, 32, 4, 60, 60, 62, 62, 61, 61, 1, 2, 31, 32, 60, 1, 61, 62,
    62, 61, 32, 31, 62, 61, 31, 32, 63, 62, 61, 61, 60, 60, 61, 61, 62, 61, 4, 31, 63, 62, 61, 61,
    61, 61, 61, 61, 32, 31, 61, 60, 61, 62, 60, 60, 62, 61, 60, 60, 4, 31, 61, 61, 61, 61, 4, 31,
    61, 61, 60, 61, 61, 62, 61, 60, 1, 2, 4, 3, 4, 3, 62, 63, 63, 62, 4, 3, 60, 60, 31, 4,
    4, 3, 31, 4, 4, 3, 4, 3, 4, 3, 60, 1, 4, 3, 4, 3, 4, 3, 62, 61, 63, 62, 62, 61,
    3, 4, 4, 3, 2, 1, 3, 4, 63, 62, 1, 2, 4, 31, 61, 61, 61, 61, 62, 61, 61, 61, 61, 62,
    3, 4, 61, 61, 4, 3, 4, 3, 63, 62, 31, 4, 61, 61, 61, 61, 31, 32, 4, 31, 31, 4, 3, 4,
    4, 3, 4, 3, 62, 63, 1, 2, 4, 3, 4, 3, 60, 61, 4, 3, 2, 3, 60, 60, 61, 60, 63, 62,
    61, 60, 60, 60, 4, 3, 3, 4, 62, 63, 2, 3, 2, 1, 60, 60, 2, 3, 2, 1, 61, 61, 3, 4,
    4, 31, 31, 32, 62, 61, 31, 4, 3, 2, 4, 3, 61, 61, 61, 62, 2, 3, 62, 61, 3, 2, 60, 1,
    62, 61, 61, 61, 61, 62, 61, 61, 31, 4, 63, 63, 62, 63, 31, 4, 2, 3, 62, 61, 61, 60, 61, 61,
    3, 2, 60, 60, 62, 61, 1, 2, 3, 2, 61, 61, 4, 3, 31, 4, 61, 61, 4, 3, 62, 61, 4, 3,
    62, 62, 61, 60, 4, 3, 63, 62, 60, 61, 61, 60, 60, 61, 60, 61, 61, 61, 60, 60, 3, 2, 3, 4,
    2, 3, 62, 62, 63, 62, 3, 4, 60, 60, 61, 62, 62, 61, 63, 62, 61, 61, 4, 3, 62, 62, 62, 63,
    1, 2, 61, 62, 61, 61, 2, 3, 60, 1, 62, 61, 61, 61, 2, 3, 61, 61, 61, 61, 62, 61, 62, 62,
    60, 60, 31, 4, 3, 4, 63, 62, 63, 62, 2, 3, 3, 2, 61, 61, 60, 60, 62, 61, 63, 62, 4, 31,
    62, 63, 4, 3, 61, 61, 60, 61, 4, 31, 1, 2, 4, 3, 60, 60, 4, 3, 61, 61, 60, 60, 60, 60,
    1, 2, 5, 31, 61, 61, 31, 5, 3, 4, 62, 63, 60, 60, 4, 3, 61, 60, 5, 4, 4, 3, 4, 3,
    60, 61, 31, 4, 31, 5, 4, 5, 3, 2, 61, 61, 61, 60, 61, 61, 61, 61, 61, 61, 60, 60, 31, 4,
    61, 61, 5, 4, 61, 61, 5, 4, 61, 60, 31, 4, 31, 4, 2, 1, 60, 61, 5, 6, 3, 4, 60, 60,
    4, 5, 31, 4, 60, 60, 6, 5, 4, 3, 4, 3, 5, 4, 60, 1, 4, 31, 5, 4, 5, 4, 60, 60,
    4, 3, 60, 60, 5, 4, 4, 31, 4, 3, 31, 4, 60, 60, 60, 60, 60, 60, 5, 4, 3, 2, 60, 60,
    2, 3, 2, 3, 6, 5, 2, 1, 4, 5, 4, 5, 2, 3, 5, 4, 3, 2, 60, 1, 5, 4, 60, 60,
    4, 3, 4, 3, 60, 60, 4, 3, 4, 3, 60, 60, 4, 3, 3, 4, 60, 60, 6, 5, 4, 3, 4, 3,
    60, 60, 3, 4, 2, 1, 4, 31, 1, 2, 4, 3, 5, 6, 1, 2, 4, 5, 5, 4, 4, 5, 3, 4,
    31, 4, 5, 4, 60, 1, 60, 60, 4, 3, 1, 2, 2, 3, 2, 3, 2, 3, 3, 2, 3, 2, 3, 4,
    4, 3, 4, 3, 4, 3, 4, 3, 4, 5, 4, 5, 4, 5, 4, 3, 4, 3, 4, 3, 55, 55, 55, 1,
    5, 4, 7, 4, 3, 4, 4, 5, 5, 4, 4, 5, 4, 3, 1, 2, 4, 7, 2, 1, 3, 4, 55, 55,
    4, 3, 55, 55, 3, 4, 4, 3, 6, 5, 55, 55, 4, 3, 4, 3, 5, 6, 55, 55, 4, 3, 4, 3,
    55, 55, 5, 4, 55, 1, 3, 2, 5, 4, 2, 3, 4, 5, 4, 5, 2, 1, 6, 5, 2, 3, 2, 3,
    55, 55, 3, 2, 5, 4, 55, 55, 55, 55, 55, 55, 7, 4, 4, 3, 4, 7, 4, 7, 5, 4, 55, 55,
    4, 3, 55, 55, 5, 4, 5, 4, 4, 7, 55, 1, 5, 4, 4, 3, 4, 3, 6, 5, 55, 55, 7, 4,
    4, 5, 55, 55, 3, 4, 5, 6, 3, 4, 55, 56, 2, 1, 7, 4, 7, 4, 56, 55, 5, 4, 56, 56,
    5, 4, 56, 56, 7, 4, 55, 55, 56, 56, 56, 56, 56, 56, 56, 55, 56, 56, 3, 2, 4, 5, 7, 5,
    7, 4, 55, 56, 4, 3, 4, 3, 4, 3, 5, 4, 56, 55, 4, 3, 55, 55, 57, 58, 3, 4, 7, 5,
    56, 56, 5, 7, 1, 2, 55, 55, 55, 55, 56, 56, 4, 3, 55, 55, 4, 3, 1, 2, 55, 56, 56, 56,
    4, 3, 57, 58, 4, 7, 58, 57, 57, 56, 55, 55, 56, 56, 3, 2, 2, 3, 58, 57, 58, 57, 3, 4,
    7, 4, 55, 55, 57, 57, 57, 56, 56, 56, 56, 56, 2, 3, 56, 56, 57, 56, 57, 58, 55, 1, 2, 3,
    56, 56, 56, 57, 1, 2, 57, 58, 57, 57, 4, 3, 56, 56, 58, 57, 57, 56, 56, 57, 55, 55, 3, 4,
    57, 57, 2, 3, 3, 4, 3, 2, 55, 55, 56, 56, 55, 56, 55, 56, 56, 55, 55, 56, 58, 57, 4, 3,
    56, 55, 57, 57, 4, 3, 57, 56, 57, 58, 4, 3, 56, 56, 7, 4, 4, 3, 56, 56, 3, 2, 1, 2,
    57, 56, 55, 55, 3, 2, 56, 56, 56, 55, 57, 56, 2, 3, 7, 4, 57, 58, 58, 58, 7, 4, 56, 56,
    56, 57, 56, 56, 57, 56, 55, 1, 3, 2, 57, 56, 2, 3, 56, 57, 56, 56, 4, 3, 3, 2, 7, 4,
    57, 56, 7, 8, 4, 7, 58, 58, 3, 4, 56, 56, 2, 1, 55, 55, 2, 1, 2, 3, 3, 4, 4, 3,
    55, 55, 56, 55, 58, 57, 56, 55, 55, 55, 2, 3, 4, 3, 55, 56, 4, 3, 4, 3, 58, 58, 1, 2,
    2, 3, 57, 58, 4, 3, 4, 3, 3, 4, 7, 4, 4, 7, 7, 8, 56, 56, 56, 56, 58, 57, 7, 4,
    4, 3, 4, 3, 56, 56, 3, 4, 56, 57, 56, 56, 58, 58, 57, 56, 56, 56, 56, 56, 4, 7, 1, 2,
    3, 4, 2, 1, 4, 3, 3, 4, 57, 56, 57, 56, 4, 3, 4, 3, 4, 3, 55, 1, 4, 3, 4, 3,
    4, 3, 7, 4, 4, 3, 7, 4, 55, 55, 4, 3, 57, 58, 4, 3, 4, 3, 1, 2, 56, 55, 56, 57,
    55, 56, 56, 56, 4, 7, 1, 2, 56, 56, 56, 56, 4, 7, 55, 55, 57, 56, 55, 55, 56, 57, 58, 57,
    56, 55, 8, 7, 1, 55, 56, 56, 56, 56, 56, 56, 58, 57, 4, 7, 57, 56, 56, 56, 55, 55, 56, 56,
    58, 57, 7, 8, 57, 56, 8, 7, 57, 56, 56, 57, 55, 1, 7, 8, 57, 57, 56, 56, 55, 55, 8, 4,
    56, 57, 4, 8, 57, 58, 8, 7, 55, 56, 55, 56, 8, 4, 57, 58, 57, 56, 57, 58, 57, 56, 57, 58,
    57, 56, 57, 56, 1, 55, 56, 55, 55, 55, 56, 55, 56, 56, 57, 58, 55, 55, 57, 58, 56, 56, 57, 56,
    8, 7, 56, 56, 55, 55, 55, 56, 55, 56, 1, 55, 56, 56, 56, 56, 8, 7, 1, 55, 8, 7, 56, 56,
    57, 56, 56, 56, 55, 55, 8, 7, 56, 56, 57, 58, 56, 56, 56, 56, 57, 58, 55, 55, 55, 55, 8, 7,
    55, 55, 55, 55, 8, 7, 55, 1, 8, 8, 8, 4, 55, 55, 55, 55, 55, 55, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 9, 8, 9, 8, 9, 8, 9, 8, 9, 8, 9, 9, 8,
    8, 9, 8, 9, 9, 8, 8, 9, 9, 8, 9, 8, 9, 8, 9, 8, 9, 8, 9, 9, 9, 9, 9, 8,
    9, 8, 9, 8, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
    9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 27, 9, 10,
    27, 9, 9, 27, 9, 27, 27, 9, 9, 27, 9, 27, 27, 9, 27, 9, 27, 9, 9, 10, 9, 27, 9, 10,
    9, 10, 9, 10, 10, 9, 9, 10, 9, 10, 9, 10, 9, 10, 9, 10, 10, 9, 27, 10, 10, 9, 10, 27,
    10, 9, 10, 9, 10, 9, 10, 9, 10, 9, 10, 9, 28, 27, 28, 27, 27, 28, 28, 27, 27, 10, 10, 27,
    28, 27, 29, 28, 28, 27, 10, 28, 10, 28, 10, 27, 10, 27, 10, 10, 29, 28, 29, 29, 10, 10, 29, 29,
    29, 29, 19, 19, 29, 29, 29, 29, 19, 20, 19, 23, 15, 10, 23, 15, 15, 10, 15, 23, 23, 19, 11, 15,
    15, 11, 11, 15, 23, 24, 11, 11, 15, 16, 20, 19, 20, 21, 20, 21, 24, 23, 24, 23, 12, 11, 24, 25,
    16, 15, 16, 15, 16, 17, 21, 21, 12, 13, 12, 13, 21, 21, 25, 24, 21, 21, 21, 21, 17, 16, 21, 21,
    21, 21, 13, 12, 13, 12, 17, 17, 25, 25, 25, 25, 25, 25, 13, 13, 13, 13, 13, 13, 25, 25, 17, 17,
    25, 25, 17, 17, 17, 17, 17, 17, 17, 17,
};
const unsigned char hero_f_c0_l0_ww[1061] = {
    241, 248, 232, 239, 208, 187, 206, 223, 235, 230, 231, 255, 255, 255, 242, 237, 246, 243, 255, 187, 170, 219, 222, 228,
    255, 240, 236, 248, 213, 221, 184, 165, 222, 238, 246, 236, 255, 246, 224, 230, 231, 220, 133, 176, 236, 154, 225, 164,
    250, 168, 247, 196, 231, 255, 247, 226, 255, 254, 255, 251, 227, 183, 135, 217, 238, 216, 229, 171, 229, 175, 182, 188,
    185, 185, 179, 192, 185, 181, 166, 183, 145, 142, 146, 155, 131, 128, 135, 178, 193, 193, 185, 174, 170, 147, 220, 187,
    175, 140, 138, 175, 154, 239, 198, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 250, 254, 255, 255,
    255, 255, 255, 250, 239, 237, 255, 255, 219, 238, 132, 134, 184, 142, 190, 141, 157, 163, 152, 129, 146, 150, 220, 169,
    251, 255, 253, 251, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 254, 254, 253, 253, 254, 255, 243,
    252, 249, 225, 255, 255, 236, 255, 254, 206, 255, 255, 224, 254, 223, 255, 255, 245, 255, 198, 148, 242, 255, 255, 247,
    244, 255, 255, 162, 248, 255, 136, 254, 200, 255, 220, 251, 234, 141, 213, 184, 186, 159, 226, 153, 231, 140, 143, 156,
    182, 246, 147, 128, 169, 253, 255, 255, 191, 137, 244, 171, 202, 144, 205, 152, 161, 255, 255, 254, 155, 168, 204, 255,
    255, 255, 174, 129, 203, 255, 138, 255, 175, 255, 255, 138, 255, 218, 184, 232, 221, 156, 191, 230, 221, 188, 254, 161,
    179, 178, 196, 186, 155, 241, 198, 166, 166, 170, 190, 138, 152, 201, 132, 166, 239, 138, 130, 255, 255, 134, 255, 137,
    129, 255, 151, 202, 239, 244, 255, 255, 238, 178, 141, 135, 158, 192, 225, 162, 188, 180, 149, 205, 183, 255, 231, 228,
    202, 255, 139, 199, 232, 185, 159, 250, 155, 130, 255, 167, 136, 239, 238, 215, 144, 204, 255, 134, 156, 186, 193, 216,
    134, 255, 247, 255, 136, 255, 203, 218, 152, 139, 177, 255, 163, 255, 148, 161, 154, 255, 190, 151, 255, 147, 202, 174,
    255, 249, 189, 244, 246, 165, 226, 177, 255, 254, 201, 162, 153, 255, 221, 206, 255, 211, 151, 249, 255, 206, 255, 248,
    157, 213, 255, 210, 245, 161, 255, 192, 255, 255, 210, 255, 255, 142, 196, 216, 240, 156, 166, 255, 255, 136, 242, 140,
    145, 198, 255, 227, 162, 155, 180, 255, 148, 255, 254, 255, 163, 134, 255, 145, 163, 174, 252, 208, 150, 134, 191, 150,
    189, 197, 156, 150, 204, 255, 129, 255, 255, 255, 255, 238, 255, 135, 253, 147, 128, 186, 153, 194, 225, 207, 205, 255,
    145, 153, 253, 204, 228, 203, 146, 217, 222, 220, 138, 255, 202, 255, 150, 216, 192, 145, 254, 255, 255, 155, 169, 255,
    168, 208, 219, 167, 128, 144, 199, 138, 196, 228, 167, 255, 207, 186, 255, 231, 151, 255, 177, 167, 255, 206, 193, 225,
    254, 145, 168, 220, 204, 151, 209, 163, 143, 144, 141, 206, 201, 141, 250, 254, 175, 164, 229, 203, 216, 178, 201, 171,
    152, 188, 148, 222, 235, 155, 136, 147, 220, 175, 254, 250, 141, 201, 206, 141, 144, 143, 151, 204, 220, 168, 145, 254,
    193, 255, 167, 177, 221, 255, 151, 231, 204, 255, 186, 207, 255, 167, 228, 196, 138, 199, 144, 128, 167, 219, 208, 168,
    255, 169, 155, 255, 255, 254, 145, 192, 216, 167, 150, 255, 202, 255, 138, 220, 222, 217, 146, 203, 228, 204, 253, 153,
    145, 255, 205, 207, 140, 225, 194, 153, 186, 128, 147, 253, 135, 255, 238, 255, 255, 255, 255, 129, 255, 204, 150, 156,
    197, 189, 150, 191, 178, 134, 150, 208, 252, 174, 163, 145, 255, 134, 163, 255, 254, 255, 148, 255, 180, 155, 227, 255,
    198, 145, 140, 242, 136, 255, 255, 166, 156, 240, 216, 196, 142, 255, 255, 210, 255, 255, 192, 255, 161, 233, 245, 210,
    255, 213, 157, 248, 255, 206, 255, 249, 151, 211, 255, 206, 255, 153, 162, 201, 254, 255, 177, 226, 165, 246, 244, 189,
    249, 255, 174, 202, 146, 147, 255, 151, 190, 255, 154, 161, 148, 255, 163, 255, 177, 139, 152, 218, 203, 255, 136, 255,
    247, 255, 134, 216, 193, 186, 156, 134, 255, 204, 144, 215, 238, 239, 136, 255, 167, 255, 130, 250, 159, 185, 199, 139,
    255, 202, 228, 231, 255, 183, 205, 149, 180, 188, 255, 162, 183, 225, 192, 158, 135, 141, 178, 238, 255, 255, 239, 244,
    151, 202, 255, 129, 137, 255, 255, 134, 255, 255, 130, 138, 166, 132, 201, 152, 138, 170, 166, 166, 198, 241, 155, 186,
    196, 178, 179, 161, 254, 188, 230, 191, 156, 221, 232, 184, 218, 255, 138, 150, 255, 255, 175, 255, 138, 255, 203, 165,
    129, 174, 190, 255, 255, 255, 204, 168, 155, 254, 255, 255, 161, 152, 205, 144, 202, 171, 244, 137, 255, 255, 253, 169,
    128, 147, 246, 182, 156, 143, 140, 231, 153, 226, 159, 186, 184, 213, 141, 234, 251, 220, 255, 200, 254, 136, 255, 248,
    162, 255, 255, 244, 247, 161, 255, 255, 242, 148, 198, 255, 245, 255, 255, 223, 254, 224, 255, 255, 206, 254, 255, 236,
    255, 255, 225, 249, 252, 243, 255, 254, 253, 253, 254, 254, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
    255, 251, 253, 255, 251, 169, 220, 150, 146, 129, 152, 163, 157, 141, 190, 142, 184, 134, 132, 238, 219, 255, 255, 237,
    239, 250, 255, 255, 255, 255, 255, 254, 250, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 198, 239,
    154, 175, 138, 140, 175, 187, 220, 147, 170, 174, 185, 193, 193, 178, 135, 128, 131, 155, 146, 142, 145, 183, 166, 181,
    185, 192, 179, 185, 185, 188, 182, 225, 175, 229, 171, 229, 235, 160, 216, 217, 135, 183, 227, 251, 239, 255, 254, 255,
    136, 255, 231, 196, 247, 164, 225, 154, 236, 176, 245, 133, 230, 224, 246, 255, 243, 236, 246, 238, 222, 184, 213, 233,
    248, 236, 240, 255, 228, 222, 219, 248, 190, 187, 244, 243, 246, 235, 242, 255, 231, 230, 235, 219, 223, 182, 189, 187,
    237, 151, 181, 248, 239,
};
const unsigned short hero_f_c0_l0_tri[6045] = {
    545, 565, 544, 590, 600, 570, 590, 570, 568, 582, 608, 599, 599, 608, 607, 607, 608, 623, 635, 660, 637, 612, 622, 600,
    612, 600, 590, 629, 650, 622, 629, 622, 612, 637, 660, 650, 637, 650, 629, 560, 510, 544, 591, 578, 586, 637, 629, 603,
    603, 629, 612, 591, 610, 637, 586, 594, 610, 586, 610, 591, 540, 543, 534, 545, 608, 571, 565, 545, 571, 565, 571, 578,
    610, 635, 637, 610, 623, 635, 594, 607, 623, 594, 623, 610, 586, 599, 607, 586, 607, 594, 578, 582, 599, 578, 599, 586,
    603, 612, 590, 591, 637, 603, 568, 570, 543, 568, 543, 540, 565, 560, 544, 533, 545, 544, 578, 591, 597, 603, 590, 573,
    590, 556, 573, 578, 571, 582, 571, 608, 582, 597, 560, 565, 565, 578, 597, 556, 590, 568, 540, 556, 568, 595, 563, 559,
    595, 559, 596, 780, 790, 760, 584, 600, 703, 584, 703, 718, 642, 595, 644, 701, 698, 752, 701, 752, 743, 829, 763, 767,
    655, 686, 687, 655, 687, 710, 660, 703, 650, 577, 634, 655, 541, 614, 608, 541, 608, 545, 671, 656, 685, 671, 685, 740,
    758, 596, 762, 730, 742, 683, 730, 683, 706, 810, 758, 762, 710, 687, 724, 771, 786, 800, 771, 800, 783, 549, 638, 547,
    525, 577, 575, 562, 563, 595, 550, 535, 530, 671, 574, 656, 703, 622, 650, 655, 634, 686, 642, 644, 698, 642, 698, 701,
    638, 549, 707, 592, 596, 559, 818, 781, 807, 707, 671, 740, 707, 740, 801, 873, 779, 854, 854, 779, 738, 854, 738, 755,
    730, 706, 726, 730, 726, 756, 655, 710, 685, 655, 685, 656, 710, 714, 685, 687, 771, 783, 687, 783, 724, 686, 736, 687,
    575, 577, 655, 548, 543, 570, 548, 570, 584, 562, 595, 642, 562, 642, 558, 829, 767, 731, 687, 736, 771, 710, 730, 756,
    710, 756, 714, 801, 740, 781, 801, 781, 818, 743, 752, 786, 743, 786, 771, 740, 685, 781, 736, 743, 771, 634, 642, 701,
    634, 701, 686, 624, 541, 503, 686, 701, 743, 686, 743, 736, 730, 780, 742, 554, 642, 634, 536, 585, 503, 724, 780, 730,
    724, 783, 780, 778, 790, 806, 710, 724, 730, 783, 800, 790, 783, 790, 780, 762, 592, 734, 577, 554, 634, 592, 584, 734,
    554, 577, 525, 596, 592, 762, 734, 584, 718, 614, 623, 608, 763, 733, 623, 763, 623, 614, 715, 703, 660, 715, 660, 635,
    703, 600, 622, 624, 767, 614, 733, 715, 635, 733, 635, 623, 767, 763, 614, 807, 749, 756, 807, 756, 873, 558, 642, 554,
    781, 749, 807, 873, 756, 741, 873, 741, 779, 779, 741, 666, 779, 666, 738, 749, 714, 756, 685, 714, 781, 549, 574, 671,
    756, 726, 741, 741, 726, 666, 781, 714, 749, 548, 584, 592, 574, 575, 656, 760, 790, 768, 752, 698, 704, 698, 644, 648,
    698, 648, 704, 644, 595, 648, 600, 584, 570, 572, 523, 511, 624, 614, 541, 726, 706, 666, 755, 738, 674, 683, 621, 706,
    655, 656, 575, 526, 523, 569, 621, 602, 606, 621, 606, 666, 569, 523, 572, 659, 602, 621, 602, 567, 569, 602, 569, 606,
    606, 569, 572, 762, 734, 761, 795, 806, 823, 793, 829, 731, 602, 542, 526, 602, 526, 567, 567, 526, 569, 530, 535, 537,
    530, 537, 520, 528, 558, 554, 528, 554, 527, 524, 574, 522, 522, 574, 549, 527, 554, 525, 529, 562, 558, 529, 558, 528,
    534, 543, 548, 532, 592, 559, 532, 559, 531, 624, 503, 585, 529, 531, 563, 529, 563, 562, 800, 810, 823, 525, 575, 524,
    522, 549, 547, 522, 547, 521, 524, 575, 574, 541, 545, 533, 738, 666, 606, 706, 621, 666, 674, 738, 606, 683, 659, 621,
    731, 767, 624, 790, 800, 823, 790, 823, 806, 648, 595, 596, 786, 752, 758, 786, 758, 810, 563, 531, 559, 752, 704, 758,
    800, 786, 810, 588, 627, 631, 627, 677, 631, 788, 782, 750, 788, 750, 769, 546, 626, 628, 769, 750, 729, 769, 753, 791,
    753, 677, 695, 799, 769, 791, 799, 791, 787, 628, 627, 583, 555, 546, 628, 552, 555, 628, 552, 628, 583, 792, 782, 788,
    585, 536, 631, 797, 792, 788, 797, 788, 799, 750, 631, 677, 750, 677, 729, 536, 552, 583, 536, 583, 588, 778, 806, 795,
    778, 795, 793, 734, 718, 761, 536, 588, 631, 794, 797, 799, 794, 799, 787, 788, 769, 799, 729, 677, 753, 769, 729, 753,
    627, 695, 677, 583, 627, 588, 520, 536, 502, 768, 790, 778, 704, 648, 596, 704, 596, 758, 768, 778, 792, 768, 792, 759,
    624, 585, 631, 793, 731, 782, 536, 520, 537, 624, 631, 750, 535, 550, 604, 535, 604, 546, 778, 793, 782, 778, 782, 792,
    537, 535, 546, 731, 624, 750, 760, 768, 759, 954, 957, 965, 958, 954, 962, 915, 930, 927, 914, 925, 928, 831, 879, 898,
    918, 924, 932, 914, 899, 925, 901, 917, 916, 817, 892, 904, 901, 909, 917, 957, 979, 965, 935, 923, 943, 939, 932, 937,
    939, 941, 929, 918, 908, 924, 923, 931, 943, 910, 927, 925, 910, 925, 899, 909, 919, 917, 917, 919, 926, 917, 926, 923,
    919, 920, 931, 919, 931, 926, 954, 964, 962, 874, 898, 914, 874, 914, 913, 906, 913, 909, 903, 906, 909, 910, 905, 915,
    902, 901, 916, 901, 903, 909, 919, 913, 920, 911, 907, 912, 911, 912, 915, 907, 904, 918, 907, 918, 912, 908, 918, 904,
    893, 900, 905, 898, 879, 899, 890, 864, 897, 934, 938, 948, 948, 938, 951, 951, 938, 949, 943, 931, 945, 943, 945, 954,
    948, 951, 959, 942, 941, 956, 937, 936, 952, 933, 947, 946, 946, 947, 957, 938, 940, 949, 935, 943, 944, 944, 943, 953,
    953, 943, 954, 939, 937, 950, 950, 952, 955, 927, 938, 934, 923, 926, 931, 932, 939, 929, 917, 923, 935, 927, 930, 940,
    927, 940, 938, 928, 925, 933, 922, 936, 937, 912, 918, 921, 925, 927, 934, 925, 934, 933, 947, 959, 957, 947, 948, 959,
    933, 934, 948, 933, 948, 947, 879, 893, 899, 905, 911, 915, 912, 921, 915, 949, 942, 956, 940, 942, 949, 916, 922, 924,
    916, 924, 908, 957, 959, 979, 839, 900, 841, 915, 921, 930, 956, 950, 955, 941, 939, 950, 941, 950, 956, 910, 915, 927,
    872, 817, 904, 918, 932, 929, 909, 913, 919, 924, 922, 937, 924, 937, 932, 950, 937, 952, 817, 887, 902, 817, 902, 892,
    922, 917, 935, 922, 935, 936, 952, 944, 953, 936, 944, 952, 936, 935, 944, 914, 920, 913, 908, 902, 916, 916, 917, 922,
    931, 928, 933, 954, 946, 957, 945, 946, 954, 931, 933, 946, 931, 946, 945, 874, 831, 898, 920, 914, 928, 920, 928, 931,
    703, 887, 817, 718, 817, 872, 718, 872, 761, 761, 839, 762, 823, 843, 795, 823, 846, 843, 761, 872, 839, 715, 887, 703,
    703, 817, 718, 795, 843, 831, 795, 831, 793, 793, 831, 835, 793, 835, 829, 841, 810, 762, 841, 762, 839, 956, 955, 977,
    952, 970, 971, 952, 971, 955, 953, 961, 970, 953, 970, 952, 953, 958, 961, 969, 956, 977, 846, 823, 810, 846, 810, 841,
    906, 874, 913, 900, 907, 911, 898, 899, 914, 904, 892, 908, 905, 900, 911, 892, 902, 908, 921, 929, 930, 930, 929, 941,
    930, 941, 942, 930, 942, 940, 921, 918, 929, 893, 846, 841, 893, 841, 900, 872, 900, 839, 953, 954, 958, 949, 969, 959,
    954, 965, 964, 951, 949, 959, 949, 956, 969, 968, 970, 961, 983, 1002, 985, 960, 966, 963, 980, 982, 969, 983, 985, 971,
    983, 971, 970, 984, 995, 996, 984, 996, 992, 990, 992, 996, 963, 966, 993, 966, 967, 990, 967, 992, 990, 1044, 1043, 1041,
    1040, 1041, 1043, 1026, 1025, 1013, 1044, 1041, 1035, 1035, 1041, 1040, 1043, 1038, 1040, 1031, 1028, 1015, 1031, 1015, 1018, 1035, 1038, 1043,
    1035, 1043, 1044, 1032, 1024, 1017, 1004, 1010, 1008, 1027, 1013, 1009, 1027, 1026, 1013, 1053, 1051, 1046, 1051, 1052, 1045, 1052, 1051, 1053,
    998, 1010, 1004, 998, 1004, 996, 1001, 1000, 1023, 1017, 1024, 1018, 999, 1000, 998, 995, 999, 998, 995, 998, 996, 1000, 1021, 1023,
    955, 971, 972, 955, 972, 973, 980, 989, 1003, 977, 980, 969, 980, 977, 989, 987, 973, 972, 987, 972, 1006, 985, 1002, 1006,
    985, 1006, 972, 985, 972, 971, 1003, 989, 1006, 989, 987, 1006, 989, 977, 973, 989, 973, 987, 955, 973, 977, 1005, 1007, 997,
    1004, 1008, 1005, 1054, 1049, 1056, 1050, 1049, 1054, 1048, 1050, 1054, 1048, 1054, 1056, 1049, 1039, 1056, 1039, 1048, 1056, 1055, 1060, 1059,
    1008, 1011, 1005, 1036, 1030, 1051, 1036, 1051, 1045, 1057, 1055, 1032, 1057, 1032, 1034, 1022, 1006, 1015, 1019, 1002, 1001, 1019, 1001, 1023,
    991, 997, 1007, 991, 1007, 993, 993, 994, 963, 994, 993, 998, 1022, 1013, 1003, 1022, 1003, 1006, 1017, 1015, 1006, 1018, 1015, 1017,
    1019, 1021, 1020, 1019, 1020, 1014, 1012, 1009, 980, 1012, 980, 1003, 1016, 1017, 1006, 1016, 1006, 1002, 1014, 1016, 1002, 1002, 1019, 1014,
    1003, 1013, 1012, 1009, 982, 980, 983, 981, 1002, 970, 968, 981, 970, 981, 983, 1002, 994, 1001, 1001, 994, 998, 1001, 998, 1000,
    981, 963, 994, 981, 994, 1002, 968, 963, 981, 1009, 1013, 986, 1009, 986, 982, 999, 1018, 1024, 1020, 999, 1024, 1013, 1022, 1018,
    999, 995, 1018, 1021, 1000, 999, 1021, 999, 1020, 1013, 1018, 995, 1013, 995, 986, 966, 990, 991, 993, 966, 991, 976, 979, 959,
    982, 986, 976, 982, 976, 969, 986, 995, 988, 986, 988, 979, 986, 979, 976, 974, 984, 992, 992, 965, 974, 967, 965, 992,
    974, 975, 984, 965, 975, 974, 964, 967, 966, 966, 962, 964, 960, 962, 966, 968, 961, 963, 978, 988, 984, 978, 984, 975,
    988, 978, 979, 995, 984, 988, 965, 979, 975, 978, 975, 979, 961, 958, 963, 958, 962, 960, 958, 960, 963, 965, 967, 964,
    1047, 1057, 1034, 1047, 1034, 1033, 1027, 1009, 1012, 1025, 1012, 1013, 1028, 1029, 1022, 1028, 1022, 1015, 1055, 1042, 1032, 1005, 990, 1004,
    991, 990, 1005, 991, 1005, 997, 1010, 998, 1007, 1007, 998, 993, 1004, 990, 996, 1057, 1060, 1055, 1042, 1055, 1059, 1042, 1059, 1060,
    1047, 1042, 1060, 1047, 1060, 1058, 1058, 1060, 1057, 1008, 1010, 1011, 1011, 1010, 1007, 1011, 1007, 1005, 1057, 1047, 1058, 1046, 1052, 1053,
    1040, 1027, 1025, 1038, 1035, 1026, 1038, 1026, 1027, 1035, 1025, 1026, 1035, 1040, 1025, 1040, 1038, 1027, 1025, 1027, 1012, 1039, 1031, 1029,
    1049, 1050, 1028, 1049, 1028, 1031, 1050, 1048, 1029, 1050, 1029, 1028, 1048, 1039, 1029, 1039, 1049, 1031, 1034, 1032, 1016, 1034, 1016, 1014,
    1032, 1017, 1016, 1032, 1020, 1024, 1033, 1034, 1014, 1020, 1033, 1014, 1042, 1047, 1033, 1042, 1033, 1032, 1037, 1052, 1046, 1030, 1046, 1051,
    1037, 1036, 1045, 1037, 1045, 1052, 1018, 1022, 1029, 1018, 1029, 1031, 1020, 1032, 1033, 1046, 1030, 1037, 1036, 1037, 1023, 1036, 1023, 1021,
    1037, 1030, 1019, 1037, 1019, 1023, 1030, 1036, 1021, 1030, 1021, 1019, 969, 976, 959, 759, 792, 797, 759, 797, 794, 782, 731, 750,
    536, 537, 552, 537, 555, 552, 537, 546, 555, 604, 626, 546, 835, 831, 874, 715, 733, 890, 715, 890, 887, 843, 893, 879,
    829, 835, 874, 829, 874, 897, 763, 829, 897, 763, 897, 864, 843, 846, 893, 733, 763, 864, 733, 864, 890, 831, 843, 879,
    887, 890, 901, 887, 901, 902, 900, 872, 907, 899, 893, 910, 890, 897, 903, 890, 903, 901, 872, 904, 907, 893, 905, 910,
    897, 906, 903, 897, 874, 906, 548, 592, 532, 548, 532, 534, 512, 513, 490, 466, 487, 485, 466, 485, 456, 473, 457, 449,
    457, 450, 449, 450, 434, 449, 423, 421, 397, 445, 466, 456, 445, 456, 435, 429, 445, 435, 429, 435, 407, 421, 429, 407,
    421, 407, 397, 465, 470, 477, 510, 513, 544, 421, 453, 429, 453, 445, 429, 465, 421, 447, 470, 465, 447, 470, 447, 462,
    517, 540, 534, 517, 534, 514, 512, 484, 449, 490, 477, 484, 490, 484, 512, 447, 421, 423, 447, 423, 434, 462, 447, 434,
    462, 434, 450, 470, 462, 450, 470, 450, 457, 477, 470, 457, 477, 457, 473, 490, 510, 477, 453, 487, 466, 453, 466, 445,
    465, 453, 421, 513, 510, 490, 487, 517, 514, 487, 514, 485, 533, 544, 513, 533, 513, 512, 556, 540, 517, 477, 459, 465,
    453, 482, 487, 487, 482, 501, 501, 556, 517, 477, 473, 484, 484, 473, 449, 510, 459, 477, 517, 487, 501, 461, 460, 495,
    461, 495, 492, 279, 299, 268, 471, 340, 355, 471, 355, 456, 416, 414, 461, 357, 314, 305, 357, 305, 359, 231, 293, 296,
    402, 348, 370, 402, 370, 371, 397, 407, 355, 478, 402, 424, 516, 512, 449, 516, 449, 443, 387, 318, 372, 387, 372, 401,
    301, 297, 460, 328, 352, 375, 328, 375, 315, 248, 297, 301, 348, 334, 370, 288, 276, 257, 288, 257, 272, 506, 508, 420,
    493, 461, 492, 505, 550, 530, 387, 401, 481, 355, 407, 435, 402, 371, 424, 416, 357, 359, 416, 359, 414, 420, 351, 506,
    532, 495, 460, 532, 460, 464, 351, 256, 318, 351, 318, 387, 187, 205, 281, 205, 303, 321, 205, 321, 281, 328, 332, 352,
    328, 320, 332, 402, 401, 372, 402, 372, 348, 348, 372, 344, 370, 334, 276, 370, 276, 288, 371, 370, 323, 480, 402, 478,
    507, 471, 485, 507, 485, 514, 493, 496, 416, 493, 416, 461, 231, 327, 293, 370, 288, 323, 348, 344, 320, 348, 320, 328,
    256, 224, 278, 256, 278, 318, 314, 288, 272, 314, 272, 305, 318, 278, 372, 323, 288, 314, 424, 371, 357, 424, 357, 416,
    433, 503, 541, 433, 541, 516, 371, 323, 314, 371, 314, 357, 328, 315, 279, 499, 424, 416, 334, 328, 279, 334, 279, 276,
    282, 251, 268, 348, 328, 334, 276, 279, 268, 276, 268, 257, 297, 324, 464, 478, 424, 499, 464, 324, 471, 460, 297, 464,
    324, 340, 471, 443, 449, 434, 296, 443, 434, 296, 434, 325, 343, 423, 397, 343, 397, 355, 355, 435, 456, 433, 443, 293,
    325, 434, 423, 325, 423, 343, 293, 443, 296, 224, 187, 320, 224, 320, 308, 496, 499, 416, 278, 224, 308, 187, 281, 317,
    187, 317, 320, 281, 321, 391, 281, 391, 317, 308, 320, 344, 372, 278, 344, 506, 387, 481, 320, 317, 332, 317, 391, 332,
    278, 308, 344, 507, 532, 464, 507, 464, 471, 481, 401, 480, 299, 290, 268, 305, 354, 359, 359, 354, 409, 359, 409, 414,
    414, 409, 461, 456, 485, 471, 483, 511, 523, 433, 516, 443, 332, 391, 352, 303, 384, 321, 375, 352, 436, 402, 480, 401,
    526, 486, 523, 436, 391, 451, 436, 451, 454, 486, 483, 523, 398, 436, 454, 515, 526, 542, 454, 451, 486, 454, 486, 488,
    451, 483, 486, 297, 298, 324, 263, 237, 251, 265, 327, 231, 454, 488, 526, 454, 526, 515, 488, 486, 526, 528, 527, 499,
    528, 499, 496, 524, 522, 481, 522, 506, 481, 527, 478, 499, 529, 528, 496, 529, 496, 493, 534, 507, 514, 527, 525, 478,
    532, 531, 495, 433, 412, 503, 529, 493, 492, 529, 492, 531, 257, 237, 248, 525, 524, 480, 525, 480, 478, 522, 521, 508,
    522, 508, 506, 502, 536, 503, 524, 481, 480, 541, 533, 512, 541, 512, 516, 321, 451, 391, 352, 391, 436, 384, 451, 321,
    375, 436, 398, 327, 433, 293, 268, 251, 237, 268, 237, 257, 409, 460, 461, 272, 248, 301, 272, 301, 305, 492, 495, 531,
    305, 301, 354, 257, 248, 272, 270, 291, 307, 270, 307, 277, 509, 498, 430, 509, 430, 431, 291, 329, 307, 291, 267, 304,
    304, 362, 381, 258, 271, 267, 258, 267, 291, 498, 472, 430, 412, 427, 503, 307, 329, 412, 502, 472, 498, 266, 270, 277,
    261, 258, 270, 261, 270, 266, 412, 329, 381, 502, 468, 472, 412, 381, 427, 282, 263, 251, 282, 265, 263, 324, 298, 340,
    503, 427, 468, 503, 468, 502, 264, 271, 258, 264, 258, 261, 270, 258, 291, 329, 304, 381, 291, 304, 329, 430, 427, 381,
    430, 381, 362, 472, 468, 427, 472, 427, 430, 290, 282, 268, 354, 301, 460, 354, 460, 409, 290, 300, 266, 290, 266, 282,
    265, 277, 327, 530, 509, 505, 282, 266, 277, 282, 277, 265, 520, 509, 530, 327, 412, 433, 299, 300, 290, 106, 95, 103,
    102, 98, 106, 145, 133, 130, 146, 132, 135, 229, 162, 181, 142, 128, 136, 146, 135, 161, 159, 144, 143, 242, 156, 168,
    159, 143, 151, 103, 95, 81, 125, 117, 137, 121, 123, 128, 121, 131, 119, 142, 136, 152, 137, 117, 129, 150, 161, 135,
    150, 135, 133, 151, 143, 141, 143, 137, 134, 143, 134, 141, 141, 134, 129, 141, 129, 140, 106, 98, 96, 186, 147, 146,
    186, 146, 162, 154, 151, 147, 157, 151, 154, 150, 145, 155, 158, 144, 159, 159, 151, 157, 141, 140, 147, 149, 145, 148,
    149, 148, 153, 153, 148, 142, 153, 142, 156, 152, 156, 142, 167, 155, 160, 162, 161, 181, 170, 163, 195, 126, 112, 122,
    112, 109, 122, 109, 111, 122, 117, 115, 129, 117, 106, 115, 112, 101, 109, 118, 104, 119, 123, 108, 124, 127, 114, 113,
    114, 103, 113, 122, 111, 120, 125, 116, 117, 116, 107, 117, 107, 106, 117, 121, 110, 123, 110, 105, 108, 133, 126, 122,
    137, 129, 134, 128, 131, 121, 143, 125, 137, 133, 122, 120, 133, 120, 130, 132, 127, 135, 138, 123, 124, 148, 139, 142,
    135, 127, 126, 135, 126, 133, 113, 103, 101, 113, 101, 112, 127, 113, 112, 127, 112, 126, 181, 161, 167, 155, 145, 149,
    148, 145, 139, 111, 104, 118, 120, 111, 118, 144, 152, 136, 144, 136, 138, 103, 81, 101, 220, 218, 160, 145, 130, 139,
    104, 105, 110, 119, 104, 110, 119, 110, 121, 150, 133, 145, 188, 156, 242, 142, 131, 128, 151, 141, 147, 136, 128, 123,
    136, 123, 138, 110, 108, 123, 242, 168, 158, 242, 158, 173, 138, 124, 125, 138, 125, 143, 108, 107, 116, 124, 108, 116,
    124, 116, 125, 146, 147, 140, 152, 144, 158, 144, 138, 143, 129, 127, 132, 106, 103, 114, 115, 106, 114, 129, 115, 114,
    129, 114, 127, 186, 162, 229, 140, 129, 132, 140, 132, 146, 355, 242, 173, 340, 298, 188, 340, 188, 242, 298, 297, 220,
    237, 263, 216, 237, 216, 213, 298, 220, 188, 343, 355, 173, 355, 340, 242, 263, 265, 229, 263, 229, 216, 265, 231, 225,
    265, 225, 229, 218, 220, 297, 218, 297, 248, 104, 83, 105, 108, 105, 89, 108, 89, 90, 107, 108, 90, 107, 90, 99,
    107, 99, 102, 91, 83, 104, 213, 218, 248, 213, 248, 237, 154, 147, 186, 160, 149, 153, 162, 146, 161, 156, 152, 168,
    155, 149, 160, 168, 152, 158, 139, 130, 131, 130, 118, 119, 130, 119, 131, 130, 120, 118, 139, 131, 142, 167, 160, 218,
    167, 218, 213, 188, 220, 160, 107, 102, 106, 111, 101, 91, 106, 96, 95, 109, 101, 111, 111, 91, 104, 92, 99, 90,
    77, 75, 60, 100, 97, 94, 80, 91, 78, 77, 90, 89, 77, 89, 75, 66, 76, 69, 66, 69, 64, 70, 64, 69,
    97, 68, 94, 94, 70, 93, 93, 70, 69, 16, 19, 17, 34, 47, 49, 34, 49, 35, 20, 17, 19, 16, 24, 20,
    16, 20, 19, 17, 20, 21, 29, 41, 45, 29, 45, 32, 21, 16, 17, 24, 16, 21, 54, 52, 48, 54, 55, 52,
    33, 53, 47, 33, 47, 34, 11, 7, 15, 7, 6, 15, 65, 64, 48, 61, 36, 62, 63, 65, 62, 66, 64, 65,
    66, 65, 63, 62, 36, 31, 105, 87, 88, 105, 88, 89, 80, 59, 71, 83, 91, 80, 80, 71, 83, 73, 57, 88,
    73, 88, 87, 75, 57, 60, 75, 89, 88, 75, 88, 57, 59, 57, 71, 71, 57, 73, 71, 73, 87, 71, 87, 83,
    105, 83, 87, 6, 14, 15, 2, 3, 9, 8, 2, 18, 8, 3, 2, 10, 3, 8, 18, 2, 9, 9, 3, 10,
    5, 1, 0, 55, 58, 51, 23, 15, 28, 4, 25, 27, 4, 27, 5, 37, 45, 57, 42, 36, 61, 42, 61, 60,
    68, 56, 58, 68, 97, 67, 67, 65, 68, 37, 57, 59, 37, 59, 49, 43, 57, 45, 41, 43, 45, 42, 46, 39,
    42, 39, 38, 50, 59, 80, 50, 80, 53, 44, 60, 57, 44, 57, 43, 46, 60, 44, 60, 46, 42, 59, 50, 49,
    53, 80, 78, 77, 60, 79, 90, 77, 79, 90, 79, 92, 60, 61, 67, 61, 62, 65, 61, 65, 67, 79, 60, 67,
    79, 67, 97, 92, 79, 97, 53, 78, 74, 53, 74, 47, 63, 43, 41, 39, 43, 63, 37, 49, 40, 49, 47, 40,
    41, 40, 66, 63, 41, 66, 31, 38, 63, 31, 63, 62, 38, 39, 63, 47, 74, 66, 47, 66, 40, 94, 68, 70,
    84, 101, 81, 78, 91, 84, 78, 84, 74, 74, 72, 66, 74, 84, 81, 74, 81, 72, 86, 69, 76, 69, 86, 95,
    93, 69, 95, 86, 76, 85, 95, 86, 85, 96, 94, 93, 94, 96, 98, 100, 94, 98, 92, 97, 99, 82, 85, 76,
    82, 76, 72, 72, 81, 82, 66, 72, 76, 95, 85, 81, 82, 81, 85, 99, 97, 102, 102, 97, 100, 102, 100, 98,
    95, 96, 93, 13, 26, 25, 13, 25, 4, 33, 50, 53, 35, 49, 50, 32, 45, 37, 32, 37, 30, 5, 27, 12,
    55, 54, 70, 68, 58, 55, 68, 55, 70, 48, 56, 65, 56, 68, 65, 54, 48, 64, 54, 64, 70, 4, 5, 0,
    12, 1, 5, 12, 0, 1, 13, 0, 12, 55, 51, 52, 48, 52, 56, 51, 56, 52, 51, 58, 56, 4, 0, 13,
    11, 6, 7, 6, 11, 14, 20, 35, 33, 21, 33, 34, 21, 34, 24, 24, 34, 35, 24, 35, 20, 20, 33, 21,
    35, 50, 33, 10, 30, 9, 9, 29, 18, 18, 29, 32, 18, 32, 8, 8, 32, 30, 8, 30, 10, 9, 30, 29,
    25, 44, 27, 25, 46, 44, 27, 44, 43, 28, 15, 14, 27, 43, 39, 26, 46, 25, 39, 46, 26, 12, 27, 26,
    12, 26, 13, 28, 14, 11, 22, 11, 15, 22, 15, 23, 40, 30, 37, 41, 29, 30, 41, 30, 40, 39, 26, 27,
    11, 22, 28, 23, 31, 36, 23, 36, 22, 22, 36, 42, 22, 42, 28, 28, 42, 38, 28, 38, 23, 23, 38, 31,
    91, 101, 84, 300, 264, 261, 300, 261, 266, 277, 307, 327, 520, 502, 498, 520, 498, 509, 327, 307, 412, 505, 509, 431,
    225, 186, 229, 343, 173, 170, 343, 170, 325, 216, 181, 167, 231, 163, 186, 231, 186, 225, 296, 195, 163, 296, 163, 231,
    216, 167, 213, 325, 170, 195, 325, 195, 296, 229, 181, 216, 173, 158, 159, 173, 159, 170, 160, 153, 188, 161, 150, 167,
    170, 159, 157, 170, 157, 163, 188, 153, 156, 167, 150, 155, 163, 157, 154, 163, 154, 186, 507, 534, 532, 727, 765, 772,
    833, 814, 785, 722, 775, 784, 722, 784, 713, 842, 832, 876, 619, 705, 712, 598, 625, 630, 598, 630, 609, 860, 838, 816,
    860, 816, 845, 709, 661, 693, 690, 751, 747, 690, 747, 692, 646, 691, 690, 646, 690, 625, 845, 816, 857, 692, 747, 696,
    816, 838, 796, 802, 751, 844, 643, 581, 587, 825, 858, 875, 776, 705, 737, 837, 827, 870, 837, 870, 877, 819, 858, 825,
    613, 667, 672, 871, 821, 809, 856, 886, 866, 882, 883, 880, 796, 709, 693, 705, 776, 745, 705, 745, 712, 739, 643, 653,
    725, 699, 697, 847, 842, 876, 847, 876, 881, 725, 697, 757, 720, 721, 678, 720, 678, 681, 764, 728, 721, 719, 770, 765,
    862, 820, 805, 661, 639, 615, 641, 617, 672, 641, 672, 678, 616, 617, 636, 702, 711, 647, 587, 581, 551, 587, 551, 564,
    855, 845, 857, 867, 868, 845, 867, 845, 855, 605, 589, 609, 605, 609, 619, 832, 852, 876, 708, 824, 832, 681, 673, 652,
    684, 732, 842, 684, 842, 676, 838, 811, 796, 654, 719, 689, 880, 883, 870, 625, 690, 692, 654, 711, 719, 883, 882, 865,
    883, 865, 862, 711, 777, 719, 875, 858, 871, 728, 737, 664, 728, 664, 665, 808, 877, 805, 721, 665, 678, 728, 665, 721,
    808, 837, 877, 858, 819, 821, 719, 777, 770, 871, 858, 821, 613, 620, 667, 691, 804, 751, 691, 751, 690, 765, 770, 808,
    765, 808, 805, 777, 773, 827, 777, 827, 837, 747, 751, 802, 709, 682, 639, 709, 639, 661, 732, 832, 842, 770, 777, 837,
    770, 837, 808, 877, 883, 862, 713, 784, 824, 713, 824, 708, 844, 867, 855, 844, 855, 802, 613, 617, 616, 877, 862, 805,
    615, 605, 632, 617, 613, 672, 589, 598, 609, 832, 824, 852, 812, 852, 824, 579, 576, 564, 579, 564, 557, 885, 866, 886,
    826, 878, 891, 826, 891, 834, 640, 646, 580, 640, 580, 593, 587, 564, 601, 601, 564, 576, 639, 576, 615, 813, 866, 804,
    709, 826, 744, 744, 826, 834, 744, 834, 739, 653, 587, 601, 653, 601, 682, 598, 589, 553, 598, 553, 561, 561, 553, 539,
    888, 889, 894, 894, 889, 895, 894, 895, 896, 748, 688, 670, 748, 670, 723, 723, 813, 748, 748, 813, 804, 748, 804, 688,
    889, 885, 886, 889, 886, 895, 646, 598, 561, 646, 561, 580, 773, 747, 802, 773, 802, 827, 773, 702, 696, 773, 696, 747,
    827, 802, 855, 827, 855, 870, 609, 630, 616, 857, 816, 825, 816, 776, 825, 619, 609, 611, 609, 616, 611, 539, 566, 561,
    813, 789, 856, 813, 856, 866, 566, 593, 580, 566, 580, 561, 723, 789, 813, 653, 643, 587, 870, 883, 877, 711, 773, 777,
    636, 617, 641, 647, 711, 654, 664, 636, 641, 551, 538, 564, 564, 538, 557, 891, 894, 896, 878, 894, 891, 878, 888, 894,
    553, 557, 539, 553, 579, 557, 589, 579, 553, 882, 875, 871, 882, 871, 865, 664, 641, 665, 708, 832, 732, 681, 652, 699,
    632, 605, 619, 665, 641, 678, 862, 809, 820, 865, 871, 809, 865, 809, 862, 868, 860, 845, 868, 888, 860, 691, 688, 804,
    878, 811, 838, 661, 615, 632, 866, 867, 844, 888, 878, 838, 888, 838, 860, 820, 814, 833, 689, 719, 727, 805, 820, 833,
    678, 672, 673, 678, 673, 681, 820, 809, 814, 764, 721, 720, 719, 765, 727, 725, 720, 699, 772, 805, 803, 699, 720, 681,
    772, 765, 805, 803, 805, 833, 857, 875, 882, 619, 636, 664, 619, 664, 705, 737, 705, 664, 647, 620, 618, 855, 880, 870,
    696, 702, 647, 611, 616, 636, 611, 636, 619, 857, 882, 880, 857, 880, 855, 711, 702, 773, 825, 875, 857, 630, 618, 616,
    850, 830, 853, 803, 840, 848, 840, 850, 848, 663, 652, 668, 727, 772, 775, 727, 775, 722, 881, 863, 884, 662, 633, 658,
    694, 716, 675, 694, 675, 658, 852, 853, 876, 757, 697, 716, 849, 836, 798, 663, 676, 662, 853, 863, 881, 830, 785, 836,
    676, 669, 649, 676, 649, 633, 785, 757, 836, 735, 766, 716, 735, 694, 717, 680, 732, 684, 663, 680, 684, 663, 684, 676,
    876, 853, 881, 850, 853, 852, 848, 852, 812, 848, 850, 852, 663, 668, 680, 735, 716, 694, 784, 775, 812, 784, 812, 824,
    662, 676, 633, 716, 697, 675, 859, 847, 881, 863, 836, 849, 853, 830, 863, 699, 663, 662, 699, 662, 697, 863, 849, 884,
    833, 785, 830, 697, 662, 675, 833, 850, 840, 803, 833, 840, 652, 673, 668, 699, 652, 663, 833, 830, 850, 775, 772, 812,
    863, 830, 836, 812, 772, 803, 812, 803, 848, 633, 657, 658, 673, 727, 668, 651, 657, 679, 694, 651, 679, 675, 662, 658,
    815, 798, 757, 815, 757, 766, 851, 849, 798, 766, 735, 717, 717, 694, 679, 828, 851, 798, 649, 657, 633, 757, 716, 766,
    859, 881, 861, 717, 774, 766, 822, 828, 815, 774, 822, 815, 828, 861, 851, 881, 884, 861, 822, 754, 746, 754, 717, 746,
    861, 828, 859, 746, 700, 859, 884, 849, 851, 884, 851, 861, 669, 700, 649, 746, 717, 700, 668, 727, 722, 618, 613, 616,
    672, 689, 727, 680, 708, 732, 620, 647, 654, 630, 696, 647, 630, 647, 618, 688, 593, 670, 688, 640, 593, 668, 722, 713,
    668, 713, 680, 680, 713, 708, 672, 727, 673, 625, 692, 630, 630, 692, 696, 667, 654, 689, 667, 689, 672, 649, 700, 679,
    649, 679, 657, 842, 700, 669, 842, 669, 676, 842, 847, 700, 717, 679, 700, 815, 828, 798, 766, 774, 815, 651, 658, 657,
    796, 693, 745, 712, 693, 632, 796, 745, 816, 745, 693, 712, 661, 632, 693, 632, 619, 712, 645, 606, 572, 674, 606, 645,
    745, 776, 816, 785, 725, 757, 809, 764, 720, 809, 720, 814, 751, 804, 844, 819, 776, 737, 825, 776, 819, 653, 744, 739,
    682, 744, 653, 682, 709, 744, 620, 654, 667, 821, 764, 809, 796, 811, 709, 821, 728, 764, 814, 720, 725, 814, 725, 785,
    847, 859, 700, 757, 798, 836, 828, 822, 746, 859, 828, 746, 754, 822, 774, 717, 754, 774, 557, 538, 539, 869, 818, 807,
    873, 869, 807, 691, 646, 640, 691, 640, 688, 589, 605, 579, 625, 598, 646, 868, 867, 885, 868, 885, 889, 888, 868, 889,
    682, 601, 639, 709, 811, 826, 601, 576, 639, 811, 878, 826, 867, 866, 885, 605, 615, 576, 605, 576, 579, 819, 737, 728,
    819, 728, 821, 658, 651, 694, 804, 866, 844, 618, 620, 613, 331, 287, 294, 227, 273, 244, 336, 345, 275, 336, 275, 285,
    217, 184, 228, 438, 346, 353, 458, 448, 428, 458, 428, 432, 199, 214, 243, 199, 243, 221, 349, 364, 396, 367, 365, 310,
    367, 310, 306, 411, 432, 367, 411, 367, 366, 214, 202, 243, 365, 361, 310, 243, 262, 221, 255, 215, 306, 415, 469, 474,
    235, 185, 201, 284, 322, 353, 223, 183, 190, 223, 190, 233, 241, 235, 201, 444, 386, 390, 189, 249, 239, 203, 193, 174,
    178, 180, 177, 262, 364, 349, 353, 346, 312, 353, 312, 284, 319, 404, 415, 333, 360, 358, 212, 179, 184, 212, 184, 217,
    333, 302, 360, 338, 377, 380, 338, 380, 337, 295, 337, 330, 339, 294, 289, 197, 252, 240, 396, 442, 419, 417, 380, 386,
    417, 386, 440, 441, 422, 440, 356, 410, 347, 469, 491, 504, 469, 504, 474, 204, 202, 214, 192, 204, 214, 192, 214, 191,
    452, 438, 448, 452, 448, 467, 228, 184, 207, 350, 228, 236, 377, 405, 385, 373, 382, 217, 373, 217, 326, 221, 262, 247,
    403, 368, 339, 180, 190, 177, 432, 365, 367, 403, 339, 347, 177, 197, 194, 177, 194, 178, 347, 339, 283, 185, 189, 201,
    330, 392, 393, 330, 393, 322, 250, 252, 183, 337, 380, 392, 330, 337, 392, 250, 183, 223, 201, 239, 241, 339, 289, 283,
    189, 239, 201, 444, 390, 437, 366, 367, 306, 366, 306, 253, 294, 252, 250, 294, 250, 289, 283, 223, 233, 283, 233, 286,
    310, 255, 306, 349, 396, 419, 349, 419, 376, 326, 217, 228, 289, 250, 223, 289, 223, 283, 183, 197, 177, 345, 350, 236,
    345, 236, 275, 215, 255, 204, 215, 204, 192, 444, 441, 440, 183, 252, 197, 442, 426, 452, 440, 386, 444, 467, 448, 458,
    228, 207, 236, 246, 236, 207, 476, 497, 491, 476, 491, 479, 175, 174, 193, 234, 169, 182, 234, 226, 169, 418, 463, 475,
    418, 475, 411, 469, 455, 491, 455, 479, 491, 419, 442, 479, 245, 253, 193, 349, 313, 234, 313, 319, 226, 313, 226, 234,
    404, 455, 469, 404, 376, 455, 458, 500, 467, 458, 494, 500, 494, 518, 500, 172, 166, 171, 166, 165, 171, 166, 164, 165,
    309, 335, 388, 309, 388, 369, 335, 309, 245, 309, 369, 253, 309, 253, 245, 171, 165, 174, 171, 174, 175, 411, 475, 494,
    411, 494, 458, 286, 233, 255, 286, 255, 310, 286, 310, 361, 286, 361, 356, 233, 190, 204, 233, 204, 255, 448, 441, 428,
    202, 235, 243, 243, 235, 284, 438, 446, 448, 448, 446, 441, 518, 494, 489, 245, 193, 203, 245, 203, 269, 489, 494, 475,
    489, 475, 463, 335, 245, 269, 404, 469, 415, 190, 183, 177, 347, 283, 286, 422, 417, 440, 410, 403, 347, 393, 417, 422,
    504, 491, 519, 491, 497, 519, 169, 164, 166, 182, 169, 166, 182, 166, 172, 500, 518, 497, 500, 497, 476, 467, 500, 476,
    178, 194, 189, 178, 189, 185, 393, 392, 417, 350, 326, 228, 377, 358, 405, 426, 438, 452, 392, 380, 417, 197, 240, 249,
    194, 197, 249, 194, 249, 189, 191, 214, 199, 191, 199, 172, 366, 253, 369, 182, 221, 247, 396, 426, 442, 193, 215, 192,
    172, 199, 221, 172, 221, 182, 240, 227, 244, 368, 331, 339, 252, 227, 240, 380, 377, 385, 380, 385, 386, 240, 244, 249,
    295, 338, 337, 339, 331, 294, 333, 358, 338, 287, 254, 252, 358, 377, 338, 287, 252, 294, 254, 227, 252, 202, 178, 185,
    438, 353, 393, 438, 393, 422, 322, 393, 353, 410, 439, 437, 204, 190, 180, 361, 410, 356, 446, 438, 422, 446, 422, 441,
    202, 204, 180, 202, 180, 178, 347, 286, 356, 235, 202, 185, 428, 441, 439, 209, 206, 230, 254, 211, 219, 219, 211, 209,
    394, 389, 405, 331, 336, 285, 331, 285, 287, 179, 176, 196, 395, 399, 425, 363, 399, 383, 363, 383, 342, 207, 184, 206,
    302, 342, 360, 210, 259, 222, 394, 395, 382, 206, 179, 196, 230, 222, 273, 382, 425, 408, 273, 222, 302, 342, 292, 341,
    378, 373, 326, 394, 382, 373, 394, 373, 378, 184, 179, 206, 209, 207, 206, 211, 246, 207, 211, 207, 209, 394, 378, 389,
    341, 363, 342, 275, 236, 246, 275, 246, 285, 395, 425, 382, 342, 383, 360, 200, 179, 212, 196, 210, 222, 206, 196, 230,
    358, 360, 395, 358, 395, 394, 196, 176, 210, 227, 230, 273, 360, 383, 395, 227, 219, 209, 254, 219, 227, 405, 389, 385,
    358, 394, 405, 227, 209, 230, 285, 246, 287, 196, 222, 230, 246, 211, 254, 246, 254, 287, 425, 399, 400, 385, 389, 331,
    406, 379, 400, 363, 379, 406, 383, 399, 395, 274, 292, 302, 274, 302, 259, 208, 259, 210, 341, 379, 363, 232, 259, 208,
    408, 425, 400, 302, 292, 342, 200, 198, 179, 341, 292, 260, 238, 274, 232, 260, 274, 238, 232, 208, 198, 179, 198, 176,
    238, 311, 280, 232, 200, 238, 341, 280, 311, 198, 200, 232, 311, 200, 316, 176, 208, 210, 176, 198, 208, 382, 408, 316,
    389, 336, 331, 439, 441, 444, 386, 331, 368, 378, 326, 350, 437, 403, 410, 428, 439, 410, 428, 410, 361, 369, 388, 463,
    369, 463, 418, 389, 378, 345, 389, 345, 336, 378, 350, 345, 386, 385, 331, 432, 428, 365, 428, 361, 365, 390, 368, 403,
    390, 386, 368, 408, 400, 374, 408, 374, 316, 217, 382, 316, 217, 316, 212, 311, 316, 374, 374, 379, 341, 374, 341, 311,
    400, 379, 374, 274, 259, 232, 292, 274, 260, 406, 400, 399, 262, 312, 364, 346, 426, 364, 262, 243, 312, 312, 346, 364,
    396, 364, 426, 426, 346, 438, 413, 483, 451, 384, 413, 451, 312, 243, 284, 273, 302, 333, 249, 244, 338, 249, 338, 295,
    306, 215, 253, 241, 322, 284, 235, 241, 284, 404, 319, 313, 376, 404, 313, 376, 313, 349, 437, 390, 403, 239, 249, 295,
    262, 349, 247, 239, 295, 330, 244, 273, 333, 244, 333, 338, 212, 316, 200, 302, 222, 259, 200, 311, 238, 280, 260, 238,
    341, 260, 280, 497, 518, 519, 366, 369, 418, 366, 418, 411, 467, 476, 452, 432, 411, 458, 191, 171, 175, 191, 175, 192,
    172, 171, 191, 376, 419, 455, 349, 234, 247, 455, 419, 479, 247, 234, 182, 192, 175, 193, 452, 476, 479, 452, 479, 442,
    241, 239, 330, 241, 330, 322, 399, 363, 406, 253, 215, 193, 439, 444, 437, 707, 549, 671, 506, 351, 387,
};
const unsigned char hero_f_c0_l0_col[6045] = {
    171, 122, 84, 171, 122, 84, 173, 126, 86, 169, 119, 82, 169, 120, 83, 169, 121, 83, 170, 123, 85, 171, 122, 84,
    173, 126, 86, 171, 122, 84, 173, 126, 86, 173, 127, 87, 173, 126, 87, 165, 112, 76, 167, 114, 79, 173, 126, 86,
    173, 126, 86, 171, 123, 84, 168, 120, 82, 168, 120, 82, 169, 120, 83, 168, 119, 82, 168, 117, 81, 170, 120, 83,
    172, 125, 86, 169, 121, 83, 169, 120, 83, 171, 124, 85, 169, 119, 82, 170, 122, 84, 169, 118, 81, 170, 121, 83,
    172, 124, 85, 172, 125, 85, 170, 121, 84, 172, 124, 86, 168, 118, 80, 169, 119, 82, 169, 115, 80, 170, 120, 83,
    172, 122, 84, 169, 120, 82, 168, 118, 81, 166, 112, 77, 170, 117, 80, 172, 123, 85, 172, 123, 85, 169, 117, 83,
    168, 119, 87, 168, 114, 80, 170, 121, 84, 171, 121, 84, 169, 117, 84, 168, 117, 85, 168, 118, 87, 171, 124, 85,
    167, 112, 78, 167, 113, 79, 171, 122, 84, 168, 116, 80, 169, 121, 84, 169, 121, 83, 170, 121, 84, 170, 121, 84,
    170, 117, 81, 168, 113, 79, 168, 113, 78, 169, 115, 80, 167, 112, 78, 168, 112, 78, 168, 112, 78, 167, 119, 86,
    169, 117, 81, 168, 117, 85, 169, 121, 87, 169, 120, 83, 171, 122, 84, 168, 114, 79, 169, 118, 86, 169, 120, 88,
    167, 119, 86, 169, 117, 81, 167, 120, 90, 167, 120, 88, 168, 119, 86, 168, 119, 86, 167, 119, 87, 167, 119, 87,
    168, 115, 80, 168, 114, 80, 169, 117, 81, 169, 118, 81, 169, 117, 81, 165, 108, 75, 165, 109, 75, 168, 112, 78,
    169, 117, 81, 171, 122, 84, 171, 122, 84, 168, 117, 85, 167, 118, 87, 171, 122, 84, 166, 110, 76, 168, 114, 79,
    168, 115, 80, 167, 119, 88, 169, 119, 86, 168, 117, 87, 169, 112, 78, 170, 120, 83, 168, 112, 78, 169, 116, 80,
    169, 115, 80, 170, 122, 84, 169, 114, 79, 168, 113, 78, 167, 112, 78, 169, 116, 80, 171, 123, 85, 167, 111, 77,
    165, 109, 76, 168, 114, 82, 167, 112, 78, 168, 113, 79, 168, 113, 79, 170, 120, 83, 169, 116, 80, 170, 119, 83,
    168, 115, 80, 170, 118, 82, 170, 120, 83, 168, 120, 83, 170, 122, 84, 170, 122, 84, 171, 123, 85, 171, 124, 85,
    171, 121, 84, 170, 122, 84, 170, 122, 84, 169, 121, 83, 171, 123, 85, 170, 119, 83, 170, 118, 82, 168, 115, 79,
    170, 117, 82, 170, 119, 82, 170, 119, 82, 169, 119, 83, 170, 119, 82, 169, 117, 81, 169, 118, 82, 170, 120, 83,
    169, 117, 82, 169, 118, 82, 169, 118, 82, 170, 121, 83, 169, 118, 82, 168, 115, 81, 168, 119, 87, 169, 120, 88,
    168, 119, 88, 168, 119, 88, 171, 122, 84, 170, 119, 82, 171, 123, 85, 169, 117, 81, 169, 117, 81, 166, 112, 78,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 170, 120, 83, 168, 115, 80, 170, 118, 81, 170, 117, 81,
    171, 120, 83, 170, 119, 82, 168, 110, 77, 170, 117, 81, 168, 116, 80, 169, 117, 81, 169, 117, 81, 168, 122, 89,
    168, 122, 89, 166, 112, 78, 165, 111, 77, 169, 120, 83, 170, 120, 83, 167, 114, 79, 167, 116, 84, 165, 116, 85,
    170, 120, 83, 169, 117, 81, 169, 116, 81, 171, 124, 85, 167, 117, 86, 166, 117, 86, 168, 111, 78, 169, 117, 81,
    166, 119, 87, 168, 119, 85, 169, 118, 82, 169, 121, 84, 170, 118, 82, 169, 116, 81, 169, 118, 81, 167, 113, 78,
    171, 124, 85, 167, 117, 86, 167, 117, 86, 169, 117, 84, 168, 117, 84, 168, 116, 84, 168, 118, 87, 168, 118, 87,
    168, 113, 80, 170, 127, 93, 170, 128, 93, 170, 124, 88, 171, 125, 89, 168, 117, 82, 170, 126, 91, 170, 126, 91,
    171, 127, 92, 170, 124, 88, 169, 122, 89, 169, 125, 90, 168, 119, 85, 168, 122, 88, 169, 122, 87, 169, 122, 88,
    170, 127, 92, 169, 118, 84, 169, 122, 88, 171, 128, 93, 171, 126, 88, 169, 123, 88, 170, 125, 90, 167, 108, 77,
    167, 108, 76, 170, 119, 82, 170, 125, 90, 169, 118, 84, 169, 119, 87, 170, 124, 88, 171, 127, 91, 171, 126, 89,
    170, 128, 93, 170, 126, 92, 169, 124, 91, 168, 113, 82, 169, 116, 81, 169, 117, 81, 168, 113, 82, 168, 114, 82,
    172, 125, 86, 170, 118, 82, 169, 123, 90, 172, 125, 86, 167, 121, 88, 168, 119, 85, 168, 112, 78, 167, 117, 86,
    169, 121, 87, 172, 124, 86, 167, 114, 81, 167, 111, 77, 171, 122, 84, 168, 111, 77, 167, 110, 77, 169, 114, 79,
    171, 121, 84, 165, 108, 75, 171, 123, 85, 169, 117, 81, 171, 123, 85, 167, 110, 76, 172, 124, 85, 170, 121, 84,
    170, 120, 84, 171, 121, 84, 171, 120, 83, 166, 109, 76, 165, 108, 75, 172, 123, 85, 170, 121, 84, 171, 122, 84,
    170, 118, 81, 170, 119, 82, 169, 118, 82, 169, 116, 81, 169, 117, 81, 171, 121, 84, 171, 123, 85, 166, 109, 76,
    171, 122, 85, 171, 123, 85, 170, 119, 82, 168, 111, 77, 167, 110, 76, 170, 117, 81, 169, 117, 81, 170, 119, 82,
    167, 110, 77, 168, 112, 78, 169, 119, 82, 168, 111, 77, 168, 111, 77, 169, 112, 78, 170, 120, 83, 171, 120, 83,
    168, 111, 77, 170, 119, 82, 171, 121, 84, 168, 112, 78, 168, 111, 77, 169, 113, 79, 171, 123, 85, 171, 122, 84,
    171, 122, 84, 171, 120, 84, 171, 121, 84, 168, 111, 78, 171, 122, 84, 170, 121, 84, 172, 124, 85, 168, 112, 78,
    169, 113, 78, 168, 111, 78, 171, 123, 85, 170, 117, 81, 167, 110, 77, 168, 111, 77, 168, 111, 77, 168, 111, 77,
    168, 111, 77, 168, 111, 77, 167, 110, 77, 166, 109, 76, 169, 113, 78, 170, 117, 81, 169, 116, 80, 171, 123, 85,
    171, 122, 84, 168, 111, 77, 169, 113, 79, 169, 114, 79, 170, 120, 83, 170, 120, 83, 170, 120, 83, 166, 109, 75,
    169, 117, 81, 171, 121, 84, 171, 121, 83, 171, 122, 85, 171, 121, 84, 171, 121, 84, 170, 120, 83, 170, 119, 83,
    172, 125, 86, 172, 124, 86, 171, 122, 84, 171, 122, 84, 171, 123, 85, 169, 116, 80, 171, 122, 84, 172, 125, 86,
    169, 113, 79, 168, 111, 77, 169, 114, 79, 169, 117, 81, 170, 118, 82, 169, 117, 81, 168, 112, 78, 169, 114, 79,
    171, 122, 84, 170, 119, 82, 170, 118, 81, 169, 117, 81, 168, 111, 78, 167, 110, 77, 169, 115, 80, 171, 123, 85,
    171, 121, 84, 169, 111, 78, 168, 111, 78, 168, 112, 78, 168, 112, 78, 169, 114, 80, 169, 115, 80, 170, 121, 84,
    171, 123, 85, 171, 122, 85, 172, 123, 85, 171, 123, 85, 172, 123, 85, 170, 120, 83, 168, 112, 78, 168, 111, 77,
    170, 120, 83, 168, 111, 77, 168, 112, 78, 171, 122, 84, 167, 110, 76, 171, 122, 84, 170, 118, 82, 170, 117, 81,
    169, 116, 80, 169, 113, 78, 170, 120, 83, 168, 111, 77, 168, 112, 78, 169, 116, 80, 171, 123, 85, 169, 116, 81,
    169, 116, 80, 169, 115, 80, 170, 118, 82, 171, 123, 85, 173, 125, 86, 172, 123, 85, 173, 124, 85, 173, 125, 86,
    171, 121, 84, 168, 112, 77, 168, 112, 77, 169, 113, 77, 172, 122, 84, 170, 116, 80, 170, 114, 78, 181, 127, 93,
    178, 124, 90, 169, 116, 80, 168, 112, 78, 172, 114, 81, 173, 120, 84, 167, 114, 79, 167, 114, 79, 170, 114, 79,
    170, 115, 79, 167, 113, 78, 169, 113, 77, 171, 119, 82, 170, 114, 79, 183, 129, 93, 168, 111, 77, 166, 108, 75,
    167, 112, 77, 167, 111, 77, 171, 120, 82, 167, 113, 78, 166, 110, 76, 168, 112, 77, 168, 112, 77, 169, 116, 80,
    170, 120, 83, 170, 119, 83, 173, 123, 85, 170, 120, 83, 173, 124, 86, 170, 119, 83, 173, 123, 85, 173, 125, 86,
    173, 123, 85, 170, 120, 84, 173, 124, 86, 173, 124, 86, 170, 119, 83, 173, 123, 85, 169, 118, 82, 173, 124, 85,
    171, 119, 82, 168, 111, 77, 167, 112, 78, 182, 127, 93, 182, 127, 93, 168, 114, 79, 171, 118, 83, 178, 123, 91,
    186, 133, 93, 160, 104, 72, 160, 104, 72, 171, 115, 80, 171, 116, 81, 172, 120, 83, 171, 119, 83, 172, 121, 84,
    173, 126, 86, 173, 125, 86, 173, 122, 85, 172, 119, 83, 170, 119, 82, 171, 120, 83, 167, 112, 77, 165, 109, 75,
    164, 109, 74, 166, 111, 76, 173, 123, 85, 173, 124, 85, 171, 119, 82, 171, 120, 83, 171, 120, 82, 168, 115, 80,
    169, 116, 80, 173, 122, 84, 173, 126, 86, 173, 126, 86, 171, 122, 84, 174, 126, 87, 171, 121, 83, 170, 119, 82,
    174, 127, 87, 174, 126, 87, 174, 126, 87, 170, 115, 79, 171, 118, 80, 167, 111, 76, 168, 112, 77, 168, 112, 77,
    169, 113, 77, 166, 111, 76, 168, 112, 77, 170, 113, 78, 170, 113, 78, 171, 117, 82, 172, 121, 84, 169, 115, 79,
    172, 120, 83, 170, 119, 82, 170, 114, 78, 170, 114, 79, 169, 114, 79, 169, 113, 78, 170, 116, 80, 170, 116, 80,
    169, 114, 78, 167, 113, 78, 168, 113, 78, 168, 114, 79, 171, 121, 84, 174, 127, 87, 168, 112, 77, 167, 110, 76,
    167, 110, 77, 167, 111, 76, 166, 110, 76, 167, 110, 77, 172, 124, 85, 170, 121, 84, 173, 126, 87, 167, 111, 77,
    168, 115, 80, 166, 114, 79, 173, 122, 84, 169, 117, 80, 171, 118, 82, 171, 118, 82, 165, 111, 76, 171, 117, 80,
    171, 118, 82, 171, 119, 83, 170, 118, 81, 171, 120, 83, 170, 116, 80, 176, 120, 87, 167, 112, 78, 167, 110, 76,
    167, 110, 77, 168, 113, 78, 178, 123, 91, 169, 113, 78, 186, 133, 93, 186, 133, 93, 168, 114, 79, 180, 126, 93,
    170, 114, 79, 170, 115, 80, 170, 115, 80, 170, 115, 80, 168, 112, 78, 172, 120, 83, 171, 119, 83, 166, 112, 77,
    167, 113, 78, 166, 112, 78, 171, 117, 82, 171, 116, 81, 167, 113, 78, 168, 111, 77, 172, 119, 83, 170, 120, 83,
    170, 117, 81, 166, 111, 76, 167, 117, 80, 165, 112, 77, 166, 110, 76, 166, 111, 77, 172, 119, 83, 164, 109, 76,
    168, 112, 78, 170, 114, 79, 165, 109, 76, 165, 109, 75, 165, 110, 76, 171, 119, 83, 169, 115, 80, 168, 113, 78,
    170, 117, 82, 172, 119, 83, 160, 107, 73, 159, 104, 71, 170, 117, 81, 168, 116, 83, 167, 116, 84, 170, 125, 91,
    169, 123, 89, 169, 123, 89, 168, 122, 89, 168, 118, 83, 169, 116, 81, 172, 124, 85, 171, 122, 85, 167, 109, 77,
    169, 117, 81, 170, 120, 83, 170, 121, 83, 171, 122, 84, 167, 110, 76, 171, 124, 85, 171, 123, 85, 168, 111, 78,
    168, 115, 80, 168, 116, 81, 169, 116, 81, 167, 110, 76, 169, 118, 82, 169, 119, 82, 170, 118, 82, 167, 110, 76,
    170, 122, 84, 171, 121, 84, 170, 119, 83, 169, 119, 82, 171, 122, 84, 173, 126, 86, 171, 122, 84, 168, 119, 82,
    169, 120, 83, 169, 121, 83, 170, 123, 84, 173, 126, 86, 171, 122, 84, 173, 126, 86, 171, 122, 84, 173, 126, 87,
    173, 127, 87, 167, 114, 79, 167, 116, 79, 173, 126, 86, 173, 126, 86, 171, 123, 84, 168, 120, 82, 169, 120, 82,
    171, 123, 85, 170, 120, 83, 168, 119, 82, 170, 120, 82, 169, 117, 81, 172, 125, 86, 169, 121, 84, 171, 124, 85,
    169, 120, 83, 170, 122, 84, 168, 119, 82, 170, 121, 83, 168, 118, 81, 170, 120, 82, 172, 124, 85, 172, 124, 85,
    172, 125, 85, 170, 120, 82, 173, 124, 86, 170, 121, 84, 170, 121, 83, 169, 119, 82, 171, 122, 83, 169, 115, 80,
    170, 119, 83, 171, 121, 84, 171, 122, 84, 169, 120, 82, 167, 118, 81, 170, 117, 80, 172, 123, 85, 168, 119, 87,
    169, 117, 83, 168, 114, 79, 170, 121, 84, 170, 121, 84, 169, 118, 84, 168, 118, 87, 168, 117, 85, 171, 123, 85,
    167, 113, 79, 167, 112, 78, 171, 122, 84, 168, 115, 80, 169, 120, 83, 169, 121, 83, 170, 121, 84, 170, 121, 84,
    170, 117, 81, 168, 113, 78, 168, 113, 79, 169, 115, 80, 167, 112, 78, 168, 112, 78, 168, 112, 78, 167, 119, 86,
    168, 117, 85, 169, 122, 90, 169, 120, 83, 171, 122, 84, 168, 114, 79, 169, 120, 88, 169, 118, 86, 167, 119, 86,
    169, 117, 81, 170, 118, 82, 168, 119, 86, 167, 120, 87, 168, 119, 86, 167, 119, 87, 167, 119, 87, 168, 115, 80,
    168, 114, 79, 169, 118, 81, 169, 117, 81, 169, 117, 81, 165, 109, 75, 165, 108, 75, 167, 112, 78, 169, 117, 81,
    171, 122, 84, 171, 122, 84, 168, 119, 87, 168, 117, 85, 170, 120, 83, 166, 110, 76, 168, 115, 80, 167, 112, 78,
    169, 119, 86, 167, 119, 88, 168, 112, 78, 168, 117, 86, 170, 120, 83, 168, 112, 78, 169, 115, 80, 169, 116, 80,
    170, 122, 85, 170, 123, 84, 168, 112, 78, 169, 114, 79, 166, 111, 77, 169, 116, 80, 167, 110, 77, 165, 108, 75,
    168, 114, 82, 167, 112, 78, 168, 113, 79, 168, 113, 79, 170, 120, 83, 169, 116, 80, 170, 119, 83, 170, 118, 82,
    170, 120, 83, 168, 120, 83, 170, 122, 84, 170, 122, 84, 171, 124, 85, 171, 123, 85, 171, 121, 84, 170, 122, 84,
    169, 121, 83, 170, 122, 84, 171, 123, 85, 169, 118, 82, 170, 119, 83, 168, 115, 79, 169, 118, 82, 170, 119, 82,
    170, 119, 82, 170, 119, 83, 169, 119, 83, 169, 117, 81, 169, 118, 82, 170, 120, 83, 169, 117, 82, 169, 118, 82,
    169, 118, 82, 170, 120, 83, 171, 121, 83, 169, 118, 82, 167, 115, 81, 168, 119, 87, 168, 119, 88, 169, 120, 88,
    169, 119, 88, 171, 122, 84, 170, 119, 82, 171, 123, 85, 169, 117, 81, 169, 117, 81, 166, 112, 78, 169, 117, 81,
    169, 117, 81, 169, 117, 81, 169, 117, 81, 170, 120, 83, 167, 115, 80, 167, 115, 80, 170, 118, 81, 170, 118, 81,
    171, 120, 83, 170, 119, 82, 168, 110, 77, 169, 116, 81, 169, 118, 81, 167, 116, 80, 170, 117, 81, 165, 111, 77,
    166, 112, 78, 169, 120, 83, 170, 120, 83, 167, 114, 79, 166, 116, 85, 167, 116, 84, 170, 120, 83, 169, 117, 81,
    169, 116, 81, 171, 124, 86, 167, 117, 86, 167, 117, 86, 168, 111, 78, 169, 117, 81, 169, 118, 81, 168, 119, 85,
    167, 119, 87, 171, 123, 84, 169, 119, 82, 169, 121, 84, 169, 122, 84, 170, 118, 82, 169, 116, 81, 169, 118, 81,
    168, 113, 79, 171, 124, 85, 167, 117, 86, 166, 116, 86, 169, 117, 84, 168, 117, 86, 168, 117, 84, 168, 118, 87,
    168, 118, 87, 168, 114, 81, 171, 125, 89, 170, 124, 88, 168, 117, 82, 168, 117, 82, 170, 126, 91, 170, 126, 91,
    171, 126, 90, 168, 121, 89, 170, 124, 88, 169, 124, 90, 171, 127, 91, 171, 126, 89, 168, 123, 90, 169, 122, 88,
    169, 122, 88, 169, 118, 84, 171, 126, 88, 169, 125, 91, 171, 126, 90, 168, 109, 77, 167, 108, 76, 170, 119, 82,
    170, 126, 91, 170, 125, 90, 168, 119, 87, 169, 118, 84, 170, 124, 88, 171, 127, 91, 171, 126, 89, 170, 127, 93,
    170, 127, 93, 170, 126, 91, 170, 126, 91, 168, 113, 82, 169, 117, 81, 169, 116, 81, 168, 114, 82, 168, 113, 82,
    170, 118, 82, 168, 119, 85, 167, 117, 86, 168, 112, 78, 169, 121, 87, 172, 124, 86, 167, 114, 81, 167, 111, 77,
    171, 121, 84, 168, 111, 77, 167, 110, 77, 169, 114, 79, 171, 121, 84, 165, 108, 75, 171, 123, 85, 169, 117, 81,
    171, 123, 85, 167, 110, 76, 172, 124, 85, 170, 121, 84, 170, 121, 84, 171, 121, 84, 170, 121, 83, 165, 108, 75,
    166, 109, 75, 172, 123, 85, 171, 122, 84, 170, 121, 84, 170, 119, 82, 170, 118, 81, 169, 118, 82, 169, 117, 81,
    169, 116, 81, 171, 122, 84, 171, 123, 85, 166, 108, 75, 171, 122, 84, 171, 123, 85, 170, 119, 82, 167, 110, 76,
    168, 111, 77, 169, 117, 81, 170, 117, 81, 170, 119, 82, 167, 110, 77, 168, 112, 78, 169, 118, 82, 168, 111, 77,
    168, 111, 77, 169, 112, 78, 170, 120, 83, 171, 120, 83, 168, 111, 77, 170, 119, 82, 171, 121, 84, 168, 112, 78,
    168, 111, 77, 169, 114, 79, 171, 123, 85, 171, 122, 84, 171, 122, 84, 171, 120, 84, 171, 121, 84, 168, 111, 78,
    171, 121, 84, 170, 122, 84, 172, 124, 85, 169, 112, 78, 168, 112, 78, 168, 111, 77, 171, 123, 85, 170, 118, 81,
    168, 111, 77, 167, 110, 77, 168, 111, 77, 168, 111, 77, 168, 111, 77, 168, 111, 77, 167, 110, 76, 166, 109, 76,
    168, 113, 78, 170, 117, 81, 169, 116, 80, 171, 122, 84, 171, 122, 85, 168, 111, 77, 169, 113, 79, 169, 114, 79,
    171, 120, 83, 170, 120, 83, 170, 120, 83, 165, 108, 75, 169, 117, 81, 171, 121, 84, 171, 121, 83, 171, 121, 84,
    171, 122, 85, 171, 121, 84, 170, 119, 83, 170, 120, 83, 172, 124, 86, 172, 125, 86, 171, 122, 84, 171, 122, 84,
    171, 123, 85, 169, 116, 80, 171, 122, 84, 172, 125, 86, 168, 113, 79, 168, 111, 77, 169, 114, 79, 170, 118, 82,
    169, 116, 81, 169, 117, 81, 169, 114, 79, 168, 112, 78, 171, 122, 84, 170, 118, 81, 170, 119, 82, 169, 117, 81,
    168, 111, 78, 167, 110, 76, 169, 115, 80, 171, 123, 85, 171, 121, 84, 168, 111, 78, 169, 111, 78, 168, 112, 78,
    168, 112, 78, 169, 115, 80, 169, 114, 80, 170, 121, 84, 171, 122, 85, 171, 122, 85, 171, 123, 85, 171, 123, 85,
    172, 124, 85, 170, 120, 83, 168, 111, 77, 168, 111, 77, 170, 120, 83, 168, 111, 77, 168, 112, 78, 171, 122, 84,
    167, 110, 76, 171, 122, 85, 170, 118, 82, 169, 116, 81, 170, 117, 81, 169, 113, 78, 170, 120, 83, 168, 112, 78,
    168, 111, 77, 169, 116, 81, 171, 123, 85, 169, 116, 81, 169, 116, 80, 169, 115, 80, 170, 118, 81, 171, 123, 85,
    173, 125, 86, 172, 123, 85, 172, 123, 85, 171, 121, 84, 173, 125, 86, 169, 113, 78, 169, 113, 77, 169, 113, 77,
    172, 121, 84, 170, 116, 81, 170, 114, 78, 182, 128, 93, 170, 117, 80, 169, 115, 80, 180, 125, 92, 167, 112, 78,
    167, 112, 78, 172, 119, 83, 167, 115, 79, 167, 114, 79, 172, 118, 82, 170, 114, 79, 168, 112, 77, 169, 113, 77,
    171, 119, 82, 170, 114, 79, 169, 112, 78, 166, 108, 75, 165, 110, 76, 171, 120, 82, 166, 110, 76, 168, 112, 77,
    168, 112, 77, 169, 116, 80, 170, 119, 83, 170, 120, 83, 173, 123, 85, 170, 120, 83, 173, 124, 86, 173, 123, 85,
    170, 119, 83, 173, 124, 86, 170, 120, 84, 173, 123, 85, 173, 124, 86, 173, 124, 86, 173, 123, 85, 170, 119, 83,
    169, 118, 82, 169, 112, 79, 168, 111, 77, 166, 112, 77, 181, 126, 93, 182, 127, 93, 167, 112, 77, 168, 114, 79,
    178, 123, 91, 186, 133, 93, 160, 105, 73, 171, 116, 81, 171, 115, 81, 172, 120, 83, 172, 121, 84, 171, 119, 83,
    173, 126, 86, 173, 122, 85, 172, 120, 83, 171, 120, 83, 170, 119, 82, 167, 112, 77, 165, 109, 75, 166, 111, 76,
    166, 110, 75, 173, 124, 85, 173, 123, 85, 171, 120, 83, 171, 119, 82, 171, 120, 83, 169, 116, 81, 169, 116, 80,
    172, 122, 84, 173, 126, 86, 171, 122, 84, 173, 126, 86, 174, 126, 87, 170, 120, 82, 171, 121, 83, 174, 126, 87,
    174, 127, 87, 174, 126, 87, 171, 118, 80, 170, 115, 79, 167, 111, 76, 168, 112, 77, 167, 114, 78, 167, 112, 77,
    169, 113, 77, 168, 112, 77, 168, 112, 77, 167, 111, 77, 169, 113, 77, 169, 113, 78, 169, 113, 78, 171, 116, 81,
    169, 114, 79, 169, 118, 82, 172, 120, 83, 170, 114, 78, 169, 114, 79, 170, 114, 79, 169, 114, 78, 170, 116, 80,
    170, 117, 80, 169, 114, 78, 167, 113, 78, 168, 113, 78, 168, 114, 79, 172, 121, 84, 174, 127, 87, 167, 110, 77,
    168, 112, 78, 167, 110, 77, 167, 111, 76, 166, 110, 76, 167, 110, 77, 172, 124, 85, 173, 126, 86, 170, 121, 83,
    166, 110, 76, 167, 115, 79, 168, 115, 79, 173, 122, 85, 169, 116, 80, 171, 118, 82, 171, 119, 82, 166, 112, 77,
    171, 117, 80, 171, 119, 82, 171, 118, 82, 169, 118, 81, 171, 121, 83, 167, 115, 79, 170, 116, 80, 173, 118, 84,
    167, 113, 78, 167, 110, 77, 167, 111, 77, 169, 113, 77, 169, 116, 80, 186, 133, 93, 186, 133, 93, 169, 115, 79,
    181, 127, 93, 183, 129, 93, 170, 114, 79, 170, 115, 80, 170, 115, 80, 170, 116, 80, 168, 112, 78, 172, 120, 83,
    171, 119, 83, 166, 111, 77, 167, 112, 77, 166, 113, 78, 167, 113, 78, 171, 116, 82, 171, 117, 82, 167, 111, 77,
    171, 119, 83, 171, 119, 83, 170, 118, 82, 161, 105, 73, 167, 112, 77, 167, 116, 80, 165, 112, 77, 166, 111, 77,
    166, 110, 76, 170, 116, 80, 170, 114, 79, 168, 112, 78, 168, 116, 80, 167, 111, 77, 165, 111, 76, 165, 109, 75,
    171, 119, 83, 168, 113, 78, 169, 115, 80, 172, 120, 83, 171, 119, 82, 160, 105, 72, 161, 107, 74, 164, 111, 76,
    169, 116, 81, 167, 116, 84, 168, 116, 83, 169, 124, 91, 169, 124, 90, 168, 122, 89, 170, 127, 93, 168, 118, 83,
    169, 117, 81, 171, 122, 84, 171, 124, 85, 167, 110, 77, 170, 120, 83, 169, 117, 81, 171, 122, 84, 170, 120, 83,
    167, 110, 76, 171, 123, 85, 172, 124, 85, 168, 111, 78, 168, 116, 81, 168, 115, 80, 169, 116, 81, 167, 110, 76,
    169, 119, 82, 169, 118, 82, 170, 118, 82, 167, 110, 76, 170, 121, 84, 171, 121, 84, 169, 119, 82, 168, 112, 79,
    169, 116, 81, 169, 116, 80, 169, 113, 79, 168, 111, 77, 167, 110, 77, 168, 114, 79, 168, 115, 80, 169, 115, 80,
    169, 115, 80, 169, 115, 80, 169, 115, 80, 169, 115, 81, 169, 116, 81, 169, 115, 80, 169, 113, 80, 169, 116, 81,
    169, 115, 80, 169, 116, 81, 170, 118, 82, 170, 118, 82, 170, 120, 82, 170, 118, 81, 169, 117, 81, 170, 119, 82,
    168, 113, 79, 169, 114, 80, 170, 117, 81, 169, 117, 81, 169, 117, 81, 169, 112, 79, 168, 111, 78, 170, 119, 82,
    170, 122, 84, 168, 111, 77, 168, 110, 77, 171, 122, 85, 169, 118, 82, 169, 117, 81, 170, 119, 82, 170, 117, 81,
    168, 112, 79, 169, 116, 80, 168, 112, 78, 168, 113, 79, 168, 114, 80, 170, 120, 83, 170, 117, 81, 169, 117, 81,
    169, 114, 79, 169, 113, 79, 169, 113, 79, 167, 111, 78, 167, 112, 78, 168, 111, 77, 168, 111, 77, 169, 117, 82,
    167, 111, 77, 167, 110, 76, 169, 114, 80, 169, 117, 81, 169, 116, 81, 168, 114, 79, 170, 117, 81, 169, 113, 79,
    169, 113, 79, 170, 117, 81, 169, 115, 80, 170, 118, 81, 170, 118, 82, 169, 115, 80, 169, 117, 81, 170, 118, 82,
    169, 115, 80, 170, 117, 81, 169, 116, 81, 169, 115, 80, 167, 111, 78, 169, 117, 81, 169, 115, 81, 169, 117, 81,
    169, 116, 81, 170, 119, 82, 170, 118, 82, 169, 115, 81, 169, 117, 81, 169, 117, 81, 168, 111, 77, 169, 116, 81,
    169, 116, 81, 169, 113, 79, 168, 111, 77, 168, 111, 77, 169, 115, 80, 169, 116, 81, 166, 112, 78, 169, 114, 79,
    168, 113, 78, 168, 112, 78, 168, 113, 79, 168, 111, 77, 168, 113, 79, 169, 113, 79, 168, 112, 78, 169, 116, 81,
    169, 117, 81, 170, 117, 81, 169, 116, 81, 169, 117, 81, 169, 116, 80, 169, 114, 80, 169, 115, 80, 170, 117, 81,
    170, 117, 81, 170, 118, 81, 170, 118, 82, 170, 117, 81, 169, 116, 81, 168, 112, 78, 169, 113, 79, 168, 113, 79,
    168, 113, 79, 169, 113, 79, 169, 114, 79, 170, 119, 82, 170, 119, 82, 170, 119, 82, 170, 118, 82, 170, 117, 81,
    169, 115, 80, 169, 115, 80, 169, 115, 80, 169, 115, 80, 170, 120, 84, 171, 121, 84, 171, 122, 84, 170, 120, 84,
    170, 119, 83, 170, 119, 83, 166, 113, 79, 169, 115, 81, 169, 114, 80, 166, 112, 78, 165, 109, 76, 169, 116, 80,
    170, 118, 82, 170, 118, 82, 168, 115, 80, 169, 116, 81, 170, 118, 82, 170, 118, 82, 169, 115, 80, 170, 119, 83,
    169, 116, 81, 169, 117, 81, 169, 116, 81, 169, 115, 80, 169, 114, 79, 169, 114, 80, 169, 115, 80, 168, 113, 78,
    169, 113, 79, 168, 112, 78, 168, 112, 78, 169, 115, 80, 169, 113, 79, 169, 117, 81, 168, 111, 77, 169, 118, 82,
    168, 112, 78, 169, 115, 80, 169, 113, 79, 169, 113, 79, 168, 112, 79, 169, 114, 79, 168, 112, 78, 170, 118, 82,
    169, 113, 78, 169, 114, 79, 169, 115, 80, 168, 112, 78, 168, 112, 78, 169, 114, 80, 169, 116, 81, 169, 113, 80,
    168, 113, 79, 168, 113, 80, 169, 116, 80, 169, 119, 82, 169, 115, 80, 170, 120, 83, 168, 112, 79, 169, 119, 83,
    169, 113, 80, 169, 115, 81, 169, 117, 81, 169, 117, 81, 169, 117, 81, 170, 119, 82, 167, 114, 79, 169, 117, 82,
    170, 121, 84, 167, 112, 78, 168, 114, 79, 169, 117, 81, 169, 117, 81, 171, 121, 84, 170, 118, 82, 167, 113, 79,
    169, 117, 81, 169, 118, 82, 169, 117, 81, 167, 112, 78, 169, 117, 81, 169, 117, 82, 169, 114, 80, 170, 119, 82,
    171, 120, 84, 170, 119, 83, 169, 116, 81, 171, 122, 84, 171, 122, 84, 169, 116, 81, 169, 117, 81, 169, 117, 81,
    168, 111, 77, 168, 112, 78, 169, 119, 82, 171, 120, 84, 168, 113, 80, 167, 110, 76, 168, 111, 78, 168, 111, 78,
    169, 116, 81, 169, 117, 81, 170, 119, 82, 169, 115, 80, 168, 113, 79, 169, 116, 81, 169, 116, 81, 169, 114, 79,
    169, 116, 81, 171, 123, 86, 168, 110, 77, 170, 119, 83, 169, 116, 81, 169, 118, 82, 170, 120, 83, 170, 117, 81,
    169, 116, 81, 170, 122, 84, 170, 119, 82, 169, 117, 81, 169, 115, 80, 169, 117, 81, 169, 117, 82, 169, 118, 82,
    169, 117, 82, 169, 117, 82, 169, 118, 82, 169, 117, 81, 169, 116, 81, 169, 113, 79, 169, 115, 80, 171, 121, 84,
    170, 121, 84, 170, 119, 83, 171, 122, 84, 169, 115, 81, 167, 108, 76, 169, 115, 81, 168, 112, 78, 171, 121, 84,
    167, 108, 76, 170, 117, 82, 168, 112, 79, 175, 120, 88, 169, 113, 80, 167, 108, 76, 166, 107, 75, 167, 108, 76,
    167, 107, 75, 167, 110, 77, 169, 116, 81, 172, 115, 84, 168, 111, 77, 166, 109, 76, 169, 117, 81, 165, 111, 77,
    169, 115, 80, 168, 111, 77, 168, 115, 80, 169, 118, 82, 168, 116, 81, 170, 118, 82, 170, 118, 81, 169, 115, 80,
    168, 112, 78, 168, 111, 77, 169, 117, 81, 169, 117, 81, 169, 118, 81, 169, 115, 80, 169, 115, 80, 167, 110, 77,
    167, 110, 76, 168, 111, 77, 167, 110, 76, 168, 111, 77, 166, 109, 76, 168, 113, 80, 169, 117, 81, 168, 112, 78,
    169, 118, 82, 169, 115, 80, 169, 114, 80, 169, 115, 80, 169, 115, 80, 168, 111, 78, 170, 118, 82, 167, 118, 85,
    168, 110, 77, 169, 121, 83, 169, 119, 82, 169, 118, 82, 169, 117, 81, 171, 120, 83, 170, 119, 82, 170, 118, 81,
    170, 117, 81, 170, 117, 81, 169, 114, 79, 170, 119, 82, 168, 114, 79, 170, 119, 82, 169, 120, 82, 169, 120, 83,
    168, 111, 77, 170, 121, 84, 167, 108, 76, 166, 107, 75, 169, 113, 79, 171, 117, 82, 168, 113, 79, 169, 119, 85,
    169, 121, 89, 170, 117, 81, 170, 117, 81, 168, 112, 78, 169, 115, 80, 169, 113, 79, 169, 113, 79, 168, 112, 78,
    169, 116, 80, 169, 116, 80, 169, 115, 80, 169, 115, 80, 169, 115, 80, 169, 114, 80, 168, 113, 79, 170, 118, 81,
    170, 118, 81, 177, 122, 90, 169, 117, 81, 166, 111, 77, 169, 113, 80, 169, 116, 81, 169, 114, 79, 169, 116, 81,
    168, 111, 77, 167, 111, 77, 168, 115, 80, 168, 114, 79, 169, 114, 80, 169, 115, 80, 169, 115, 80, 169, 115, 81,
    169, 115, 80, 169, 115, 80, 169, 116, 81, 169, 113, 79, 169, 116, 81, 169, 115, 80, 169, 116, 81, 170, 118, 82,
    170, 118, 82, 170, 120, 82, 169, 116, 81, 170, 118, 81, 170, 119, 82, 168, 113, 79, 169, 114, 80, 170, 117, 81,
    169, 117, 81, 169, 117, 81, 168, 111, 78, 169, 112, 79, 170, 119, 82, 170, 122, 84, 168, 110, 77, 168, 111, 77,
    171, 122, 85, 169, 117, 81, 169, 118, 82, 170, 119, 82, 170, 117, 81, 168, 112, 79, 169, 116, 80, 168, 113, 79,
    168, 113, 79, 168, 114, 80, 170, 120, 83, 169, 117, 81, 170, 117, 81, 169, 113, 80, 169, 113, 79, 169, 113, 79,
    167, 112, 78, 167, 111, 78, 168, 111, 77, 168, 111, 77, 169, 117, 82, 167, 110, 76, 167, 111, 77, 169, 114, 80,
    169, 117, 81, 169, 116, 81, 168, 114, 79, 170, 117, 81, 169, 113, 79, 169, 113, 79, 170, 117, 81, 169, 115, 80,
    170, 118, 82, 170, 118, 81, 169, 115, 80, 169, 117, 81, 170, 118, 82, 169, 115, 80, 170, 117, 81, 169, 116, 81,
    169, 115, 80, 167, 111, 78, 169, 116, 81, 169, 117, 81, 169, 116, 81, 170, 117, 81, 170, 118, 82, 170, 119, 82,
    169, 115, 81, 169, 117, 81, 169, 117, 81, 168, 111, 77, 169, 116, 81, 169, 116, 81, 169, 113, 79, 168, 111, 77,
    168, 111, 77, 169, 117, 81, 169, 115, 80, 166, 112, 78, 169, 113, 79, 168, 113, 78, 168, 112, 78, 168, 113, 79,
    168, 111, 77, 168, 113, 79, 168, 112, 78, 169, 113, 79, 169, 116, 81, 169, 117, 81, 170, 117, 81, 169, 117, 81,
    169, 116, 81, 169, 116, 80, 169, 114, 79, 169, 115, 80, 170, 117, 81, 170, 117, 81, 170, 118, 82, 170, 118, 81,
    170, 117, 81, 169, 116, 81, 168, 112, 78, 169, 113, 79, 168, 112, 79, 168, 113, 79, 169, 113, 79, 169, 113, 79,
    170, 119, 82, 170, 119, 82, 170, 119, 82, 170, 117, 81, 170, 118, 81, 169, 115, 80, 169, 115, 80, 169, 115, 80,
    169, 114, 80, 171, 121, 84, 170, 120, 84, 170, 120, 84, 171, 122, 84, 170, 119, 83, 170, 119, 83, 166, 113, 79,
    169, 115, 80, 169, 114, 80, 166, 112, 77, 165, 109, 76, 169, 116, 80, 170, 118, 82, 170, 118, 82, 169, 116, 81,
    168, 115, 80, 170, 118, 82, 170, 118, 82, 169, 115, 80, 170, 119, 83, 169, 116, 81, 169, 117, 81, 169, 116, 81,
    169, 115, 80, 169, 114, 79, 169, 114, 80, 169, 115, 80, 168, 112, 78, 169, 113, 79, 168, 112, 78, 167, 112, 78,
    169, 113, 79, 169, 115, 80, 169, 117, 81, 168, 111, 77, 170, 118, 82, 168, 112, 78, 169, 115, 80, 169, 113, 79,
    168, 112, 79, 169, 113, 79, 169, 114, 79, 168, 112, 78, 170, 118, 82, 169, 113, 78, 169, 114, 79, 169, 115, 80,
    168, 112, 78, 168, 112, 78, 169, 114, 80, 169, 116, 81, 169, 113, 80, 169, 114, 79, 168, 113, 79, 169, 116, 80,
    169, 119, 82, 169, 115, 80, 170, 120, 83, 168, 112, 79, 170, 119, 83, 169, 113, 80, 169, 115, 80, 169, 117, 81,
    169, 116, 81, 169, 116, 81, 170, 119, 82, 167, 114, 79, 169, 117, 82, 170, 121, 84, 168, 114, 79, 167, 112, 78,
    169, 116, 81, 169, 117, 81, 171, 121, 84, 170, 118, 82, 167, 113, 79, 169, 117, 81, 169, 118, 82, 169, 117, 81,
    167, 112, 78, 169, 117, 82, 169, 116, 81, 169, 114, 81, 170, 118, 82, 171, 120, 84, 171, 119, 84, 169, 116, 81,
    171, 122, 85, 170, 122, 84, 169, 116, 81, 169, 117, 82, 169, 117, 81, 168, 112, 78, 169, 119, 82, 169, 116, 81,
    167, 110, 76, 168, 111, 78, 168, 111, 78, 169, 116, 81, 169, 117, 81, 170, 119, 83, 169, 115, 80, 168, 113, 79,
    169, 117, 81, 168, 114, 79, 169, 116, 81, 169, 115, 80, 171, 123, 85, 168, 110, 77, 170, 120, 83, 169, 116, 81,
    170, 120, 83, 169, 118, 82, 170, 117, 82, 169, 116, 81, 170, 122, 84, 170, 119, 82, 169, 117, 81, 169, 115, 80,
    169, 117, 81, 169, 118, 82, 169, 117, 82, 169, 118, 82, 169, 118, 82, 169, 117, 82, 169, 116, 81, 169, 116, 81,
    169, 113, 79, 169, 115, 80, 171, 121, 84, 169, 118, 82, 170, 120, 83, 171, 122, 85, 167, 108, 76, 169, 116, 81,
    168, 112, 78, 171, 121, 84, 167, 108, 76, 170, 117, 82, 168, 113, 80, 176, 122, 89, 169, 113, 81, 167, 109, 76,
    166, 107, 75, 166, 106, 75, 167, 109, 76, 167, 108, 75, 167, 110, 77, 169, 116, 81, 171, 114, 83, 167, 110, 76,
    169, 117, 81, 165, 111, 77, 169, 115, 80, 168, 111, 77, 168, 115, 80, 168, 116, 81, 169, 118, 82, 170, 118, 82,
    170, 118, 81, 168, 112, 78, 169, 114, 80, 168, 111, 77, 169, 117, 81, 169, 116, 81, 169, 118, 82, 169, 115, 80,
    169, 115, 80, 167, 110, 76, 167, 110, 77, 167, 110, 76, 168, 111, 77, 166, 109, 76, 166, 108, 76, 165, 108, 75,
    167, 110, 76, 169, 114, 80, 169, 116, 81, 168, 111, 78, 169, 118, 81, 169, 115, 80, 169, 114, 79, 169, 115, 80,
    169, 115, 80, 168, 112, 78, 170, 118, 82, 166, 118, 86, 168, 109, 77, 169, 121, 83, 169, 118, 82, 170, 119, 82,
    169, 117, 81, 171, 120, 83, 170, 119, 82, 170, 118, 81, 170, 117, 81, 170, 117, 81, 168, 114, 79, 170, 119, 82,
    168, 114, 79, 170, 118, 82, 169, 119, 82, 169, 119, 82, 168, 111, 77, 170, 121, 84, 166, 107, 75, 170, 114, 81,
    171, 117, 82, 169, 113, 79, 170, 117, 81, 170, 117, 81, 168, 112, 78, 169, 115, 80, 169, 113, 79, 169, 113, 79,
    168, 112, 78, 169, 116, 80, 169, 116, 80, 169, 115, 80, 169, 115, 80, 169, 115, 80, 168, 113, 79, 169, 114, 79,
    170, 118, 82, 170, 118, 82, 172, 117, 84, 169, 117, 81, 166, 111, 77, 167, 120, 87, 167, 120, 87,
};
const unsigned char hero_f_c0_l0_flg[2015] = {
    8, 0, 8, 0, 0, 0, 0, 0, 8, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 0, 0, 0, 8, 8, 0, 0, 8, 0, 8, 0, 8,
    8, 8, 0, 8, 8, 0, 8, 8, 8, 8, 0, 8, 8, 8, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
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
    0, 0, 0, 0, 8, 8, 8, 8, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 0, 0, 8, 0, 8, 0, 8, 8, 8, 0, 8, 8, 0, 8, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 0, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 0, 8, 0, 8, 8, 0, 8, 8, 8, 8, 0, 8, 0, 8, 8, 8, 0,
    0, 8, 0, 0, 0, 0, 8, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 8, 8, 0, 0, 0, 0, 0, 8, 0, 8, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 0, 0, 8, 0, 8, 0, 8,
    0, 8, 0, 8, 0, 8, 8, 8, 8, 8, 8, 0, 8, 0, 8, 8, 8, 8, 8, 8, 0, 8, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0,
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
    0, 0, 0, 0, 0, 0, 0, 0, 8, 8, 8, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 0, 0, 8, 0, 8, 8, 0, 8, 0, 8, 8, 8, 8, 0, 0, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 0, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 0, 0, 8, 8, 0, 8, 8, 8, 8, 8, 0, 8, 0, 8, 8, 0,
    8, 0, 8, 0, 0, 0, 8, 0, 0, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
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
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
const unsigned char hero_f_c0_l0_reg[2015] = {
    0, 5, 0, 5, 5, 5, 5, 5, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 5, 5, 0, 0, 5, 5, 0, 5, 0, 5, 0,
    0, 0, 5, 0, 0, 5, 0, 0, 0, 0, 5, 0, 0, 0, 0, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 4, 5, 5, 5, 5, 5, 5, 5, 5, 4, 5, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 3, 5, 5, 5, 3, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 4, 5, 5, 4, 5, 5, 5, 5, 5, 4, 5, 5, 5, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 4, 4, 5, 5, 5, 5, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 7, 7, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 6, 7, 6, 6, 6, 6, 7,
    6, 7, 7, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 6, 6, 7, 7, 7, 7, 7, 6, 6, 6, 7, 7, 6, 6, 7, 6, 6, 7, 7, 7, 6,
    6, 7, 6, 6, 7, 7, 6, 6, 6, 7, 7, 7, 7, 6, 6, 6, 7, 7, 7, 7, 7, 6, 6, 7, 6, 6, 5, 5, 5, 6, 6, 5,
    5, 6, 5, 5, 5, 5, 5, 7, 7, 7, 7, 7, 7, 7, 5, 5, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 6, 6, 6, 6, 7, 7,
    7, 7, 7, 7, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 7, 7, 0, 7, 0, 7, 0, 0, 0, 7, 0, 0, 7, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 0, 7, 0, 0, 7, 0, 0, 0, 0, 7, 0, 7, 0, 0, 0, 7,
    7, 0, 7, 7, 7, 7, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 7, 5, 5, 5, 5, 5, 5, 5, 6, 5, 6, 6, 5, 6, 5, 6, 6, 5, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 5, 5, 0, 0, 5, 5, 5, 5, 5, 0, 5, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 5, 0, 5, 0, 5, 0,
    5, 0, 5, 0, 5, 0, 0, 0, 0, 0, 0, 5, 0, 5, 0, 0, 0, 0, 0, 0, 5, 0, 0, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 4, 5, 5, 5, 5, 5, 5, 5, 4, 5, 5, 4, 4, 4, 4, 4, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 3, 5, 5, 5, 3, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 4, 5, 5, 4, 5, 5, 5, 5, 5, 4, 5, 5, 5, 5, 4, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 4, 4, 5, 5, 5, 5, 5, 5, 4, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 7, 7, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 6, 7, 6,
    6, 6, 7, 6, 7, 6, 7, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 6, 7, 6, 7, 7, 7, 7, 6, 6, 6, 7, 7, 6, 6, 7, 6, 6,
    7, 7, 7, 6, 6, 7, 6, 7, 6, 7, 6, 6, 7, 6, 7, 7, 7, 6, 6, 6, 7, 7, 7, 7, 7, 6, 7, 6, 6, 5, 6, 5,
    5, 6, 6, 5, 5, 5, 6, 5, 5, 5, 5, 7, 7, 7, 7, 7, 7, 7, 5, 5, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 6, 6,
    6, 6, 7, 7, 7, 7, 7, 7, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 7, 0, 7, 0, 0, 7, 0, 7, 0, 0, 0, 0, 7, 7, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 7, 0, 0, 7, 0, 0, 0, 0, 0, 7, 0, 7, 0, 0, 7,
    0, 7, 0, 7, 7, 7, 0, 7, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 7, 5, 5, 5, 5, 5, 5, 5, 6, 6, 5, 6, 6, 5, 6, 5, 6, 6, 5, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 5, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1, 2, 1, 1, 1,
    1, 1, 3, 1, 3, 2, 2, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1,
    1, 1, 3, 1, 1, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 3, 1, 1, 1, 1, 3, 3, 3, 1, 1,
    1, 1, 1, 1, 3, 3, 1, 1, 3, 1, 3, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 1, 1,
    1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 3, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1, 2, 2, 2, 2, 2, 2, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 2, 2, 3, 3, 1, 1, 1, 1, 3, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    3, 3, 3, 3, 3, 3, 4, 4, 3, 1, 1, 1, 3, 1, 2, 3, 3, 3, 1, 1, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 4,
    4, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 3, 1, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 1, 2, 1, 1, 1, 1, 1, 3, 1, 3, 2, 2, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 1,
    1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 3, 1, 1, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 3, 3, 1, 1, 1, 1, 3, 3, 3, 1, 1, 1, 1, 1, 1, 3, 3, 1, 1, 3, 1, 3, 1, 1, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 3, 1, 1,
    1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1, 2, 2, 2, 2,
    2, 2, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 2, 2, 3, 3, 1, 1, 1, 1, 3, 3, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 4, 4, 3, 1, 1, 1, 3, 1, 2, 3, 3, 3, 1, 1,
    3, 1, 1, 1, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 3, 1, 4, 4,
};
const unsigned char hero_f_c0_l0_mod[2015] = {
    85, 89, 88, 85, 86, 86, 88, 88, 89, 89, 88, 89, 89, 75, 78, 88, 89, 85, 82, 82, 86, 84, 83, 83, 88, 87, 86, 86, 85, 84, 84, 84,
    87, 87, 88, 87, 80, 85, 79, 83, 85, 82, 83, 76, 81, 86, 86, 98, 87, 81, 88, 88, 93, 97, 87, 90, 79, 80, 88, 82, 87, 86, 87, 87,
    84, 80, 79, 82, 79, 79, 79, 90, 84, 109, 104, 86, 88, 81, 93, 88, 91, 84, 88, 87, 92, 90, 86, 86, 81, 81, 83, 84, 84, 75, 75, 79,
    83, 88, 88, 93, 86, 89, 77, 81, 81, 87, 94, 86, 80, 86, 79, 82, 82, 88, 81, 80, 79, 83, 90, 78, 75, 103, 79, 80, 80, 87, 82, 86,
    82, 85, 87, 86, 88, 88, 89, 89, 88, 88, 88, 86, 89, 86, 85, 81, 85, 86, 86, 86, 86, 84, 85, 86, 84, 85, 84, 87, 85, 103, 109, 109,
    109, 109, 88, 86, 89, 83, 84, 78, 83, 83, 84, 84, 87, 81, 85, 84, 87, 86, 78, 84, 82, 84, 84, 109, 109, 78, 77, 86, 86, 81, 90, 83,
    86, 84, 83, 90, 109, 109, 79, 84, 86, 89, 85, 87, 85, 83, 84, 79, 90, 85, 85, 102, 103, 103, 86, 86, 109, 109, 109, 109, 109, 108, 109, 109,
    109, 109, 109, 108, 107, 107, 108, 109, 94, 109, 109, 95, 105, 105, 105, 77, 76, 86, 105, 109, 109, 109, 109, 109, 109, 109, 91, 109, 83, 84, 109, 109,
    91, 85, 94, 91, 88, 101, 79, 85, 107, 90, 103, 78, 88, 78, 78, 81, 88, 75, 90, 84, 89, 77, 90, 87, 87, 88, 87, 76, 75, 90, 88, 89,
    85, 86, 85, 83, 84, 88, 89, 76, 89, 89, 86, 78, 77, 84, 84, 86, 77, 79, 85, 78, 79, 79, 87, 87, 78, 86, 88, 79, 78, 81, 89, 88,
    88, 87, 88, 79, 88, 88, 90, 79, 80, 79, 89, 85, 78, 78, 78, 78, 78, 78, 78, 76, 80, 84, 83, 89, 89, 78, 80, 81, 87, 87, 87, 75,
    84, 88, 88, 89, 88, 88, 87, 86, 91, 91, 88, 88, 89, 82, 88, 91, 80, 79, 81, 83, 85, 84, 79, 80, 89, 86, 85, 84, 79, 78, 82, 89,
    88, 79, 79, 79, 79, 82, 83, 87, 89, 89, 90, 89, 90, 87, 79, 79, 86, 78, 79, 88, 77, 89, 85, 84, 83, 80, 87, 78, 79, 83, 89, 83,
    83, 82, 85, 90, 88, 86, 87, 88, 88, 77, 77, 77, 85, 81, 78, 96, 92, 80, 77, 81, 85, 78, 78, 79, 79, 77, 77, 83, 79, 98, 76, 73,
    76, 76, 83, 77, 74, 76, 77, 80, 87, 86, 87, 87, 87, 86, 87, 88, 87, 87, 88, 87, 86, 87, 85, 87, 82, 76, 76, 97, 97, 79, 83, 92,
    103, 67, 68, 81, 81, 84, 83, 85, 89, 88, 86, 83, 82, 83, 76, 73, 72, 74, 87, 87, 83, 84, 83, 80, 80, 86, 89, 89, 88, 89, 84, 83,
    90, 89, 89, 80, 81, 75, 77, 76, 77, 75, 77, 78, 78, 82, 85, 82, 84, 86, 78, 79, 81, 78, 80, 80, 78, 79, 78, 81, 84, 90, 77, 77,
    78, 76, 77, 77, 90, 88, 89, 78, 79, 78, 86, 81, 83, 82, 74, 81, 83, 83, 81, 84, 80, 88, 77, 75, 75, 78, 92, 78, 103, 103, 79, 95,
    79, 80, 80, 80, 77, 84, 83, 75, 77, 76, 82, 81, 77, 76, 83, 83, 81, 75, 80, 75, 75, 75, 83, 73, 77, 79, 73, 73, 74, 83, 80, 77,
    82, 83, 69, 66, 84, 109, 109, 92, 104, 108, 105, 103, 83, 90, 89, 77, 84, 87, 87, 88, 77, 90, 89, 79, 82, 83, 83, 77, 85, 85, 85, 77,
    88, 88, 86, 85, 85, 88, 88, 84, 86, 87, 88, 89, 88, 88, 88, 89, 89, 78, 79, 88, 89, 85, 82, 82, 86, 86, 84, 83, 83, 88, 87, 86,
    86, 84, 85, 83, 84, 83, 86, 87, 87, 82, 87, 88, 84, 85, 84, 79, 83, 85, 85, 82, 83, 81, 86, 87, 100, 81, 88, 88, 93, 87, 102, 89,
    80, 79, 88, 82, 86, 87, 87, 87, 84, 80, 80, 82, 79, 79, 79, 90, 109, 90, 86, 88, 81, 88, 93, 91, 84, 85, 92, 87, 90, 86, 87, 81,
    80, 84, 83, 83, 75, 75, 79, 83, 88, 88, 86, 93, 87, 77, 81, 79, 94, 87, 80, 86, 86, 79, 82, 82, 88, 88, 79, 81, 78, 83, 78, 75,
    103, 79, 80, 80, 87, 82, 86, 85, 87, 85, 88, 88, 90, 89, 88, 88, 86, 88, 89, 85, 86, 81, 85, 86, 86, 86, 86, 84, 85, 86, 84, 85,
    85, 87, 87, 85, 103, 109, 109, 109, 109, 88, 86, 89, 83, 84, 78, 83, 83, 84, 84, 87, 81, 81, 85, 85, 87, 85, 78, 83, 84, 82, 84, 77,
    78, 86, 86, 81, 84, 91, 87, 83, 83, 90, 109, 109, 79, 84, 84, 89, 86, 89, 85, 87, 87, 85, 83, 84, 80, 90, 85, 84, 97, 103, 103, 86,
    86, 109, 109, 109, 108, 108, 109, 109, 109, 109, 109, 108, 94, 105, 108, 109, 109, 109, 105, 108, 103, 77, 76, 86, 105, 104, 109, 109, 109, 109, 109, 109,
    109, 109, 109, 109, 84, 83, 109, 109, 85, 101, 85, 80, 106, 90, 103, 78, 88, 78, 78, 81, 88, 75, 89, 84, 89, 77, 90, 87, 87, 88, 87, 75,
    76, 90, 89, 88, 86, 85, 85, 84, 83, 88, 89, 75, 89, 89, 86, 77, 79, 84, 84, 86, 77, 79, 85, 78, 79, 79, 87, 87, 78, 86, 88, 80,
    78, 81, 89, 88, 88, 87, 88, 79, 88, 88, 90, 80, 79, 78, 89, 85, 78, 78, 78, 78, 78, 78, 77, 76, 80, 84, 82, 88, 89, 78, 80, 81,
    87, 87, 87, 75, 84, 88, 88, 88, 89, 88, 86, 87, 91, 91, 88, 88, 89, 82, 88, 91, 80, 79, 81, 85, 83, 84, 81, 79, 88, 85, 86, 84,
    79, 77, 82, 89, 87, 79, 79, 79, 79, 82, 81, 87, 89, 89, 89, 90, 90, 87, 79, 78, 86, 79, 79, 88, 77, 89, 85, 83, 84, 80, 87, 79,
    78, 83, 89, 83, 83, 82, 85, 90, 88, 86, 86, 88, 88, 78, 77, 77, 85, 81, 78, 98, 81, 80, 94, 77, 76, 83, 78, 78, 82, 79, 76, 77,
    83, 79, 77, 73, 74, 83, 75, 77, 76, 80, 86, 87, 87, 87, 87, 87, 86, 88, 87, 87, 88, 87, 87, 86, 85, 78, 76, 76, 96, 96, 76, 79,
    92, 103, 68, 81, 81, 84, 85, 83, 89, 86, 83, 83, 82, 76, 73, 75, 74, 87, 87, 84, 82, 83, 81, 80, 86, 89, 88, 89, 89, 83, 84, 89,
    90, 89, 81, 80, 75, 77, 78, 76, 77, 77, 77, 76, 78, 78, 78, 81, 81, 85, 84, 78, 81, 79, 78, 80, 81, 78, 79, 77, 80, 85, 90, 77,
    77, 78, 75, 77, 77, 90, 89, 88, 77, 78, 79, 86, 80, 83, 83, 75, 81, 83, 82, 81, 84, 79, 80, 84, 77, 75, 76, 78, 80, 103, 103, 79,
    96, 99, 79, 80, 80, 80, 77, 84, 83, 75, 76, 76, 77, 81, 82, 76, 83, 83, 82, 68, 76, 79, 76, 75, 75, 80, 79, 77, 80, 76, 75, 73,
    83, 78, 80, 84, 82, 68, 70, 74, 83, 109, 109, 92, 108, 106, 94, 103, 83, 89, 90, 77, 86, 84, 88, 87, 77, 90, 90, 79, 82, 81, 83, 77,
    85, 85, 85, 77, 88, 88, 85, 79, 83, 83, 80, 79, 78, 81, 81, 82, 82, 82, 82, 82, 83, 82, 81, 83, 82, 83, 85, 85, 86, 85, 83, 86,
    80, 82, 84, 83, 83, 80, 79, 86, 88, 78, 78, 89, 85, 84, 86, 84, 80, 83, 80, 80, 81, 87, 84, 83, 81, 80, 81, 79, 79, 79, 78, 84,
    78, 77, 82, 83, 83, 81, 84, 80, 80, 84, 82, 85, 85, 82, 84, 85, 82, 84, 83, 82, 79, 84, 83, 84, 83, 86, 85, 83, 84, 83, 78, 83,
    83, 81, 78, 78, 82, 83, 78, 81, 80, 79, 80, 78, 80, 80, 80, 83, 84, 84, 83, 84, 83, 81, 82, 85, 84, 85, 85, 84, 83, 79, 81, 80,
    80, 81, 81, 86, 86, 86, 85, 84, 82, 82, 82, 82, 87, 88, 88, 87, 86, 86, 80, 82, 82, 79, 76, 82, 85, 85, 81, 83, 85, 85, 82, 86,
    83, 84, 83, 82, 81, 81, 82, 80, 80, 79, 79, 82, 81, 84, 78, 85, 80, 82, 80, 80, 80, 81, 80, 85, 80, 81, 82, 79, 80, 82, 83, 81,
    81, 81, 83, 86, 82, 87, 80, 86, 81, 82, 84, 83, 83, 86, 80, 84, 88, 79, 81, 83, 84, 88, 85, 80, 84, 85, 84, 79, 83, 84, 82, 86,
    87, 87, 83, 88, 88, 83, 84, 84, 78, 80, 86, 87, 81, 77, 79, 79, 83, 84, 86, 82, 80, 83, 83, 81, 82, 90, 78, 86, 84, 85, 87, 84,
    83, 88, 85, 84, 82, 84, 84, 85, 85, 84, 85, 84, 83, 81, 82, 88, 87, 86, 88, 83, 76, 82, 80, 88, 76, 84, 80, 91, 91, 76, 75, 76,
    76, 78, 83, 85, 78, 76, 83, 77, 82, 78, 82, 85, 82, 85, 85, 82, 79, 78, 83, 83, 84, 82, 82, 78, 77, 78, 77, 78, 76, 81, 84, 79,
    85, 82, 81, 82, 82, 79, 85, 85, 78, 87, 85, 85, 84, 86, 86, 85, 84, 84, 81, 86, 80, 85, 86, 86, 78, 88, 76, 75, 80, 85, 80, 93,
    89, 84, 85, 80, 82, 80, 80, 80, 83, 83, 82, 82, 82, 81, 80, 85, 85, 94, 84, 78, 81, 83, 81, 83, 79, 78, 81, 81, 82, 82, 82, 82,
    82, 82, 83, 81, 83, 82, 83, 85, 85, 86, 83, 85, 86, 80, 82, 84, 83, 83, 79, 80, 86, 88, 78, 78, 89, 84, 85, 86, 84, 80, 83, 80,
    80, 81, 86, 83, 84, 81, 81, 80, 79, 79, 79, 78, 84, 77, 78, 82, 83, 83, 81, 84, 80, 80, 84, 82, 85, 85, 82, 84, 85, 82, 84, 83,
    82, 78, 83, 84, 83, 84, 85, 86, 83, 83, 84, 78, 83, 83, 81, 78, 78, 83, 82, 78, 81, 80, 79, 80, 78, 80, 80, 80, 83, 83, 84, 84,
    83, 83, 81, 82, 85, 84, 85, 85, 84, 83, 79, 81, 80, 80, 81, 81, 86, 86, 86, 84, 85, 82, 82, 82, 82, 88, 87, 87, 88, 86, 86, 79,
    82, 81, 78, 76, 83, 85, 85, 83, 81, 85, 85, 82, 86, 83, 84, 83, 82, 81, 81, 82, 80, 80, 79, 79, 81, 82, 84, 78, 85, 80, 82, 80,
    80, 80, 81, 80, 85, 80, 81, 82, 80, 79, 82, 83, 81, 81, 81, 82, 86, 82, 87, 80, 86, 81, 82, 84, 83, 83, 86, 80, 84, 88, 80, 79,
    83, 83, 88, 85, 80, 84, 85, 84, 79, 84, 84, 82, 85, 87, 87, 83, 88, 88, 83, 84, 84, 80, 86, 83, 77, 79, 79, 83, 84, 86, 82, 80,
    84, 80, 83, 82, 90, 78, 87, 84, 86, 85, 84, 83, 88, 86, 84, 82, 84, 85, 85, 85, 85, 84, 83, 83, 80, 82, 88, 85, 87, 89, 76, 83,
    80, 88, 76, 84, 80, 93, 93, 77, 75, 74, 77, 76, 78, 83, 84, 77, 83, 77, 82, 78, 82, 82, 84, 85, 85, 79, 81, 78, 84, 83, 84, 82,
    82, 77, 78, 77, 78, 76, 86, 75, 77, 82, 83, 79, 84, 82, 81, 82, 82, 79, 85, 85, 78, 87, 85, 86, 84, 86, 86, 85, 84, 84, 81, 86,
    80, 85, 86, 85, 78, 88, 75, 83, 85, 80, 85, 84, 80, 82, 80, 80, 80, 82, 83, 82, 82, 82, 80, 81, 85, 85, 94, 84, 78, 87, 87,
};
const SkinMesh hero_f_p0_l0 = { 1061, 2015, hero_f_c0_l0_pos, hero_f_c0_l0_nrm, hero_f_c0_l0_wb, hero_f_c0_l0_ww, hero_f_c0_l0_tri, hero_f_c0_l0_col, hero_f_c0_l0_flg, hero_f_c0_l0_reg, hero_f_c0_l0_mod, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };



