#include "gamba/madrugahome.h"
#include "gamba/x86.h"

/* Madruga Goes Home's form: 800x600 as the game sets DXDraw1's display,
 * its TImages (the maps), lists, waves and memo by name, as its published
 * fields from 2D0h hold them */
enum { IMAGE_MAPA1, IMAGE_MAPA_COPIA, IMAGE_MAPA2, IMAGE_MAPA3, IMAGE_MAPA4 };
enum { LIST_MADRUGA, LIST_ICONES, LIST_FLORINDA, LIST_OBJETOS, LIST_EFEITOS, LIST_FINAL };
enum { WAVES_MUSICA, WAVES_SOM };

const form_layout_t madrugahome_form = {
    .width = 800,
    .height = 600,
    .images = { "ImageMapa1", "ImageMapaCopia", "ImageMapa2", "ImageMapa3", "ImageMapa4" },
    .lists = {
        [LIST_MADRUGA] = "DXImageListMadruga", [LIST_ICONES] = "DXImageListIcones",
        [LIST_FLORINDA] = "DXImageListFlorinda", [LIST_OBJETOS] = "DXImageListObjetos",
        [LIST_EFEITOS] = "DXImageListEfeitos", [LIST_FINAL] = "DXImageListFinal",
    },
    .waves = { [WAVES_MUSICA] = "DXWaveListMusica", [WAVES_SOM] = "DXWaveListSom" },
    .memos = { "MemoFinal" },
};

static const vcl_component_t components[] = {
    { 0x2d0, FIELD_DXDRAW, 0 }, { 0x2d4, FIELD_OTHER, 0 }, { 0x2d8, FIELD_IMAGES, LIST_MADRUGA },
    { 0x2dc, FIELD_DXINPUT, 0 }, { 0x2e0, FIELD_IMAGES, LIST_ICONES }, { 0x2e4, FIELD_IMAGES, LIST_FLORINDA },
    { 0x2e8, FIELD_IMAGES, LIST_OBJETOS }, { 0x2ec, FIELD_OTHER, 0 }, { 0x2f0, FIELD_WAVES, WAVES_MUSICA },
    { 0x2f4, FIELD_IMAGES, LIST_EFEITOS }, { 0x2f8, FIELD_IMAGE, IMAGE_MAPA1 },
    { 0x2fc, FIELD_IMAGE, IMAGE_MAPA_COPIA }, { 0x300, FIELD_IMAGE, IMAGE_MAPA2 },
    { 0x304, FIELD_IMAGE, IMAGE_MAPA3 }, { 0x308, FIELD_IMAGE, IMAGE_MAPA4 },
    { 0x30c, FIELD_WAVES, WAVES_SOM }, { 0x310, FIELD_IMAGES, LIST_FINAL }, { 0x314, FIELD_LINES, 0 },
    { 0 },
};

void madrugahome_vcl(void)
{
    vcl_create(components);
}
