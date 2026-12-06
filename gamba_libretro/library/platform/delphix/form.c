#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gamba/delphix.h"
#include "gamba/state.h"

/* an item of a list of pictures: what the game made of it since it loaded, or
 * as it loaded (the exe's, made by FormCreate: the same in every session of
 * the game) kept in base once it is made something else, for a state of
 * another moment to put it back */
typedef struct {
    surface_t surface, base;
    bool dirty;
} picture_t;

typedef struct {
    uint8_t *data;
    wave_t wave;
    bool ok, looped;
    char *name; /* the file it was loaded from, none of the DFM's */
} sound_t;

static struct {
    image_t image[DX_FORM_IMAGES];
    struct {
        picture_t *item;
        int count, base_count; /* the items there were when the game had loaded */
        bool derived;          /* made again by the game's own state, from files by name */
    } list[DX_IMAGE_LISTS];
    struct {
        sound_t *item;
        int count;
    } waves[DX_WAVE_LISTS];
    struct {
        char **line;
        int count;
    } memo[DX_MEMOS];
    surface_t screen;
    dx_player_t player[DX_PLAYERS];
    uint32_t pad[DX_PLAYERS], input[DX_DEVICES], states[DX_DEVICES];
} form;

static int named(const char *const *names, int n, const char *name)
{
    for (int i = 0; i < n; i++)
        if (names[i] && !strcmp(names[i], name))
            return i;
    return -1;
}

/* a TImage's picture (no item name) or an item of a list */
static void from_dfm(void *ctx, const dfm_item_t *item)
{
    const form_layout_t *layout = ctx;
    if (item->line) {
        int m = named(layout->memos, DX_MEMOS, item->component);
        if (m >= 0) {
            form.memo[m].line = realloc(form.memo[m].line, (size_t)(form.memo[m].count + 1) * sizeof(char *));
            form.memo[m].line[form.memo[m].count++] = strdup(item->line);
        }
        return;
    }
    int i = named(layout->images, DX_FORM_IMAGES, item->component);
    if (i >= 0 && !*item->name) {
        image_t img;
        if (item->data.data && image_picture(item->data.data, item->data.size, &img)) {
            image_free(&form.image[i]);
            form.image[i] = img;
        }
        return;
    }
    int l = named(layout->lists, DX_IMAGE_LISTS, item->component);
    if (l >= 0) {
        int n = dx_images_add(l) - 1;
        image_t img;
        if (item->data.data && image_picture(item->data.data, item->data.size, &img)) {
            surface_from_image(&form.list[l].item[n].surface, &img, item->transparent, item->transparent_color);
            image_free(&img);
        }
        return;
    }
    l = named(layout->waves, DX_WAVE_LISTS, item->component);
    if (l >= 0) {
        int n = dx_waves_add(l) - 1;
        sound_t *s = &form.waves[l].item[n];
        s->ok = item->data.data && wave_parse(item->data.data, item->data.size, &s->wave);
        s->looped = item->looped;
    }
}

bool form_create(const uint8_t *exe, size_t size, const form_layout_t *layout)
{
    form_destroy();
    surface_new(&form.screen, layout->width, layout->height);
    static const dx_player_t usual[DX_PLAYERS] = { { DX_KEYBOARD, 8 }, { DX_JOYSTICK, 8 } };
    memcpy(form.player, layout->players[0].bits ? layout->players : usual, sizeof form.player);
    blob_t dfm;
    return pe_resource(exe, size, 10, "TFORM1", &dfm) && dfm_items(dfm.data, dfm.size, from_dfm, (void *)layout);
}

void form_destroy(void)
{
    surface_free(&form.screen);
    for (int i = 0; i < DX_FORM_IMAGES; i++)
        image_free(&form.image[i]);
    for (int m = 0; m < DX_MEMOS; m++) {
        for (int i = 0; i < form.memo[m].count; i++)
            free(form.memo[m].line[i]);
        free(form.memo[m].line);
    }
    for (int l = 0; l < DX_IMAGE_LISTS; l++) {
        for (int i = 0; i < form.list[l].count; i++) {
            surface_free(&form.list[l].item[i].surface);
            surface_free(&form.list[l].item[i].base);
        }
        free(form.list[l].item);
    }
    for (int l = 0; l < DX_WAVE_LISTS; l++) {
        for (int i = 0; i < form.waves[l].count; i++) {
            free(form.waves[l].item[i].data);
            free(form.waves[l].item[i].name);
        }
        free(form.waves[l].item);
    }
    memset(&form, 0, sizeof form);
}

