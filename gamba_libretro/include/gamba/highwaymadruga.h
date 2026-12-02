#pragma once

#include <stdint.h>

#include "gamba/delphix.h"

/* Highway Crossing Madruga's own: its form (game/highwaymadruga/form.c), and
 * the game, every method of its TForm1 lifted (library/game/highwaymadruga/) */
extern const form_layout_t highwaymadruga_form;
void highwaymadruga_vcl(void);
void highwaymadruga_create(void);
int highwaymadruga_frame(const uint16_t *keys, int count);
void highwaymadruga_state(void *s);
