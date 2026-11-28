#include <string.h>

#include "gamba/game.h"

/* the games the core knows, each by a unit only its exe has */
const gamba_game_t *const gamba_games[] = { &streetchaves_game, &madrugaworld_game, &chavesarena_game, NULL };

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
