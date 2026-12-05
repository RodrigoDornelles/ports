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

const struct retro_variable gamba_options[] = { { "gamba-credits", "Credits; enabled|disabled" }, { NULL, NULL } };

static int net_level = -1, net_credits = -1;

void gamba_net_options(int level, int credits)
{
    net_level = level;
    net_credits = credits;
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

bool gamba_credits(void)
{
    if (net_credits >= 0)
        return net_credits;
    const char *v = gamba_option("gamba-credits");
    return !v || strcasecmp(v, "disabled");
}