image_t *form_image(int image)
{
    return &form.image[image];
}

int form_memo_count(int memo)
{
    return form.memo[memo].count;
}

const char *form_memo_line(int memo, int index)
{
    return index >= 0 && index < form.memo[memo].count ? form.memo[memo].line[index] : "";
}

/* Picture.LoadFromFile: the picture is the file's, or stays as it was */
bool form_image_load(int image, const char *name)
{
    size_t size;
    uint8_t *data = vfs_load(name, &size);
    image_t img;
    bool ok = data && image_bmp(data, size, &img);
    free(data);
    if (!ok) {
        gamba_log("cannot load the picture %s\n", name);
        return false;
    }
    image_free(&form.image[image]);
    form.image[image] = img;
    return true;
}

/* Picture.Bitmap.Width and Height: what was there stays at the top left */
void form_image_resize(int image, int w, int h)
{
    image_resize(&form.image[image], w, h);
}

/* an item's surface to make over: what it is, if as it loaded, goes to base */
static surface_t *edit(int list, int index)
{
    picture_t *p = &form.list[list].item[index];
    if (!p->dirty && index < form.list[list].base_count) {
        p->base = p->surface;
        memset(&p->surface, 0, sizeof p->surface);
    } else {
        surface_free(&p->surface);
    }
    p->dirty = true;
    return &p->surface;
}

int dx_images_add(int list)
{
    int n = form.list[list].count + 1;
    form.list[list].item = realloc(form.list[list].item, n * sizeof(picture_t));
    memset(&form.list[list].item[n - 1], 0, sizeof(picture_t));
    return form.list[list].count = n;
}

int dx_images_count(int list)
{
    return form.list[list].count;
}

/* Items[index].Picture := image's picture, Transparent, TransparentColor,
 * then Restore, which makes its 16-bit surface */
void dx_images_assign(int list, int index, int image, bool transparent, uint32_t color)
{
    if (index < 0 || index >= form.list[list].count)
        return;
    surface_from_image(edit(list, index), &form.image[image], transparent, color);
}

const surface_t *dx_images_get(int list, int index)
{
    if (index < 0 || index >= form.list[list].count || !form.list[list].item[index].surface.px)
        return NULL;
    return &form.list[list].item[index].surface;
}

int dx_waves_add(int list)
{
    int n = form.waves[list].count + 1;
    form.waves[list].item = realloc(form.waves[list].item, n * sizeof(sound_t));
    memset(&form.waves[list].item[n - 1], 0, sizeof(sound_t));
    return form.waves[list].count = n;
}

void dx_waves_clear(int list)
{
    for (int i = 0; i < form.waves[list].count; i++) {
        sound_t *s = &form.waves[list].item[i];
        dx_stop(&s->wave);
        free(s->data);
        free(s->name);
    }
    form.waves[list].count = 0;
}

int dx_waves_count(int list)
{
    return form.waves[list].count;
}

/* the file of a wave as the game names it, or an .ogg or an .mp3 of that name
 * in its place (a mod's, over the game's .wav) */
static uint8_t *wave_file(const char *name, size_t *size)
{
    const char *dot = strrchr(name, '.');
    static const char *const others[] = { ".ogg", ".mp3" };
    for (int i = 0; dot && i < 2; i++) {
        char other[512];
        snprintf(other, sizeof other, "%.*s%s", (int)(dot - name), name, others[i]);
        uint8_t *data = vfs_load(other, size);
        if (data) {
            gamba_log("the wave %s is %s\n", name, other);
            return data;
        }
    }
    return vfs_load(name, size);
}

/* Items[index].Wave.LoadFromFile */
bool dx_waves_load(int list, int index, const char *name)
{
    if (index < 0 || index >= form.waves[list].count)
        return false;
    sound_t *s = &form.waves[list].item[index];
    size_t size;
    uint8_t *data = wave_file(name, &size);
    wave_t wave;
    uint8_t *pcm;
    if (!data || !wave_decode(data, size, &wave, &pcm)) {
        free(data);
        gamba_log("cannot load the wave %s\n", name);
        return false;
    }
    free(s->data);
    free(s->name);
    if (pcm) {
        free(data);
        data = pcm;
    }
    s->data = data;
    s->name = strdup(name);
    s->wave = wave;
    return s->ok = true;
}

