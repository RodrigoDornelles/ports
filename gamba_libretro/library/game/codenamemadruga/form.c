#include "gamba/codenamemadruga.h"
#include "gamba/x86.h"

/* Codename Madruga's form: the 600x700 its FormCreate gives the form and
 * DXDraw1, its eight TImages (the stages' maps), its lists and its two wave
 * lists by name, as its published fields from 2D0h hold them */
enum { IMAGE_MAPA, IMAGE_MAPA01 };
enum { LIST_CARACT, LIST_ICONES, LIST_EFEITOS, LIST_CENARIO, LIST_INIMIGOS, LIST_FINAL };
enum { WAVES_SOM, WAVES_MUSICA };

const form_layout_t codenamemadruga_form = {
    .width = 600,
    .height = 700,
    .images = {
        "ImageMapa", "ImageMapa01", "ImageMapa02", "ImageMapa03", "ImageMapa04", "ImageMapa05", "ImageMapa06", "ImageMapa07",
    },
    .lists = {
        [LIST_CARACT] = "DXImageListCaract", [LIST_ICONES] = "DXImageListIcones", [LIST_EFEITOS] = "DXImageListEfeitos",
        [LIST_CENARIO] = "DXImageListCenario", [LIST_INIMIGOS] = "DXImageListInimigos", [LIST_FINAL] = "DXImageListFinal",
    },
    .waves = { [WAVES_SOM] = "DXWaveListSom", [WAVES_MUSICA] = "DXWaveListMusica" },
};

static const vcl_component_t components[] = {
    { 0x2d0, FIELD_DXDRAW, 0 }, { 0x2d4, FIELD_OTHER, 0 }, { 0x2d8, FIELD_IMAGES, LIST_CARACT },
    { 0x2dc, FIELD_IMAGES, LIST_ICONES }, { 0x2e0, FIELD_DXINPUT, 0 }, { 0x2e4, FIELD_IMAGES, LIST_EFEITOS },
    { 0x2e8, FIELD_IMAGE, IMAGE_MAPA }, { 0x2ec, FIELD_IMAGES, LIST_CENARIO }, { 0x2f0, FIELD_IMAGES, LIST_INIMIGOS },
    { 0x2f4, FIELD_OTHER, 0 }, { 0x2f8, FIELD_WAVES, WAVES_SOM }, { 0x2fc, FIELD_WAVES, WAVES_MUSICA },
    { 0x300, FIELD_IMAGE, IMAGE_MAPA01 }, { 0x304, FIELD_IMAGE, IMAGE_MAPA01 + 1 }, { 0x308, FIELD_IMAGE, IMAGE_MAPA01 + 2 },
    { 0x30c, FIELD_IMAGE, IMAGE_MAPA01 + 3 }, { 0x310, FIELD_IMAGE, IMAGE_MAPA01 + 4 }, { 0x314, FIELD_IMAGE, IMAGE_MAPA01 + 5 },
    { 0x318, FIELD_IMAGE, IMAGE_MAPA01 + 6 }, { 0x31c, FIELD_IMAGES, LIST_FINAL },
    { 0 },
};

void codenamemadruga_vcl(void)
{
    vcl_create(components);
}
