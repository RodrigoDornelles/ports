#include "gamba/highwaymadruga.h"
#include "gamba/x86.h"

/* Highway Crossing Madruga's form: the 800x600 its FormCreate gives the form
 * and DXDraw1, its lists and wave list by name, as its published fields
 * from 2D0h hold them (no TImage, no memo) */
enum { LIST_CENARIO, LIST_MADRUGA, LIST_ICONES, LIST_INIMIGOS };

const form_layout_t highwaymadruga_form = {
    .width = 800,
    .height = 600,
    .lists = {
        [LIST_CENARIO] = "DXImageListCenario", [LIST_MADRUGA] = "DXImageListMadruga",
        [LIST_ICONES] = "DXImageListIcones", [LIST_INIMIGOS] = "DXImageListInimigos",
    },
    .waves = { "DXWaveList1" },
};

static const vcl_component_t components[] = {
    { 0x2d0, FIELD_DXDRAW, 0 }, { 0x2d4, FIELD_OTHER, 0 }, { 0x2d8, FIELD_DXINPUT, 0 },
    { 0x2dc, FIELD_IMAGES, LIST_CENARIO }, { 0x2e0, FIELD_IMAGES, LIST_MADRUGA },
    { 0x2e4, FIELD_IMAGES, LIST_ICONES }, { 0x2e8, FIELD_IMAGES, LIST_INIMIGOS },
    { 0x2ec, FIELD_OTHER, 0 }, { 0x2f0, FIELD_WAVES, 0 },
    { 0 },
};

void highwaymadruga_vcl(void)
{
    vcl_create(components);
}
