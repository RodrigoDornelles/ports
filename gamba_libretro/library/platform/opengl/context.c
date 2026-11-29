#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#ifndef __EMSCRIPTEN__
#include <dlfcn.h>
#endif

#include "gamba/delphix.h"
#include "gamba/opengl.h"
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
    U_MATERIAL_DIFFUSE, U_MATERIAL_SPECULAR, U_MATERIAL_EMISSION, U_SHININESS, UNIFORMS
};
static const char *const uniform_names[UNIFORMS] = {
    "u_modelview", "u_projection", "u_texture", "u_textured", "u_alpha_ref", "u_lighting", "u_scene_ambient",
    "u_light_position", "u_light_ambient", "u_light_diffuse", "u_light_specular", "u_material_ambient",
    "u_material_diffuse", "u_material_specular", "u_material_emission", "u_shininess",
};
static const char *const attribute_names[] = { "a_position", "a_color", "a_texcoord", "a_normal" };

static struct retro_hw_render_callback hw;
static const char *vertex_src, *fragment_src;
static bool ready, swapped;
static GLuint program, buffer, overlay;
static int overlay_w, overlay_h, overlay_base;

void opengl_overlay_base(int width)
{
    overlay_base = width;
}
static uint8_t *overlay_rgba;
#define OVERLAY 0xffffffffu
static GLint uniforms[UNIFORMS];

static struct {
    uint8_t *rgba;
    int w, h;
    GLuint name;
} *textures;
static int texture_count;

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
    overlay = 0;
    for (int t = 0; t < texture_count; t++)
        textures[t].name = 0;
}

/* every GL name died with the context: nothing is deleted */
static void context_destroy(void)
{
    ready = false;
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
    swapped = false;
    canvas_fill_rect(s, 0, 0, s->w, s->h, OPENGL_KEY);
    if (!ready)
        return;
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)hw.get_current_framebuffer());
    glViewport(0, 0, s->w, s->h);
    glDisable(GL_SCISSOR_TEST);
}

/* SwapBuffers */
void gles_swap(void)
{
    swapped = true;
}

/* the canvas, its key colour clear, over the whole frame */
static void put_overlay(const surface_t *s)
{
    uint16_t key = dx_565(OPENGL_KEY);
    bool any = false;
    if (overlay_w != s->w || overlay_h != s->h) {
        free(overlay_rgba);
        overlay_rgba = malloc((size_t)s->w * s->h * 4);
        overlay_w = s->w;
        overlay_h = s->h;
        overlay = 0;
    }
    for (size_t i = 0; i < (size_t)s->w * s->h; i++) {
        uint16_t p = s->px[i];
        uint8_t *o = overlay_rgba + 4 * i;
        o[0] = (uint8_t)((p >> 8 & 0xf8) | p >> 13);
        o[1] = (uint8_t)((p >> 3 & 0xfc) | (p >> 9 & 3));
        o[2] = (uint8_t)((p << 3 & 0xf8) | (p >> 2 & 7));
        o[3] = p == key ? 0 : 255;
        any |= p != key;
    }
    if (!any)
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

bool opengl_frame_end(const surface_t *s)
{
    if (!ready || !swapped)
        return false;
    put_overlay(s);
    return true;
}

void opengl_close(void)
{
    opengl32_reset();
    for (int t = 0; t < texture_count; t++)
        free(textures[t].rgba);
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

uint32_t opengl_texture(const uint8_t *rgba, int w, int h)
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
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, overlay_w, overlay_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        }
        glBindTexture(GL_TEXTURE_2D, overlay);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, overlay_w, overlay_h, GL_RGBA, GL_UNSIGNED_BYTE, overlay_rgba);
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

void gles_clear(unsigned mask, const float color[4])
{
    if (!ready)
        return;
    glClearColor(color[0], color[1], color[2], color[3]);
    glClear(mask);
}

void gles_draw(unsigned mode, const gl_vertex_t *v, int n, const gl_draw_t *d)
{
    if (!ready || n <= 0)
        return;
    glUseProgram(program);
    toggle(GL_BLEND, d->blend);
    toggle(GL_DEPTH_TEST, d->depth);
    toggle(GL_CULL_FACE, d->cull);
    glBlendFunc(d->blend_src, d->blend_dst);
    glCullFace(d->cull_face);
    glLineWidth(d->line_width);
    bind(d->texture);
    glUniformMatrix4fv(uniforms[U_MODELVIEW], 1, 0, d->modelview);
    glUniformMatrix4fv(uniforms[U_PROJECTION], 1, 0, d->projection);
    glUniform1i(uniforms[U_TEXTURE], 0);
    glUniform1f(uniforms[U_TEXTURED], d->texture ? 1.0f : 0.0f);
    glUniform1f(uniforms[U_ALPHA_REF], d->alpha_ref);
    glUniform1f(uniforms[U_LIGHTING], d->lighting ? 1.0f : 0.0f);
    glUniform4fv(uniforms[U_SCENE_AMBIENT], 1, d->scene_ambient);
    glUniform4fv(uniforms[U_LIGHT_POSITION], 1, d->light_position);
    glUniform4fv(uniforms[U_LIGHT_AMBIENT], 1, d->light_ambient);
    glUniform4fv(uniforms[U_LIGHT_DIFFUSE], 1, d->light_diffuse);
    glUniform4fv(uniforms[U_LIGHT_SPECULAR], 1, d->light_specular);
    glUniform4fv(uniforms[U_MATERIAL_AMBIENT], 1, d->material_ambient);
    glUniform4fv(uniforms[U_MATERIAL_DIFFUSE], 1, d->material_diffuse);
    glUniform4fv(uniforms[U_MATERIAL_SPECULAR], 1, d->material_specular);
    glUniform4fv(uniforms[U_MATERIAL_EMISSION], 1, d->material_emission);
    glUniform1f(uniforms[U_SHININESS], d->shininess);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)n * (GLsizeiptr)sizeof *v, v, GL_STREAM_DRAW);
    static const GLint sizes[] = { 3, 4, 2, 3 };
    static const size_t offsets[] = {
        offsetof(gl_vertex_t, position), offsetof(gl_vertex_t, color),
        offsetof(gl_vertex_t, texcoord), offsetof(gl_vertex_t, normal),
    };
    for (GLuint a = 0; a < 4; a++) {
        glVertexAttribPointer(a, sizes[a], GL_FLOAT, 0, sizeof *v, (const void *)offsets[a]);
        glEnableVertexAttribArray(a);
    }
    glDrawArrays(mode, 0, n);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}
