#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "stb_image.h"
#define DMC_UNRAR_HEADER_FILE_ONLY
#include "dmc_unrar.c"

#include "gamba/platform.h"

/* where files are: the game's folder, or an archive, or one file, in the
 * order the playlist gave them, the later over the earlier */
typedef struct {
    char *root;
    FILE *zip;
    dmc_unrar_archive *rar;
    char *file;
} source_t;

typedef struct {
    char *name;
    char *key;
    uint64_t offset;
    uint32_t csize, usize;
    uint16_t method;
    uint16_t source;
} entry_t;

typedef struct {
    entry_t *e;
    size_t n, cap;
} list_t;

#define SOURCES 16

static struct {
    source_t src[SOURCES];
    size_t sources;
    char *exe, *bank;
    list_t all;
} vfs;

/* what the source being indexed holds, until it is put over the others */
static list_t cur;
static source_t *now;

static char *key_of(const char *name)
{
    char *k = strdup(name);
    for (char *c = k; *c; c++)
        *c = *c == '\\' ? '/' : (char)tolower((unsigned char)*c);
    return k;
}

static void add(const char *name, uint64_t offset, uint32_t csize, uint32_t usize, uint16_t method)
{
    if (cur.n == cur.cap) {
        cur.cap = cur.cap ? cur.cap * 2 : 512;
        cur.e = realloc(cur.e, cur.cap * sizeof *cur.e);
    }
    entry_t *e = &cur.e[cur.n++];
    e->name = strdup(name);
    for (char *c = e->name; *c; c++)
        if (*c == '\\')
            *c = '/';
    e->key = key_of(name);
    e->offset = offset;
    e->csize = csize;
    e->usize = usize;
    e->method = method;
    e->source = (uint16_t)(now - vfs.src);
}

static void walk(const char *rel, int depth)
{
    char path[4096];
    snprintf(path, sizeof path, "%s/%s", now->root, rel);
    DIR *d = opendir(path);
    if (!d)
        return;
    struct dirent *de;
    while ((de = readdir(d))) {
        if (de->d_name[0] == '.')
            continue;
        char name[4096];
        struct stat st;
        if (snprintf(name, sizeof name, "%s%s%s", rel, *rel ? "/" : "", de->d_name) >= (int)sizeof name
            || snprintf(path, sizeof path, "%s/%s", now->root, name) >= (int)sizeof path
            || stat(path, &st))
            continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth < 2)
                walk(name, depth + 1);
        } else {
            add(name, 0, 0, (uint32_t)st.st_size, 0);
        }
    }
    closedir(d);
}

static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return u16(p) | (uint32_t)u16(p + 2) << 16; }

static bool ends_with(const char *s, const char *end)
{
    size_t n = strlen(s), m = strlen(end);
    return n >= m && !strcmp(s + n - m, end);
}

static int by_key(const void *a, const void *b)
{
    return strcmp(((const entry_t *)a)->key, ((const entry_t *)b)->key);
}

static entry_t *find(const char *name)
{
    while (name[0] == '.' && (name[1] == '/' || name[1] == '\\'))
        name += 2;
    entry_t probe = { .key = key_of(name) };
    entry_t *e = bsearch(&probe, vfs.all.e, vfs.all.n, sizeof *vfs.all.e, by_key);
    free(probe.key);
    return e;
}

/* the entry of cur without its first prefix bytes */
static void strip(entry_t *e, size_t prefix)
{
    char *name = strdup(e->name + prefix), *key = strdup(e->key + prefix);
    free(e->name);
    free(e->key);
    e->name = name;
    e->key = key;
}

/* a file of the game by that name, an .ogg or an .mp3 being its .wav */
static bool game_has(const char *key)
{
    if (find(key))
        return true;
    const char *dot = strrchr(key, '.');
    if (!dot || (strcmp(dot, ".ogg") && strcmp(dot, ".mp3")))
        return false;
    char wav[1024];
    snprintf(wav, sizeof wav, "%.*s.wav", (int)(dot - key), key);
    return find(wav) != NULL;
}

/* the folder a mod's files sit in, which is that where most of them are a
 * file of the game by the same name (the archive's root, or a folder in it);
 * as they are, if none is */
