#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#ifndef __EMSCRIPTEN__
#include <dlfcn.h>
#endif

#include "gamba/delphix.h"
#include "gamba/opengl.h"
#include "gamba/state.h"
#include "gles.h"

/* The frontend's OpenGL ES 2 context and what draws in it: one program,
 * the game's shaders, a vertex buffer streamed a draw at a time, and the
 * textures, kept as pixels so a new context (the frontend going fullscreen)
 * gets them again */

typedef unsigned int GLuint;
typedef int GLint;
typedef unsigned int GLenum;
typedef unsigned int GLbitfield;
typedef int GLsizei;
typedef float GLfloat;
typedef unsigned char GLboolean;
typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;

#define GL_TEXTURE_2D 0x0DE1
#define GL_RGBA 0x1908
#define GL_RGB 0x1907
#define GL_UNSIGNED_SHORT_5_6_5 0x8363
#define GL_UNSIGNED_BYTE 0x1401
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_LINEAR 0x2601
#define GL_NEAREST 0x2600
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_ARRAY_BUFFER 0x8892
#define GL_STREAM_DRAW 0x88E0
#define GL_FLOAT 0x1406
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_FRAMEBUFFER 0x8D40
#define GL_BLEND 0x0BE2
#define GL_DEPTH_TEST 0x0B71
#define GL_CULL_FACE 0x0B44
#define GL_SCISSOR_TEST 0x0C11
#define GL_TEXTURE0 0x84C0
#define GL_UNPACK_ALIGNMENT 0x0CF5

#define GL_FUNCTIONS(X) \
    X(void, glBindFramebuffer, (GLenum, GLuint)) \
    X(void, glViewport, (GLint, GLint, GLsizei, GLsizei)) \
    X(void, glEnable, (GLenum)) \
    X(void, glDisable, (GLenum)) \
    X(void, glBlendFunc, (GLenum, GLenum)) \
    X(void, glCullFace, (GLenum)) \
    X(void, glLineWidth, (GLfloat)) \
    X(void, glClearColor, (GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(void, glClear, (GLbitfield)) \
    X(void, glGenTextures, (GLsizei, GLuint *)) \
    X(void, glDeleteTextures, (GLsizei, const GLuint *)) \
    X(void, glBindTexture, (GLenum, GLuint)) \
    X(void, glActiveTexture, (GLenum)) \
    X(void, glTexParameteri, (GLenum, GLenum, GLint)) \
    X(void, glTexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *)) \
    X(void, glTexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
    X(void, glPixelStorei, (GLenum, GLint)) \
    X(void, glGenBuffers, (GLsizei, GLuint *)) \
    X(void, glBindBuffer, (GLenum, GLuint)) \
    X(void, glBufferData, (GLenum, GLsizeiptr, const void *, GLenum)) \
    X(GLuint, glCreateShader, (GLenum)) \
    X(void, glShaderSource, (GLuint, GLsizei, const GLchar *const *, const GLint *)) \
    X(void, glCompileShader, (GLuint)) \
    X(void, glGetShaderiv, (GLuint, GLenum, GLint *)) \
    X(void, glGetShaderInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *)) \
    X(GLuint, glCreateProgram, (void)) \
    X(void, glAttachShader, (GLuint, GLuint)) \
    X(void, glBindAttribLocation, (GLuint, GLuint, const GLchar *)) \
    X(void, glLinkProgram, (GLuint)) \
    X(void, glGetProgramiv, (GLuint, GLenum, GLint *)) \
    X(void, glGetProgramInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *)) \
    X(void, glUseProgram, (GLuint)) \
    X(GLint, glGetUniformLocation, (GLuint, const GLchar *)) \
    X(void, glUniform1f, (GLint, GLfloat)) \
    X(void, glUniform1i, (GLint, GLint)) \
    X(void, glUniform3f, (GLint, GLfloat, GLfloat, GLfloat)) \
    X(void, glUniform4fv, (GLint, GLsizei, const GLfloat *)) \
    X(void, glUniformMatrix4fv, (GLint, GLsizei, GLboolean, const GLfloat *)) \
    X(void, glVertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void *)) \
    X(void, glEnableVertexAttribArray, (GLuint)) \
    X(void, glDrawArrays, (GLenum, GLint, GLsizei))

#define DECLARE(ret, name, args) static ret(*name) args;
GL_FUNCTIONS(DECLARE)

