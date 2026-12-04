#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "gamba/delphix.h"
#include "gamba/streetchaves.h"
#include "gamba/state.h"
#include "gamba/x86.h"

/* The form and its components as the lifted code reaches them: objects
 * whose fields hold the addresses of others, read the way Delphi read them
 * ([self+320h] the image list, [list+28h] its items...), down to handles
 * the routines below take back to platform/delphix/form.c. What each
 * published field of the form is comes from the game (vcl_component_t).
 *   50000000  TForm1: Width at +38h, Height +3Ch; its fields from 2D0h
 *   50000400  the components, 400h apiece, in the fields' order; a TImage's
 *             Picture (+128h) at its +200h, a TMediaPlayer's FileName +300h
 *   50011000  the lists' collections, 100h apiece: images, then waves
 *   50013000  the memos' Lines, 100h apiece
 *   50014000  DXDraw1's surface
 *   50018000  the keyboard, 5001C000 the joystick: their states at +2038h
 *   51000000  the canvases, 400h apiece: the screen's, the TImages', the
 *             TBitmaps'; their font at +100h, pen +200h, brush +300h
 *   52000000  the TBitmaps the code creates, 100h apiece
 *   58000000  the lists' items, 4000h a list, 40h an item; an item's
 *             Picture (+20h) is itself+30h, its own bitmap, a wave's Wave
 *             (+3Ch) itself
 *   5F000000  the classes the code calls virtually, its methods; the
 *             form's do nothing */

#define OBJECTS 0x50000000u
#define FORM OBJECTS
#define FIRST_FIELD 0x2d0u
#define SLOTS 64
#define COMPONENT(f) (OBJECTS + 0x400u + ((f) - FIRST_FIELD) / 4u * 0x400u)
#define COLLECTION(l) (OBJECTS + 0x11000u + (l) * 0x100u)
#define LINES(m) (OBJECTS + 0x13000u + (m) * 0x100u)
#define SURFACE (OBJECTS + 0x14000u)
#define KEYBOARD (OBJECTS + 0x18000u)
#define JOYSTICK (OBJECTS + 0x1c000u)
#define CANVASES 0x51000000u
#define CANVAS(c) (CANVASES + (c) * 0x400u)
#define BITMAPS 0x52000000u
#define BITMAP(b) (BITMAPS + (b) * 0x100u)
#define ITEMS 0x58000000u
#define ITEM(l, i) (ITEMS + (l) * 0x4000u + (i) * 0x40u)
#define CLASSES 0x5f000000u
#define LISTS (DX_IMAGE_LISTS + DX_WAVE_LISTS)
#define MAX_BITMAPS 256
#define DFM_LINES 8

/* the canvases: the screen's, then each TImage's, then each TBitmap's */
#define CANVAS_IMAGE(i) (1 + (i))
#define CANVAS_BITMAP(b) (1 + DX_FORM_IMAGES + (b))
#define CANVAS_COUNT (1 + DX_FORM_IMAGES + MAX_BITMAPS)

/* the classes' methods: addresses no code has, to know them by */
enum {
    STRINGS_GET = 0x7f000001, STRINGS_COUNT, GRAPHIC_EMPTY,
    BITMAP_EMPTY, BITMAP_HEIGHT, BITMAP_WIDTH, BITMAP_SET_HEIGHT, BITMAP_SET_TRANSPARENT, BITMAP_SET_WIDTH,
    FORM_METHOD,
};
#define VMT_STRINGS CLASSES
#define VMT_GRAPHIC (CLASSES + 0x100u)
#define VMT_BITMAP (CLASSES + 0x200u)
#define VMT_FORM (CLASSES + 0x300u)

static uint8_t objects[0x20000], canvas_objects[CANVAS_COUNT * 0x400], bitmap_objects[MAX_BITMAPS * 0x100],
    classes[0x500], items[LISTS * 0x4000];
static const vcl_component_t *slots[SLOTS];
static uint32_t input;
static int language = 1;

static struct {
    uint32_t pen, brush, font;
    bool hollow;
    int font_size, pen_x, pen_y;
} canvases[CANVAS_COUNT];

static struct {
    image_t image;
    bool transparent;
    uint32_t color;
} bitmaps[MAX_BITMAPS];
static int bitmap_count;

static struct {
    bool enabled;
    int interval;
} timer;

static void put(uint32_t at, uint32_t v)
{
    wr32(at, v);
}