const wave_t *dx_waves_get(int list, int index)
{
    if (index < 0 || index >= form.waves[list].count || !form.waves[list].item[index].ok)
        return NULL;
    return &form.waves[list].item[index].wave;
}

surface_t *dx_screen(void)
{
    return &form.screen;
}

uint32_t form_image_pixel(int image, int x, int y)
{
    return canvas_pixel(&form.image[image], x, y);
}

void dx_images_draw(int list, int index, int x, int y)
{
    const surface_t *s = dx_images_get(list, index);
    if (s)
        dx_draw(&form.screen, x, y, s);
}

/* Items[index].StretchDraw: a DirectDraw Blt onto the rect */
void dx_images_stretch(int list, int index, int l, int t, int r, int b)
{
    const surface_t *s = dx_images_get(list, index);
    if (s)
        dx_draw_alpha(&form.screen, l, t, r, b, s, 255);
}

void dx_images_rotate(int list, int index, int x, int y, int w, int h, double cx, double cy, int angle)
{
    const surface_t *s = dx_images_get(list, index);
    if (s)
        dx_draw_rotate(&form.screen, x, y, w, h, s, cx, cy, angle);
}

void dx_images_draw_alpha(int list, int index, int l, int t, int r, int b, int alpha)
{
    const surface_t *s = dx_images_get(list, index);
    if (s)
        dx_draw_alpha(&form.screen, l, t, r, b, s, alpha);
}

void dx_waves_loop(int list, int index, bool looped)
{
    if (index >= 0 && index < form.waves[list].count)
        form.waves[list].item[index].looped = looped;
}

/* Items[index].Play: each call plays the wave once more, over the others,
 * over and over if the item is Looped */
void dx_waves_play(int list, int index)
{
    const wave_t *w = dx_waves_get(list, index);
    if (w)
        dx_play(w, form.waves[list].item[index].looped);
}

void dx_waves_stop(int list, int index)
{
    const wave_t *w = dx_waves_get(list, index);
    if (w)
        dx_stop(w);
}

static bool terminated;

/* Application.Terminate: the frontend is asked to close the core */
void dx_terminate(void)
{
    terminated = true;
}

bool dx_terminated(void)
{
    bool t = terminated;
    terminated = false;
    return t;
}

int dx_players(void)
{
    int n = 0;
    while (n < DX_PLAYERS && form.player[n].bits)
        n++;
    return n;
}

void dx_input_player(unsigned player, uint32_t states)
{
    int used[DX_DEVICES] = { 0 };
    form.pad[player] = states;
    memset(form.input, 0, sizeof form.input);
    for (int p = 0; p < dx_players(); p++) {
        int d = form.player[p].device, bits = form.player[p].bits;
        form.input[d] |= (form.pad[p] & ((1u << bits) - 1)) << used[d];
        used[d] += bits;
    }
}

void dx_input_update(void)
{
    memcpy(form.states, form.input, sizeof form.states);
}

uint32_t dx_input_states(int device)
{
    return device < DX_DEVICES ? form.states[device] : form.states[DX_KEYBOARD] | form.states[DX_JOYSTICK];
}

/* Items[index].Picture.LoadFromFile, Transparent, TransparentColor, Restore */
bool dx_images_load(int list, int index, const char *name, bool transparent, uint32_t color)
{
    if (index < 0 || index >= form.list[list].count)
        return false;
    size_t size;
    uint8_t *data = vfs_load(name, &size);
    image_t img;
    bool ok = data && image_bmp(data, size, &img);
    free(data);
    if (!ok) {
        gamba_log("cannot load the picture %s\n", name);
        return false;
    }
    surface_from_image(edit(list, index), &img, transparent, color);
    image_free(&img);
    return true;
}

/* where a wave is in the lists, for the mixer's state to say it */
bool dx_wave_find(const wave_t *wave, int *list, int *index)
{
    for (int l = 0; l < DX_WAVE_LISTS; l++)
        for (int i = 0; i < form.waves[l].count; i++)
            if (form.waves[l].item[i].ok && &form.waves[l].item[i].wave == wave) {
                *list = l;
                *index = i;
                return true;
            }
    return false;
}

