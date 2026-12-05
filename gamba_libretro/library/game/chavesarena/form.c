#include "gamba/chavesarena.h"
#include "gamba/x86.h"

/* Chaves Arena's form: square, 640x640 as its first resolution made it
 * (FormKeyDown gives Width and Height the same 640, 800, 1024 or 1280),
 * or the size gamba-resolution says (game.c); GDI drawing over what
 * OpenGL drew; its "processing" picture and its two wave lists by
 * name, as its published fields from 2D0h hold them. Its players: 1 has
 * all the keyboard's states, B A X Y L R L2 START; 2 the joystick's
 * directions and eight buttons (joyGetPos) */
enum { WAVES_SONS, WAVES_MUSICAS };
enum { MEMO_TEXTO, MEMO_NOMES, MEMO_CONFIGURACOES, MEMO_CENARIOS };

const form_layout_t chavesarena_form = {
    .width = 640,
    .height = 480,
    .players = { { DX_KEYBOARD, 12 }, { DX_JOYSTICK, 12 } },
    .images = { "ImagemProcessando" },
    .waves = { [WAVES_SONS] = "DXWaveListSons", [WAVES_MUSICAS] = "DXWaveListMusicas" },
    .memos = { "MemoTexto", "MemoNomes", "MemoConfiguracoes", "MemoCenarios" },
};

static const vcl_component_t components[] = {
    { 0x2d0, FIELD_OTHER, 0 }, { 0x2d4, FIELD_DXINPUT, 0 }, { 0x2d8, FIELD_OTHER, 0 },
    { 0x2dc, FIELD_WAVES, WAVES_SONS }, { 0x2e0, FIELD_WAVES, WAVES_MUSICAS },
    { 0x2e4, FIELD_LINES, MEMO_TEXTO }, { 0x2e8, FIELD_LINES, MEMO_NOMES },
    { 0x2ec, FIELD_LINES, MEMO_CONFIGURACOES }, { 0x2f0, FIELD_LINES, MEMO_CENARIOS },
    { 0x2f4, FIELD_IMAGE, 0 },
    { 0 },
};

void chavesarena_vcl(void)
{
    vcl_create(components);
}
