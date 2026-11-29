#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "gamba/delphix.h"
#include "gamba/opengl.h"
#include "gamba/x86.h"
#include "gles.h"

/* opengl32.dll's OpenGL 1.1 as the games called it: the state its fixed
 * pipeline kept, glBegin..glEnd made into what OpenGL ES 2 draws (quads
 * and polygons into triangles, outlines into lines), display lists kept as
 * the calls they were made of, and the calls of the lifted code (stdcall:
 * the arguments on its stack, the callee dropping them) */

#define GL_LINES 0x0001
#define GL_LINE_LOOP 0x0002
#define GL_TRIANGLES 0x0004
#define GL_TRIANGLE_STRIP 0x0005
#define GL_TRIANGLE_FAN 0x0006
#define GL_QUADS 0x0007
#define GL_QUAD_STRIP 0x0008
#define GL_POLYGON 0x0009
#define GL_BLEND 0x0BE2
#define GL_TEXTURE_2D 0x0DE1
#define GL_LIGHTING 0x0B50
#define GL_DEPTH_TEST 0x0B71
#define GL_LIGHT0 0x4000
#define GL_CULL_FACE 0x0B44
#define GL_ALPHA_TEST 0x0BC0
#define GL_NEVER 0x0200
#define GL_ALWAYS 0x0207
#define GL_BACK 0x0405
#define GL_LINE 0x1B01
#define GL_ONE 1
#define GL_ZERO 0
#define GL_MODELVIEW 0x1700
#define GL_PROJECTION 0x1701
#define GL_MODELVIEW_MATRIX 0x0BA6
#define GL_PROJECTION_MATRIX 0x0BA7
#define GL_AMBIENT 0x1200
#define GL_DIFFUSE 0x1201
#define GL_SPECULAR 0x1202
#define GL_POSITION 0x1203
#define GL_EMISSION 0x1600
#define GL_SHININESS 0x1601
#define GL_AMBIENT_AND_DIFFUSE 0x1602
#define GL_COMPILE_AND_EXECUTE 0x1301

/* a call kept in a display list: the routine and its arguments */
typedef struct {
    uint32_t op;
    double a[6];
} call_t;

typedef struct {
    call_t *calls;
    int count, size;
} list_t;

static struct {
    float color[4], texcoord[2], normal[3];
    int mode;
    float stack[2][32][16];
    int depth[2];
    bool blend, texture, lighting, depth_test, light0, cull, alpha;
    unsigned alpha_func, blend_src, blend_dst, cull_face, polygon;
    float alpha_ref, line_width, clear[4];
    float light[4][4];
    float material[4][4], shininess;
    uint32_t bound;
    int primitive;
    gl_vertex_t *vertices;
    int count, size;
    list_t *lists;
    int list_count;
    int compiling;
    bool execute;
    int nesting;
} gl;

enum { AMBIENT, DIFFUSE, SPECULAR, POSITION };
enum { EMISSION = POSITION };

static void identity(float *m)
{
    memset(m, 0, 16 * sizeof *m);
    m[0] = m[5] = m[10] = m[15] = 1;
}

static float *matrix(void)
{
    return gl.stack[gl.mode][gl.depth[gl.mode]];
}

/* the matrix is itself times m, column-major as GL keeps them */
static void multiply(const float *m)
{
    float *c = matrix(), r[16];
    for (int col = 0; col < 4; col++)
        for (int row = 0; row < 4; row++) {
            float s = 0;
            for (int k = 0; k < 4; k++)
                s += c[k * 4 + row] * m[col * 4 + k];
            r[col * 4 + row] = s;
        }
    memcpy(c, r, sizeof r);
}

static void translate(double x, double y, double z)
{
    float m[16];
    identity(m);
    m[12] = (float)x;
    m[13] = (float)y;
    m[14] = (float)z;
    multiply(m);
}

