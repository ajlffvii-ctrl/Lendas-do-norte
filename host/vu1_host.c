/* Sem VU1 no PC: tudo vai pelo caminho do EE.
   VUPROF=1: finge uma VU1 que aceita tudo e nao desenha (mede so o custo do EE) */
#include <stdlib.h>
#include <stdio.h>
#include "../src/vu1.h"
static int vp = -1, vp_n, vp_fid;
static long vp_verts;
static int vprof(void) { if (vp < 0) vp = getenv("VUPROF") != 0; return vp; }
int vu1_init(void) { return 0; }
int vu1_ready(void) { return vprof(); }
int vu1_active(void) { return vprof(); }
void vu1_set_enabled(int on) { (void)on; }
int vu1_enabled(void) { return 0; }
int vu1_mesh_begin(int max_verts) { (void)max_verts; return vprof(); }
int vu1_mesh_begin2(int max_tris) { (void)max_tris; return vprof(); }
void vu1_mesh_tri(int kind) { (void)kind; }
void vu1_mesh_quad(int kind) { (void)kind; }
int vu1_tex_static(int tex) { return tex; }
int vu1_mesh_layout(void) { return vprof(); }
int vu1_tex_metal(int tex) { (void)tex; return 0; }
int vu1_tex_fit(int tex) { (void)tex; return 0; }
void vu1_mesh_vertex(float x, float y, float z, float w0, float nx, float ny, float nz, float amb,
                     float r, float g, float b, int bone0, int bone1)
{ (void)x; (void)y; (void)z; (void)w0; (void)nx; (void)ny; (void)nz; (void)amb; (void)r; (void)g; (void)b; (void)bone0; (void)bone1; vp_verts++; }
void vu1_mesh_vertex_tex(float x, float y, float z, float r, float g, float b, float u, float v, int tex)
{ (void)x; (void)y; (void)z; (void)r; (void)g; (void)b; (void)u; (void)v; (void)tex; vp_verts++; }
void vu1_mesh_vertex_lamp(float x, float y, float z, float r, float g, float b, float u, float v, int tex, float lamp)
{ (void)lamp; vu1_mesh_vertex_tex(x, y, z, r, g, b, u, v, tex); }
int vu1_mesh_end(void) { return vprof() && vp_n < 1000 ? vp_n++ : -1; }
void vu1_mesh_set_color(int mesh, int vertex, float r, float g, float b) { (void)mesh; (void)vertex; (void)r; (void)g; (void)b; }
void vu1_frame_begin(void) { vp_fid++; }
void vu1_set_camera(const float view[12], float fx, float fy, float cx, float cy, float near_, float fog_near,
                    float fog_far, const float fog_rgb[3], const float light_view[3])
{ (void)view; (void)fx; (void)fy; (void)cx; (void)cy; (void)near_; (void)fog_near; (void)fog_far; (void)fog_rgb; (void)light_view; }
void vu1_draw_static(int mesh) { (void)mesh; }
void vu1_set_ambient_tint(float r, float g, float b, float amt) { (void)r; (void)g; (void)b; (void)amt; }
void vu1_mesh_lamps(int mesh, float k, float glass) { (void)mesh; (void)k; (void)glass; }
void vu1_mesh_light_add(int mesh, const float L[7]) { (void)mesh; (void)L; }
void vu1_static_dirty(void) {}
void vu1_begin_skinned(const float (*bone_view)[12], int nbones, float kd, float tr, float tg, float tb, float ta)
{ (void)bone_view; (void)nbones; (void)kd; (void)tr; (void)tg; (void)tb; (void)ta; }
void vu1_draw_skinned(int mesh) { (void)mesh; }
void vu1_frame_kick(void) {}
void vu1_frame_wait(void) {}
int vu1_tri_count(void) { return 0; }
void vu1_mesh_set_pos(int mesh, int vertex, float x, float y, float z, float nx, float ny, float nz)
{ (void)mesh; (void)vertex; (void)x; (void)y; (void)z; (void)nx; (void)ny; (void)nz; }
int vu1_frame_id(void) { return vp_fid; }
void vu1_mesh_set_positions(int mesh, const unsigned short *idx, const unsigned char *tri_flags,
                            const float (*p)[3], const float (*n)[3])
{ (void)mesh; (void)idx; (void)tri_flags; (void)p; (void)n; }
int vu1_mesh_batches(int mesh) { (void)mesh; return 0; }
const float *vu1_batch_sphere(int mesh, int b) { (void)mesh; (void)b; return 0; }
const float *vu1_batch_verts(int mesh, int b, int *n, int *quad, int *tex) { (void)mesh; (void)b; *n = *quad = *tex = 0; return 0; }
int vu1_room(int qw) { (void)qw; return vprof(); }
void vu1_draw_batch(int mesh, int b) { (void)mesh; (void)b; }
void vu1_mesh_vertex_metal(float x, float y, float z, float w0, float nx, float ny, float nz, float amb,
                           float r, float g, float b, int bone0, int bone1, int tex)
{ (void)x; (void)y; (void)z; (void)w0; (void)nx; (void)ny; (void)nz; (void)amb; (void)r; (void)g; (void)b; (void)bone0; (void)bone1; (void)tex; }
void vu1_mesh_vertex_skin_tex(float x, float y, float z, float w0, float nx, float ny, float nz, float amb,
                              float r, float g, float b, int bone0, int bone1, float u, float v, int tex)
{ (void)u; (void)v; (void)tex; vu1_mesh_vertex(x, y, z, w0, nx, ny, nz, amb, r, g, b, bone0, bone1); }
int vu1_mesh_count(void) { return vp_n; }
int vu1_stream(const void *gs_packet, int qw) { (void)gs_packet; (void)qw; return 1; }
void vu1_mesh_free(int mesh) { (void)mesh; }
int vu1_fail_count;
int vu1_hang_count;
void vu1_mesh_head_tex(int mesh, int tex) { (void)mesh; (void)tex; }
const float *vu1_skin_block(int *qw) { *qw = 0; return 0; }
void vu1_skin_again(const float *blk, int qw) { (void)blk; (void)qw; }
const float *vu1_skin_prepare(const float (*bone_view)[12], int nbones, float kd, float tint_r, float tint_g, float tint_b, float tint_amt, int *qw)
{ (void)bone_view; (void)nbones; (void)kd; (void)tint_r; (void)tint_g; (void)tint_b; (void)tint_amt; *qw = 0; return 0; }
