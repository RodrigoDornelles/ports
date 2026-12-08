#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* the frontend's log, and a message on its screen */
void gamba_log(const char *fmt, ...);
void gamba_notify(const char *text);
/* the frontend's save folder, NULL if none; the exe loaded */
const char *gamba_save_dir(void);
const uint8_t *gamba_exe(size_t *size);

/* the game's files: the folder of the Chaves.exe given as content, or a .zip
 * or .rar holding it, or a .m3u playlist, which lists the game first and more
 * after it, put over it in that order: archives (mods, whose files take the
 * place of the game's of the same name), a SoundFont (.sf2 or .sf3, the
 * bank) and other files (by the name the playlist writes, without its ./ and
 * ../), paths relative to the playlist; names are relative to the exe's
 * folder, '/' separated and matched without case, as Windows did */
bool vfs_open(const char *content);
void vfs_close(void);
const char *vfs_exe(void);
/* the SoundFont (.sf2 or .sf3) a playlist gave, the name vfs_load takes; NULL if none */
const char *vfs_bank(void);
bool vfs_exists(const char *name);
uint8_t *vfs_load(const char *name, size_t *size);
size_t vfs_list(const char *dir, const char **names, size_t max);

typedef struct {
    const uint8_t *data;
    size_t size;
} blob_t;

bool pe_resource(const uint8_t *exe, size_t size, unsigned type, const char *name, blob_t *out);
/* of a type known by its name ("JPEG") */
bool pe_named_resource(const uint8_t *exe, size_t size, const char *type, const char *name, blob_t *out);
const uint8_t *pe_va(const uint8_t *exe, size_t size, uint32_t va, size_t len);
bool pe_code(const uint8_t *exe, size_t size, blob_t *code, uint32_t *va);

/* an AnsiString literal of the exe's code */
size_t exe_literal(uint32_t va, const char **text);

/* the image and wave items of the form's TDXImageList and TDXWaveList
 * components, as the DFM stores them, and the Picture.Data of a component
 * (a TImage's, its name empty), and each line of a TMemo; data is empty
 * for an item without its picture or wave */
typedef struct {
    const char *component;
    const char *name;
    blob_t data;
    bool transparent;
    uint32_t transparent_color;
    bool looped;
    /* a line of a TMemo's Lines, name and data empty */
    const char *line;
} dfm_item_t;

typedef void (*dfm_item_fn)(void *ctx, const dfm_item_t *item);
bool dfm_items(const uint8_t *dfm, size_t size, dfm_item_fn fn, void *ctx);

/* 24-bit pictures as GDI read them: top-down, R G B */
typedef struct {
    int w, h;
    uint8_t *rgb;
} image_t;

bool image_bmp(const uint8_t *data, size_t size, image_t *out);
bool image_picture(const uint8_t *data, size_t size, image_t *out);
bool image_new(image_t *img, int w, int h);
/* a new size, what was there staying at the top left */
void image_resize(image_t *img, int w, int h);
void image_free(image_t *img);

typedef struct {
    const uint8_t *pcm;
    uint32_t frames;
    uint32_t rate;
    uint8_t channels, bits;
} wave_t;

bool wave_parse(const uint8_t *data, size_t size, wave_t *out);
/* a WAV, Ogg Vorbis or MP3: the last two are decoded into the buffer owned,
 * which the caller frees (NULL for a WAV, whose pcm is in data) */
bool wave_decode(const uint8_t *data, size_t size, wave_t *out, uint8_t **owned);

/* the game's settings, kept as key=value in streetchaves.ini of the frontend's
 * save folder (none: they are not kept) */
void config_open(const char *dir);
const char *config_get(const char *key);
void config_set(const char *key, const char *value);
void config_clear(void);
bool config_save(void);
void config_close(void);

/* the seed of every random the games draw (Randomize) and the ms of the day
 * their clocks start at: the time of the day, as Randomize took it, unless
 * one was set (netplay's handshake gives the peers one, before the game
 * loads); the next game loaded takes the time again */
uint32_t randomize_seed(void);
void randomize_seed_set(uint32_t seed);

/* Sin and Cos the same on every architecture (platform/emu/math.c) */
double freebsd_sin(double x);
double freebsd_cos(double x);
