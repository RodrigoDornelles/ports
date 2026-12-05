#include "gamba/game.h"
#include "gamba/madrugaworld.h"

/* Madruga World (2003), known by Madrugaworld, its only unit. Each pad is
 * a player (form.c says where in DXInput): B runs, A jumps; START pauses */

static bool load(const uint8_t *exe, size_t size)
{
    if (!form_create(exe, size, &madrugaworld_form))
        gamba_log("no form in the exe\n");
    madrugaworld_create();
    return true;
}

static void unload(void) { }

static const gamba_key_t keys[] = { { GAMBA_ANY, RETRO_DEVICE_ID_JOYPAD_START, 'P' }, { 0 } };

static int frame(const uint16_t held[GAMBA_PADS], const uint16_t pressed[GAMBA_PADS])
{
    uint16_t pressed_keys[GAMBA_KEYS];
    for (unsigned p = 0; p < 2; p++)
        dx_input_player(p, gamba_states(held[p]));
    return madrugaworld_frame(pressed_keys, gamba_keys(keys, pressed, pressed_keys));
}

static const struct retro_variable options[] = { { NULL, NULL } };

static void state(state_t *s)
{
    delphix_state(s);
    madrugaworld_state(s);
}

const gamba_game_t madrugaworld_game = {
    .name = "Madruga World",
    .unit = "Madrugaworld",
    .interval = 80,
    .options = options,
    .load = load,
    .unload = unload,
    .state = state,
    .frame = frame,
};