static void rotate(double angle, double x, double y, double z)
{
    double len = sqrt(x * x + y * y + z * z);
    if (len == 0)
        return;
    x /= len;
    y /= len;
    z /= len;
    double a = angle * M_PI / 180, c = cos(a), s = sin(a), t = 1 - c;
    float m[16] = {
        (float)(t * x * x + c), (float)(t * x * y + s * z), (float)(t * x * z - s * y), 0,
        (float)(t * x * y - s * z), (float)(t * y * y + c), (float)(t * y * z + s * x), 0,
        (float)(t * x * z + s * y), (float)(t * y * z - s * x), (float)(t * z * z + c), 0,
        0, 0, 0, 1,
    };
    multiply(m);
}

static void frustum(double l, double r, double b, double t, double n, double f)
{
    float m[16] = {
        (float)(2 * n / (r - l)), 0, 0, 0,
        0, (float)(2 * n / (t - b)), 0, 0,
        (float)((r + l) / (r - l)), (float)((t + b) / (t - b)), (float)(-(f + n) / (f - n)), -1,
        0, 0, (float)(-2 * f * n / (f - n)), 0,
    };
    multiply(m);
}

static void transform(const float *m, const float *v, float *out)
{
    for (int row = 0; row < 4; row++)
        out[row] = m[row] * v[0] + m[4 + row] * v[1] + m[8 + row] * v[2] + m[12 + row] * v[3];
}

static void set4(float *dst, double a, double b, double c, double d)
{
    dst[0] = (float)a;
    dst[1] = (float)b;
    dst[2] = (float)c;
    dst[3] = (float)d;
}

/* a new context: nothing kept, every state as GL starts it */
void opengl32_reset(void)
{
    for (int i = 0; i < gl.list_count; i++)
        free(gl.lists[i].calls);
    free(gl.lists);
    free(gl.vertices);
    memset(&gl, 0, sizeof gl);
    set4(gl.color, 1, 1, 1, 1);
    gl.normal[2] = 1;
    identity(gl.stack[0][0]);
    identity(gl.stack[1][0]);
    gl.alpha_func = GL_ALWAYS;
    gl.blend_src = GL_ONE;
    gl.blend_dst = GL_ZERO;
    gl.cull_face = GL_BACK;
    gl.line_width = 1;
    set4(gl.light[AMBIENT], 0, 0, 0, 1);
    set4(gl.light[DIFFUSE], 1, 1, 1, 1);
    set4(gl.light[SPECULAR], 1, 1, 1, 1);
    set4(gl.light[POSITION], 0, 0, 1, 0);
    set4(gl.material[AMBIENT], 0.2, 0.2, 0.2, 1);
    set4(gl.material[DIFFUSE], 0.8, 0.8, 0.8, 1);
    set4(gl.material[SPECULAR], 0, 0, 0, 1);
    set4(gl.material[EMISSION], 0, 0, 0, 1);
}

static float aspect = 1;

void opengl_aspect(float a)
{
    aspect = a > 0 ? a : 1;
}

static float zoom = 1, lift;

void opengl_zoom(float factor, float up)
{
    zoom = factor;
    lift = up;
}

static void state(gl_draw_t *d)
{
    memset(d, 0, sizeof *d);
    memcpy(d->modelview, gl.stack[0][gl.depth[0]], sizeof d->modelview);
    memcpy(d->projection, gl.stack[1][gl.depth[1]], sizeof d->projection);
    for (int col = 0; col < 4; col++)
        d->projection[col * 4] *= zoom / aspect;
    for (int col = 0; col < 4; col++)
        d->projection[col * 4 + 1] = zoom * d->projection[col * 4 + 1] + lift * d->projection[col * 4 + 3];
    d->texture = gl.texture ? gl.bound : 0;
    d->blend = gl.blend;
    d->depth = gl.depth_test;
    d->cull = gl.cull;
    d->lighting = gl.lighting;
    d->blend_src = gl.blend_src;
    d->blend_dst = gl.blend_dst;
    d->cull_face = gl.cull_face;
    d->line_width = gl.line_width;
    d->alpha_ref = !gl.alpha || gl.alpha_func == GL_ALWAYS ? -1.0f : gl.alpha_func == GL_NEVER ? 2.0f : gl.alpha_ref;
    set4(d->scene_ambient, 0.2, 0.2, 0.2, 1);
    memcpy(d->light_position, gl.light[POSITION], sizeof d->light_position);
    float none[4] = { 0, 0, 0, 1 };
    memcpy(d->light_ambient, gl.light0 ? gl.light[AMBIENT] : none, sizeof none);
    memcpy(d->light_diffuse, gl.light0 ? gl.light[DIFFUSE] : none, sizeof none);
    memcpy(d->light_specular, gl.light0 ? gl.light[SPECULAR] : none, sizeof none);
    memcpy(d->material_ambient, gl.material[AMBIENT], sizeof none);
    memcpy(d->material_diffuse, gl.material[DIFFUSE], sizeof none);
    memcpy(d->material_specular, gl.material[SPECULAR], sizeof none);
    memcpy(d->material_emission, gl.material[EMISSION], sizeof none);
    d->shininess = gl.shininess;
}

