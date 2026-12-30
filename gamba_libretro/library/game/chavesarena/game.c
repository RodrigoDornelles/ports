#include <stdio.h>

#include "gamba/chavesarena.h"
#include "gamba/chavesarena_shaders.h"
#include "gamba/game.h"
#include "gamba/opengl.h"

/* Chaves Arena (2006), known by ChavesArena, its program's unit: drawn
 * with OpenGL 1.1, through the frontend's OpenGL ES 2.
 *
 * Player 1's pad
 * has all its states, B A X Y L R L2 START, and picks the menus by number
 * (FormKeyDown: B A X Y L are 1 to 5, START 1, SELECT Esc); player 2's
 * (joyGetPos) the directions and four buttons */

/* gamba-ca-nivel in place of its DIFICULDADE (1 to 5), every frame, as its
 * DEBUG-DIFICULDADE screen asks before each fight */
static int level;

static void configure(void)
{
    level = gamba_level("gamba-ca-nivel");
}

/* the window's size: the game's square ones (the 640, 800, 1024 or 1280
 * of its DEBUG-RESOLUCAO screen), or wider, the projection opened sideways
 * (opengl_aspect); the game's own choice moves no window here */
static bool load(const uint8_t *exe, size_t size)
{
    form_layout_t layout = chavesarena_form;
    const char *v = gamba_option("gamba-resolution");
    if (!v || sscanf(v, "%dx%d", &layout.width, &layout.height) != 2 || layout.width <= 0 || layout.height <= 0)
        layout.width = 640, layout.height = 480; /* original: 4:3, the square's HUD and floor not spread over a tall frame */
    opengl_aspect((float)layout.width / (float)layout.height);
    opengl_zoom(1.2f, 0.2f);
    opengl_overlay_base(chavesarena_form.width);
    if (!form_create(exe, size, &layout))
        gamba_log("no form in the exe\n");
    chavesarena_create();
    return true;
}

static void unload(void) { }

static const gamba_key_t keys[] = {
    { 0, RETRO_DEVICE_ID_JOYPAD_B, '1' }, { 0, RETRO_DEVICE_ID_JOYPAD_A, '2' }, { 0, RETRO_DEVICE_ID_JOYPAD_X, '3' },
    { 0, RETRO_DEVICE_ID_JOYPAD_Y, '4' }, { 0, RETRO_DEVICE_ID_JOYPAD_L, '5' },
    { 0, RETRO_DEVICE_ID_JOYPAD_START, '1' }, { 0, RETRO_DEVICE_ID_JOYPAD_SELECT, 0x1b }, { 0 },
};

static int frame(const uint16_t held[GAMBA_PADS], const uint16_t pressed[GAMBA_PADS])
{
    uint16_t pressed_keys[GAMBA_KEYS];
    for (unsigned p = 0; p < 2; p++)
        dx_input_player(p, gamba_states(held[p]));
    if (level)
        chavesarena_level(level);
    return chavesarena_frame(pressed_keys, gamba_keys(keys, pressed, pressed_keys));
}

static const struct retro_variable options[] = {
    { "gamba-ca-nivel", "Chaves Arena level; 4|1|2|3|5" }, { NULL, NULL },
};

static const char *const picks[] = { "CHAVES", "SEU MADRUGA", NULL };
static const char *const places[] = { "ALEAT\xD3RIO", "VILA", "CASA DO SEU MADRUGA", NULL };

static void netgame(unsigned players, const uint8_t chosen[GAMBA_PADS], unsigned place)
{
    (void)players;
    chavesarena_netgame(chosen, place);
}

static void state(state_t *s)
{
    delphix_state(s);
    chavesarena_state(s);
    opengl_state(s);
}

const gamba_game_t chavesarena_game = {
    .name = "Chaves Arena",
    .unit = "ChavesArena",
    .interval = 25,
    .vertex = (const char *)vertex,
    .fragment = (const char *)fragment,
    .options = options,
    .load = load,
    .unload = unload,
    .configure = configure,
    .level = "gamba-ca-nivel",
    .state = state,
    .players = 2,
    .netgame = netgame,
    .netover = chavesarena_netover,
    .picks = picks,
    .places = places,
    .frame = frame,
};