enum {
    U_MODELVIEW, U_PROJECTION, U_TEXTURE, U_TEXTURED, U_ALPHA_REF, U_LIGHTING, U_SCENE_AMBIENT,
    U_LIGHT_POSITION, U_LIGHT_AMBIENT, U_LIGHT_DIFFUSE, U_LIGHT_SPECULAR, U_MATERIAL_AMBIENT,
    U_MATERIAL_DIFFUSE, U_MATERIAL_SPECULAR, U_MATERIAL_EMISSION, U_SHININESS, U_KEY, UNIFORMS
};
static const char *const uniform_names[UNIFORMS] = {
    "u_modelview", "u_projection", "u_texture", "u_textured", "u_alpha_ref", "u_lighting", "u_scene_ambient",
    "u_light_position", "u_light_ambient", "u_light_diffuse", "u_light_specular", "u_material_ambient",
    "u_material_diffuse", "u_material_specular", "u_material_emission", "u_shininess", "u_key",
};
static const char *const attribute_names[] = { "a_position", "a_color", "a_texcoord", "a_normal" };

static struct retro_hw_render_callback hw;
static const char *vertex_src, *fragment_src;
static bool ready, swapped;
static GLuint program, buffer, overlay;
static int overlay_w, overlay_h, overlay_base;

/* the frame's draws, collected (gles_draw) and drawn at its end: the
 * vertices of all of them in one array, uploaded once, and the batches
 * (what is drawn from it, and with which state) */
typedef struct {
    unsigned mode;
    int first, count;
    gl_draw_t state;
} batch_t;
static gl_vertex_t *batch;
static int batch_count, batch_size, batch_first;
static unsigned batch_mode;
static gl_draw_t batch_state, applied;
static batch_t *calls;
static int call_count, call_size;
static bool pending, applied_valid, primed;

void opengl_overlay_base(int width)
{
    overlay_base = width;
}
static const uint16_t *overlay_px;
/* the canvas as it was, and by row whether it changed since it was last
 * uploaded and whether it has more than the key colour */
static uint16_t *overlay_prev;
static uint8_t *overlay_dirty, *overlay_content;
static int overlay_rows;
#define OVERLAY 0xffffffffu
static GLint uniforms[UNIFORMS];

static struct {
    uint8_t *rgba;
    int w, h;
    GLuint name;
    char *key;
    int atlas_x, atlas_y; /* where the texture is in the atlas, or -1 */
} *textures;
static int texture_count;
/* the GL names of textures forgotten, deleted when a frame begins, which is
 * where the context is the frontend's to use */
static GLuint *dead;
static int dead_count;

/* the small textures, side by side in one, so that draws of different ones
 * can be drawn together: each with a border of what the texture repeating
 * would have there (the draws that stay inside the texture are the same);
 * packed in rows as they come, uploaded where they changed */
#define ATLAS_W 2048
#define ATLAS_H 2048
#define ATLAS_MAX 128
#define ATLAS 0xfffffffeu
static uint8_t *atlas_rgba;
static int atlas_x, atlas_y, atlas_row, atlas_dirty0, atlas_dirty1;
static GLuint atlas;

/* old EGL (before 1.5, common with Mali drivers) only hands out extension
 * functions through eglGetProcAddress: the core GLES2 ones then come from
 * the GL library loaded in the process, or from loading it */
static void *proc(const char *name)
{
    void *p = hw.get_proc_address ? (void *)hw.get_proc_address(name) : NULL;
#ifndef __EMSCRIPTEN__
    static void *lib;
    static const char *const libs[] = { "libGLESv2.so.2", "libGLESv2.so", "libGL.so.1", "libGL.so" };
    if (!p)
        p = dlsym(RTLD_DEFAULT, name);
    for (size_t i = 0; !p && !lib && i < sizeof libs / sizeof *libs; i++)
        lib = dlopen(libs[i], RTLD_LAZY | RTLD_GLOBAL);
    if (!p && lib)
        p = dlsym(lib, name);
#endif
    return p;
}

static GLuint shader(GLenum type, const char *src)
{
    GLuint s = glCreateShader(type);
    GLint ok = 0;
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024] = "";
        glGetShaderInfoLog(s, sizeof log, NULL, log);
        gamba_log("opengl: a shader does not compile: %s\n", log);
    }
    return s;
}