static gl_vertex_t *out;
static int out_count, out_size;

static void emit(const gl_vertex_t *v)
{
    if (out_count == out_size) {
        out_size = out_size ? 2 * out_size : 256;
        out = realloc(out, (size_t)out_size * sizeof *out);
    }
    out[out_count++] = *v;
}

/* whether a polygon shows its front: counterclockwise on the screen */
static bool front(const gl_vertex_t *v, int n, const gl_draw_t *d)
{
    float mvp[16], area = 0, x[64], y[64];
    for (int col = 0; col < 4; col++)
        for (int row = 0; row < 4; row++) {
            float s = 0;
            for (int k = 0; k < 4; k++)
                s += d->projection[k * 4 + row] * d->modelview[col * 4 + k];
            mvp[col * 4 + row] = s;
        }
    if (n > 64)
        n = 64;
    for (int i = 0; i < n; i++) {
        float p[4] = { v[i].position[0], v[i].position[1], v[i].position[2], 1 }, c[4];
        transform(mvp, p, c);
        float w = c[3] != 0 ? c[3] : 1e-6f;
        x[i] = c[0] / w;
        y[i] = c[1] / w;
    }
    for (int i = 0; i < n; i++)
        area += x[i] * y[(i + 1) % n] - x[(i + 1) % n] * y[i];
    return area > 0;
}

/* glEnd: the vertices as triangles, or their outlines as lines, of the
 * polygons culling leaves (OpenGL culls them before outlining) */
static void end(void)
{
    gl_vertex_t *v = gl.vertices;
    int n = gl.count, p = gl.primitive;
    gl.count = 0;
    gl_draw_t d;
    state(&d);
    out_count = 0;
    bool fill = p >= GL_TRIANGLES;
    if (fill && gl.polygon == GL_LINE) {
        int step = p == GL_TRIANGLES ? 3 : p == GL_QUADS ? 4 : n;
        for (int s = 0; s + step <= n && step >= 2; s += step) {
            if (gl.cull && front(&v[s], step, &d) == (gl.cull_face != GL_BACK))
                continue;
            for (int k = 0; k < step; k++) {
                emit(&v[s + k]);
                emit(&v[s + (k + 1) % step]);
            }
        }
        gles_draw(GL_LINES, out, out_count, &d);
        return;
    }
    switch (p) {
    case GL_QUADS:
        for (int s = 0; s + 4 <= n; s += 4) {
            static const int order[6] = { 0, 1, 2, 0, 2, 3 };
            for (int k = 0; k < 6; k++)
                emit(&v[s + order[k]]);
        }
        gles_draw(GL_TRIANGLES, out, out_count, &d);
        return;
    case GL_POLYGON:
        gles_draw(GL_TRIANGLE_FAN, v, n, &d);
        return;
    case GL_QUAD_STRIP:
        gles_draw(GL_TRIANGLE_STRIP, v, n, &d);
        return;
    default:
        gles_draw((unsigned)p, v, n, &d);
    }
}

