#include "gamba/madrugaworld.h"
#include "gamba/x86.h"

/* Madruga World's form: 800x600, its TImages (the stages' maps), lists,
 * waves and players by name, as its published fields from 2D0h hold them */
enum { IMAGE1, IMAGE_ESTAGIO, IMAGE_ESTAGIO11 };
enum { LIST_PLATAFORMA, LIST_ICONES, LIST_EFEITOS, LIST_INIMIGO };

const form_layout_t madrugaworld_form = {
    .width = 800,
    .height = 600,
    .images = {
        "Image1", "ImageEstagio",
        "ImageEstagio11", "ImageEstagio12", "ImageEstagio13", "ImageEstagio21", "ImageEstagio22", "ImageEstagio23",
        "ImageEstagio31", "ImageEstagio32", "ImageEstagio33", "ImageEstagio41", "ImageEstagio42", "ImageEstagio43",
        "ImageEstagio51", "ImageEstagio52", "ImageEstagio53", "ImageEstagio61", "ImageEstagio62", "ImageEstagio63",
    },
    .lists = {
        [LIST_PLATAFORMA] = "DXImageListPlataforma", [LIST_ICONES] = "DXImageListIcones",
        [LIST_EFEITOS] = "DXImageListEfeitos", [LIST_INIMIGO] = "DXImageListInimigo",
    },
    .waves = { "DXWaveList1" },
};

static const vcl_component_t components[] = {
    { 0x2d0, FIELD_DXDRAW, 0 }, { 0x2d4, FIELD_OTHER, 0 }, { 0x2d8, FIELD_IMAGES, LIST_PLATAFORMA },
    { 0x2dc, FIELD_IMAGE, IMAGE1 }, { 0x2e0, FIELD_IMAGES, LIST_ICONES }, { 0x2e4, FIELD_DXINPUT, 0 },
    { 0x2e8, FIELD_IMAGE, IMAGE_ESTAGIO11 }, { 0x2ec, FIELD_IMAGE, IMAGE_ESTAGIO },
    { 0x2f0, FIELD_IMAGES, LIST_EFEITOS }, { 0x2f4, FIELD_OTHER, 0 }, { 0x2f8, FIELD_WAVES, 0 },
    { 0x2fc, FIELD_PLAYER, 0 }, { 0x300, FIELD_IMAGES, LIST_INIMIGO },
    { 0x304, FIELD_IMAGE, IMAGE_ESTAGIO11 + 1 }, { 0x308, FIELD_IMAGE, IMAGE_ESTAGIO11 + 2 },
    { 0x30c, FIELD_IMAGE, IMAGE_ESTAGIO11 + 3 }, { 0x310, FIELD_IMAGE, IMAGE_ESTAGIO11 + 4 },
    { 0x314, FIELD_IMAGE, IMAGE_ESTAGIO11 + 5 }, { 0x318, FIELD_IMAGE, IMAGE_ESTAGIO11 + 6 },
    { 0x31c, FIELD_IMAGE, IMAGE_ESTAGIO11 + 7 }, { 0x320, FIELD_IMAGE, IMAGE_ESTAGIO11 + 8 },
    { 0x324, FIELD_IMAGE, IMAGE_ESTAGIO11 + 9 }, { 0x328, FIELD_IMAGE, IMAGE_ESTAGIO11 + 10 },
    { 0x32c, FIELD_IMAGE, IMAGE_ESTAGIO11 + 11 }, { 0x330, FIELD_IMAGE, IMAGE_ESTAGIO11 + 12 },
    { 0x334, FIELD_IMAGE, IMAGE_ESTAGIO11 + 13 }, { 0x338, FIELD_IMAGE, IMAGE_ESTAGIO11 + 14 },
    { 0x33c, FIELD_IMAGE, IMAGE_ESTAGIO11 + 15 }, { 0x340, FIELD_IMAGE, IMAGE_ESTAGIO11 + 16 },
    { 0x344, FIELD_IMAGE, IMAGE_ESTAGIO11 + 17 },
    { 0x348, FIELD_PLAYER, 1 }, { 0x34c, FIELD_PLAYER, 2 }, { 0x350, FIELD_PLAYER, 3 },
    { 0 },
};

void madrugaworld_vcl(void)
{
    vcl_create(components);
}
