#pragma once

/* The machine the Delphi code ran on, for the C that scripts/lift.nim makes
 * of game/streetchaves/assembly/dump.tar.xz: the registers, the flags (kept as the last operation, read
 * when a jump asks), the x87 as doubles, a stack, and memory at the original
 * addresses, mapped onto the ports' own bytes (ChavesVar's, mainly). */

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum { X86_EAX, X86_ECX, X86_EDX, X86_EBX, X86_ESP, X86_EBP, X86_ESI, X86_EDI };
enum { FLAG_SUB, FLAG_ADD, FLAG_LOGIC, FLAG_INC, FLAG_DEC, FLAG_SAHF };

typedef struct {
    uint32_t r[8];
    int op, bits;
    uint32_t a, b, res;
    bool carry;
    uint8_t ah;
    double st[8];
    int top;
    bool c0, c2, c3;
    uint32_t fs0;
} x86_t;

extern x86_t x86;

typedef struct {
    uint32_t base, size;
    uint8_t *mem;
    bool state; /* part of the game's state: not the stack nor the heap, which a frame starts afresh, nor the code */
} x86_region_t;

#define X86_REGIONS 16
extern x86_region_t x86_regions[X86_REGIONS];

void x86_map(uint32_t base, void *mem, uint32_t size);
/* every region but the stack and the heap: what a game mapped goes when another loads */
void x86_unmap_all(void);
uint32_t x86_hash(void);
/* memory the game only reads, the code, which a state leaves out */
void x86_map_rom(uint32_t base, void *mem, uint32_t size);

/* the routines of Delphi's RTL, the VCL and DelphiX the lifted code calls,
 * by name: each game's assembly/symbols gives their addresses in its exe,
 * which scripts/lift.nim writes as these */
enum {
    RTL_Random = 1, RTL_Round, RTL_Trunc, RTL_Int, RTL_Cos, RTL_LlMul, RTL_RGB, RTL_Rect,
    RTL_IntToStr, RTL_IntToStr64, RTL_FloatToStr, RTL_LStrCmp, RTL_LStrAddRef, RTL_LStrClr,
    RTL_LStrArrayClr, RTL_LStrAsg, RTL_Length, RTL_LStrCat, RTL_LStrCat3, RTL_LStrCatN,
    RTL_LStrFromChar, RTL_LStrFromString, VCL_PictureItems, VCL_WaveItems, VCL_CollectionCount,
    VCL_ItemDraw, VCL_ItemStretchDraw, VCL_ItemDrawAlpha, VCL_ItemDrawRotate, VCL_ItemWidth,
    VCL_ItemHeight, VCL_PictureBitmap, VCL_WavePlay, VCL_WaveStop, VCL_InputUpdate,
    VCL_SurfaceCanvas, VCL_CanvasRelease, VCL_BrushColor, VCL_BrushStyle, VCL_PenColor,
    VCL_FontSize, VCL_Ellipse, VCL_TextWidth,
    RTL_Sin, RTL_Randomize, RTL_Free, RTL_FileSearch,
    VCL_ImageCanvas, VCL_BitmapCanvas, VCL_BitmapCreate, VCL_TransparentColor, VCL_LoadFromFile,
    VCL_GetPixel, VCL_SetPixel, VCL_Draw, VCL_CopyRect, VCL_FillRect, VCL_FrameRect, VCL_RoundRect,
    VCL_TextOut, VCL_FontColor, VCL_FontName, VCL_SetLeft, VCL_SetTop, VCL_SetWidth, VCL_SetHeight,
    VCL_Terminate, VCL_TimerEnabled, VCL_TimerInterval, VCL_SoundInitialize, VCL_Flip,
    VCL_MediaOpen, VCL_MediaPlay, VCL_MediaStop, VCL_MediaRewind, VCL_MediaLength, VCL_MediaPosition,
    RTL_LlMod, RTL_IOTest, RTL_ReadLn, RTL_WriteLn, RTL_StrToFloat, RTL_ReadLString, RTL_Write0Long,
    RTL_FormatFloat, RTL_GetBValue, RTL_GetGValue, RTL_GetRValue, RTL_Write0Char, RTL_UpperCase,
    RTL_ReadExt, RTL_ReadLong, RTL_Time, RTL_CloseText, RTL_FlushText, RTL_AssignText, RTL_StrToInt,
    RTL_ResetText, RTL_LStrToString, RTL_PStrNCpy, RTL_TimeToStr, RTL_DecodeTime, RTL_EncodeTime,
    RTL_RewriteText, VCL_FormCanvas, VCL_WaveVolume, VCL_ScreenWidth, VCL_ScreenHeight,
    VCL_SetColor, VCL_WaveLooped, VCL_WaveLoadFile, VCL_Handle, VCL_CollectionAdd,
    RTL_PStrNCat, RTL_PStrCmp, VCL_MoveTo, VCL_LineTo, VCL_DXDrawOptions, VCL_DXDrawInitialize,
    RTL_Halt, RTL_PStrCpy, VCL_DXDrawDisplay, VCL_CollectionClear,
    GLTEXTURE_LoadTexture,
    /* what the exe imports, named dll!function in the symbols */
    OPENGL_glEnable, OPENGL_glDisable, OPENGL_glAlphaFunc, OPENGL_glBegin, OPENGL_glEnd,
    OPENGL_glVertex3f, OPENGL_glVertex3d, OPENGL_glVertex3s, OPENGL_glColor3f, OPENGL_glColor3ub,
    OPENGL_glColor4f, OPENGL_glColor4ub, OPENGL_glTexCoord2f, OPENGL_glNormal3f,
    OPENGL_glTranslatef, OPENGL_glTranslated, OPENGL_glRotatef, OPENGL_glRotated,
    OPENGL_glLoadIdentity, OPENGL_glMatrixMode, OPENGL_glFrustum, OPENGL_glGetDoublev,
    OPENGL_glBindTexture, OPENGL_glLightfv, OPENGL_glMaterialfv, OPENGL_glLineWidth,
    OPENGL_glPolygonMode, OPENGL_glCullFace, OPENGL_glBlendFunc, OPENGL_glClearColor,
    OPENGL_glClear, OPENGL_glGenLists, OPENGL_glNewList, OPENGL_glEndList, OPENGL_glCallList,
    OPENGL_wglCreateContext, OPENGL_wglMakeCurrent, OPENGL_wglGetCurrentDC, GDI_ChoosePixelFormat,
    GDI_SetPixelFormat, GDI_SwapBuffers, USER_GetDC, USER_SystemParametersInfo, WINMM_joyGetPos,
};