static void context_reset(void)
{
    ready = true;
#define LOAD(ret, name, args) \
    if (!(*(void **)&name = proc(#name))) { gamba_log("opengl: no %s\n", #name); ready = false; }
    GL_FUNCTIONS(LOAD)
    if (!ready)
        return;
    program = glCreateProgram();
    glAttachShader(program, shader(GL_VERTEX_SHADER, vertex_src));
    glAttachShader(program, shader(GL_FRAGMENT_SHADER, fragment_src));
    for (GLuint a = 0; a < sizeof attribute_names / sizeof *attribute_names; a++)
        glBindAttribLocation(program, a, attribute_names[a]);
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024] = "";
        glGetProgramInfoLog(program, sizeof log, NULL, log);
        gamba_log("opengl: the shaders do not link: %s\n", log);
        ready = false;
        return;
    }
    for (int u = 0; u < UNIFORMS; u++)
        uniforms[u] = glGetUniformLocation(program, uniform_names[u]);
    glGenBuffers(1, &buffer);
    overlay = atlas = 0;
    for (int t = 0; t < texture_count; t++)
        textures[t].name = 0;
}

/* every GL name died with the context: nothing is deleted */
static void context_destroy(void)
{
    ready = false;
    pending = primed = false;
    batch_count = batch_first = call_count = 0;
}

bool opengl_context(retro_environment_t environ_cb, const char *vertex, const char *fragment)
{
    vertex_src = vertex;
    fragment_src = fragment;
    memset(&hw, 0, sizeof hw);
    hw.context_reset = context_reset;
    hw.context_destroy = context_destroy;
    hw.bottom_left_origin = true;
    hw.depth = true;
    hw.context_type = RETRO_HW_CONTEXT_OPENGLES2;
    hw.version_major = 2;
    if (environ_cb(RETRO_ENVIRONMENT_SET_HW_RENDER, &hw))
        return true;
    hw.context_type = RETRO_HW_CONTEXT_OPENGL;
    return environ_cb(RETRO_ENVIRONMENT_SET_HW_RENDER, &hw);
}

void opengl_frame_begin(surface_t *s)
{
    if (ready)
        for (; dead_count > 0; dead_count--)
            glDeleteTextures(1, &dead[dead_count - 1]);
    dead_count = 0;
    swapped = false;
    primed = false;
    canvas_fill_rect(s, 0, 0, s->w, s->h, OPENGL_KEY);
    if (!ready)
        return;
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)hw.get_current_framebuffer());
    glViewport(0, 0, s->w, s->h);
    glDisable(GL_SCISSOR_TEST);
}

static void finish(void);

/* SwapBuffers */
void gles_swap(void)
{
    swapped = true;
}

/* the canvas, its key colour clear, over the whole frame: its RGB565 as
 * a texture, the key colour left out by the fragment shader (the text has
 * no edges in between); only the rows that changed are uploaded */
static void put_overlay(const surface_t *s)
{
    uint16_t key = dx_565(OPENGL_KEY);
    size_t w = (size_t)s->w;
    bool fresh = overlay_w != s->w || overlay_h != s->h;
    if (fresh) {
        free(overlay_prev);
        free(overlay_dirty);
        overlay_prev = malloc(w * (size_t)s->h * sizeof *overlay_prev);
        overlay_dirty = calloc((size_t)s->h, 2);
        overlay_content = overlay_dirty + s->h;
        overlay_w = s->w;
        overlay_h = s->h;
        overlay_rows = 0;
        overlay = 0;
    }
    for (int y = 0; y < s->h; y++) {
        const uint16_t *row = s->px + (size_t)y * w;
        uint16_t *was = overlay_prev + (size_t)y * w;
        if (!fresh && !memcmp(row, was, w * sizeof *row))
            continue;
        memcpy(was, row, w * sizeof *row);
        overlay_dirty[y] = 1;
        bool content = false;
        for (size_t x = 0; !content && x < w; x++)
            content = row[x] != key;
        overlay_rows += content - overlay_content[y];
        overlay_content[y] = content;
    }
    overlay_px = s->px;
    if (!overlay_rows)
        return;
    float l = -1, r = 1;
    if (overlay_base > 0 && overlay_base < s->w) {
        float t = 1 - (float)overlay_base / (float)s->w;
        l += t;
        r += t;
    }
    const gl_vertex_t corners[4] = {
        { { l, -1, 0 }, { 1, 1, 1, 1 }, { 0, 1 }, { 0, 0, 1 } },
        { { r, -1, 0 }, { 1, 1, 1, 1 }, { 1, 1 }, { 0, 0, 1 } },
        { { l, 1, 0 }, { 1, 1, 1, 1 }, { 0, 0 }, { 0, 0, 1 } },
        { { r, 1, 0 }, { 1, 1, 1, 1 }, { 1, 0 }, { 0, 0, 1 } },
    };
    gl_draw_t d;
    memset(&d, 0, sizeof d);
    for (int k = 0; k < 16; k += 5)
        d.modelview[k] = d.projection[k] = 1;
    d.texture = OVERLAY;
    d.alpha_ref = 0.5f;
    d.line_width = 1;
    d.blend_src = 1;
    d.cull_face = 0x405;
    gles_draw(0x0005, corners, 4, &d);
}

