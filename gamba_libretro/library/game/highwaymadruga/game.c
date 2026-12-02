#include "gamba/game.h"
#include "gamba/highwaymadruga.h"

/* Highway Crossing Madruga (2004), known by HighwayMadruga, its only unit.
 * One player on the arrows, B starts and crosses; START pauses (P) and
 * SELECT is F1, the extra life a Cheat.dat beside the exe allows */

static bool load(const uint8_t *exe, size_t size)
{
    if (!form_create(exe, size, &highwaymadruga_form))
        gamba_log("no form in the exe\n");
    highwaymadruga_create();
    return true;
}

static void unload(void) { }

static const gamba_key_t keys[] = {
    { GAMBA_ANY, RETRO_DEVICE_ID_JOYPAD_START, 'P' }, { GAMBA_ANY, RETRO_DEVICE_ID_JOYPAD_SELECT, 0x70 }, { 0 },
};

static int frame(const uint16_t held[GAMBA_PADS], const uint16_t pressed[GAMBA_PADS])
{
    uint16_t pressed_keys[GAMBA_KEYS];
    for (unsigned p = 0; p < 2; p++)
        dx_input_player(p, gamba_states(held[p]));
    return highwaymadruga_frame(pressed_keys, gamba_keys(keys, pressed, pressed_keys));
}

static const struct retro_variable options[] = { { NULL, NULL } };

static void state(state_t *s)
{
    delphix_state(s);
    highwaymadruga_state(s);
}

const gamba_game_t highwaymadruga_game = {
    .name = "Highway Crossing Madruga",
    .unit = "HighwayMadruga",
    .interval = 15,
    .options = options,
    .load = load,
    .unload = unload,
    .state = state,
    .frame = frame,
};