/* a call out of the lifted code: to a hook if one was given for the
 * address (a method of the game ported), else to the routine named, as
 * x86.c and vcl.c do Delphi's RTL, VCL and DelphiX; an address no symbols
 * name is a routine not done;
 * the arguments past the registers are from esp up, and the callee drops
 * them as Delphi's did */
void x86_rtl(uint32_t target);
typedef void (*x86_hook_fn)(void);
void x86_hook(uint32_t target, x86_hook_fn fn);
bool vcl_call(uint32_t target);

/* the form as objects in that memory (platform/emu/vcl.c): what each of
 * its published fields is, the game's, a table ending at a field 0; the
 * input DXInput1.Update reads into them, the language of the memos' Lines,
 * and DXTimer1: whether it runs, its Interval if the code set one */
enum {
    FIELD_OTHER, FIELD_DXDRAW, FIELD_DXINPUT, FIELD_IMAGES, FIELD_WAVES, FIELD_MEMO, FIELD_IMAGE, FIELD_PLAYER,
    /* a memo with the Lines its DFM has (form_memo_line), not the code's */
    FIELD_LINES,
};
typedef struct {
    uint32_t field;
    int kind, index;
} vcl_component_t;
void vcl_create(const vcl_component_t *components);
void vcl_input(void);
void vcl_language(int language);
bool vcl_timer(int *interval);

/* where the lifted code is, for x86_fail to say, built with X86_TRACE */
#ifdef X86_TRACE
extern uint32_t x86_pc;
#define X86_PC(at) (x86_pc = (at))
#else
#define X86_PC(at) ((void)0)
#endif

/* runs fn, false if the lifted code failed in it (x86_fail) */
bool x86_call(void (*fn)(void));

/* AnsiStrings the lifted code makes live in a heap emptied each frame */
void x86_heap_reset(void);
/* the ms of the day Time reads, from where a frame starts */
void x86_clock(uint32_t ms);
uint32_t x86_string_new(const char *text, uint32_t len);
const char *x86_string(uint32_t at, uint32_t *len);
_Noreturn void x86_fail(const char *what, uint32_t at);
extern const char *(*x86_literal)(uint32_t at, uint32_t *len);

static inline uint8_t *x86_at(uint32_t a, uint32_t n)
{
    for (int i = 0; i < X86_REGIONS; i++) {
        const x86_region_t *r = &x86_regions[i];
        if (a - r->base < r->size && a - r->base + n <= r->size)
            return r->mem + (a - r->base);
    }
    x86_fail("no memory", a);
}

static inline uint32_t rd8(uint32_t a) { return *x86_at(a, 1); }
static inline uint32_t rd16(uint32_t a) { uint16_t v; memcpy(&v, x86_at(a, 2), 2); return v; }
static inline uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, x86_at(a, 4), 4); return v; }
static inline uint64_t rd64(uint32_t a) { uint64_t v; memcpy(&v, x86_at(a, 8), 8); return v; }
static inline void wr8(uint32_t a, uint32_t v) { *x86_at(a, 1) = (uint8_t)v; }
static inline void wr16(uint32_t a, uint32_t v) { uint16_t w = (uint16_t)v; memcpy(x86_at(a, 2), &w, 2); }
static inline void wr32(uint32_t a, uint32_t v) { memcpy(x86_at(a, 4), &v, 4); }
static inline void wr64(uint32_t a, uint64_t v) { memcpy(x86_at(a, 8), &v, 8); }

