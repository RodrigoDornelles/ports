#pragma once

#include <stdint.h>

#include "gamba/delphix.h"

/* Madruga from Mars's own: its form (game/madrugamars/form.c), and the
 * game, every method of its TForm1 lifted (library/game/madrugamars/) */
extern const form_layout_t madrugamars_form;
void madrugamars_vcl(void);
void madrugamars_create(void);
int madrugamars_frame(void);
void madrugamars_state(void *s);
