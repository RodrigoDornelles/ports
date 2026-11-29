#include <stdio.h>

#include "gamba/chavesarena.h"
#include "gamba/chavesarena_shaders.h"
#include "gamba/game.h"
#include "gamba/opengl.h"

/* Chaves Arena (2006), known by ChavesArena, its program's unit: drawn
 * with OpenGL 1.1, through the frontend's OpenGL ES 2.
 *
 * Its keyboard (DXInput's Keyboard.Assigns) has the arrows and Z X C V A S
 * D 1 as its states, the menus are picked by number (FormKeyDown); player
 * 2 had the joystick (joyGetPos). Player 1's B A X Y are Z X C V and the
 * numbers 1 to 4, L R L2 are A S D and 5, START is 1, SELECT Esc */

static const unsigned keyboard[12] = {
    RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN, RETRO_DEVICE_ID_JOYPAD_LEFT,
    RETRO_DEVICE_ID_JOYPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_B, RETRO_DEVICE_ID_JOYPAD_A, RETRO_DEVICE_ID_JOYPAD_X,
    RETRO_DEVICE_ID_JOYPAD_Y, RETRO_DEVICE_ID_JOYPAD_L, RETRO_DEVICE_ID_JOYPAD_R, RETRO_DEVICE_ID_JOYPAD_L2,
    RETRO_DEVICE_ID_JOYPAD_START,
};

/* gamba-level in place of its DIFICULDADE (1 to 5), every frame, as its
 * DEBUG-DIFICULDADE screen asks before each fight; the pads */
static int level;

static void configure(void)
{
    level = gamba_level();
    static const struct retro_input_descriptor desc[] = {
#define DESC(p, id, text) { p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_##id, text }
        DESC(0, UP, "Cima"), DESC(0, DOWN, "Baixo"), DESC(0, LEFT, "Esquerda"), DESC(0, RIGHT, "Direita"),
        DESC(0, B, "Z / 1"), DESC(0, A, "X / 2"), DESC(0, X, "C / 3"), DESC(0, Y, "V / 4"),
        DESC(0, L, "A / 5"), DESC(0, R, "S"), DESC(0, L2, "D"), DESC(0, START, "1"), DESC(0, SELECT, "Esc"),
        DESC(1, UP, "Cima"), DESC(1, DOWN, "Baixo"), DESC(1, LEFT, "Esquerda"), DESC(1, RIGHT, "Direita"),
        DESC(1, B, "Botao 1"), DESC(1, A, "Botao 2"), DESC(1, X, "Botao 3"), DESC(1, Y, "Botao 4"),
#undef DESC
        { 0 },
    };
    gamba_describe(desc);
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

static int frame(const uint16_t held[GAMBA_PADS], const uint16_t pressed[GAMBA_PADS])
{
    static const unsigned numbers[5] = {
        RETRO_DEVICE_ID_JOYPAD_B, RETRO_DEVICE_ID_JOYPAD_A, RETRO_DEVICE_ID_JOYPAD_X, RETRO_DEVICE_ID_JOYPAD_Y,
        RETRO_DEVICE_ID_JOYPAD_L,
    };
    uint32_t s = 0, j = 0;
    for (unsigned i = 0; i < 12; i++)
        s |= (uint32_t)(held[0] >> keyboard[i] & 1) << i;
    for (unsigned i = 0; i < 8; i++)
        j |= (uint32_t)(held[1] >> keyboard[i] & 1) << i;
    dx_input_set(DX_KEYBOARD, s);
    dx_input_set(DX_JOYSTICK, j);
    uint16_t keys[8];
    int count = 0;
    for (unsigned i = 0; i < 5; i++)
        if (pressed[0] >> numbers[i] & 1)
            keys[count++] = (uint16_t)('1' + i);
    if (GAMBA_PRESSED(pressed[0], START))
        keys[count++] = '1';
    if (GAMBA_PRESSED(pressed[0], SELECT))
        keys[count++] = 0x1b;
    if (level)
        chavesarena_level(level);
    return chavesarena_frame(keys, count);
}

static const struct retro_variable options[] = { { NULL, NULL } };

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
    .frame = frame,
};
