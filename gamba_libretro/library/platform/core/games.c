#include <string.h>
#include <strings.h>

#include "gamba/game.h"

/* the games the core knows, each by a unit only its exe has */
const gamba_game_t *const gamba_games[] = { &streetchaves_game, &madrugaworld_game, &chavesarena_game, &madrugahome_game, &fainoufaiti_game, &highwaymadruga_game, &madrugamars_game, &codenamemadruga_game, NULL };

static bool contains(const blob_t *b, const char *s)
{
    size_t n = strlen(s);
    for (size_t i = 0; i + n <= b->size; i++)
        if (!memcmp(b->data + i, s, n))
            return true;
    return false;
}

const gamba_game_t *gamba_detect(const uint8_t *exe, size_t size)
{
    blob_t units;
    if (!pe_resource(exe, size, 10, "PACKAGEINFO", &units))
        return NULL;
    for (const gamba_game_t *const *g = gamba_games; *g; g++)
        if (contains(&units, (*g)->unit))
            return *g;
    return NULL;
}

const struct retro_variable gamba_options[] = {
    { "gamba-resolution", "Resolution (Chaves Arena, on restart); original|854x480|1280x720|1920x1080" },
    { "gamba-level", "Difficulty; original|very easy|easy|normal|hard|very hard" },
    { "gamba-arcade", "Arcade (a coin to start); enabled|disabled" },
    { NULL, NULL },
};

static int net_level = -1, net_arcade = -1;

void gamba_net_options(int level, int arcade)
{
    net_level = level;
    net_arcade = arcade;
}

int gamba_level(void)
{
    if (net_level >= 0)
        return net_level;
    static const char *const levels[] = { "very easy", "easy", "normal", "hard", "very hard" };
    const char *v = gamba_option("gamba-level");
    for (int i = 0; v && i < 5; i++)
        if (!strcasecmp(v, levels[i]))
            return i + 1;
    return 0;
}

bool gamba_arcade(void)
{
    if (net_arcade >= 0)
        return net_arcade;
    const char *v = gamba_option("gamba-arcade");
    return !v || strcasecmp(v, "disabled");
}
