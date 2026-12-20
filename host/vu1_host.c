/* Sem VU1 no PC: tudo vai pelo caminho do EE */
#include "../src/vu1.h"
int vu1_init(void) { return 0; }
int vu1_ready(void) { return 0; }
int vu1_active(void) { return 0; }
void vu1_set_enabled(int on) { (void)on; }
int vu1_enabled(void) { return 0; }
int vu1_mesh_begin(int max_verts) { (void)max_verts; return 0; }
void vu1_mesh_vertex(float x, float y, float z, float w0, float nx, float ny, float nz, float amb,
                     float r, float g, float b, int bone0, int bone1)
{ (void)x; (void)y; (void)z; (void)w0; (void)nx; (void)ny; (void)nz; (void)amb; (void)r; (void)g; (void)b; (void)bone0; (void)bone1; }
void vu1_mesh_vertex_tex(float x, float y, float z, float r, float g, float b, float u, float v, int tex)
{ (void)x; (void)y; (void)z; (void)r; (void)g; (void)b; (void)u; (void)v; (void)tex; }
int vu1_mesh_end(void) { return -1; }
void vu1_mesh_set_color(int mesh, int vertex, float r, float g, float b) { (void)mesh; (void)vertex; (void)r; (void)g; (void)b; }
void vu1_frame_begin(void) {}
void vu1_set_camera(const float view[12], float fx, float fy, float cx, float cy, float near_, float fog_near,
                    float fog_far, const float fog_rgb[3], const float light_view[3])
{ (void)view; (void)fx; (void)fy; (void)cx; (void)cy; (void)near_; (void)fog_near; (void)fog_far; (void)fog_rgb; (void)light_view; }
void vu1_draw_static(int mesh) { (void)mesh; }
void vu1_begin_skinned(const float (*bone_view)[12], int nbones, float kd, float tr, float tg, float tb, float ta)
{ (void)bone_view; (void)nbones; (void)kd; (void)tr; (void)tg; (void)tb; (void)ta; }
void vu1_draw_skinned(int mesh) { (void)mesh; }
void vu1_frame_kick(void) {}
void vu1_frame_wait(void) {}
int vu1_tri_count(void) { return 0; }
void vu1_mesh_set_pos(int mesh, int vertex, float x, float y, float z, float nx, float ny, float nz)
{ (void)mesh; (void)vertex; (void)x; (void)y; (void)z; (void)nx; (void)ny; (void)nz; }
int vu1_frame_id(void) { return 0; }
void vu1_mesh_set_positions(int mesh, const unsigned short *idx, const unsigned char *tri_flags,
                            const float (*p)[3], const float (*n)[3])
{ (void)mesh; (void)idx; (void)tri_flags; (void)p; (void)n; }
int vu1_mesh_batches(int mesh) { (void)mesh; return 0; }
const float *vu1_batch_sphere(int mesh, int b) { (void)mesh; (void)b; return 0; }
const int *vu1_batch_tris(int mesh, int b, int *count) { (void)mesh; (void)b; *count = 0; return 0; }
int vu1_room(int qw) { (void)qw; return 0; }
void vu1_draw_batch(int mesh, int b) { (void)mesh; (void)b; }
void vu1_mesh_vertex_metal(float x, float y, float z, float w0, float nx, float ny, float nz, float amb,
                           float r, float g, float b, int bone0, int bone1, int tex)
{ (void)x; (void)y; (void)z; (void)w0; (void)nx; (void)ny; (void)nz; (void)amb; (void)r; (void)g; (void)b; (void)bone0; (void)bone1; (void)tex; }
