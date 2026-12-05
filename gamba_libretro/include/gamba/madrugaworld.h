#pragma once

#include <stdint.h>

#include "gamba/delphix.h"

/* Madruga World's own: its form (game/madrugaworld/form.c), and the game,
 * every method of its TForm1 lifted (library/game/madrugaworld/) */
extern const form_layout_t madrugaworld_form;
void madrugaworld_vcl(void);
void madrugaworld_create(void);
int madrugaworld_frame(const uint16_t *keys, int count);
void madrugaworld_state(void *s);
