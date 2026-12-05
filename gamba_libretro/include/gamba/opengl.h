#pragma once

#include "gamba/state.h"

#include <stdbool.h>
#include <stdint.h>

#include "libretro.h"

#include "gamba/delphix.h"

/* What a game got from opengl32.dll and glu32.dll (platform/opengl/): the
 * OpenGL 1.1 the lifted code calls, its fixed pipeline, immediate mode and
 * display lists, drawn through the frontend's OpenGL ES 2 context (else a
 * desktop GL one running the same GLSL ES 1.00), as a Mali-400 has.
 *
 * The fixed pipeline is the game's shaders (game/<game>/shaders/), which
 * get, a vertex at a time:
 *   attribute vec3 a_position; vec4 a_color; vec2 a_texcoord; vec3 a_normal;
 * and per draw:
 *   uniform mat4 u_modelview, u_projection;
 *   uniform sampler2D u_texture; float u_textured (0 or 1);
 *   uniform float u_alpha_ref (GL_GREATER's reference, -1 without the test);
 *   uniform float u_lighting (0 or 1); vec4 u_scene_ambient;
 *   uniform vec4 u_light_position (eye space), u_light_ambient,
 *     u_light_diffuse, u_light_specular;
 *   uniform vec4 u_material_ambient, u_material_diffuse,
 *     u_material_specular, u_material_emission; float u_shininess; */

/* asked of the frontend from retro_load_game only, with the game's shaders */
bool opengl_context(retro_environment_t environ_cb, const char *vertex, const char *fragment);

/* a frame: into the frontend's framebuffer, the size of the window's
 * canvas, which GDI drew on over what OpenGL drew (overlay, emptied to
 * OPENGL_KEY first); whether the game swapped buffers in it, then the
 * canvas put over, a frame to show */
#define OPENGL_KEY 0xFF00FF
void opengl_frame_begin(surface_t *overlay);
bool opengl_frame_end(const surface_t *overlay);
bool opengl_menu(const surface_t *overlay);
void opengl_close(void);

/* a call of the lifted code to opengl32, glu32, gdi32's pixel format and
 * SwapBuffers (x86_rtl): false if not one of them */
bool opengl_call(uint32_t target);

/* a frame wider (or taller) than the game drew for: its projection seeing
 * as much more around as the frame has more, the height kept (hor+) */
void opengl_aspect(float width_over_height);

/* the picture magnified about its centre (less above, below and aside),
 * then moved up by that much of the frame's half height */
void opengl_zoom(float factor, float up);

/* the width the game's GDI drawing (its HUD, fixed pixels from the left)
 * was made for: the canvas put over centred as that wide in a wider frame */
void opengl_overlay_base(int width);

/* a call to the Delphi units around OpenGL the games used (texture.c:
 * GLTexture's LoadTexture) */
bool opengl_unit(uint32_t target);

/* a texture the game asked for by its key, or 0 if there is none yet */
uint32_t opengl_texture_find(const char *key);
/* a texture made again from its key (texture.c), the id it takes next; 0 if it cannot */
uint32_t opengl_texture_from(const char *key);
/* the GL state the game keeps on the CPU, in its state (gamba/state.h): the
 * current values and matrices, the display lists it compiled and the textures
 * it loaded, by key and in order, so that the atlas packs them as it did; what
 * the GPU holds is drawn again by the game's next frame */
void opengl_state(state_t *s);
void opengl_textures_state(state_t *s);
/* a texture made from 32-bit RGBA pixels, in the rows OpenGL takes (the
 * first at t 0), scaled to powers of two as gluBuild2DMipmaps did, drawn
 * with linear filters; the name glBindTexture takes */
uint32_t opengl_texture(const char *key, const uint8_t *rgba, int w, int h);
