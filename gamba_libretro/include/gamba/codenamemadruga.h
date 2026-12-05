#pragma once

#include <stdint.h>

#include "gamba/delphix.h"

/* Codename Madruga's own: its form (game/codenamemadruga/form.c), and the
 * game, every method of its TForm1 lifted (library/game/codenamemadruga/) */
extern const form_layout_t codenamemadruga_form;
void codenamemadruga_vcl(void);
void codenamemadruga_create(void);
int codenamemadruga_frame(const uint16_t *keys, int count);
void codenamemadruga_state(void *s);