/* a surface: its size, color key and pixels */
static void surface_state(state_t *s, surface_t *sf)
{
    int w = sf->w, h = sf->h;
    STATE(s, w);
    STATE(s, h);
    if (!s->saving && s->ok) {
        if (w < 0 || h < 0 || (size_t)w * (size_t)h > (1u << 26)) {
            s->ok = false;
            return;
        }
        if (w != sf->w || h != sf->h || !sf->px) {
            surface_free(sf);
            if (w || h)
                surface_new(sf, w, h);
        }
    }
    STATE(s, sf->transparent);
    STATE(s, sf->key);
    if (sf->px)
        state_bytes(s, sf->px, (size_t)sf->w * (size_t)sf->h * sizeof *sf->px);
}

static void hash_bytes(uint64_t *h, const void *data, size_t n)
{
    const uint8_t *p = data;
    for (size_t i = 0; i < n; i++)
        *h = (*h ^ p[i]) * 1099511628211ull;
}

static uint64_t baseline;

/* the game has loaded: its lists as they are are what every session of it
 * starts from, which a state need not say (the hash says it is the same) */
void form_baseline(void)
{
    baseline = 1469598103934665603ull;
    for (int l = 0; l < DX_IMAGE_LISTS; l++) {
        form.list[l].base_count = form.list[l].count;
        hash_bytes(&baseline, &form.list[l].count, sizeof(int));
        for (int i = 0; i < form.list[l].count; i++) {
            picture_t *p = &form.list[l].item[i];
            surface_free(&p->base);
            p->dirty = false;
            hash_bytes(&baseline, &p->surface.w, 2 * sizeof(int));
            if (p->surface.px)
                hash_bytes(&baseline, p->surface.px, (size_t)p->surface.w * (size_t)p->surface.h * 2);
        }
    }
}

/* the pad, the pictures the games load into their lists (those made over
 * since the game loaded: the rest is the exe's), the waves they load from
 * files; the screen is drawn again every frame, the form's TImages are read
 * to make the items, and the DFM's pictures and waves are the exe's */
void form_state(state_t *s)
{
    STATE(s, form.pad);
    STATE(s, form.input);
    STATE(s, form.states);
    uint64_t same = baseline;
    STATE(s, same);
    if (same != baseline)
        s->ok = false;
    for (int l = 0; s->ok && l < DX_IMAGE_LISTS; l++) {
        if (form.list[l].derived)
            continue;
        int n = form.list[l].count, base = form.list[l].base_count;
        STATE(s, n);
        STATE(s, base);
        if (!s->saving && s->ok) {
            if (n < base || base != form.list[l].base_count || n > 1 << 16) {
                s->ok = false;
                return;
            }
            for (int i = n; i < form.list[l].count; i++) {
                surface_free(&form.list[l].item[i].surface);
                surface_free(&form.list[l].item[i].base);
            }
            form.list[l].item = realloc(form.list[l].item, (size_t)(n ? n : 1) * sizeof(picture_t));
            for (int i = form.list[l].count; i < n; i++)
                memset(&form.list[l].item[i], 0, sizeof(picture_t));
            form.list[l].count = n;
        }
        for (int i = 0; s->ok && i < n; i++) {
            picture_t *p = &form.list[l].item[i];
            bool made = p->dirty || i >= base;
            STATE(s, made);
            if (made) {
                if (!s->saving && i < base)
                    edit(l, i);
                surface_state(s, &p->surface);
            } else if (!s->saving && p->dirty) {
                surface_free(&p->surface);
                p->surface = p->base;
                memset(&p->base, 0, sizeof p->base);
                p->dirty = false;
            }
        }
    }
    for (int l = 0; l < DX_WAVE_LISTS; l++) {
        int n = form.waves[l].count;
        STATE(s, n);
        if (!s->saving && s->ok) {
            if (n < 0 || n > 1 << 16) {
                s->ok = false;
                return;
            }
            while (form.waves[l].count < n)
                dx_waves_add(l);
        }
        for (int i = 0; s->ok && i < n && i < form.waves[l].count; i++) {
            sound_t *w = &form.waves[l].item[i];
            uint32_t len = w->name ? (uint32_t)strlen(w->name) : 0;
            STATE(s, len);
            char name[512] = "";
            if (len >= sizeof name) {
                s->ok = false;
                return;
            }
            if (s->saving && len)
                memcpy(name, w->name, len);
            state_bytes(s, name, len);
            name[len] = 0;
            STATE(s, w->looped);
            if (!s->saving && len && (!w->name || strcmp(w->name, name)))
                dx_waves_load(l, i, name);
        }
    }
}

/* a list whose items the game makes again when its state is loaded (its
 * pictures come from files by name, which its own state says): not in the form's */
void form_derive(int list)
{
    form.list[list].derived = true;
}

