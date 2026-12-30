#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "libretro.h"

#include "gamba/delphix.h"
#include "gamba/state.h"

/* the pads a game reads: Fainou Faiti has three players, the others two */
#define GAMBA_PADS 3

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
     * changes them; NULL if it reads none */
    void (*configure)(void);
    /* the key of its level option, NULL if it has none */
    const char *level;
    /* what it keeps outside the machine and the platform (its Nim's variables),
     * written or read (gamba/state.h); NULL, a game with no state to save */
    void (*state)(state_t *s);
    /* how many may play over the network (0: none); and what puts the game
     * where they all are in, at the fighter selection, with their coins
     * (the players that play, a bit each: 1 is the host's, their picks and the
     * host's place, which are what the room lets them choose) */
    int players;
    void (*netgame)(unsigned players, const uint8_t picks[GAMBA_PADS], unsigned place);
    /* what the room lets each player pick (a character) and the host choose (a stage):
     * labels ending at a NULL, the first the default; NULL, nothing to choose */
    const char *const *picks, *const *places;
    /* whether the match that began is over, asked of the host after each
     * frame: the fight ended, the players back in the room; NULL, never */
    bool (*netover)(void);
    /* a frame: each pad's buttons held, and those pressed since the last
     * (RETRO_DEVICE_ID_JOYPAD_* bits); the ms it lasts */
    int (*frame)(const uint16_t held[GAMBA_PADS], const uint16_t pressed[GAMBA_PADS]);
} gamba_game_t;

extern const gamba_game_t streetchaves_game, madrugaworld_game, chavesarena_game, madrugahome_game, fainoufaiti_game,
    highwaymadruga_game, madrugamars_game, codenamemadruga_game;

/* library/gamba.nim, every game's Nim */
void gamba_NimMain(void);

/* the game whose unit the exe has, NULL if none (platform/core/games.c) */
const gamba_game_t *gamba_detect(const uint8_t *exe, size_t size);
extern const gamba_game_t *const gamba_games[];

/* the options of every game: gamba-credits (and gamba-mw-synth, Madruga World's). A game's own
 * are gamba-<two letters of the game>-<name>, in its options, as
 * gamba-sc-nivel (Street Chaves) and gamba-ca-nivel (Chaves Arena) */
extern const struct retro_variable gamba_options[];
/* a level option's value, 0 the game's own */
int gamba_level(const char *key);
/* the host's levels and coins for a session's sake, which the options of the machine give way to (-1: the options') */
void gamba_net_options(int level, int credits);

/* gamba-credits: a coin is needed to start and the credits are shown (the
 * default), or neither is */
bool gamba_credits(void);

/* the frontend's, for the games: an option's value (NULL if unset) */
const char *gamba_option(const char *key);

#define GAMBA_PRESSED(b, id) ((b) >> RETRO_DEVICE_ID_JOYPAD_##id & 1)

/* a pad as DXInput's states, the order the games' keys had: isUp, isDown,
 * isLeft, isRight, then B A X Y L R L2 START as the buttons (platform/core/input.c) */
uint32_t gamba_states(uint16_t held);

/* the key of FormKeyDown a button pressed is, by player (GAMBA_ANY: any);
 * the table ends at a key 0 */
#define GAMBA_ANY (-1)
typedef struct {
    int player;
    unsigned button;
    uint16_t key;
} gamba_key_t;

/* the keys of the table the pads pressed give, in keys (GAMBA_KEYS at
 * most); how many */
#define GAMBA_KEYS 32
int gamba_keys(const gamba_key_t *table, const uint16_t pressed[GAMBA_PADS], uint16_t keys[GAMBA_KEYS]);