/* a frame with no game frame in it (the room's menu): black, the canvas over it, opaque where it was drawn */
bool opengl_menu(const surface_t *s)
{
    if (!ready)
        return false;
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)hw.get_current_framebuffer());
    glViewport(0, 0, s->w, s->h);
    glDisable(GL_SCISSOR_TEST);
    gles_clear(0x4100, (const float[4]){ 0, 0, 0, 1 });
    primed = false;
    swapped = true;
    put_overlay(s);
    finish();
    return true;
}

bool opengl_frame_end(const surface_t *s)
{
    if (!ready)
        return false;
    if (swapped)
        put_overlay(s);
    finish();
    return swapped;
}

void opengl_close(void)
{
    free(overlay_prev);
    free(overlay_dirty);
    overlay_prev = NULL;
    overlay_dirty = overlay_content = NULL;
    overlay_w = overlay_h = overlay_rows = 0;
    opengl32_reset();
    for (int t = 0; t < texture_count; t++) {
        free(textures[t].rgba);
        free(textures[t].key);
    }
    free(atlas_rgba);
    atlas_rgba = NULL;
    atlas_x = atlas_y = atlas_row = atlas_dirty0 = atlas_dirty1 = 0;
    free(textures);
    textures = NULL;
    texture_count = 0;
}

/* gluBuild2DMipmaps' size: the nearest power of two */
static int pot(int n)
{
    int p = 1;
    while (p * 2 <= n)
        p *= 2;
    return n - p > p * 2 - n ? p * 2 : p;
}

uint32_t opengl_texture_find(const char *key)
{
    for (int t = 0; t < texture_count; t++)
        if (textures[t].key && !strcmp(textures[t].key, key))
            return (uint32_t)t + 1;
    return 0;
}

/* in the atlas, with its border, if there is room */
static void pack(int t, const uint8_t *px, int w, int h)
{
    textures[t].atlas_x = textures[t].atlas_y = -1;
    if (w > ATLAS_MAX || h > ATLAS_MAX)
        return;
    if (!atlas_rgba)
        atlas_rgba = calloc((size_t)ATLAS_W * ATLAS_H, 4);
    if (atlas_x + w + 2 > ATLAS_W) {
        atlas_x = 0;
        atlas_y += atlas_row;
        atlas_row = 0;
    }
    if (!atlas_rgba || atlas_y + h + 2 > ATLAS_H)
        return;
    for (int y = -1; y <= h; y++) {
        const uint8_t *from = px + (size_t)((y + h) % h) * w * 4;
        uint8_t *to = atlas_rgba + ((size_t)(atlas_y + 1 + y) * ATLAS_W + atlas_x) * 4;
        memcpy(to + 4, from, (size_t)w * 4);
        memcpy(to, from + (size_t)(w - 1) * 4, 4);
        memcpy(to + (size_t)(w + 1) * 4, from, 4);
    }
    textures[t].atlas_x = atlas_x + 1;
    textures[t].atlas_y = atlas_y + 1;
    if (atlas_dirty1 == atlas_dirty0)
        atlas_dirty0 = atlas_y;
    if (atlas_y + h + 2 > atlas_dirty1)
        atlas_dirty1 = atlas_y + h + 2;
    atlas_x += w + 2;
    if (h + 2 > atlas_row)
        atlas_row = h + 2;
}

uint32_t opengl_texture(const char *key, const uint8_t *rgba, int w, int h)
{
    int pw = pot(w), ph = pot(h);
    uint8_t *px = malloc((size_t)pw * ph * 4);
    for (int y = 0; y < ph; y++) {
        float fy = ((float)y + 0.5f) * (float)h / (float)ph - 0.5f;
        int y0 = fy < 0 ? 0 : (int)fy, y1 = y0 + 1 < h ? y0 + 1 : y0;
        float ty = fy - (float)y0 < 0 ? 0 : fy - (float)y0;
        for (int x = 0; x < pw; x++) {
            float fx = ((float)x + 0.5f) * (float)w / (float)pw - 0.5f;
            int x0 = fx < 0 ? 0 : (int)fx, x1 = x0 + 1 < w ? x0 + 1 : x0;
            float tx = fx - (float)x0 < 0 ? 0 : fx - (float)x0;
            for (int c = 0; c < 4; c++) {
                float a = rgba[((size_t)y0 * w + x0) * 4 + c] * (1 - tx) + rgba[((size_t)y0 * w + x1) * 4 + c] * tx;
                float b = rgba[((size_t)y1 * w + x0) * 4 + c] * (1 - tx) + rgba[((size_t)y1 * w + x1) * 4 + c] * tx;
                px[((size_t)y * pw + x) * 4 + c] = (uint8_t)(a * (1 - ty) + b * ty + 0.5f);
            }
        }
    }
    textures = realloc(textures, (size_t)(texture_count + 1) * sizeof *textures);
    textures[texture_count].rgba = px;
    textures[texture_count].w = pw;
    textures[texture_count].h = ph;
    textures[texture_count].name = 0;
    textures[texture_count].key = strdup(key);
    pack(texture_count, px, pw, ph);
    return (uint32_t)++texture_count;
}