static void vertex(double x, double y, double z)
{
    if (gl.count == gl.size) {
        gl.size = gl.size ? 2 * gl.size : 64;
        gl.vertices = realloc(gl.vertices, (size_t)gl.size * sizeof *gl.vertices);
    }
    gl_vertex_t *v = &gl.vertices[gl.count++];
    v->position[0] = (float)x;
    v->position[1] = (float)y;
    v->position[2] = (float)z;
    memcpy(v->color, gl.color, sizeof v->color);
    memcpy(v->texcoord, gl.texcoord, sizeof v->texcoord);
    memcpy(v->normal, gl.normal, sizeof v->normal);
}

static void enable(unsigned cap, bool on)
{
    switch (cap) {
    case GL_BLEND: gl.blend = on; break;
    case GL_TEXTURE_2D: gl.texture = on; break;
    case GL_LIGHTING: gl.lighting = on; break;
    case GL_DEPTH_TEST: gl.depth_test = on; break;
    case GL_LIGHT0: gl.light0 = on; break;
    case GL_CULL_FACE: gl.cull = on; break;
    case GL_ALPHA_TEST: gl.alpha = on; break;
    }
}

static void run(const call_t *c);

static void call_list(int id)
{
    if (id < 1 || id > gl.list_count || gl.nesting > 64)
        return;
    gl.nesting++;
    list_t *l = &gl.lists[id - 1];
    for (int i = 0; i < l->count; i++)
        run(&l->calls[i]);
    gl.nesting--;
}

/* a call, made or kept (glNewList) */
static void run(const call_t *c)
{
    const double *a = c->a;
    switch (c->op) {
    case OPENGL_glEnable: enable((unsigned)a[0], true); break;
    case OPENGL_glDisable: enable((unsigned)a[0], false); break;
    case OPENGL_glAlphaFunc:
        gl.alpha_func = (unsigned)a[0];
        gl.alpha_ref = (float)a[1];
        break;
    case OPENGL_glBegin:
        gl.primitive = (int)a[0];
        gl.count = 0;
        break;
    case OPENGL_glEnd: end(); break;
    case OPENGL_glVertex3f: vertex(a[0], a[1], a[2]); break;
    case OPENGL_glColor4f: set4(gl.color, a[0], a[1], a[2], a[3]); break;
    case OPENGL_glTexCoord2f:
        gl.texcoord[0] = (float)a[0];
        gl.texcoord[1] = (float)a[1];
        break;
    case OPENGL_glNormal3f:
        gl.normal[0] = (float)a[0];
        gl.normal[1] = (float)a[1];
        gl.normal[2] = (float)a[2];
        break;
    case OPENGL_glTranslatef: translate(a[0], a[1], a[2]); break;
    case OPENGL_glRotatef: rotate(a[0], a[1], a[2], a[3]); break;
    case OPENGL_glLoadIdentity: identity(matrix()); break;
    case OPENGL_glMatrixMode: gl.mode = a[0] == GL_PROJECTION; break;
    case OPENGL_glFrustum: frustum(a[0], a[1], a[2], a[3], a[4], a[5]); break;
    case OPENGL_glBindTexture: gl.bound = (uint32_t)a[1]; break;
    case OPENGL_glLightfv: {
        float v[4] = { (float)a[2], (float)a[3], (float)a[4], (float)a[5] };
        int at = a[1] == GL_AMBIENT ? AMBIENT : a[1] == GL_DIFFUSE ? DIFFUSE : a[1] == GL_SPECULAR ? SPECULAR
            : a[1] == GL_POSITION ? POSITION : -1;
        if (a[0] != GL_LIGHT0 || at < 0)
            break;
        if (at == POSITION)
            transform(gl.stack[0][gl.depth[0]], v, gl.light[POSITION]);
        else
            memcpy(gl.light[at], v, sizeof v);
        break;
    }
    case OPENGL_glMaterialfv: {
        unsigned pname = (unsigned)a[1];
        float v[4] = { (float)a[2], (float)a[3], (float)a[4], (float)a[5] };
        if (pname == GL_AMBIENT || pname == GL_AMBIENT_AND_DIFFUSE)
            memcpy(gl.material[AMBIENT], v, sizeof v);
        if (pname == GL_DIFFUSE || pname == GL_AMBIENT_AND_DIFFUSE)
            memcpy(gl.material[DIFFUSE], v, sizeof v);
        if (pname == GL_SPECULAR)
            memcpy(gl.material[SPECULAR], v, sizeof v);
        if (pname == GL_EMISSION)
            memcpy(gl.material[EMISSION], v, sizeof v);
        if (pname == GL_SHININESS)
            gl.shininess = v[0];
        break;
    }
    case OPENGL_glLineWidth: gl.line_width = (float)a[0]; break;
    case OPENGL_glPolygonMode: gl.polygon = (unsigned)a[1]; break;
    case OPENGL_glCullFace: gl.cull_face = (unsigned)a[0]; break;
    case OPENGL_glBlendFunc:
        gl.blend_src = (unsigned)a[0];
        gl.blend_dst = (unsigned)a[1];
        break;
    case OPENGL_glClearColor: set4(gl.clear, a[0], a[1], a[2], a[3]); break;
    case OPENGL_glClear: gles_clear((unsigned)a[0], gl.clear); break;
    case OPENGL_glCallList: call_list((int)a[0]); break;
    }
}

