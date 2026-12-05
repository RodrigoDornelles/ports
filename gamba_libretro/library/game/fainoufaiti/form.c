#include "gamba/fainoufaiti.h"
#include "gamba/x86.h"

/* Fainou Faiti's form: the 400x300 its FormCreate gives the form and
 * DXDraw1, its TImages (the sprite sheets cut into bitmaps, the stage's
 * colours), lists, waves and memo by name, as its published fields from
 * 2D0h hold them. Its players: 1 the keyboard's arrows and Z X C, 2 the
 * joystick's, 3 the keyboard's buttons 4 to 10 (the numpad), 7 states each */
enum { IMAGE_ESTAGIO = 18 };
enum { LIST_PISO, LIST_ICONES, LIST_CENARIO, LIST_ROSTOS, LIST_PAREDE, LIST_EFEITOS };

const form_layout_t fainoufaiti_form = {
    .width = 400,
    .height = 300,
    .players = { { DX_KEYBOARD, 7 }, { DX_JOYSTICK, 7 }, { DX_KEYBOARD, 7 } },
    .images = {
        "Image1", "Image2", "Image3", "Image4", "Image5", "Image6", "Image7", "Image8", "Image9", "Image10",
        "Image11", "Image12", "Image13", "Image14", "Image15", "Image16", "Image17", "Image18", "ImageEstagio",
    },
    .lists = {
        [LIST_PISO] = "DXImageListPiso", [LIST_ICONES] = "DXImageListIcones", [LIST_CENARIO] = "DXImageListCenario",
        [LIST_ROSTOS] = "DXImageListRostos", [LIST_PAREDE] = "DXImageListParede", [LIST_EFEITOS] = "DXImageListEfeitos",
    },
    .waves = { "DXWaveList1" },
    .memos = { "Memo1" },
};

static const vcl_component_t components[] = {
    { 0x2d0, FIELD_DXDRAW, 0 }, { 0x2d4, FIELD_IMAGE, 0 }, { 0x2d8, FIELD_OTHER, 0 }, { 0x2dc, FIELD_IMAGE, 1 },
    { 0x2e0, FIELD_DXINPUT, 0 }, { 0x2e4, FIELD_LINES, 0 }, { 0x2e8, FIELD_IMAGES, LIST_PISO },
    { 0x2ec, FIELD_IMAGES, LIST_ICONES }, { 0x2f0, FIELD_IMAGES, LIST_CENARIO }, { 0x2f4, FIELD_IMAGE, IMAGE_ESTAGIO },
    { 0x2f8, FIELD_IMAGES, LIST_ROSTOS }, { 0x2fc, FIELD_IMAGES, LIST_PAREDE }, { 0x300, FIELD_OTHER, 0 },
    { 0x304, FIELD_WAVES, 0 },
    { 0x308, FIELD_IMAGE, 2 }, { 0x30c, FIELD_IMAGE, 3 }, { 0x310, FIELD_IMAGE, 4 }, { 0x314, FIELD_IMAGE, 5 },
    { 0x318, FIELD_IMAGE, 6 }, { 0x31c, FIELD_IMAGE, 7 }, { 0x320, FIELD_IMAGE, 8 },
    { 0x324, FIELD_IMAGES, LIST_EFEITOS },
    { 0x328, FIELD_IMAGE, 9 }, { 0x32c, FIELD_IMAGE, 10 }, { 0x330, FIELD_IMAGE, 11 }, { 0x334, FIELD_IMAGE, 12 },
    { 0x338, FIELD_IMAGE, 13 }, { 0x33c, FIELD_IMAGE, 14 }, { 0x340, FIELD_IMAGE, 15 }, { 0x344, FIELD_IMAGE, 16 },
    { 0x348, FIELD_IMAGE, 17 }, { 0x34c, FIELD_OTHER, 0 },
    { 0 },
};

void fainoufaiti_vcl(void)
{
    vcl_create(components);
}
