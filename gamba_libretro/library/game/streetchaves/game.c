#include <stdlib.h>
#include <string.h>

#include "gamba/game.h"
#include "gamba/streetchaves.h"

/* Street Chaves (2004), known by ChavesGolpes, the unit of its moves.
 *
 * Player 1 had the keyboard (arrows, Z X C V), player 2 the joystick (its
 * first four buttons): light punch, light kick, strong punch, strong kick;
 * the screens out of the fight read only the first, to confirm.
 * Modern: B on Z and A on X as RetroArch's keyboard has them, X and Y the
 * strong ones; out of the fight A confirms and B goes back as SELECT does
 * (streetchaves_v1_back); A or START puts a coin in and starts where a
 * player may enter (streetchaves_v1_start), SELECT is F1, the settings.
 * Arcade, as in 2004: the same blows, B (Z) confirming as Z did; SELECT
 * is 5, the coin, START 1 or 2, which needs one.
 * Single button: A is any of the four blows, picked when pressed, and
 * confirms out of the fight; B, X and Y do nothing. */

enum control { MODERN, ARCADE, SINGLE };
static enum control control = MODERN;
static unsigned picked[2];
static bool viewer;
static surface_t viewer_screen;

static const unsigned buttons[4] = {
    RETRO_DEVICE_ID_JOYPAD_B, RETRO_DEVICE_ID_JOYPAD_A, RETRO_DEVICE_ID_JOYPAD_X, RETRO_DEVICE_ID_JOYPAD_Y,
};

static const struct retro_variable options[] = {
    { "streetchaves-nivel", "Difficulty (the game's Nivel); 4|5|6|7|8|1|2|3" },
    { "streetchaves-control", "Controls; modern|arcade|single" },
    { "streetchaves-viewer", "Asset viewer instead of the game; disabled|enabled" },
    { NULL, NULL },
};

static void describe(void)
{
    static const char *blow[4] = { "Soco fraco", "Chute fraco", "Soco forte", "Chute forte" };
    struct retro_input_descriptor desc[2 * 10 + 1], *d = desc;
    for (unsigned p = 0; p < 2; p++) {
#define DESC(id, text) (*d++ = (struct retro_input_descriptor){ p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_##id, text })
        DESC(UP, "Cima");
        DESC(DOWN, "Baixo");
        DESC(LEFT, "Esquerda");
        DESC(RIGHT, "Direita");
        if (control == SINGLE) {
            DESC(A, "Golpe / Confirma");
        } else if (control == ARCADE) {
            for (unsigned b = 0; b < 4; b++)
                *d++ = (struct retro_input_descriptor){ p, RETRO_DEVICE_JOYPAD, 0, buttons[b], blow[b] };
        } else {
            DESC(B, "Soco fraco / Voltar");
            DESC(A, "Chute fraco / Confirma");
            DESC(X, "Soco forte");
            DESC(Y, "Chute forte");
        }
        DESC(START, control == ARCADE ? "Comecar (com ficha)" : "Comecar");
        DESC(SELECT, control == ARCADE ? "Ficha" : "Configuracoes");
#undef DESC
    }
    *d = (struct retro_input_descriptor){ 0 };
    gamba_describe(desc);
}

/* the difficulty in place of the one the game saved, and the controls */
static void configure(void)
{
    const char *v = gamba_option("streetchaves-nivel");
    if (v)
        streetchaves_v1_nivel(atoi(v));
    v = gamba_option("streetchaves-control");
    control = v && !strcmp(v, "arcade") ? ARCADE : v && !strcmp(v, "single") ? SINGLE : MODERN;
    describe();
}

static bool load(const uint8_t *exe, size_t size)
{
    if (!texts_load(exe, size))
        gamba_log("the texts were not found in the exe's code\n");
    if (!form_create(exe, size, &streetchaves_form))
        gamba_log("no form in the exe\n");
    config_open(gamba_save_dir());
    streetchaves_v1_create();
    const char *v = gamba_option("streetchaves-viewer");
    viewer = v && !strcmp(v, "enabled");
    if (!viewer)
        return true;
    surface_new(&viewer_screen, DX_WIDTH, DX_HEIGHT);
    return viewer_init(exe, size);
}

static void unload(void)
{
    if (viewer)
        viewer_deinit();
    surface_free(&viewer_screen);
    config_close();
    texts_free();
}

/* isUp, isDown, isLeft, isRight, isButton1..4 */
static uint32_t states(uint16_t b, uint16_t press, unsigned port, bool menu)
{
    static const unsigned dpad[4] = {
        RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN, RETRO_DEVICE_ID_JOYPAD_LEFT, RETRO_DEVICE_ID_JOYPAD_RIGHT,
    };
    uint32_t s = 0;
    for (unsigned i = 0; i < 4; i++)
        s |= (uint32_t)(b >> dpad[i] & 1) << i;
    if (menu && control != ARCADE)
        return s | (uint32_t)GAMBA_PRESSED(b, A) << 4;
    if (control == SINGLE) {
        if (GAMBA_PRESSED(press, A))
            picked[port] = (unsigned)rand() % 4;
        return s | (uint32_t)GAMBA_PRESSED(b, A) << (4 + picked[port]);
    }
    for (unsigned i = 0; i < 4; i++)
        s |= (uint32_t)(b >> buttons[i] & 1) << (4 + i);
    return s;
}

static int frame(const uint16_t held[2], const uint16_t pressed[2])
{
    if (viewer) {
        viewer_run(held[0], &viewer_screen);
        return 28;
    }
    uint16_t keys[8];
    int count = 0;
    bool menu = streetchaves_v1_tela() != 7;
    for (unsigned p = 0; p < 2; p++) {
        dx_input_set(p == 0 ? DX_KEYBOARD : DX_JOYSTICK, states(held[p], pressed[p], p, menu));
        if (control == ARCADE) {
            if (GAMBA_PRESSED(pressed[p], START))
                keys[count++] = p == 0 ? '1' : '2';
            if (GAMBA_PRESSED(pressed[p], SELECT))
                keys[count++] = '5';
            continue;
        }
        if (GAMBA_PRESSED(pressed[p], START) || GAMBA_PRESSED(pressed[p], A))
            count += streetchaves_v1_start((int)p + 1, keys + count);
        if (control == MODERN && menu && GAMBA_PRESSED(pressed[p], B) && streetchaves_v1_back())
            keys[count++] = (uint16_t)streetchaves_v1_back();
        if (GAMBA_PRESSED(pressed[p], SELECT))
            keys[count++] = 0x70;
    }
    return streetchaves_v1_frame(keys, count);
}

static const surface_t *screen(void)
{
    return viewer ? &viewer_screen : dx_screen();
}

const gamba_game_t streetchaves_game = {
    .name = "Street Chaves",
    .unit = "ChavesGolpes",
    .width = DX_WIDTH,
    .height = DX_HEIGHT,
    .interval = 28,
    .options = options,
    .load = load,
    .unload = unload,
    .configure = configure,
    .frame = frame,
    .screen = screen,
};