static char *mod_dir(void)
{
    char *best = strdup("");
    size_t most = 0, whole = 0;
    for (size_t k = 0; k < cur.n; k++)
        whole += game_has(cur.e[k].key);
    for (size_t i = 0; i < cur.n; i++) {
        const char *slash = cur.e[i].key;
        while ((slash = strchr(slash, '/'))) {
            size_t prefix = (size_t)(++slash - cur.e[i].key), matches = 0;
            for (size_t k = 0; k < cur.n; k++)
                if (!strncmp(cur.e[k].key, cur.e[i].key, prefix) && cur.e[k].key[prefix] && game_has(cur.e[k].key + prefix))
                    matches++;
            if (matches > most && matches > whole) {
                most = matches;
                free(best);
                best = strndup(cur.e[i].key, prefix);
            }
        }
    }
    return best;
}

/* of an archive's entries, only what sits beside the exe, a game's known
 * exe first or else any, relative to its folder; for the game, which has
 * one, or else a mod, by where its files match the game's */
static bool rebase(bool game)
{
    char *dir;
    const entry_t *exe = NULL;
    if (game) {
        for (size_t i = 0; i < cur.n; i++) {
            const char *base = strrchr(cur.e[i].key, '/');
            base = base ? base + 1 : cur.e[i].key;
            if (!strcmp(base, "chaves.exe") || !strcmp(base, "madrugaworld.exe") || (!exe && ends_with(base, ".exe")))
                exe = &cur.e[i];
        }
        if (!exe)
            return false;
        const char *slash = strrchr(exe->key, '/');
        dir = strndup(exe->key, slash ? (size_t)(slash - exe->key) + 1 : 0);
    } else {
        dir = mod_dir();
    }
    size_t prefix = strlen(dir);
    list_t kept = { 0 };
    for (size_t i = 0; i < cur.n; i++) {
        entry_t *e = &cur.e[i];
        if (strncmp(e->key, dir, prefix) || !e->key[prefix]) {
            free(e->name);
            free(e->key);
            continue;
        }
        if (e == exe)
            vfs.exe = strdup(e->name + prefix);
        strip(e, prefix);
        if (kept.n == kept.cap) {
            kept.cap = kept.cap ? kept.cap * 2 : 512;
            kept.e = realloc(kept.e, kept.cap * sizeof *kept.e);
        }
        kept.e[kept.n++] = *e;
    }
    free(dir);
    free(cur.e);
    cur = kept;
    return true;
}

/* what cur holds over what the files before it gave: a file of the same
 * name is replaced */
static void merge(void)
{
    for (size_t i = 0; i < cur.n; i++) {
        entry_t *old = find(cur.e[i].key);
        if (old) {
            free(old->name);
            free(old->key);
            *old = cur.e[i];
            cur.e[i].name = NULL;
        }
    }
    for (size_t i = 0; i < cur.n; i++) {
        if (!cur.e[i].name)
            continue;
        if (vfs.all.n == vfs.all.cap) {
            vfs.all.cap = vfs.all.cap ? vfs.all.cap * 2 : 512;
            vfs.all.e = realloc(vfs.all.e, vfs.all.cap * sizeof *vfs.all.e);
        }
        vfs.all.e[vfs.all.n++] = cur.e[i];
    }
    free(cur.e);
    cur = (list_t){ 0 };
    qsort(vfs.all.e, vfs.all.n, sizeof *vfs.all.e, by_key);
}

