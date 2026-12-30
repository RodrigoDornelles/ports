#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include "libretro.h"

#include "gamba/game.h"
#include "gamba/multiplayer.h"
#include "gamba/opengl.h"
#include "gamba/state.h"
#include "gamba/x86.h"

/* The frontend: the game the exe is (games.c) loaded, run a frame at a
 * time as long as its DXTimer1 ticked, and heard */

static retro_environment_t environ_cb;
static retro_video_refresh_t video_cb;
static retro_audio_sample_batch_t audio_batch_cb;
static retro_input_poll_t input_poll_cb;
static retro_input_state_t input_state_cb;
static retro_log_printf_t log_cb;

static const gamba_game_t *game;
static uint8_t *exe;
static size_t exe_size;
static unsigned audio_rest;
static int interval;
static uint16_t held[GAMBA_PADS];

void gamba_log(const char *fmt, ...)
{
    char line[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    if (log_cb)
        log_cb(RETRO_LOG_INFO, "[gamba] %s", line);
    else
        fprintf(stderr, "[gamba] %s", line);
}

void gamba_notify(const char *text)
{
    struct retro_message msg = { text, 300 };
    if (environ_cb)
        environ_cb(RETRO_ENVIRONMENT_SET_MESSAGE, &msg);
}

bool gamba_environment(unsigned cmd, void *data)
{
    return environ_cb && environ_cb(cmd, data);
}

const char *gamba_option(const char *key)
{
    struct retro_variable var = { key, NULL };
    return environ_cb(RETRO_ENVIRONMENT_GET_VARIABLE, &var) ? var.value : NULL;
}

/* the options, the core's and the game's */
static void configure(void)
{
    const char *synth = gamba_option("gamba-mw-synth");
    media_synth(!synth || strcmp(synth, "wt"));
    if (game->configure)
        game->configure();
}

/* every pad's buttons as the keys of the originals' keyboard */
static void describe(void)
{
    static const char *const keys[16] = {
        [RETRO_DEVICE_ID_JOYPAD_UP] = "Up", [RETRO_DEVICE_ID_JOYPAD_DOWN] = "Down",
        [RETRO_DEVICE_ID_JOYPAD_LEFT] = "Left", [RETRO_DEVICE_ID_JOYPAD_RIGHT] = "Right",
        [RETRO_DEVICE_ID_JOYPAD_B] = "Z", [RETRO_DEVICE_ID_JOYPAD_A] = "X", [RETRO_DEVICE_ID_JOYPAD_X] = "C",
        [RETRO_DEVICE_ID_JOYPAD_Y] = "V", [RETRO_DEVICE_ID_JOYPAD_L] = "A", [RETRO_DEVICE_ID_JOYPAD_R] = "S",
        [RETRO_DEVICE_ID_JOYPAD_L2] = "D", [RETRO_DEVICE_ID_JOYPAD_START] = "Start",
        [RETRO_DEVICE_ID_JOYPAD_SELECT] = "Select",
    };
    struct retro_input_descriptor desc[GAMBA_PADS * 16 + 1], *d = desc;
    for (int p = 0; p < dx_players(); p++)
        for (unsigned id = 0; id < 16; id++)
            if (keys[id])
                *d++ = (struct retro_input_descriptor){ (unsigned)p, RETRO_DEVICE_JOYPAD, 0, id, keys[id] };
    *d = (struct retro_input_descriptor){ 0 };
    environ_cb(RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS, desc);
}

const uint8_t *gamba_exe(size_t *size)
{
    *size = exe_size;
    return exe;
}

const char *gamba_save_dir(void)
{
    const char *dir = NULL;
    environ_cb(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &dir);
    return dir;
}

static uint32_t seed;
static bool seeded;

void randomize_seed_set(uint32_t s)
{
    seed = s;
    seeded = true;
}

uint32_t randomize_seed(void)
{
    if (!seeded) {
        struct timeval tv;
        gettimeofday(&tv, NULL);
        randomize_seed_set((uint32_t)(tv.tv_sec % 86400) * 1000 + (uint32_t)(tv.tv_usec / 1000));
    }
    return seed;
}

unsigned retro_api_version(void) { return RETRO_API_VERSION; }

/* every game's options, for whichever is loaded */
void retro_set_environment(retro_environment_t cb)
{
    environ_cb = cb;
    struct retro_log_callback log;
    if (cb(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &log))
        log_cb = log.log;
    static struct retro_variable vars[32];
    size_t n = 0;
    for (const struct retro_variable *v = gamba_options; v->key; v++)
        vars[n++] = *v;
    for (const gamba_game_t *const *g = gamba_games; *g; g++)
        for (const struct retro_variable *v = (*g)->options; v->key && n + 1 < sizeof vars / sizeof *vars; v++)
            vars[n++] = *v;
    vars[n] = (struct retro_variable){ NULL, NULL };
    cb(RETRO_ENVIRONMENT_SET_VARIABLES, vars);
}

void retro_set_video_refresh(retro_video_refresh_t cb) { video_cb = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { (void)cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio_batch_cb = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { input_poll_cb = cb; }
void retro_set_input_state(retro_input_state_t cb) { input_state_cb = cb; }

void retro_init(void)
{
    gamba_NimMain();
}

void retro_deinit(void) { }

void retro_get_system_info(struct retro_system_info *info)
{
    memset(info, 0, sizeof *info);
    info->library_name = GAMBA_CORE;
    info->library_version = GAMBA_VERSION;
    info->valid_extensions = "exe|zip|rar|m3u";
    info->need_fullpath = true;
    info->block_extract = true;
}

/* the game's display; a frame as long as its timer's interval, 0 as often
 * as the display allowed */
void retro_get_system_av_info(struct retro_system_av_info *info)
{
    memset(info, 0, sizeof *info);
    info->geometry.base_width = game ? (unsigned)dx_screen()->w : DX_WIDTH;
    info->geometry.base_height = game ? (unsigned)dx_screen()->h : DX_HEIGHT;
    info->geometry.max_width = info->geometry.base_width;
    info->geometry.max_height = info->geometry.base_height;
    info->geometry.aspect_ratio = (float)info->geometry.base_width / (float)info->geometry.base_height;
    info->timing.fps = interval > 0 ? 1000.0 / interval : 60.0;
    info->timing.sample_rate = DX_RATE;
}

void retro_set_controller_port_device(unsigned port, unsigned device) { (void)port; (void)device; }
void retro_reset(void) { }

void retro_unload_game(void)
{
    seeded = false;
    if (game)
        game->unload();
    game = NULL;
    opengl_close();
    dx_stop_all();
    media_close();
    form_destroy();
    free(exe);
    exe = NULL;
    vfs_close();
}

bool retro_load_game(const struct retro_game_info *info)
{
    x86_unmap_all();
    enum retro_pixel_format format = RETRO_PIXEL_FORMAT_RGB565;
    if (!info || !info->path || !environ_cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format))
        return false;
    if (!vfs_open(info->path)) {
        gamba_log("no exe in %s\n", info->path);
        return false;
    }
    size_t size;
    exe = vfs_load(vfs_exe(), &size);
    exe_size = size;
    if (!exe)
        gamba_log("cannot read %s\n", vfs_exe());
    else if (!(game = gamba_detect(exe, size)))
        gamba_log("%s is not a CyberGamba game\n", vfs_exe());
    else if (game->vertex && !opengl_context(environ_cb, game->vertex, game->fragment)) {
        gamba_log("%s: %s needs OpenGL ES 2.0, the frontend gave none\n", vfs_exe(), game->name);
        gamba_notify("This game needs OpenGL ES 2.0: pick a video driver with it (gl, glcore)");
    } else if (!game->load(exe, size))
        gamba_log("%s: %s did not load\n", vfs_exe(), game->name);
    else {
        gamba_log("%s: %s\n", vfs_exe(), game->name);
        if (game->players && game->netgame) {
            environ_cb(RETRO_ENVIRONMENT_SET_NETPACKET_INTERFACE, (void *)multiplayer_interface());
            lobby_boot();
        }
        form_baseline();
        interval = game->interval;
        configure();
        describe();
        return true;
    }
    retro_unload_game();
    return false;
}

static uint16_t pad(unsigned port)
{
    uint16_t buttons = 0;
    for (unsigned id = 0; id < 16; id++)
        if (input_state_cb(port, RETRO_DEVICE_JOYPAD, 0, id))
            buttons |= (uint16_t)(1 << id);
    return buttons;
}

/* what the menu had pressed, which the game does not see until it is let go */
static uint16_t swallowed[GAMBA_PADS];

static uint16_t game_pad(unsigned port)
{
    uint16_t buttons = pad(port);
    swallowed[port] &= buttons;
    return buttons & ~swallowed[port];
}

/* the video of a frame the game ran, or of the room's menu (the canvas, over black in an OpenGL game) */
static void present(bool menu)
{
    if (game->vertex) {
        bool drawn = menu ? opengl_menu(dx_screen()) : opengl_frame_end(dx_screen());
        video_cb(drawn ? RETRO_HW_FRAME_BUFFER_VALID : NULL, (unsigned)dx_screen()->w, (unsigned)dx_screen()->h, 0);
    } else {
        const surface_t *out = dx_screen();
        video_cb(out->px, (unsigned)out->w, (unsigned)out->h, (size_t)out->w * sizeof *out->px);
    }
}

static size_t audio_frames(void)
{
    audio_rest += DX_RATE * (unsigned)(interval > 0 ? interval : 17);
    size_t frames = audio_rest / 1000;
    audio_rest %= 1000;
    return frames > 2 * (DX_RATE / 10) / 2 ? 2 * (DX_RATE / 10) / 2 : frames;
}

/* a frame of the game with the pads given */
static void run_frame(const uint16_t pads[GAMBA_PADS], const uint16_t pressed[GAMBA_PADS])
{
    if (game->vertex)
        opengl_frame_begin(dx_screen());
    int next = game->frame(pads, pressed);
    if (dx_terminated())
        environ_cb(RETRO_ENVIRONMENT_SHUTDOWN, NULL);
    if (next != interval) {
        interval = next;
        struct retro_system_av_info av;
        retro_get_system_av_info(&av);
        environ_cb(RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO, &av);
    }
    present(false);
    static int16_t audio[2 * (DX_RATE / 10)];
    size_t frames = audio_frames();
    dx_mix(audio, frames);
    audio_batch_cb(audio, frames);
}

/* no frame of the game: what it drew last (the lobby's menu, if it is up) and its sounds, silence if none */
static void still_frame(bool menu)
{
    present(menu);
    static int16_t audio[2 * (DX_RATE / 10)];
    size_t frames = audio_frames();
    lobby_mix(audio, frames);
    audio_batch_cb(audio, frames);
}

/* no frame of the game: what it drew last, with what the session says over it, and silence */
static void wait_frame(void)
{
    surface_t *s = dx_screen();
    if (!game->vertex) {
        const char *text = mp_status();
        int w = canvas_text_width(10, text);
        canvas_fill_rect(s, 0, s->h - 22, s->w, s->h, 0);
        canvas_text_out(s, (s->w - w) / 2, s->h - 20, 0xFFFFFF, 10, text);
    }
    still_frame(false);
}

void retro_run(void)
{
    input_poll_cb();
    bool changed = false;
    if (environ_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &changed) && changed)
        configure();
    if (game->players && lobby_frame(pad(0))) {
        for (unsigned p = 0; p < GAMBA_PADS; p++)
            swallowed[p] = pad(p);
        still_frame(true);
        return;
    }
    if (mp_active()) {
        uint16_t nh[GAMBA_PADS] = { 0 }, np[GAMBA_PADS] = { 0 };
        int r = mp_step(game_pad(0), nh, np);
        if (r == MP_RUN) {
            memcpy(held, nh, sizeof held);
            run_frame(nh, np);
            mp_after();
            return;
        }
        if (r == MP_WAIT) {
            wait_frame();
            return;
        }
    }
    uint16_t pressed[GAMBA_PADS];
    for (unsigned p = 0; p < GAMBA_PADS; p++) {
        uint16_t b = game_pad(p);
        pressed[p] = b & ~held[p];
        held[p] = b;
    }
    run_frame(held, pressed);
}

bool retro_load_game_special(unsigned type, const struct retro_game_info *info, size_t num)
{
    (void)type; (void)info; (void)num;
    return false;
}

/* the state of a game, as the frontend saves and loads it, to rewind, to
 * resume and for a netplay peer to be given: what the machine, the VCL, the
 * form, the mixer and the game keep, packed (gamba/state.h) */
#define STATE_MAGIC 0x41424d47u /* GMBA */
#define STATE_VERSION 2u

typedef struct {
    uint32_t magic, version, game, size, packed;
} state_header_t;

static bool run_state(state_t *s)
{
    STATE(s, held);
    STATE(s, interval);
    STATE(s, audio_rest);
    /* the game's first: what it makes again (pictures from files) the rest then overwrites */
    game->state(s);
    x86_state(s);
    vcl_state(s);
    form_state(s);
    sound_state(s);
    media_state(s);
    return s->ok;
}

static uint32_t game_index(void)
{
    uint32_t i = 0;
    while (gamba_games[i] != game)
        i++;
    return i;
}

/* the state written, packed, in a buffer of its own: the header and what
 * follows it; NULL if the game keeps none or it cannot be written */
static uint8_t *state_write(size_t *size)
{
    if (!game || !game->state)
        return NULL;
    state_t s = { .saving = true, .ok = true };
    if (!run_state(&s)) {
        free(s.p);
        return NULL;
    }
    uint8_t *out = malloc(sizeof(state_header_t) + 2 * s.n + 64);
    size_t packed = out ? state_pack(s.p, s.n, out + sizeof(state_header_t)) : 0;
    free(s.p);
    if (!packed) {
        free(out);
        return NULL;
    }
    state_header_t h = { STATE_MAGIC, STATE_VERSION, game_index(), (uint32_t)s.n, (uint32_t)packed };
    memcpy(out, &h, sizeof h);
    *size = sizeof h + packed;
    return out;
}

/* what a state may grow to: it holds the pictures a game has loaded */
size_t retro_serialize_size(void)
{
    size_t size;
    uint8_t *out = state_write(&size);
    free(out);
    return out ? size + size / 2 + 65536 : 0;
}

bool retro_serialize(void *data, size_t size)
{
    size_t n;
    uint8_t *out = state_write(&n);
    if (!out || n > size) {
        free(out);
        return false;
    }
    memcpy(data, out, n);
    memset((uint8_t *)data + n, 0, size - n);
    free(out);
    return true;
}

bool retro_unserialize(const void *data, size_t size)
{
    state_header_t h;
    if (!game || !game->state || size < sizeof h)
        return false;
    memcpy(&h, data, sizeof h);
    if (h.magic != STATE_MAGIC || h.version != STATE_VERSION || h.game != game_index() || h.size > (1u << 28) ||
        h.packed > size - sizeof h)
        return false;
    state_t s = { .p = malloc(h.size ? h.size : 1), .n = 0, .cap = h.size, .ok = true };
    if (!s.p || !state_unpack((const uint8_t *)data + sizeof h, h.packed, s.p, h.size)) {
        free(s.p);
        return false;
    }
    bool ok = run_state(&s) && s.n == h.size;
    free(s.p);
    return ok;
}
void retro_cheat_reset(void) { }
void retro_cheat_set(unsigned index, bool enabled, const char *code) { (void)index; (void)enabled; (void)code; }
unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }
void *retro_get_memory_data(unsigned id) { (void)id; return NULL; }
size_t retro_get_memory_size(unsigned id) { (void)id; return 0; }

