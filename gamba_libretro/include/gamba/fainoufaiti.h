#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gamba/delphix.h"

/* Fainou Faiti's own: its form (game/fainoufaiti/form.c), and the game,
 * every method of its TForm1 lifted (library/game/fainoufaiti/) */
extern const form_layout_t fainoufaiti_form;
void fainoufaiti_vcl(void);
void fainoufaiti_create(void);
int fainoufaiti_frame(const uint16_t *keys, int count, bool credits);
void fainoufaiti_state(void *s);
void fainoufaiti_netgame(unsigned players);
bool fainoufaiti_netover(void);
