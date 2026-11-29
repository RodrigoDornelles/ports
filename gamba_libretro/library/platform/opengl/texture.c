#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "stb_image.h"

#include "gamba/opengl.h"
#include "gamba/x86.h"

/* a texture of the key its load was known by: "<from the exe's resources>:<type>:<name>",
 * the name the resource's (without its extension, in capitals) or the file's */
uint32_t opengl_texture_from(const char *key)
{
    char *end;
    long resource = strtol(key, &end, 10);
    if (*end != ':')
        return 0;
    const char *type = end + 1, *rest = strchr(type, ':');
    if (!rest)
        return 0;
    char kind[16];
    snprintf(kind, sizeof kind, "%.*s", (int)(rest - type), type);
    rest++;
    size_t exe_size;
    const uint8_t *exe = gamba_exe(&exe_size);
    blob_t res = { 0 };
    uint8_t *file = NULL;
    if (resource)
        pe_named_resource(exe, exe_size, kind, rest, &res);
    else
        res.data = file = vfs_load(rest, &res.size);
    int w, h, comp;
    uint8_t *rgba = res.data ? stbi_load_from_memory(res.data, (int)res.size, &w, &h, &comp, 4) : NULL;
    free(file);
    if (!rgba) {
        gamba_log("opengl: no texture %s\n", rest);
        return 0;
    }
    size_t row = (size_t)w * 4;
    uint8_t *tmp = malloc(row);
    for (int y = 0; y < h / 2; y++) {
        memcpy(tmp, rgba + row * (size_t)y, row);
        memcpy(rgba + row * (size_t)y, rgba + row * (size_t)(h - 1 - y), row);
        memcpy(rgba + row * (size_t)(h - 1 - y), tmp, row);
    }
    free(tmp);
    uint32_t id = opengl_texture(key, rgba, w, h);
    stbi_image_free(rgba);
    return id;
}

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
    uint32_t id = opengl_texture_find(key);
    if (!id)
        id = opengl_texture_from(key);
    if (id)
        wr32(r[X86_EDX], id);
}

bool opengl_unit(uint32_t target)
{
    if (target != GLTEXTURE_LoadTexture)
        return false;
    load_texture();
    return true;
}