static void bind(uint32_t texture)
{
    glActiveTexture(GL_TEXTURE0);
    if (texture == OVERLAY) {
        if (!overlay) {
            glGenTextures(1, &overlay);
            glBindTexture(GL_TEXTURE_2D, overlay);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, overlay_w, overlay_h, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, NULL);
            memset(overlay_dirty, 1, (size_t)overlay_h);
        }
        glBindTexture(GL_TEXTURE_2D, overlay);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
        for (int y = 0; y < overlay_h; y++) {
            if (!overlay_dirty[y])
                continue;
            int end = y + 1, gap = 0;
            for (int k = y + 1; k < overlay_h && gap < 8; k++) {
                if (overlay_dirty[k]) {
                    end = k + 1;
                    gap = 0;
                } else
                    gap++;
            }
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, y, overlay_w, end - y, GL_RGB, GL_UNSIGNED_SHORT_5_6_5,
                            overlay_px + (size_t)y * overlay_w);
            memset(overlay_dirty + y, 0, (size_t)(end - y));
            y = end - 1;
        }
        return;
    }
    if (texture == ATLAS) {
        if (!atlas) {
            glGenTextures(1, &atlas);
            glBindTexture(GL_TEXTURE_2D, atlas);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, ATLAS_W, ATLAS_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            atlas_dirty0 = 0;
            atlas_dirty1 = atlas_y + atlas_row;
        }
        glBindTexture(GL_TEXTURE_2D, atlas);
        if (atlas_dirty1 > atlas_dirty0) {
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, atlas_dirty0, ATLAS_W, atlas_dirty1 - atlas_dirty0, GL_RGBA,
                            GL_UNSIGNED_BYTE, atlas_rgba + (size_t)atlas_dirty0 * ATLAS_W * 4);
            atlas_dirty0 = atlas_dirty1 = 0;
        }
        return;
    }
    if (!texture || texture > (uint32_t)texture_count) {
        glBindTexture(GL_TEXTURE_2D, 0);
        return;
    }
    __typeof__(*textures) *t = &textures[texture - 1];
    if (t->name) {
        glBindTexture(GL_TEXTURE_2D, t->name);
        return;
    }
    glGenTextures(1, &t->name);
    glBindTexture(GL_TEXTURE_2D, t->name);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t->w, t->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, t->rgba);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

static void toggle(GLenum cap, bool on)
{
    (on ? glEnable : glDisable)(cap);
}

#define GL_LINES 0x0001
#define GL_TRIANGLES 0x0004
#define GL_TRIANGLE_STRIP 0x0005
#define GL_TRIANGLE_FAN 0x0006
#define GL_QUADS 0x0007

/* the draws wait until the state changes: their vertices already in eye
 * space (the modelview applied here, not by one uniform per draw), as
 * triangles or lines, drawn by one glDrawArrays */

/* 0 plain, 1 textured, 2 the overlay, whose key colour is left out */
static float mode(uint32_t texture)
{
    return texture == OVERLAY ? 2.0f : texture ? 1.0f : 0.0f;
}

/* what GL keeps that the draw does not need is left alone: culling is for
 * triangles, the line width for lines, and the light and the material for
 * what is lit; known says GL has been given them since the frame began */
static bool known_cull, known_width, known_light;

