#include "gamba/madrugamars.h"
#include "gamba/x86.h"

/* Madruga from Mars's form: the 800x600 its FormCreate gives the form and
 * DXDraw1, its lists and wave list by name, as its published fields from
 * 2D0h hold them (no TImage, no memo) */
enum { LIST_ICONES, LIST_EFEITOS, LIST_MADRUGA };

const form_layout_t madrugamars_form = {
    .width = 800,
    .height = 600,
    .lists = {
        [LIST_ICONES] = "DXImageListIcones", [LIST_EFEITOS] = "DXImageListEfeitos", [LIST_MADRUGA] = "DXImageListMadruga",
    },
    .waves = { "DXWaveList1" },
};

static const vcl_component_t components[] = {
    { 0x2d0, FIELD_DXDRAW, 0 }, { 0x2d4, FIELD_OTHER, 0 }, { 0x2d8, FIELD_IMAGES, LIST_ICONES },
    { 0x2dc, FIELD_DXINPUT, 0 }, { 0x2e0, FIELD_IMAGES, LIST_EFEITOS }, { 0x2e4, FIELD_OTHER, 0 },
    { 0x2e8, FIELD_WAVES, 0 }, { 0x2ec, FIELD_IMAGES, LIST_MADRUGA },
    { 0 },
};

void madrugamars_vcl(void)
{
    vcl_create(components);
}
