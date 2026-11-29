#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "stb_image.h"

#include "gamba/opengl.h"
#include "gamba/x86.h"

/* LoadTexture(FileName, var Texture, LoadFromResource) of the GLTexture
 * unit the games built on (NeHe's, for Delphi): the picture of the exe's
 * resource named as the file without its extension, in capitals, of the
 * type its extension says (JPEG, TGA), or the file itself; its rows as
 * OpenGL takes them, the bottom one first, as the unit put them */
static void load_texture(void)
{
    uint32_t *r = x86.r, n;
    const char *s = x86_string(r[X86_EAX], &n);
    char name[260], base[260];
    snprintf(name, sizeof name, "%.*s", (int)n, s);
    const char *slash = strrchr(name, '/'), *bslash = strrchr(name, '\\');
    const char *b = bslash > slash ? bslash + 1 : slash ? slash + 1 : name;
    snprintf(base, sizeof base, "%s", b);
    char *dot = strrchr(base, '.');
    const char *type = dot && !strcasecmp(dot, ".jpg") ? "JPEG" : dot && !strcasecmp(dot, ".tga") ? "TGA" : "BMP";
    if (dot)
        *dot = 0;
    for (char *c = base; *c; c++)
        if (*c >= 'a' && *c <= 'z')
            *c = (char)(*c - 32);
    char key[600];
    snprintf(key, sizeof key, "%d:%s:%s", r[X86_ECX] & 0xff, type, r[X86_ECX] & 0xff ? base : name);
    uint32_t known = opengl_texture_find(key);
    if (known) {
        wr32(r[X86_EDX], known);
        return;
    }
    size_t exe_size;
    const uint8_t *exe = gamba_exe(&exe_size);
    blob_t res = { 0 };
    uint8_t *file = NULL;
    if (r[X86_ECX] & 0xff)
        pe_named_resource(exe, exe_size, type, base, &res);
    else
        res.data = file = vfs_load(name, &res.size);
    int w, h, comp;
    uint8_t *rgba = res.data ? stbi_load_from_memory(res.data, (int)res.size, &w, &h, &comp, 4) : NULL;
    free(file);
    if (!rgba) {
        gamba_log("opengl: no texture %s\n", name);
        return;
    }
    size_t row = (size_t)w * 4;
    uint8_t *tmp = malloc(row);
    for (int y = 0; y < h / 2; y++) {
        memcpy(tmp, rgba + row * (size_t)y, row);
        memcpy(rgba + row * (size_t)y, rgba + row * (size_t)(h - 1 - y), row);
        memcpy(rgba + row * (size_t)(h - 1 - y), tmp, row);
    }
    free(tmp);
    wr32(r[X86_EDX], opengl_texture(key, rgba, w, h));
    stbi_image_free(rgba);
}

bool opengl_unit(uint32_t target)
{
    if (target != GLTEXTURE_LoadTexture)
        return false;
    load_texture();
    return true;
}