/* the central directory: where each entry is, packed or deflated */
static bool zip_index(bool game)
{
    uint8_t tail[65557];
    fseek(now->zip, 0, SEEK_END);
    long size = ftell(now->zip);
    long n = size < (long)sizeof tail ? size : (long)sizeof tail;
    fseek(now->zip, size - n, SEEK_SET);
    if (fread(tail, 1, (size_t)n, now->zip) != (size_t)n)
        return false;
    long eocd = n - 22;
    while (eocd >= 0 && u32(tail + eocd) != 0x06054b50)
        eocd--;
    if (eocd < 0)
        return false;
    uint32_t count = u16(tail + eocd + 10), cd_size = u32(tail + eocd + 12), cd_offset = u32(tail + eocd + 16);
    uint8_t *cd = malloc(cd_size);
    fseek(now->zip, cd_offset, SEEK_SET);
    if (fread(cd, 1, cd_size, now->zip) != cd_size) {
        free(cd);
        return false;
    }
    const uint8_t *p = cd;
    for (uint32_t i = 0; i < count && p + 46 <= cd + cd_size && u32(p) == 0x02014b50; i++) {
        uint16_t nlen = u16(p + 28), xlen = u16(p + 30), clen = u16(p + 32);
        char name[1024];
        snprintf(name, sizeof name, "%.*s", nlen, (const char *)p + 46);
        if (!ends_with(name, "/"))
            add(name, u32(p + 42), u32(p + 20), u32(p + 24), u16(p + 10));
        p += 46 + nlen + xlen + clen;
    }
    free(cd);
    return rebase(game);
}

/* the entries' headers; an entry's offset is its index in the archive */
static bool rar_index(const char *content, bool game)
{
    now->rar = calloc(1, sizeof *now->rar);
    if (dmc_unrar_archive_init(now->rar) || dmc_unrar_archive_open_path(now->rar, content)) {
        free(now->rar);
        now->rar = NULL;
        return false;
    }
    for (dmc_unrar_size_t i = 0, n = dmc_unrar_get_file_count(now->rar); i < n; i++) {
        char name[1024];
        const dmc_unrar_file *f = dmc_unrar_get_file_stat(now->rar, i);
        if (f && !dmc_unrar_file_is_directory(now->rar, i) && dmc_unrar_get_filename(now->rar, i, name, sizeof name))
            add(name, i, 0, (uint32_t)f->uncompressed_size, 0);
    }
    return rebase(game);
}

static source_t *new_source(void)
{
    if (vfs.sources == SOURCES)
        return NULL;
    now = &vfs.src[vfs.sources++];
    return now;
}

static bool add_archive(const char *path, bool game)
{
    if (!new_source())
        return false;
    char *key = key_of(path);
    bool ok;
    if (ends_with(key, ".zip")) {
        now->zip = fopen(path, "rb");
        ok = now->zip && zip_index(game);
    } else {
        ok = rar_index(path, game);
    }
    free(key);
    if (!ok) {
        for (size_t i = 0; i < cur.n; i++) {
            free(cur.e[i].name);
            free(cur.e[i].key);
        }
        free(cur.e);
        cur = (list_t){ 0 };
        return false;
    }
    merge();
    return true;
}

/* the game as the folder of its exe */
static bool add_folder(const char *exe)
{
    if (!new_source())
        return false;
    now->root = strdup(exe);
    char *slash = strrchr(now->root, '/');
    if (!slash)
        return false;
    *slash = 0;
    vfs.exe = strdup(slash + 1);
    walk("", 0);
    merge();
    return true;
}

/* one file, as name in the game's folder */
static bool add_file(const char *path, const char *name)
{
    struct stat st;
    if (stat(path, &st) || !new_source())
        return false;
    now->file = strdup(path);
    add(name, 0, 0, (uint32_t)st.st_size, 0);
    merge();
    return true;
}

/* a playlist line as the name of a file in the game's folder: as written,
 * without the ./ and ../ it starts with */
static const char *listed(const char *line)
{
    for (;;) {
        if (!strncmp(line, "./", 2))
            line += 2;
        else if (!strncmp(line, "../", 3))
            line += 3;
        else
            return line;
    }
}

/* a file of the content: the game (the first archive, or an exe, which is
 * then its folder), a mod (the archives after it, put over it), a SoundFont
 * (.sf2 or .sf3, the bank the music plays on) or any other file, put over
 * the game's; what the playlist says first is under what it says later */
static bool add_content(const char *path, const char *line, bool *game)
{
    char *key = key_of(path);
    bool archive = ends_with(key, ".zip") || ends_with(key, ".rar");
    bool exe = ends_with(key, ".exe");
    bool bank = ends_with(key, ".sf2") || ends_with(key, ".sf3");
    free(key);
    if ((archive || exe) && !*game) {
        *game = archive ? add_archive(path, true) : add_folder(path);
        return *game;
    }
    bool ok = archive ? add_archive(path, false) : add_file(path, listed(line));
    if (ok && bank) {
        free(vfs.bank);
        vfs.bank = strdup(path);
    }
    if (!ok)
        gamba_log("%s of the playlist is not read\n", line);
    return true;
}

