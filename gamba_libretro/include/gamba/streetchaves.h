#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "gamba/delphix.h"

/* Street Chaves' own: its form's components, and the lines ChavesTexto puts
 * in its memos, read from its code (texts.c): Portuguese is language 1,
 * anything else Spanish, as the game decides */
enum { IMAGE_LUTADOR, IMAGE_RETRATO, IMAGE_LUTADOR_FRAME, IMAGE_RETRATO_INVERT, FORM_IMAGES };
enum {
    LIST_RETRATO, LIST_EFEITOS, LIST_CENARIO, LIST_ICONE, LIST_LUTADOR, LIST_LUTADOR_INVERT,
    LIST_ABERTURA, LIST_FINAL, LIST_ANIMACAO, LIST_EFEITOS_INVERT, IMAGE_LISTS
};
enum { WAVES_SND, WAVES_MUSICA, WAVES_VITORIA, WAVE_LISTS };
enum { MEMO_NOMES, MEMO_TEXTO, MEMO_CONFIG, MEMO_FRASES, MEMO_DIALOGO, MEMO_FINAIS, MEMO_CENARIOS, MEMOS };
extern const form_layout_t streetchaves_form;
void streetchaves_vcl(void);
bool texts_load(const uint8_t *exe, size_t size);
void texts_free(void);
size_t texts_count(int language, int memo);
const char *texts_line(int language, int memo, size_t index);

/* browses what vfs_open found: the folders' pictures and waves, the exe's
 * own, fighters sliced into frames as the game does, and the font */
bool viewer_init(const uint8_t *exe, size_t size);
void viewer_run(uint16_t buttons, surface_t *screen);
void viewer_deinit(void);

/* library/gamba.nim */
const char *gamba_game_name(int version);
const char *streetchaves_v1_line(int idioma, int memo, int index);
void streetchaves_v1_create(void);
void streetchaves_v1_nivel(int nivel);
const char *streetchaves_v1_state(void);
int streetchaves_v1_frame(const uint16_t *keys, int count);
int streetchaves_v1_start(int player, uint16_t *keys);
int streetchaves_v1_tela(void);
int streetchaves_v1_back(void);
