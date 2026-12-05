#pragma once

#include <stdbool.h>
#include <stdint.h>

/* between the OpenGL 1.1 the game calls (opengl32.c) and the OpenGL ES 2
 * that draws it (context.c): a vertex, and what a draw is drawn with */

typedef struct {
    float position[3], color[4], texcoord[2], normal[3];
} gl_vertex_t;

typedef struct {
    float modelview[16];
    /* changes when anything but the modelview does: equal ids, equal draws */
    uint32_t id;
    /* what is bound, taken at every draw, apart from the id */
    uint32_t texture;
    float projection[16];
    bool blend, depth, cull, lighting;
    unsigned blend_src, blend_dst, cull_face;
    float alpha_ref, line_width;
    float scene_ambient[4], light_position[4], light_ambient[4], light_diffuse[4], light_specular[4];
    float material_ambient[4], material_diffuse[4], material_specular[4], material_emission[4], shininess;
} gl_draw_t;

/* GL_POINTS, GL_LINES, GL_LINE_LOOP, GL_LINE_STRIP, GL_TRIANGLES,
 * GL_TRIANGLE_STRIP, GL_TRIANGLE_FAN or GL_QUADS, the same numbers in both */
void gles_draw(unsigned mode, const gl_vertex_t *v, int n, const gl_draw_t *d);
/* the polygons of n vertices (step each) drawn as outlines, those facing away
 * left out if cull (which side is cull_front) */
void gles_outline(const gl_vertex_t *v, int n, int step, const gl_draw_t *d, bool cull, bool cull_front);
void gles_clear(unsigned mask, const float color[4]);
/* opengl32.c: every state as GL starts it */
void opengl32_reset(void);
/* SwapBuffers: the frame is done */
void gles_swap(void);