void vcl_create(const vcl_component_t *components)
{
    x86_map(OBJECTS, objects, sizeof objects);
    x86_map(CANVASES, canvas_objects, sizeof canvas_objects);
    x86_map(BITMAPS, bitmap_objects, sizeof bitmap_objects);
    x86_map(CLASSES, classes, sizeof classes);
    x86_map(ITEMS, items, sizeof items);
    memset(objects, 0, sizeof objects);
    memset(slots, 0, sizeof slots);
    for (int b = 0; b < bitmap_count; b++)
        image_free(&bitmaps[b].image);
    bitmap_count = 0;
    timer.enabled = true;
    timer.interval = -1;
    put(FORM, VMT_FORM);
    for (uint32_t m = 0; m < 0x200; m += 4)
        put(VMT_FORM + m, FORM_METHOD);
    put(FORM + 0x38, (uint32_t)dx_screen()->w);
    put(FORM + 0x3c, (uint32_t)dx_screen()->h);
    for (const vcl_component_t *c = components; c->field; c++) {
        uint32_t at = COMPONENT(c->field);
        slots[(c->field - FIRST_FIELD) / 4] = c;
        put(FORM + c->field, at);
        switch (c->kind) {
        case FIELD_DXDRAW: put(at + 0x270, SURFACE); break;
        case FIELD_DXINPUT:
            put(at + 0x34, JOYSTICK);
            put(at + 0x38, KEYBOARD);
            input = at;
            break;
        case FIELD_IMAGES: put(at + 0x28, COLLECTION((uint32_t)c->index)); break;
        case FIELD_WAVES: put(at + 0x28, COLLECTION(DX_IMAGE_LISTS + (uint32_t)c->index)); break;
        case FIELD_MEMO:
        case FIELD_LINES: {
            uint32_t m = (uint32_t)c->index + (c->kind == FIELD_LINES ? DFM_LINES : 0);
            put(at + 0x208, LINES(m));
            put(LINES(m), VMT_STRINGS);
            break;
        }
        case FIELD_IMAGE: {
            const image_t *p = form_image(c->index);
            put(at + 0x38, p ? (uint32_t)p->w : 0);
            put(at + 0x3c, p ? (uint32_t)p->h : 0);
            put(at + 0x128, at + 0x200);
            break;
        }
        }
    }
    for (int c = 0; c < CANVAS_COUNT; c++) {
        put(CANVAS(c) + 0xc, CANVAS(c) + 0x100);
        put(CANVAS(c) + 0x10, CANVAS(c) + 0x200);
        put(CANVAS(c) + 0x14, CANVAS(c) + 0x300);
        canvases[c].pen = canvases[c].font = 0;
        canvases[c].brush = 0xffffff;
        canvases[c].hollow = false;
        canvases[c].font_size = 8;
    }
    put(VMT_STRINGS + 0xc, STRINGS_GET);
    put(VMT_STRINGS + 0x14, STRINGS_COUNT);
    put(VMT_GRAPHIC + 0x1c, GRAPHIC_EMPTY);
    put(VMT_BITMAP + 0x1c, BITMAP_EMPTY);
    put(VMT_BITMAP + 0x20, BITMAP_HEIGHT);
    put(VMT_BITMAP + 0x2c, BITMAP_WIDTH);
    put(VMT_BITMAP + 0x34, BITMAP_SET_HEIGHT);
    put(VMT_BITMAP + 0x3c, BITMAP_SET_TRANSPARENT);
    put(VMT_BITMAP + 0x40, BITMAP_SET_WIDTH);
    for (uint32_t l = 0; l < LISTS; l++)
        for (uint32_t i = 0; i < 256; i++) {
            put(ITEM(l, i) + 0x20, ITEM(l, i) + 0x30);
            put(ITEM(l, i) + 0x30, VMT_GRAPHIC);
            put(ITEM(l, i) + 0x3c, ITEM(l, i));
        }
}

/* the states DXInput1.Update read: each device's at +2038h, both at +45h */
void vcl_input(void)
{
    uint32_t k = dx_input_states(DX_KEYBOARD), j = dx_input_states(DX_JOYSTICK), b = k | j;
    put(KEYBOARD + 0x2038, k);
    put(JOYSTICK + 0x2038, j);
    for (int i = 0; input && i < 4; i++)
        wr8(input + 0x45 + (uint32_t)i, b >> (8 * i));
}

