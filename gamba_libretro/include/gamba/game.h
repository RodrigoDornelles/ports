#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "libretro.h"

#include "gamba/delphix.h"

/* A game the core runs (library/game/<game>/game.c), known by a unit only
 * its exe has (PACKAGEINFO); platform/core/games.c lists them and the
 * frontend (platform/core/libretro.c) asks no more of one than this */
typedef struct {
    const char *name;
    const char *unit;
    /* DXTimer1.Interval in its DFM, the ms of a frame until one says */
    int interval;
    /* drawn with OpenGL: its fixed pipeline's shaders (gamba/opengl.h),
     * the frontend's context asked for; NULL, a 16-bit screen of its own */
    const char *vertex, *fragment;
    /* its core options, ending at a NULL key */
    const struct retro_variable *options;
    /* from the exe the frontend gave, all of it but the files read later;
     * false if it cannot run, said in the log */
    bool (*load)(const uint8_t *exe, size_t size);
    void (*unload)(void);
    /* its options read again, the first time and when the frontend
     * changes them; its input descriptors given (gamba_describe) */
    void (*configure)(void);
    /* a frame: each pad's buttons held, and those pressed since the last
     * (RETRO_DEVICE_ID_JOYPAD_* bits); the ms it lasts */
    int (*frame)(const uint16_t held[2], const uint16_t pressed[2]);
    /* what it shows, without OpenGL; its size is the screen its form
     * made (dx_screen), the frontend's frame */
    const surface_t *(*screen)(void);
} gamba_game_t;

extern const gamba_game_t streetchaves_game, madrugaworld_game, chavesarena_game;

/* library/gamba.nim, every game's Nim */
void gamba_NimMain(void);

/* the game whose unit the exe has, NULL if none (platform/core/games.c) */
const gamba_game_t *gamba_detect(const uint8_t *exe, size_t size);
extern const gamba_game_t *const gamba_games[];

/* the options every game reads its way: gamba-resolution, the original's
 * or a 16:9 one (a game drawn at its own size reads none), and gamba-level,
 * the difficulty: 0 for the one the game keeps, else 1 (very easy) to 5
 * (very hard), each game putting it on its own scale */
extern const struct retro_variable gamba_options[];
int gamba_level(void);

/* the frontend's, for the games: an option's value (NULL if unset), the
 * descriptors of the pads (ending at a 0 description) */
const char *gamba_option(const char *key);
void gamba_describe(const struct retro_input_descriptor *desc);

#define GAMBA_PRESSED(b, id) ((b) >> RETRO_DEVICE_ID_JOYPAD_##id & 1)
