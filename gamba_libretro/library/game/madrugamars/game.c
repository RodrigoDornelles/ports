#include "gamba/game.h"
#include "gamba/madrugamars.h"

/* Madruga from Mars (2003), known by MadrugaMars, its only unit. Each pad is
 * a player (form.c says where in DXInput), the arrows and B A X Y as the
 * original's four buttons (Z X C V); the game has no keys but Escape */

static bool load(const uint8_t *exe, size_t size)
{
    if (!form_create(exe, size, &madrugamars_form))
        gamba_log("no form in the exe\n");
    madrugamars_create();
    return true;
}

static void unload(void) { }

static int frame(const uint16_t held[GAMBA_PADS], const uint16_t pressed[GAMBA_PADS])
{
    (void)pressed;
    for (unsigned p = 0; p < 2; p++)
        dx_input_player(p, gamba_states(held[p]));
    return madrugamars_frame();
}

static const struct retro_variable options[] = { { NULL, NULL } };

static void state(state_t *s)
{
    delphix_state(s);
    madrugamars_state(s);
}

const gamba_game_t madrugamars_game = {
    .name = "Madruga from Mars",
    .unit = "MadrugaMars",
    .interval = 25,
    .options = options,
    .load = load,
    .unload = unload,
    .state = state,
    .frame = frame,
};
