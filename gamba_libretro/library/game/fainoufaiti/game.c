#include "gamba/fainoufaiti.h"
#include "gamba/game.h"

/* Fainou Faiti (2003), known by FAINOUF, its only unit. Three players on
 * what DXInput read: the keyboard's arrows and Z X C for the first, the
 * joystick's d-pad and three buttons for the second, the numpad (5 2 1 3,
 * 7 8 9) for the third, which DXInput's keyboard had as its buttons 4 to
 * 10. Each pad's B punches, A jumps and X is the special; SELECT puts a
 * coin in and START starts its player (a coin goes in if there is none) */

static void configure(void)
{
    static const struct retro_input_descriptor desc[] = {
#define PLAYER(p) \
        { p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_UP, "Cima" }, \
        { p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_DOWN, "Baixo" }, \
        { p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_LEFT, "Esquerda" }, \
        { p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_RIGHT, "Direita" }, \
        { p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B, "Soco" }, \
        { p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A, "Pulo" }, \
        { p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_X, "Especial" }, \
        { p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_SELECT, "Ficha" }, \
        { p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_START, "Start" },
        PLAYER(0) PLAYER(1) PLAYER(2)
#undef PLAYER
        { 0 },
    };
    gamba_describe(desc);
}

static bool load(const uint8_t *exe, size_t size)
{
    if (!form_create(exe, size, &fainoufaiti_form))
        gamba_log("no form in the exe\n");
    fainoufaiti_create();
    return true;
}

static void unload(void) { }

static int frame(const uint16_t held[GAMBA_PADS], const uint16_t pressed[GAMBA_PADS])
{
    static const unsigned ids[7] = {
        RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN, RETRO_DEVICE_ID_JOYPAD_LEFT,
        RETRO_DEVICE_ID_JOYPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_B, RETRO_DEVICE_ID_JOYPAD_A,
        RETRO_DEVICE_ID_JOYPAD_X,
    };
    uint32_t states[GAMBA_PADS] = { 0 };
    uint16_t keys[2 * GAMBA_PADS];
    int count = 0;
    for (unsigned p = 0; p < GAMBA_PADS; p++) {
        for (unsigned i = 0; i < 7; i++)
            states[p] |= (uint32_t)(held[p] >> ids[i] & 1) << i;
        if (GAMBA_PRESSED(pressed[p], SELECT))
            keys[count++] = '5';
        if (GAMBA_PRESSED(pressed[p], START))
            keys[count++] = (uint16_t)('1' + p);
    }
    dx_input_set(DX_KEYBOARD, states[0] | states[2] << 7);
    dx_input_set(DX_JOYSTICK, states[1]);
    return fainoufaiti_frame(keys, count);
}

static const struct retro_variable options[] = { { NULL, NULL } };

const gamba_game_t fainoufaiti_game = {
    .name = "Fainou Faiti",
    .unit = "FAINOUF",
    .interval = 51,
    .options = options,
    .load = load,
    .unload = unload,
    .configure = configure,
    .frame = frame,
};