static void apply(const gl_draw_t *d, unsigned primitive)
{
    gl_draw_t *a = &applied;
    float was = mode(a->texture);
    bool all = !applied_valid, triangles = primitive >= GL_TRIANGLES && primitive <= GL_QUADS,
         lines = primitive >= GL_LINES && primitive < GL_TRIANGLES;
    if (all || a->blend != d->blend) {
        toggle(GL_BLEND, d->blend);
        a->blend = d->blend;
    }
    if (all || a->depth != d->depth) {
        toggle(GL_DEPTH_TEST, d->depth);
        a->depth = d->depth;
    }
    if (all || a->blend_src != d->blend_src || a->blend_dst != d->blend_dst) {
        glBlendFunc(d->blend_src, d->blend_dst);
        a->blend_src = d->blend_src;
        a->blend_dst = d->blend_dst;
    }
    if (triangles) {
        if (!known_cull || a->cull != d->cull) {
            toggle(GL_CULL_FACE, d->cull);
            a->cull = d->cull;
        }
        if (!known_cull || a->cull_face != d->cull_face) {
            glCullFace(d->cull_face);
            a->cull_face = d->cull_face;
        }
        known_cull = true;
    }
    if (lines) {
        if (!known_width || a->line_width != d->line_width) {
            glLineWidth(d->line_width);
            a->line_width = d->line_width;
        }
        known_width = true;
    }
    if (d->texture == OVERLAY || all || a->texture != d->texture || (d->texture == ATLAS && atlas_dirty1 > atlas_dirty0)) {
        bind(d->texture);
        a->texture = d->texture;
    }
    if (all) {
        static const float identity[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
        glUniformMatrix4fv(uniforms[U_MODELVIEW], 1, 0, identity);
        glUniform1i(uniforms[U_TEXTURE], 0);
        uint16_t k = dx_565(OPENGL_KEY);
        glUniform3f(uniforms[U_KEY], (float)(k >> 11) / 31.0f, (float)(k >> 5 & 63) / 63.0f, (float)(k & 31) / 31.0f);
    }
    if (all || memcmp(a->projection, d->projection, sizeof d->projection)) {
        glUniformMatrix4fv(uniforms[U_PROJECTION], 1, 0, d->projection);
        memcpy(a->projection, d->projection, sizeof d->projection);
    }
    if (all || was != mode(d->texture))
        glUniform1f(uniforms[U_TEXTURED], mode(d->texture));
    if (all || a->alpha_ref != d->alpha_ref) {
        glUniform1f(uniforms[U_ALPHA_REF], d->alpha_ref);
        a->alpha_ref = d->alpha_ref;
    }
    if (all || a->lighting != d->lighting) {
        glUniform1f(uniforms[U_LIGHTING], d->lighting ? 1.0f : 0.0f);
        a->lighting = d->lighting;
    }
    if (d->lighting) {
        bool every = !known_light;
        if (every || a->shininess != d->shininess) {
            glUniform1f(uniforms[U_SHININESS], d->shininess);
            a->shininess = d->shininess;
        }
#define VEC4(u, field) \
    if (every || memcmp(a->field, d->field, sizeof a->field)) { \
        glUniform4fv(uniforms[u], 1, d->field); \
        memcpy(a->field, d->field, sizeof a->field); \
    }
        VEC4(U_SCENE_AMBIENT, scene_ambient);
        VEC4(U_LIGHT_POSITION, light_position);
        VEC4(U_LIGHT_AMBIENT, light_ambient);
        VEC4(U_LIGHT_DIFFUSE, light_diffuse);
        VEC4(U_LIGHT_SPECULAR, light_specular);
        VEC4(U_MATERIAL_AMBIENT, material_ambient);
        VEC4(U_MATERIAL_DIFFUSE, material_diffuse);
        VEC4(U_MATERIAL_SPECULAR, material_specular);
        VEC4(U_MATERIAL_EMISSION, material_emission);
#undef VEC4
        known_light = true;
    }
    a->texture = d->texture;
    applied_valid = true;
}

/* the frontend may have changed any state since the last frame: the first
 * draw of each sets them all */
static void prime(void)
{
    glUseProgram(program);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    static const GLint sizes[] = { 3, 4, 2, 3 };
    static const size_t offsets[] = {
        offsetof(gl_vertex_t, position), offsetof(gl_vertex_t, color),
        offsetof(gl_vertex_t, texcoord), offsetof(gl_vertex_t, normal),
    };
    for (GLuint a = 0; a < 4; a++) {
        glVertexAttribPointer(a, sizes[a], GL_FLOAT, 0, sizeof(gl_vertex_t), (const void *)offsets[a]);
        glEnableVertexAttribArray(a);
    }
    applied_valid = false;
    known_cull = known_width = known_light = false;
    primed = true;
}

/* the batch being filled is done: the next draw starts another */
static void close_batch(void)
{
    if (pending && batch_count > batch_first) {
        if (call_count == call_size) {
            call_size = call_size ? 2 * call_size : 512;
            calls = realloc(calls, (size_t)call_size * sizeof *calls);
        }
        calls[call_count++] = (batch_t){ batch_mode, batch_first, batch_count - batch_first, batch_state };
    }
    pending = false;
    batch_first = batch_count;
}

/* what is collected is drawn: its vertices uploaded once, then each batch
 * with its state */
static void submit(void)
{
    close_batch();
    if (call_count) {
        if (!primed)
            prime();
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)batch_count * (GLsizeiptr)sizeof *batch, batch, GL_STREAM_DRAW);
        for (int i = 0; i < call_count; i++) {
            apply(&calls[i].state, calls[i].mode);
            glDrawArrays(calls[i].mode, calls[i].first, calls[i].count);
        }
    }
    call_count = batch_count = batch_first = 0;
}

