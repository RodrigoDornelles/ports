#include "gamba/game.h"
#include "gamba/streetchaves.h"

/* Street Chaves (2004), known by ChavesGolpes, the unit of its moves.
 *
 * Two players, a pad each, the arrows and four buttons: B light punch, A
 * light kick, X strong punch, Y strong kick; out of the fight A or B
 * confirm and X or Y go back (streetchaves_back), and on the opening L opens
 * the settings and R the keys (F1 and F2); in the fight L shows the moves (G)
 * and R pauses (P). SELECT puts a coin in
 * and START starts its player, which needs one; with gamba-credits disabled
 * there are no coins to put in nor credits shown, and A or B start it too
 * where a player may enter (the opening, the selection, the fight and the
 * continue). */

static bool credits;

static const struct retro_variable options[] = {
    { "gamba-sc-nivel", "Street Chaves level; 4|1|2|3|5|6|7|8" }, { NULL, NULL },
};

/* gamba-sc-nivel in place of the Nivel the game saved, and gamba-credits */
static void configure(void)
{
    if (gamba_level("gamba-sc-nivel"))
        streetchaves_nivel(gamba_level("gamba-sc-nivel"));
    credits = gamba_credits();
    streetchaves_credits(credits);
}

static bool load(const uint8_t *exe, size_t size)
{
    if (!texts_load(exe, size))
        gamba_log("the texts were not found in the exe's code\n");
    if (!form_create(exe, size, &streetchaves_form))
        gamba_log("no form in the exe\n");
    config_open(gamba_save_dir());
    streetchaves_create();
    form_derive(LIST_LUTADOR);
    form_derive(LIST_LUTADOR_INVERT);
    form_derive(LIST_CENARIO);
    return true;
}

static void unload(void)
{
    config_close();
    texts_free();
}

/* the directions and the four blows, or out of the fight the directions
 * and A or B as the one button */
static uint32_t states(uint16_t held, bool menu)
{
    uint32_t s = gamba_states(held);
    return menu ? (s & 15) | (uint32_t)(GAMBA_PRESSED(held, A) || GAMBA_PRESSED(held, B)) << 4 : s & 0xff;
}

static int frame(const uint16_t held[GAMBA_PADS], const uint16_t pressed[GAMBA_PADS])
{
    uint16_t keys[GAMBA_KEYS];
    int count = 0;
    bool menu = streetchaves_tela() != 7;
    for (unsigned p = 0; p < 2; p++) {
        dx_input_player(p, states(held[p], menu));
        int tela = streetchaves_tela();
        bool enter = !credits && (tela == 1 || tela == 4 || tela == 7 || tela == 9) &&
            (GAMBA_PRESSED(pressed[p], A) || GAMBA_PRESSED(pressed[p], B));
        if (GAMBA_PRESSED(pressed[p], START) || enter)
            keys[count++] = (uint16_t)('1' + p);
        if (credits && GAMBA_PRESSED(pressed[p], SELECT))
            keys[count++] = '5';
        if (GAMBA_PRESSED(pressed[p], L) && (tela == 1 || tela == 2))
            keys[count++] = 0x70; /* F1: the settings, in and out */
        else if (GAMBA_PRESSED(pressed[p], L) && tela == 7)
            keys[count++] = 'G'; /* the moves, pausing */
        if (GAMBA_PRESSED(pressed[p], R) && (tela == 1 || tela == 3))
            keys[count++] = 0x71; /* F2: the keys, in and out */
        else if (GAMBA_PRESSED(pressed[p], R))
            keys[count++] = 'P'; /* the pause */
        if (menu && (GAMBA_PRESSED(pressed[p], X) || GAMBA_PRESSED(pressed[p], Y)) && streetchaves_back())
            keys[count++] = (uint16_t)streetchaves_back();
    }
    return streetchaves_frame(keys, count);
}

static void state(state_t *s)
{
    delphix_state(s);
    streetchaves_state(s);
}

static void netgame(unsigned players, const uint8_t picks[GAMBA_PADS], unsigned place)
{
    (void)players;
    (void)picks;
    (void)place;
    streetchaves_netgame();
}

const gamba_game_t streetchaves_game = {
    .name = "Street Chaves",
    .unit = "ChavesGolpes",
    .interval = 28,
    .options = options,
    .load = load,
    .unload = unload,
    .configure = configure,
    .level = "gamba-sc-nivel",
    .state = state,
    .players = 2,
    .netgame = netgame,
    .netover = streetchaves_netover,
    .frame = frame,
};
