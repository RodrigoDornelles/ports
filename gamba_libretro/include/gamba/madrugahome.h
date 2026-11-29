#pragma once

#include <stdint.h>

#include "gamba/delphix.h"

/* Madruga Goes Home's own: its form (game/madrugahome/form.c), and the
 * game, every method of its TForm1 lifted (library/game/madrugahome/) */
extern const form_layout_t madrugahome_form;
void madrugahome_vcl(void);
void madrugahome_create(void);
int madrugahome_frame(const uint16_t *keys, int count);
void madrugahome_state(void *s);
