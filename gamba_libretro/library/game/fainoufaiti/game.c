#include "gamba/fainoufaiti.h"
#include "gamba/game.h"
#include "gamba/x86.h"

/* Fainou Faiti (2003), known by FAINOUF, its only unit. Three players,
 * a pad each (form.c says where in DXInput). B punches, A jumps and X is
 * the special; SELECT puts a coin in and START starts its player, which
 * needs one unless gamba-credits is disabled, which also takes the credits
 * off the screen (the TextOut at the bottom right) and lets A or B start
 * a player too */

static bool credits;

/* Canvas.TextOut(X, Y, Text) as the form's, but for the credits' text: the label and the number at the bottom */
static void text_out(void)
{
    if (!credits && (int32_t)x86.r[X86_ECX] >= 280) {
        x86.r[X86_ESP] += 4;
        return;
    }
    vcl_call(VCL_TextOut);
}

static void configure(void)
{
    credits = gamba_credits();
}

static bool load(const uint8_t *exe, size_t size)
{
    if (!form_create(exe, size, &fainoufaiti_form))
        gamba_log("no form in the exe\n");
    fainoufaiti_create();
    x86_hook(VCL_TextOut, text_out);
    return true;
}

static void unload(void)
{
    credits = true;
}

static const gamba_key_t keys[] = {
    { 0, RETRO_DEVICE_ID_JOYPAD_START, '1' }, { 1, RETRO_DEVICE_ID_JOYPAD_START, '2' },
    { 2, RETRO_DEVICE_ID_JOYPAD_START, '3' }, { GAMBA_ANY, RETRO_DEVICE_ID_JOYPAD_SELECT, '5' }, { 0 },
};

static const gamba_key_t keys_free[] = {
    { 0, RETRO_DEVICE_ID_JOYPAD_START, '1' }, { 1, RETRO_DEVICE_ID_JOYPAD_START, '2' },
    { 2, RETRO_DEVICE_ID_JOYPAD_START, '3' }, { 0, RETRO_DEVICE_ID_JOYPAD_A, '1' },
    { 1, RETRO_DEVICE_ID_JOYPAD_A, '2' }, { 2, RETRO_DEVICE_ID_JOYPAD_A, '3' },
    { 0, RETRO_DEVICE_ID_JOYPAD_B, '1' }, { 1, RETRO_DEVICE_ID_JOYPAD_B, '2' },
    { 2, RETRO_DEVICE_ID_JOYPAD_B, '3' }, { 0 },
};

static int frame(const uint16_t held[GAMBA_PADS], const uint16_t pressed[GAMBA_PADS])
{
    uint16_t pressed_keys[GAMBA_KEYS];
    for (unsigned p = 0; p < GAMBA_PADS; p++)
        dx_input_player(p, gamba_states(held[p]));
    return fainoufaiti_frame(pressed_keys, gamba_keys(credits ? keys : keys_free, pressed, pressed_keys), credits);
}

static const struct retro_variable options[] = { { NULL, NULL } };

static void netgame(unsigned players, const uint8_t picks[GAMBA_PADS], unsigned place)
{
    (void)picks;
    (void)place;
    fainoufaiti_netgame(players);
}

static void state(state_t *s)
{
    delphix_state(s);
    fainoufaiti_state(s);
}

const gamba_game_t fainoufaiti_game = {
    .name = "Fainou Faiti",
    .unit = "FAINOUF",
    .interval = 51,
    .options = options,
    .load = load,
    .unload = unload,
    .configure = configure,
    .state = state,
    .players = 3,
    .netgame = netgame,
    .netover = fainoufaiti_netover,
    .frame = frame,
};