void vcl_language(int l)
{
    language = l;
}

bool vcl_timer(int *interval)
{
    if (timer.interval >= 0)
        *interval = timer.interval;
    return timer.enabled;
}

static const vcl_component_t *slot(uint32_t object)
{
    uint32_t s = (object - COMPONENT(FIRST_FIELD)) / 0x400u;
    return s < SLOTS ? slots[s] : NULL;
}

static int list_of(uint32_t collection)
{
    return (int)((collection - COLLECTION(0)) / 0x100u);
}

static void item_of(uint32_t item, int *list, int *index)
{
    *list = (int)((item - ITEMS) / 0x4000u);
    *index = (int)((item - ITEMS) % 0x4000u / 0x40u);
}

/* a canvas, or its font, pen or brush */
static int canvas_of(uint32_t at)
{
    uint32_t c = (at - CANVASES) / 0x400u;
    return c < CANVAS_COUNT ? (int)c : 0;
}

static int bitmap_of(uint32_t at)
{
    uint32_t b = (at - BITMAPS) / 0x100u;
    return b < (uint32_t)bitmap_count ? (int)b : -1;
}

/* what a canvas draws on: the screen (NULL) or a 24-bit bitmap */
static image_t *image_of(int c)
{
    if (c <= 0)
        return NULL;
    if (c < CANVAS_BITMAP(0))
        return form_image(c - CANVAS_IMAGE(0));
    return &bitmaps[c - CANVAS_BITMAP(0)].image;
}

/* TBitmap's Width and Height: what grows is white, as the VCL's PatBlt
 * WHITENESS leaves a new bitmap */
static void bitmap_size(image_t *b, int w, int h)
{
    int ow = b->w, oh = b->h;
    image_resize(b, w, h);
    if (w > ow)
        image_fill_rect(b, ow, 0, w, h, 0xffffff);
    if (h > oh)
        image_fill_rect(b, 0, oh, w, h, 0xffffff);
}

static uint32_t arg(int i) { return rd32(x86.r[X86_ESP] + 4u * (uint32_t)i); }
static void drop(uint32_t bytes) { x86.r[X86_ESP] += bytes; }

static void rect_at(uint32_t at, int *l, int *t, int *r, int *b)
{
    *l = (int32_t)rd32(at);
    *t = (int32_t)rd32(at + 4);
    *r = (int32_t)rd32(at + 8);
    *b = (int32_t)rd32(at + 12);
}

static void text_of(uint32_t at, char *buf, size_t size)
{
    uint32_t n;
    const char *s = x86_string(at, &n);
    snprintf(buf, size, "%.*s", (int)n, s);
}

static int player_of(uint32_t object)
{
    const vcl_component_t *c = slot(object);
    return c && c->kind == FIELD_PLAYER ? c->index : -1;
}

