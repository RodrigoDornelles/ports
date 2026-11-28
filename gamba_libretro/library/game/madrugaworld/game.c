#include "gamba/game.h"
#include "gamba/madrugaworld.h"

/* Madruga World (2003), known by Madrugaworld, its only unit. The pad as
 * DXInput's keyboard read it, the arrows and Z X C V its buttons: B on Z
 * runs, A on X jumps; START the P that pauses */

static void configure(void)
{
    static const struct retro_input_descriptor desc[] = {
#define DESC(p, id, text) { p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_##id, text }
        DESC(0, UP, "Cima"), DESC(0, DOWN, "Baixo"), DESC(0, LEFT, "Esquerda"), DESC(0, RIGHT, "Direita"),
        DESC(0, B, "Correr (Z)"), DESC(0, A, "Pular (X)"), DESC(0, X, "C"), DESC(0, START, "Pausa"),
#undef DESC
        { 0 },
    };
    gamba_describe(desc);
}

static bool load(const uint8_t *exe, size_t size)
{
    if (!form_create(exe, size, &madrugaworld_form))
        gamba_log("no form in the exe\n");
    madrugaworld_create();
    return true;
}

static void unload(void) { }

static int frame(const uint16_t held[2], const uint16_t pressed[2])
{
    static const unsigned ids[8] = {
        RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN, RETRO_DEVICE_ID_JOYPAD_LEFT,
        RETRO_DEVICE_ID_JOYPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_B, RETRO_DEVICE_ID_JOYPAD_A,
        RETRO_DEVICE_ID_JOYPAD_X, RETRO_DEVICE_ID_JOYPAD_Y,
    };
    uint16_t keys[2];
    int count = 0;
    for (unsigned p = 0; p < 2; p++) {
        uint32_t s = 0;
        for (unsigned i = 0; i < 8; i++)
            s |= (uint32_t)(held[p] >> ids[i] & 1) << i;
        dx_input_set(p == 0 ? DX_KEYBOARD : DX_JOYSTICK, s);
        if (GAMBA_PRESSED(pressed[p], START))
            keys[count++] = 'P';
    }
    return madrugaworld_frame(keys, count);
}

static const surface_t *screen(void)
{
    return dx_screen();
}

static const struct retro_variable options[] = { { NULL, NULL } };

const gamba_game_t madrugaworld_game = {
    .name = "Madruga World",
    .unit = "Madrugaworld",
    .width = 800,
    .height = 600,
    .interval = 80,
    .options = options,
    .load = load,
    .unload = unload,
    .configure = configure,
    .frame = frame,
    .screen = screen,
};
