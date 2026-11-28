#include "gamba/streetchaves.h"
#include "gamba/x86.h"

/* Street Chaves' form: 400x300, its lists and memos by name, and every
 * published field from 2D0h to 340h as the lifted code reaches them */
const form_layout_t streetchaves_form = {
    .width = DX_WIDTH,
    .height = DX_HEIGHT,
    .lists = {
        [LIST_RETRATO] = "DXImageListRetrato", [LIST_EFEITOS] = "DXImageListEfeitos",
        [LIST_CENARIO] = "DXImageListCenario", [LIST_ICONE] = "DXImageListIcone",
        [LIST_LUTADOR] = "DXImageListLutador", [LIST_LUTADOR_INVERT] = "DXImageListLutadorInvert",
        [LIST_ABERTURA] = "DXImageListAbertura", [LIST_FINAL] = "DXImageListFinal",
        [LIST_ANIMACAO] = "DXImageListAnimacao", [LIST_EFEITOS_INVERT] = "DXImageListEfeitosInvert",
    },
    .waves = { [WAVES_SND] = "DXWaveListSnd", [WAVES_MUSICA] = "DXWaveListMusica", [WAVES_VITORIA] = "DXWaveListVitoria" },
};

static const vcl_component_t components[] = {
    { 0x2d0, FIELD_DXDRAW, 0 }, { 0x2d4, FIELD_OTHER, 0 }, { 0x2d8, FIELD_DXINPUT, 0 }, { 0x2dc, FIELD_OTHER, 0 },
    { 0x2e0, FIELD_OTHER, 0 }, { 0x2e4, FIELD_OTHER, 0 }, { 0x2e8, FIELD_OTHER, 0 }, { 0x2ec, FIELD_OTHER, 0 },
    { 0x2f0, FIELD_MEMO, MEMO_NOMES }, { 0x2f4, FIELD_MEMO, MEMO_TEXTO }, { 0x2f8, FIELD_MEMO, MEMO_CONFIG },
    { 0x2fc, FIELD_MEMO, MEMO_FRASES }, { 0x300, FIELD_MEMO, MEMO_DIALOGO },
    { 0x304, FIELD_IMAGES, LIST_RETRATO }, { 0x308, FIELD_IMAGES, LIST_EFEITOS }, { 0x30c, FIELD_WAVES, WAVES_SND },
    { 0x310, FIELD_IMAGES, LIST_CENARIO }, { 0x314, FIELD_IMAGES, LIST_ICONE }, { 0x318, FIELD_WAVES, WAVES_MUSICA },
    { 0x31c, FIELD_WAVES, WAVES_VITORIA }, { 0x320, FIELD_IMAGES, LIST_LUTADOR },
    { 0x324, FIELD_IMAGES, LIST_LUTADOR_INVERT }, { 0x328, FIELD_IMAGES, LIST_ABERTURA },
    { 0x32c, FIELD_MEMO, MEMO_FINAIS }, { 0x330, FIELD_IMAGES, LIST_FINAL }, { 0x334, FIELD_MEMO, MEMO_CENARIOS },
    { 0x338, FIELD_IMAGES, LIST_ANIMACAO }, { 0x33c, FIELD_IMAGES, LIST_EFEITOS_INVERT }, { 0x340, FIELD_OTHER, 0 },
    { 0 },
};

void streetchaves_vcl(void)
{
    vcl_create(components);
}