bool vcl_call(uint32_t target)
{
    uint32_t *r = x86.r;
    int list, index, L, T, R, B;
    int c = canvas_of(r[X86_EAX]);
    image_t *img = image_of(c);
    char text[512];
    switch (target) {
    case VCL_PictureItems:
    case VCL_WaveItems:
        r[X86_EAX] = ITEM((uint32_t)list_of(r[X86_EAX]), r[X86_EDX] & 0xff);
        return true;
    case VCL_CollectionCount: {
        int l = list_of(r[X86_EAX]);
        r[X86_EAX] = (uint32_t)(l < DX_IMAGE_LISTS ? dx_images_count(l) : dx_waves_count(l - DX_IMAGE_LISTS));
        return true;
    }
    case VCL_ItemDraw: /* Item.Draw(Dest, X, Y, PatternIndex) */
        item_of(r[X86_EAX], &list, &index);
        dx_images_draw(list, index, (int32_t)r[X86_ECX], (int32_t)arg(1));
        drop(8);
        return true;
    case VCL_ItemStretchDraw: /* Item.StretchDraw(Dest, Rect, PatternIndex) */
        item_of(r[X86_EAX], &list, &index);
        rect_at(r[X86_ECX], &L, &T, &R, &B);
        dx_images_stretch(list, index, L, T, R, B);
        drop(4);
        return true;
    case VCL_ItemDrawAlpha: /* Item.DrawAlpha(Dest, Rect, PatternIndex, Alpha) */
        item_of(r[X86_EAX], &list, &index);
        rect_at(r[X86_ECX], &L, &T, &R, &B);
        dx_images_draw_alpha(list, index, L, T, R, B, (int32_t)arg(0));
        drop(8);
        return true;
    case VCL_ItemDrawRotate: { /* Item.DrawRotate(Dest, X, Y, Width, Height, PatternIndex, CenterX, CenterY, Angle) */
        item_of(r[X86_EAX], &list, &index);
        double cx = f64(rd64(r[X86_ESP] + 12)), cy = f64(rd64(r[X86_ESP] + 4));
        dx_images_rotate(list, index, (int32_t)r[X86_ECX], (int32_t)arg(8), (int32_t)arg(7), (int32_t)arg(6),
            cx, cy, (int32_t)arg(0));
        drop(0x24);
        return true;
    }
    case VCL_ItemWidth:
    case VCL_ItemHeight: {
        item_of(r[X86_EAX], &list, &index);
        const surface_t *s = dx_images_get(list, index);
        r[X86_EAX] = s ? (uint32_t)(target == VCL_ItemWidth ? s->w : s->h) : 0;
        return true;
    }
    case VCL_PictureBitmap: /* Picture.Bitmap: the item's picture stands for it */
        return true;
    case GRAPHIC_EMPTY: {
        item_of(r[X86_EAX] - 0x30, &list, &index);
        r[X86_EAX] = (r[X86_EAX] & ~0xffu) | (dx_images_get(list, index) ? 0u : 1u);
        return true;
    }
    case VCL_WavePlay: /* Item.Play(Wait) */
        item_of(r[X86_EAX], &list, &index);
        dx_waves_play(list - DX_IMAGE_LISTS, index);
        return true;
    case VCL_WaveStop:
        item_of(r[X86_EAX], &list, &index);
        dx_waves_stop(list - DX_IMAGE_LISTS, index);
        return true;
    case STRINGS_GET: { /* Lines[i] */
        int memo = (int)((r[X86_EAX] - LINES(0)) / 0x100u);
        const char *line = memo >= DFM_LINES ? form_memo_line(memo - DFM_LINES, (int)r[X86_EDX])
                                             : texts_line(language, memo, r[X86_EDX]);
        wr32(r[X86_ECX], x86_string_new(line, (uint32_t)strlen(line)));
        return true;
    }
    case STRINGS_COUNT: {
        int memo = (int)((r[X86_EAX] - LINES(0)) / 0x100u);
        r[X86_EAX] = (uint32_t)(memo >= DFM_LINES ? form_memo_count(memo - DFM_LINES) : (int)texts_count(language, memo));
        return true;
    }
    case VCL_InputUpdate: /* DXInput1.Update */
        dx_input_update();
        vcl_input();
        return true;
    case VCL_SurfaceCanvas:
        r[X86_EAX] = CANVAS(0);
        return true;
    case FORM_METHOD: /* the window's own (Repaint, Show...): it stays as it is */
    case VCL_CanvasRelease:
    case VCL_FontName: /* Comic Sans MS is all the games ask for */
    case VCL_SetLeft:
    case VCL_SetTop:
    case VCL_SetWidth:
    case VCL_SetHeight:
    case VCL_SoundInitialize:
    case VCL_Flip: /* the frame goes out when the timer's event ends */
        return true;
    case VCL_BrushColor:
        canvases[c].brush = r[X86_EDX];
        return true;
    case VCL_BrushStyle: /* bsClear is 1 */
        canvases[c].hollow = (r[X86_EDX] & 0xff) == 1;
        return true;
    case VCL_PenColor:
        canvases[c].pen = r[X86_EDX];
        return true;
    case VCL_FontSize:
        canvases[c].font_size = (int)(r[X86_EDX] & 0xff);
        return true;
    case VCL_FontColor:
        canvases[c].font = r[X86_EDX];
        return true;
    case VCL_MoveTo:
        canvases[c].pen_x = (int32_t)r[X86_EDX];
        canvases[c].pen_y = (int32_t)r[X86_ECX];
        return true;
    case VCL_LineTo: { /* Canvas.LineTo(X, Y) with the pen, its last point left out */
        int x = canvases[c].pen_x, y = canvases[c].pen_y, x1 = (int32_t)r[X86_EDX], y1 = (int32_t)r[X86_ECX];
        int dx = abs(x1 - x), dy = -abs(y1 - y), sx = x < x1 ? 1 : -1, sy = y < y1 ? 1 : -1, err = dx + dy;
        while (x != x1 || y != y1) {
            if (img)
                image_set_pixel(img, x, y, canvases[c].pen);
            else
                canvas_fill_rect(dx_screen(), x, y, x + 1, y + 1, canvases[c].pen);
            int e2 = 2 * err;
            if (e2 >= dy) {
                err += dy;
                x += sx;
            }
            if (e2 <= dx) {
                err += dx;
                y += sy;
            }
        }
        canvases[c].pen_x = x1;
        canvases[c].pen_y = y1;
        return true;
    }
    case VCL_DXDrawDisplay: /* its width, height, bit count: the frontend's */
    case VCL_DXDrawOptions: /* the display it sets is the frontend's */
    case VCL_DXDrawInitialize:
        return true;
    case VCL_Ellipse: /* Canvas.Ellipse(X1, Y1, X2, Y2) */
        canvas_ellipse(dx_screen(), (int32_t)r[X86_EDX], (int32_t)r[X86_ECX], (int32_t)arg(1), (int32_t)arg(0),
            canvases[c].pen, canvases[c].brush, canvases[c].hollow);
        drop(8);
        return true;
    case VCL_TextWidth:
        text_of(r[X86_EDX], text, sizeof text);
        r[X86_EAX] = (uint32_t)canvas_text_width(canvases[c].font_size, text);
        return true;
    case VCL_TextOut: /* Canvas.TextOut(X, Y, Text), the brush clear */
        text_of(arg(0), text, sizeof text);
        if (!img)
            canvas_text_out(dx_screen(), (int32_t)r[X86_EDX], (int32_t)r[X86_ECX], canvases[c].font,
                canvases[c].font_size, text);
        drop(4);
        return true;
    case VCL_FillRect: /* Canvas.FillRect(Rect) with the brush */
        rect_at(r[X86_EDX], &L, &T, &R, &B);
        if (img)
            image_fill_rect(img, L, T, R, B, canvases[c].brush);
        else
            canvas_fill_rect(dx_screen(), L, T, R, B, canvases[c].brush);
        return true;
    case VCL_FrameRect: /* Canvas.FrameRect(Rect) with the brush */
        rect_at(r[X86_EDX], &L, &T, &R, &B);
        if (!img)
            canvas_frame_rect(dx_screen(), L, T, R, B, canvases[c].brush);
        return true;
    case VCL_RoundRect: /* Canvas.RoundRect(X1, Y1, X2, Y2, X3, Y3) */
        if (!img)
            canvas_round_rect(dx_screen(), (int32_t)r[X86_EDX], (int32_t)r[X86_ECX], (int32_t)arg(3),
                (int32_t)arg(2), (int32_t)arg(1), (int32_t)arg(0), canvases[c].pen, canvases[c].brush);
        drop(16);
        return true;
    case VCL_GetPixel: /* Canvas.Pixels[X, Y] */
        if (img) {
            r[X86_EAX] = canvas_pixel(img, (int32_t)r[X86_EDX], (int32_t)r[X86_ECX]);
        } else {
            const surface_t *s = dx_screen();
            int x = (int32_t)r[X86_EDX], y = (int32_t)r[X86_ECX];
            uint16_t p = x >= 0 && y >= 0 && x < s->w && y < s->h ? s->px[(size_t)y * s->w + x] : 0;
            r[X86_EAX] = (uint32_t)((p >> 8 & 0xf8) | (p >> 3 & 0xfc) << 8 | (p << 3 & 0xf8) << 16);
        }
        return true;
    case VCL_SetPixel: /* Canvas.Pixels[X, Y] := Color */
        if (img)
            image_set_pixel(img, (int32_t)r[X86_EDX], (int32_t)r[X86_ECX], arg(0));
        else
            canvas_fill_rect(dx_screen(), (int32_t)r[X86_EDX], (int32_t)r[X86_ECX], (int32_t)r[X86_EDX] + 1,
                (int32_t)r[X86_ECX] + 1, arg(0));
        drop(4);
        return true;
    case VCL_CopyRect: { /* Canvas.CopyRect(Dest, Canvas, Source) */
        int sl, st, sr, sb;
        image_t *src = image_of(canvas_of(r[X86_ECX]));
        rect_at(r[X86_EDX], &L, &T, &R, &B);
        rect_at(arg(0), &sl, &st, &sr, &sb);
        if (img && src)
            canvas_copy_rect(img, L, T, R, B, src, sl, st, sr, sb);
        drop(4);
        return true;
    }
    case VCL_Draw: { /* Canvas.Draw(X, Y, Graphic): a TBitmap, or a TImage's
                      * picture, transparent by its bottom left pixel */
        int b = bitmap_of(arg(0));
        const vcl_component_t *k = slot(arg(0) - 0x200);
        if (!img && b >= 0)
            canvas_draw(dx_screen(), (int32_t)r[X86_EDX], (int32_t)r[X86_ECX], &bitmaps[b].image,
                bitmaps[b].transparent, bitmaps[b].color);
        else if (!img && k && k->kind == FIELD_IMAGE) {
            const image_t *p = form_image(k->index);
            canvas_draw(dx_screen(), (int32_t)r[X86_EDX], (int32_t)r[X86_ECX], p, true, canvas_pixel(p, 0, p->h - 1));
        }
        drop(4);
        return true;
    }
    case VCL_FormCanvas: /* the window's, drawn over what OpenGL drew */
        r[X86_EAX] = CANVAS(0);
        return true;
    case VCL_ScreenWidth:
        r[X86_EAX] = (uint32_t)dx_screen()->w;
        return true;
    case VCL_ScreenHeight:
        r[X86_EAX] = (uint32_t)dx_screen()->h;
        return true;
    case VCL_Handle:
        r[X86_EAX] = 1;
        return true;
    case VCL_SetColor:
    case VCL_WaveVolume:
        return true;
    case VCL_CollectionAdd: { /* Items.Add: the new item */
        int l = list_of(r[X86_EAX]);
        int n = l < DX_IMAGE_LISTS ? dx_images_add(l) : dx_waves_add(l - DX_IMAGE_LISTS);
        r[X86_EAX] = ITEM((uint32_t)l, (uint32_t)n - 1);
        return true;
    }
    case VCL_CollectionClear: { /* Items.Clear */
        int l = list_of(r[X86_EAX]);
        if (l >= DX_IMAGE_LISTS)
            dx_waves_clear(l - DX_IMAGE_LISTS);
        return true;
    }
    case VCL_WaveLoadFile: /* Items[i].Wave.LoadFromFile(FileName) */
        item_of(r[X86_EAX], &list, &index);
        text_of(r[X86_EDX], text, sizeof text);
        dx_waves_load(list - DX_IMAGE_LISTS, index, text);
        return true;
    case VCL_WaveLooped:
        item_of(r[X86_EAX], &list, &index);
        dx_waves_loop(list - DX_IMAGE_LISTS, index, r[X86_EDX] & 0xff);
        return true;
    case WINMM_joyGetPos: { /* joyGetPos(id, info): the joystick's, its eight buttons */
        uint32_t s = dx_input_states(DX_JOYSTICK), info = arg(1);
        wr32(info, s & 4 ? 0 : s & 8 ? 65535 : 32767);
        wr32(info + 4, s & 1 ? 0 : s & 2 ? 65535 : 32767);
        wr32(info + 8, 32767);
        wr32(info + 12, s >> 4 & 0x3ff);
        drop(8);
        r[X86_EAX] = 0;
        return true;
    }
    case VCL_ImageCanvas: { /* TImage.Canvas */
        const vcl_component_t *k = slot(r[X86_EAX]);
        r[X86_EAX] = CANVAS(CANVAS_IMAGE(k && k->kind == FIELD_IMAGE ? (uint32_t)k->index : 0u));
        return true;
    }
    case VCL_LoadFromFile: { /* TImage.Picture.LoadFromFile(FileName) */
        const vcl_component_t *k = slot(r[X86_EAX] - 0x200);
        text_of(r[X86_EDX], text, sizeof text);
        if (k && k->kind == FIELD_IMAGE)
            form_image_load(k->index, text);
        return true;
    }
    case RTL_Free: { /* TObject.Free: the objects live as long as the game, but for a bitmap made and freed within
                        a frame (the last made) */
        int b = bitmap_of(r[X86_EAX]);
        if (b >= 0 && b == bitmap_count - 1) {
            image_free(&bitmaps[b].image);
            bitmap_count--;
        }
        return true;
    }
    case VCL_BitmapCreate: /* TBitmap.Create */
        if (bitmap_count == MAX_BITMAPS)
            x86_fail("too many bitmaps", target);
        memset(&bitmaps[bitmap_count], 0, sizeof bitmaps[bitmap_count]);
        image_new(&bitmaps[bitmap_count].image, 0, 0);
        put(BITMAP(bitmap_count), VMT_BITMAP);
        r[X86_EAX] = BITMAP(bitmap_count++);
        return true;
    case VCL_BitmapCanvas: {
        int b = bitmap_of(r[X86_EAX]);
        r[X86_EAX] = CANVAS(CANVAS_BITMAP(b < 0 ? 0 : b));
        return true;
    }
    case VCL_TransparentColor:
    case BITMAP_EMPTY:
    case BITMAP_HEIGHT:
    case BITMAP_WIDTH:
    case BITMAP_SET_HEIGHT:
    case BITMAP_SET_TRANSPARENT:
    case BITMAP_SET_WIDTH: {
        int b = bitmap_of(r[X86_EAX]);
        if (b < 0)
            x86_fail("not a bitmap", r[X86_EAX]);
        image_t *bi = &bitmaps[b].image;
        switch (target) {
        case VCL_TransparentColor: bitmaps[b].color = r[X86_EDX]; break;
        case BITMAP_EMPTY: r[X86_EAX] = (r[X86_EAX] & ~0xffu) | (!bi->w || !bi->h); break;
        case BITMAP_HEIGHT: r[X86_EAX] = (uint32_t)bi->h; break;
        case BITMAP_WIDTH: r[X86_EAX] = (uint32_t)bi->w; break;
        case BITMAP_SET_HEIGHT: bitmap_size(bi, bi->w, (int32_t)r[X86_EDX]); break;
        case BITMAP_SET_TRANSPARENT: bitmaps[b].transparent = r[X86_EDX] & 0xff; break;
        case BITMAP_SET_WIDTH: bitmap_size(bi, (int32_t)r[X86_EDX], bi->h); break;
        }
        return true;
    }
    case VCL_Terminate:
    case RTL_Halt: /* Escape: Halt, the game's end */
        dx_terminate();
        return true;
    case USER_SystemParametersInfo: /* the screen saver and Ctrl+Alt+Del it switched off: nothing here */
        drop(16);
        r[X86_EAX] = 1;
        return true;
    case VCL_TimerEnabled:
        timer.enabled = r[X86_EDX] & 0xff;
        return true;
    case VCL_TimerInterval:
        timer.interval = (int32_t)r[X86_EDX] < 0 ? 0 : (int)r[X86_EDX];
        return true;
    case VCL_MediaOpen: /* the FileName, set at +300h */
        text_of(rd32(r[X86_EAX] + 0x300), text, sizeof text);
        media_open(player_of(r[X86_EAX]), text);
        return true;
    case VCL_MediaPlay:
        media_play(player_of(r[X86_EAX]));
        return true;
    case VCL_MediaStop:
        media_stop(player_of(r[X86_EAX]));
        return true;
    case VCL_MediaRewind:
        media_rewind(player_of(r[X86_EAX]));
        return true;
    case VCL_MediaLength:
        r[X86_EAX] = media_length(player_of(r[X86_EAX]));
        return true;
    case VCL_MediaPosition:
        r[X86_EAX] = media_position(player_of(r[X86_EAX]));
        return true;
    }
    return false;
}

/* the canvases' pens, brushes and fonts, the timer, the bitmaps there are
 * (what they hold is drawn again each frame) and the language; the objects
 * the code reads are in the machine's regions */
void vcl_state(state_t *s)
{
    int count = bitmap_count;
    uint32_t layout = sizeof canvases + sizeof timer;
    STATE(s, layout);
    if (layout != sizeof canvases + sizeof timer)
        s->ok = false;
    STATE(s, language);
    STATE(s, input);
    STATE(s, timer);
    STATE(s, canvases);
    STATE(s, count);
    if (!s->saving && s->ok) {
        if (count < 0 || count > MAX_BITMAPS) {
            s->ok = false;
            return;
        }
        for (; bitmap_count < count; bitmap_count++) {
            memset(&bitmaps[bitmap_count], 0, sizeof bitmaps[bitmap_count]);
            image_new(&bitmaps[bitmap_count].image, 0, 0);
        }
        while (bitmap_count > count)
            image_free(&bitmaps[--bitmap_count].image);
    }
    for (int b = 0; s->ok && b < bitmap_count; b++) {
        STATE(s, bitmaps[b].transparent);
        STATE(s, bitmaps[b].color);
    }
}