/* what the session asks of the core: the state to give, taking one, and the hash that says two agree */
uint8_t *gamba_net_state(size_t *size)
{
    return state_write(size);
}

bool gamba_net_load(const uint8_t *data, size_t size, int level, int credits)
{
    gamba_net_options(level, credits);
    bool ok = retro_unserialize(data, size);
    if (ok && game->configure)
        game->configure();
    return ok;
}

uint32_t gamba_net_hash(void)
{
    return x86_hash();
}

/* the host's, as a session starts: its levels and coins, and the game where the players (a bit each) are in */
void gamba_net_prepare(int level, int credits, unsigned players, const uint8_t *picks, unsigned place)
{
    gamba_net_options(level, credits);
    if (game->configure)
        game->configure();
    game->netgame(players, picks, place);
}

/* whether the game says the match is over */
bool gamba_net_over(void)
{
    return game && game->netover && game->netover();
}

/* the session is over: the machine's own levels and coins again */
void gamba_net_end(void)
{
    gamba_net_options(-1, -1);
    if (game && game->configure)
        game->configure();
}

/* the session's account of itself, in the frontend's log */
void gamba_net_log(const char *text)
{
    gamba_log("netplay: %s\n", text);
}

int gamba_net_game(void)
{
    return game ? (int)game_index() : -1;
}

int gamba_net_level(void)
{
    return gamba_level(game->level);
}

int gamba_net_credits(void)
{
    return gamba_credits();
}

const char *gamba_net_username(void)
{
    const char *name = NULL;
    if (environ_cb(RETRO_ENVIRONMENT_GET_USERNAME, &name) && name && *name)
        return name;
    return "Player";
}

const char *gamba_net_game_name(void)
{
    return game ? game->name : "";
}

int gamba_net_players(void)
{
    return game ? game->players : 0;
}

int gamba_net_players_of(const char *name)
{
    for (const gamba_game_t *const *g = gamba_games; *g; g++)
        if (!strcmp((*g)->name, name))
            return (*g)->players;
    return 0;
}

static int labels(const char *const *list)
{
    int n = 0;
    while (list && list[n])
        n++;
    return n;
}

int gamba_net_picks(void)
{
    return game ? labels(game->picks) : 0;
}

const char *gamba_net_pick_label(int i)
{
    return game->picks[i];
}

int gamba_net_places(void)
{
    return game ? labels(game->places) : 0;
}

const char *gamba_net_place_label(int i)
{
    return game->places[i];
}

const char *gamba_net_version(void)
{
    return GAMBA_VERSION;
}