void gles_clear(unsigned mask, const float color[4])
{
    if (!ready)
        return;
    submit();
    glClearColor(color[0], color[1], color[2], color[3]);
    glClear(mask);
}

/* the same state: the id says it, or the contents (not the modelview) do */
static bool same(const gl_draw_t *a, const gl_draw_t *b)
{
    return a->id == b->id || !memcmp(&a->projection, &b->projection, sizeof *a - offsetof(gl_draw_t, projection));
}

static gl_vertex_t *room(int n)
{
    if (batch_count + n > batch_size) {
        batch_size = 2 * (batch_count + n);
        batch = realloc(batch, (size_t)batch_size * sizeof *batch);
    }
    return batch + batch_count;
}

/* the vertex in eye space: the position by the modelview, the normal by
 * its 3x3 (what the vertex shader did) */
static void bake(gl_vertex_t *o, const gl_vertex_t *v, const float *m, const float *uv)
{
    *o = *v;
    if (uv) {
        o->texcoord[0] = v->texcoord[0] * uv[0] + uv[2];
        o->texcoord[1] = v->texcoord[1] * uv[1] + uv[3];
    }
    for (int r = 0; r < 3; r++) {
        o->position[r] = m[r] * v->position[0] + m[4 + r] * v->position[1] + m[8 + r] * v->position[2] + m[12 + r];
        o->normal[r] = m[r] * v->normal[0] + m[4 + r] * v->normal[1] + m[8 + r] * v->normal[2];
    }
}

static void put(const gl_vertex_t *v, const float *m, const float *uv)
{
    bake(&batch[batch_count++], v, m, uv);
}

/* the batch the draw goes on in: the open one, or a new one */
static void open_for(unsigned kind, unsigned mode, const gl_draw_t *d, uint32_t texture)
{
    if (!kind || (pending && (batch_mode != kind || texture != batch_state.texture || !same(d, &batch_state))))
        close_batch();
    if (!pending) {
        batch_state = *d;
        batch_state.texture = texture;
        batch_mode = kind ? kind : mode;
        pending = true;
    }
}

static void draw(unsigned mode, const gl_vertex_t *v, int n, const gl_draw_t *d)
{
    if (!ready || n <= 0)
        return;
    bool fan = mode == GL_TRIANGLE_FAN, strip = mode == GL_TRIANGLE_STRIP, quads = mode == GL_QUADS;
    unsigned kind = fan || strip || quads || mode == GL_TRIANGLES ? GL_TRIANGLES : mode == GL_LINES ? GL_LINES : 0;
    uint32_t texture = d->texture;
    float uv[4], *remap = NULL;
    if (kind == GL_TRIANGLES && texture && texture <= (uint32_t)texture_count && textures[texture - 1].atlas_x >= 0) {
        bool inside = true;
        for (int i = 0; inside && i < n; i++)
            inside = v[i].texcoord[0] >= -0.0001f && v[i].texcoord[0] <= 1.0001f && v[i].texcoord[1] >= -0.0001f
                && v[i].texcoord[1] <= 1.0001f;
        if (inside) {
            uv[0] = (float)textures[texture - 1].w / ATLAS_W;
            uv[1] = (float)textures[texture - 1].h / ATLAS_H;
            uv[2] = (float)textures[texture - 1].atlas_x / ATLAS_W;
            uv[3] = (float)textures[texture - 1].atlas_y / ATLAS_H;
            remap = uv;
            texture = ATLAS;
        }
    }
    open_for(kind, mode, d, texture);
    if (!kind) {
        room(n);
        for (int i = 0; i < n; i++)
            put(&v[i], d->modelview, NULL);
        close_batch();
        return;
    }
    if (quads) {
        static const int order[6] = { 0, 1, 2, 0, 2, 3 };
        room(n / 4 * 6);
        for (int q = 0; q + 4 <= n; q += 4)
            for (int k = 0; k < 6; k++)
                put(&v[q + order[k]], d->modelview, remap);
        return;
    }
    if (!fan && !strip) {
        room(n);
        for (int i = 0; i < n; i++)
            put(&v[i], d->modelview, remap);
        return;
    }
    room(3 * (n - 2));
    for (int i = 0; i + 2 < n; i++) {
        bool odd = strip && (i & 1);
        put(&v[fan ? 0 : odd ? i + 1 : i], d->modelview, remap);
        put(&v[fan ? i + 1 : odd ? i : i + 1], d->modelview, remap);
        put(&v[i + 2], d->modelview, remap);
    }
}