static inline void push32(uint32_t v) { x86.r[X86_ESP] -= 4; wr32(x86.r[X86_ESP], v); }
static inline uint32_t pop32(void) { uint32_t v = rd32(x86.r[X86_ESP]); x86.r[X86_ESP] += 4; return v; }

static inline uint32_t x86_mask(int bits) { return bits == 32 ? 0xffffffffu : (1u << bits) - 1; }
static inline bool x86_msb(uint32_t v, int bits) { return (v >> (bits - 1)) & 1; }

static inline bool cf(void)
{
    uint32_t m = x86_mask(x86.bits);
    switch (x86.op) {
    case FLAG_SUB: return (x86.a & m) < (x86.b & m);
    case FLAG_ADD: return (x86.res & m) < (x86.a & m);
    case FLAG_SAHF: return x86.ah & 1;
    case FLAG_INC: case FLAG_DEC: return x86.carry;
    default: return false;
    }
}

/* inc and dec keep CF: it is taken from the operation before */
static inline void set_flags(int op, uint32_t a, uint32_t b, uint32_t res, int bits)
{
    if (op == FLAG_INC || op == FLAG_DEC)
        x86.carry = cf();
    x86.op = op;
    x86.a = a;
    x86.b = b;
    x86.res = res;
    x86.bits = bits;
}

static inline bool zf(void) { return x86.op == FLAG_SAHF ? x86.ah & 0x40 : (x86.res & x86_mask(x86.bits)) == 0; }
static inline bool sf(void) { return x86.op == FLAG_SAHF ? x86.ah & 0x80 : x86_msb(x86.res, x86.bits); }
static inline bool of(void)
{
    uint32_t a = x86.a, b = x86.b, r = x86.res, m = x86_mask(x86.bits);
    switch (x86.op) {
    case FLAG_SUB: return x86_msb((a ^ b) & (a ^ r), x86.bits);
    case FLAG_ADD: return x86_msb(~(a ^ b) & (a ^ r), x86.bits);
    case FLAG_INC: return (r & m) == 1u << (x86.bits - 1);
    case FLAG_DEC: return (r & m) == (1u << (x86.bits - 1)) - 1;
    default: return false;
    }
}
static inline bool pf(void)
{
    if (x86.op == FLAG_SAHF)
        return x86.ah & 4;
    return !__builtin_parity(x86.res & 0xff);
}

static inline void sahf(void)
{
    x86.ah = (uint8_t)(x86.r[X86_EAX] >> 8);
    x86.op = FLAG_SAHF;
}

/* the x87, a stack of doubles */
#define ST(i) x86.st[(x86.top + (i)) & 7]
static inline void fpush(double v) { x86.top = (x86.top + 7) & 7; x86.st[x86.top] = v; }
static inline double fpop(void) { double v = x86.st[x86.top]; x86.top = (x86.top + 1) & 7; return v; }

static inline void fcom(double a, double b)
{
    bool unordered = a != a || b != b;
    x86.c0 = unordered || a < b;
    x86.c3 = unordered || a == b;
    x86.c2 = unordered;
}

static inline uint32_t fnstsw(void)
{
    return (x86.c0 ? 0x100u : 0) | (x86.c2 ? 0x400u : 0) | (x86.c3 ? 0x4000u : 0) | (uint32_t)x86.top << 11;
}

static inline double f32(uint32_t bits) { float f; memcpy(&f, &bits, 4); return f; }
static inline double f64(uint64_t bits) { double d; memcpy(&d, &bits, 8); return d; }
static inline uint32_t bits32(double v) { float f = (float)v; uint32_t b; memcpy(&b, &f, 4); return b; }
static inline uint64_t bits64(double v) { uint64_t b; memcpy(&b, &v, 8); return b; }

/* the x87's 80-bit format, to and from doubles, which it holds exactly */
static inline void x86_wr80(uint32_t a, double v)
{
    uint64_t d, mant = 0;
    memcpy(&d, &v, 8);
    int ex = (int)(d >> 52 & 0x7ff);
    uint16_t e16 = (uint16_t)(d >> 48 & 0x8000);
    if (ex) {
        mant = 1ull << 63 | (d & 0xfffffffffffffull) << 11;
        e16 |= (uint16_t)(ex - 1023 + 16383);
    }
    uint8_t *p = x86_at(a, 10);
    memcpy(p, &mant, 8);
    memcpy(p + 8, &e16, 2);
}

static inline double x86_rd80(uint32_t a)
{
    const uint8_t *p = x86_at(a, 10);
    uint64_t m;
    uint16_t e;
    memcpy(&m, p, 8);
    memcpy(&e, p + 8, 2);
    if (!(e & 0x7fff))
        return 0.0;
    double v = ldexp((double)m, (e & 0x7fff) - 16383 - 63);
    return e & 0x8000 ? -v : v;
}

/* fistp, as Round: to the nearest, halves to even */
int64_t x86_round(double v);