/* made now, kept in the list being compiled, or both */
static void submit(const call_t *c)
{
    if (gl.compiling) {
        list_t *l = &gl.lists[gl.compiling - 1];
        if (l->count == l->size) {
            l->size = l->size ? 2 * l->size : 64;
            l->calls = realloc(l->calls, (size_t)l->size * sizeof *l->calls);
        }
        l->calls[l->count++] = *c;
        if (!gl.execute)
            return;
    }
    run(c);
}

static uint32_t arg(int i) { return rd32(x86.r[X86_ESP] + 4u * (uint32_t)i); }
static double argf(int i) { return f32(arg(i)); }
static double argd(int i) { return f64(rd64(x86.r[X86_ESP] + 4u * (uint32_t)i)); }
static void drop(uint32_t bytes) { x86.r[X86_ESP] += bytes; }

/* the number of dwords each takes on the stack, and how each is read:
 * i an integer, f a float, d a double (two dwords), v four floats at a
 * pointer */
static const struct {
    uint32_t op;
    const char *args;
} signatures[] = {
    { OPENGL_glEnable, "i" }, { OPENGL_glDisable, "i" }, { OPENGL_glAlphaFunc, "if" }, { OPENGL_glBegin, "i" },
    { OPENGL_glEnd, "" }, { OPENGL_glVertex3f, "fff" }, { OPENGL_glVertex3d, "ddd" }, { OPENGL_glVertex3s, "iii" },
    { OPENGL_glColor3f, "fff" }, { OPENGL_glColor3ub, "iii" }, { OPENGL_glColor4f, "ffff" },
    { OPENGL_glColor4ub, "iiii" }, { OPENGL_glTexCoord2f, "ff" }, { OPENGL_glNormal3f, "fff" },
    { OPENGL_glTranslatef, "fff" }, { OPENGL_glTranslated, "ddd" }, { OPENGL_glRotatef, "ffff" },
    { OPENGL_glRotated, "dddd" }, { OPENGL_glLoadIdentity, "" }, { OPENGL_glMatrixMode, "i" },
    { OPENGL_glFrustum, "dddddd" }, { OPENGL_glBindTexture, "ii" }, { OPENGL_glLightfv, "iiv" },
    { OPENGL_glMaterialfv, "iiv" }, { OPENGL_glLineWidth, "f" }, { OPENGL_glPolygonMode, "ii" },
    { OPENGL_glCullFace, "i" }, { OPENGL_glBlendFunc, "ii" }, { OPENGL_glClearColor, "ffff" },
    { OPENGL_glClear, "i" }, { OPENGL_glCallList, "i" },
};

/* the call's arguments off the stack, the variants made one: the double,
 * short and byte forms into the float ones */