void gles_draw(unsigned mode, const gl_vertex_t *v, int n, const gl_draw_t *d)
{
    draw(mode, v, n, d);
}

/* whether a polygon, its vertices already in eye space, shows its front:
 * counterclockwise on the screen */
static bool facing(const gl_vertex_t *e, int n, const float *p)
{
    float area = 0, x[64], y[64];
    if (n > 64)
        n = 64;
    for (int i = 0; i < n; i++) {
        const float *q = e[i].position;
        float cw = p[3] * q[0] + p[7] * q[1] + p[11] * q[2] + p[15], w = cw != 0 ? cw : 1e-6f;
        x[i] = (p[0] * q[0] + p[4] * q[1] + p[8] * q[2] + p[12]) / w;
        y[i] = (p[1] * q[0] + p[5] * q[1] + p[9] * q[2] + p[13]) / w;
    }
    for (int i = 0; i < n; i++)
        area += x[i] * y[(i + 1) % n] - x[(i + 1) % n] * y[i];
    return area > 0;
}

/* the polygons of n vertices (step each) as outlines, those OpenGL would
 * cull left out, each vertex made eye space once */
void gles_outline(const gl_vertex_t *v, int n, int step, const gl_draw_t *d, bool cull, bool cull_front)
{
    if (!ready || n <= 0 || step < 2)
        return;
    static gl_vertex_t *e;
    static int e_size;
    if (step > e_size) {
        e_size = step;
        e = realloc(e, (size_t)e_size * sizeof *e);
    }
    open_for(GL_LINES, 0, d, d->texture);
    for (int s = 0; s + step <= n; s += step) {
        for (int k = 0; k < step; k++)
            bake(&e[k], &v[s + k], d->modelview, NULL);
        if (cull && facing(e, step, d->projection) == cull_front)
            continue;
        room(2 * step);
        for (int k = 0; k < step; k++) {
            batch[batch_count++] = e[k];
            batch[batch_count++] = e[(k + 1) % step];
        }
    }
}

/* the frame's last draws, and the buffer left as the frontend had it */
static void finish(void)
{
    submit();
    if (primed)
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    primed = false;
}

/* every texture forgotten (a state loaded over others in a different order) */
static void textures_forget(void)
{
    for (int t = 0; t < texture_count; t++) {
        if (textures[t].name) {
            dead = realloc(dead, (size_t)(dead_count + 1) * sizeof *dead);
            dead[dead_count++] = textures[t].name;
        }
        free(textures[t].rgba);
        free(textures[t].key);
    }
    free(textures);
    textures = NULL;
    texture_count = 0;
    if (atlas_rgba)
        memset(atlas_rgba, 0, (size_t)ATLAS_W * ATLAS_H * 4);
    atlas_x = atlas_y = atlas_row = atlas_dirty0 = atlas_dirty1 = 0;
}

void opengl_textures_state(state_t *s)
{
    int n = texture_count;
    STATE(s, n);
    if (!s->ok || n < 0 || n > 4096) {
        s->ok = false;
        return;
    }
    char **keys = calloc((size_t)(n ? n : 1), sizeof *keys);
    for (int t = 0; keys && s->ok && t < n; t++) {
        uint32_t len = s->saving ? (uint32_t)strlen(textures[t].key) : 0;
        STATE(s, len);
        if (len >= 1024) {
            s->ok = false;
            break;
        }
        keys[t] = calloc(1, len + 1);
        if (s->saving && keys[t])
            memcpy(keys[t], textures[t].key, len);
        if (keys[t])
            state_bytes(s, keys[t], len);
    }
    if (!s->saving && s->ok && keys) {
        /* the textures there are, if they are the first of those saved (as a game
         * a little further along has them), stay; else all are made again, in order */
        int same = 0;
        while (same < texture_count && same < n && keys[same] && !strcmp(textures[same].key, keys[same]))
            same++;
        if (same != texture_count)
            textures_forget(), same = 0;
        for (int t = same; s->ok && t < n; t++)
            if (!keys[t] || opengl_texture_from(keys[t]) != (uint32_t)t + 1)
                s->ok = false;
    }
    for (int t = 0; keys && t < n; t++)
        free(keys[t]);
    free(keys);
}
