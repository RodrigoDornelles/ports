#include "gamba/codenamemadruga.h"
#include "gamba/game.h"

/* Codename Madruga (2004), known by Codenamemadrugaprj, its only unit. Each
 * pad is a player (form.c says where in DXInput), the arrows and B A X Y as
 * the original's buttons (Z X C V); START pauses (P), L and R are the speed
 * (- and = set DXTimer1's Interval), and Musica01.wav and Musica02.wav, if
 * beside the exe, are the stages' music */

static bool load(const uint8_t *exe, size_t size)
{
    if (!form_create(exe, size, &codenamemadruga_form))
        gamba_log("no form in the exe\n");
    codenamemadruga_create();
    return true;
}

static void unload(void) { }

static const gamba_key_t keys[] = {
    { GAMBA_ANY, RETRO_DEVICE_ID_JOYPAD_START, 'P' }, { GAMBA_ANY, RETRO_DEVICE_ID_JOYPAD_L, 0xbd },
    { GAMBA_ANY, RETRO_DEVICE_ID_JOYPAD_R, 0xbb }, { 0 },
};

static int frame(const uint16_t held[GAMBA_PADS], const uint16_t pressed[GAMBA_PADS])
{
    uint16_t pressed_keys[GAMBA_KEYS];
    for (unsigned p = 0; p < 2; p++)
        dx_input_player(p, gamba_states(held[p]));
    return codenamemadruga_frame(pressed_keys, gamba_keys(keys, pressed, pressed_keys));
}

static const struct retro_variable options[] = { { NULL, NULL } };

static void state(state_t *s)
{
    delphix_state(s);
    codenamemadruga_state(s);
}

const gamba_game_t codenamemadruga_game = {
    .name = "Codename Madruga",
    .unit = "Codenamemadrugaprj",
    .interval = 10,
    .options = options,
    .load = load,
    .unload = unload,
    .state = state,
    .frame = frame,
};