static bool take(uint32_t target, call_t *c)
{
    for (size_t s = 0; s < sizeof signatures / sizeof *signatures; s++) {
        if (signatures[s].op != target)
            continue;
        int k = 0, word = 0;
        for (const char *t = signatures[s].args; *t; t++) {
            switch (*t) {
            case 'i': c->a[k++] = (int32_t)arg(word++); break;
            case 'f': c->a[k++] = argf(word++); break;
            case 'd': c->a[k++] = argd(word); word += 2; break;
            case 'v':
                for (int j = 0; j < 4; j++)
                    c->a[k++] = f32(rd32(arg(word) + 4u * (uint32_t)j));
                word++;
                break;
            }
        }
        drop(4u * (uint32_t)word);
        c->op = target;
        switch (target) {
        case OPENGL_glVertex3s:
            for (int j = 0; j < 3; j++)
                c->a[j] = (int16_t)(uint32_t)(int32_t)c->a[j];
            c->op = OPENGL_glVertex3f;
            break;
        case OPENGL_glVertex3d: c->op = OPENGL_glVertex3f; break;
        case OPENGL_glTranslated: c->op = OPENGL_glTranslatef; break;
        case OPENGL_glRotated: c->op = OPENGL_glRotatef; break;
        case OPENGL_glColor3f: c->op = OPENGL_glColor4f; c->a[3] = 1; break;
        case OPENGL_glColor3ub:
            for (int j = 0; j < 3; j++)
                c->a[j] = ((uint32_t)c->a[j] & 0xff) / 255.0;
            c->op = OPENGL_glColor4f;
            c->a[3] = 1;
            break;
        case OPENGL_glColor4ub:
            for (int j = 0; j < 4; j++)
                c->a[j] = ((uint32_t)c->a[j] & 0xff) / 255.0;
            c->op = OPENGL_glColor4f;
            break;
        }
        return true;
    }
    return false;
}

bool opengl_call(uint32_t target)
{
    uint32_t *r = x86.r;
    call_t c;
    memset(&c, 0, sizeof c);
    if (take(target, &c)) {
        submit(&c);
        return true;
    }
    switch (target) {
    case OPENGL_glGenLists: { /* glGenLists(range): the first of them */
        int n = (int)arg(0);
        drop(4);
        gl.lists = realloc(gl.lists, (size_t)(gl.list_count + n) * sizeof *gl.lists);
        memset(gl.lists + gl.list_count, 0, (size_t)n * sizeof *gl.lists);
        r[X86_EAX] = (uint32_t)gl.list_count + 1;
        gl.list_count += n;
        return true;
    }
    case OPENGL_glNewList: { /* glNewList(list, mode): what it had is gone */
        int id = (int)arg(0);
        gl.execute = arg(1) == GL_COMPILE_AND_EXECUTE;
        drop(8);
        if (id >= 1 && id <= gl.list_count) {
            gl.lists[id - 1].count = 0;
            gl.compiling = id;
        }
        return true;
    }
    case OPENGL_glEndList:
        gl.compiling = 0;
        return true;
    case OPENGL_glGetDoublev: { /* glGetDoublev(pname, params): the matrices */
        uint32_t pname = arg(0), at = arg(1);
        drop(8);
        const float *m = pname == GL_PROJECTION_MATRIX ? gl.stack[1][gl.depth[1]] : gl.stack[0][gl.depth[0]];
        if (pname == GL_MODELVIEW_MATRIX || pname == GL_PROJECTION_MATRIX)
            for (uint32_t k = 0; k < 16; k++)
                wr64(at + 8 * k, bits64(m[k]));
        return true;
    }
    /* the window's pixel format and context: there is one, the frontend's */
    case USER_GetDC:
    case OPENGL_wglCreateContext:
        drop(4);
        r[X86_EAX] = 1;
        return true;
    case OPENGL_wglGetCurrentDC:
        r[X86_EAX] = 1;
        return true;
    case OPENGL_wglMakeCurrent:
        drop(8);
        r[X86_EAX] = 1;
        opengl32_reset();
        return true;
    case GDI_ChoosePixelFormat:
        drop(8);
        r[X86_EAX] = 1;
        return true;
    case GDI_SetPixelFormat:
        drop(12);
        r[X86_EAX] = 1;
        return true;
    case GDI_SwapBuffers:
        drop(4);
        r[X86_EAX] = 1;
        gles_swap();
        return true;
    }
    return false;
}