bool vfs_open(const char *content)
{
    vfs_close();
    char *key = key_of(content);
    bool playlist = ends_with(key, ".m3u");
    free(key);
    bool game = false;
    if (!playlist) {
        add_content(content, content, &game);
    } else {
        FILE *f = fopen(content, "rb");
        char *dir = strdup(content), line[4096];
        char *slash = strrchr(dir, '/');
        if (slash)
            *slash = 0;
        while (f && fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = 0;
            char *text = line + strspn(line, " \t");
            if (!*text || *text == '#')
                continue;
            char path[8192];
            snprintf(path, sizeof path, "%s%s%s", text[0] == '/' || !slash ? "" : dir, text[0] == '/' || !slash ? "" : "/", text);
            add_content(path, text, &game);
        }
        free(dir);
        if (f)
            fclose(f);
    }
    if (!game) {
        vfs_close();
        return false;
    }
    return true;
}

void vfs_close(void)
{
    for (size_t i = 0; i < vfs.all.n; i++) {
        free(vfs.all.e[i].name);
        free(vfs.all.e[i].key);
    }
    free(vfs.all.e);
    for (size_t i = 0; i < vfs.sources; i++) {
        free(vfs.src[i].root);
        free(vfs.src[i].file);
        if (vfs.src[i].zip)
            fclose(vfs.src[i].zip);
        if (vfs.src[i].rar) {
            dmc_unrar_archive_close(vfs.src[i].rar);
            free(vfs.src[i].rar);
        }
    }
    free(vfs.exe);
    free(vfs.bank);
    memset(&vfs, 0, sizeof vfs);
    now = NULL;
}

const char *vfs_exe(void)
{
    return vfs.exe;
}

const char *vfs_bank(void)
{
    return vfs.bank;
}

bool vfs_exists(const char *name)
{
    return find(name) != NULL;
}

uint8_t *vfs_load(const char *name, size_t *size)
{
    entry_t *e = find(name);
    if (!e)
        return NULL;
    source_t *src = &vfs.src[e->source];
    uint8_t *data = malloc(e->usize ? e->usize : 1);
    bool ok = false;
    if (src->zip) {
        uint8_t local[30];
        fseek(src->zip, (long)e->offset, SEEK_SET);
        if (fread(local, 1, 30, src->zip) == 30 && u32(local) == 0x04034b50) {
            fseek(src->zip, u16(local + 26) + u16(local + 28), SEEK_CUR);
            if (e->method == 0) {
                ok = fread(data, 1, e->usize, src->zip) == e->usize;
            } else if (e->method == 8) {
                char *packed = malloc(e->csize ? e->csize : 1);
                ok = fread(packed, 1, e->csize, src->zip) == e->csize
                    && stbi_zlib_decode_noheader_buffer((char *)data, (int)e->usize, packed, (int)e->csize) == (int)e->usize;
                free(packed);
            }
        }
    } else if (src->rar) {
        ok = dmc_unrar_extract_file_to_mem(src->rar, e->offset, data, e->usize, NULL, false) == DMC_UNRAR_OK;
    } else {
        char path[4096];
        snprintf(path, sizeof path, "%s/%s", src->root, e->name);
        FILE *f = fopen(src->file ? src->file : path, "rb");
        if (f) {
            ok = fread(data, 1, e->usize, f) == e->usize;
            fclose(f);
        }
    }
    if (!ok) {
        free(data);
        return NULL;
    }
    *size = e->usize;
    return data;
}

size_t vfs_list(const char *dir, const char **names, size_t max)
{
    char *prefix = key_of(dir);
    size_t len = strlen(prefix), n = 0;
    for (size_t i = 0; i < vfs.all.n && n < max; i++) {
        const char *k = vfs.all.e[i].key;
        if (!strncmp(k, prefix, len) && k[len] == '/' && !strchr(k + len + 1, '/'))
            names[n++] = vfs.all.e[i].name + len + 1;
    }
    free(prefix);
    return n;
}
