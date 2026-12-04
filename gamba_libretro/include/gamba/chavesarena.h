#pragma once

#include <stdint.h>

#include "gamba/delphix.h"

/* Chaves Arena's own: its form (game/chavesarena/form.c), and the game,
 * every method of its units lifted (library/game/chavesarena/) */
extern const form_layout_t chavesarena_form;
void chavesarena_vcl(void);
void chavesarena_create(void);
int chavesarena_frame(const uint16_t *keys, int count);
void chavesarena_level(int level);
void chavesarena_state(void *s);
void chavesarena_netgame(const uint8_t *picks, unsigned place);
bool chavesarena_netover(void);
