#include <stdlib.h>
#include <string.h>

#include <eas.h>

#include "gamba/delphix.h"
#include "gamba/state.h"

/* TMediaPlayer on a MIDI file through MCI: Open, Play, Stop, Rewind (a
 * seek to the start), Length and Position in ms. The position goes by the
 * game's frames, the sound by the samples mixed: the player played last
 * sounds on SoniVox, on its wavetable or its FM sounds (media_synth) */
typedef struct {
    uint64_t at;
    uint8_t status, a, b;
} event_t;

static struct {
    event_t *events;
    size_t count, next;
    uint64_t cursor;
    uint32_t length, position;
    bool open, playing;
} players[DX_PLAYERS];

static int active = -1;
static EAS_DATA_HANDLE eas;
static EAS_HANDLE stream;
static EAS_PCM block[2 * 1024];
static size_t block_size, block_left;
static bool synth_fm, sounding;

static uint32_t be(const uint8_t *p, int n)
{
    uint32_t v = 0;
    while (n--)
        v = v << 8 | *p++;
    return v;
}

static uint32_t varlen(const uint8_t **p, const uint8_t *end)
{
    uint32_t v = 0;
    while (*p < end) {
        uint8_t b = *(*p)++;
        v = v << 7 | (b & 0x7f);
        if (!(b & 0x80))
            break;
    }
    return v;
}

typedef struct {
    uint32_t tick, order;
    uint32_t tempo;
    event_t event;
} raw_t;

static int by_tick(const void *x, const void *y)
{
    const raw_t *a = x, *b = y;
    return a->tick != b->tick ? (a->tick > b->tick ? 1 : -1) : (a->order > b->order) - (a->order < b->order);
}

/* the events of every track on the sample clock, through the tempo changes
 * (a tempo has status 0xff); the length is where the last one is */
static bool midi_events(const uint8_t *d, size_t size, event_t **out, size_t *count, uint32_t *length)
{
    if (size < 14 || memcmp(d, "MThd", 4))
        return false;
    uint32_t tracks = be(d + 10, 2), division = be(d + 12, 2);
    raw_t *raw = NULL;
    size_t n = 0, cap = 0;
    uint32_t last = 0;
    const uint8_t *p = d + 8 + be(d + 4, 4), *end = d + size;
    for (uint32_t t = 0; t < tracks && p + 8 <= end; t++) {
        const uint8_t *q = p + 8, *te = q + be(p + 4, 4);
        if (te > end)
            te = end;
        p = te;
        uint32_t tick = 0;
        uint8_t status = 0;
        while (q < te) {
            tick += varlen(&q, te);
            if (q >= te)
                break;
            if (*q & 0x80)
                status = *q++;
            raw_t r = { tick, (uint32_t)n, 0, { 0, status, 0, 0 } };
            bool keep = false;
            if (status == 0xff) {
                uint8_t type = q < te ? *q++ : 0;
                uint32_t len = varlen(&q, te);
                if (type == 0x51 && len == 3 && q + 3 <= te) {
                    r.tempo = be(q, 3);
                    keep = true;
                }
                q += len;
            } else if (status == 0xf0 || status == 0xf7) {
                q += varlen(&q, te);
            } else {
                int bytes = (status & 0xf0) == 0xc0 || (status & 0xf0) == 0xd0 ? 1 : 2;
                if (q + bytes <= te) {
                    r.event.a = q[0];
                    r.event.b = bytes == 2 ? q[1] : 0;
                    keep = status >= 0x80;
                }
                q += bytes;
            }
            if (keep) {
                if (n == cap) {
                    cap = cap ? cap * 2 : 1024;
                    raw = realloc(raw, cap * sizeof *raw);
                }
                raw[n++] = r;
            }
        }
        if (tick > last)
            last = tick;
    }
    qsort(raw, n, sizeof *raw, by_tick);
    double per_tick = 0, us = 0;
    uint32_t at = 0;
    uint32_t tempo = 500000;
    if (division & 0x8000)
        per_tick = 1000000.0 / ((256 - (division >> 8)) * (division & 0xff) + 1e-9);
    else if (division)
        per_tick = (double)tempo / division;
    event_t *events = malloc((n + 1) * sizeof *events);
    size_t kept = 0;
    for (size_t i = 0; i < n; i++) {
        us += (raw[i].tick - at) * per_tick;
        at = raw[i].tick;
        if (raw[i].event.status == 0xff) {
            if (!(division & 0x8000) && division)
                per_tick = (double)raw[i].tempo / division;
            continue;
        }
        events[kept] = raw[i].event;
        events[kept++].at = (uint64_t)(us * DX_RATE / 1000000);
    }
    us += (last - at) * per_tick;
    *length = (uint32_t)(us / 1000);
    free(raw);
    *out = events;
    *count = kept;
    return true;
}

static void synth_init(void)
{
    if (eas)
        return;
    if (EAS_Init(&eas) != EAS_SUCCESS) {
        gamba_log("SoniVox did not start\n");
        eas = NULL;
        return;
    }
    if (synth_fm)
        EAS_SetSoundLibrary(eas, NULL, EAS_GetSoundLibrary(eas, EAS_GetDefaultSoundLibrary(EAS_SNDLIB_FM)));
    EAS_SetVolume(eas, NULL, synth_fm ? 84 : 90);
    if (EAS_OpenMIDIStream(eas, &stream, NULL) != EAS_SUCCESS) {
        gamba_log("SoniVox gave no MIDI stream\n");
        EAS_Shutdown(eas);
        eas = NULL;
        return;
    }
    block_size = (size_t)EAS_Config()->mixBufferSize;
    block_left = 0;
}

static void synth_close(void)
{
    if (eas) {
        EAS_CloseMIDIStream(eas, stream);
        EAS_Shutdown(eas);
    }
    eas = NULL;
    sounding = false;
}

/* silent, and the programs and controllers as at the start */
static void synth_stop(void)
{
    if (!sounding)
        return;
    synth_close();
    synth_init();
}

static void dispatch(const event_t *e)
{
    if (!eas || e->status < 0x80 || e->status >= 0xf0)
        return;
    EAS_U8 bytes[3] = { e->status, e->a, e->b };
    EAS_WriteMIDIStream(eas, stream, bytes, (e->status >> 4) == 0xc || (e->status >> 4) == 0xd ? 2 : 3);
}

/* to a ms of the song, with the programs, controllers and bends before it */
static void seek(int player, uint32_t ms)
{
    synth_stop();
    players[player].cursor = (uint64_t)ms * DX_RATE / 1000;
    players[player].next = 0;
    while (players[player].next < players[player].count && players[player].events[players[player].next].at < players[player].cursor) {
        const event_t *e = &players[player].events[players[player].next++];
        if ((e->status >> 4) >= 0xb)
            dispatch(e);
    }
}

/* the song of the active player into mix, 2 values a frame */
void media_mix(int32_t *mix, size_t frames)
{
    if (!eas || active < 0 || !players[active].playing) {
        synth_stop();
        return;
    }
    int player = active;
    while (frames) {
        size_t n = frames;
        while (players[player].next < players[player].count && players[player].events[players[player].next].at <= players[player].cursor)
            dispatch(&players[player].events[players[player].next++]);
        if (players[player].next < players[player].count) {
            uint64_t until = players[player].events[players[player].next].at - players[player].cursor;
            if (until < n)
                n = until;
        }
        if (!block_left) {
            EAS_I32 got = 0;
            if (EAS_Render(eas, block, (EAS_I32)block_size, &got) != EAS_SUCCESS || got != (EAS_I32)block_size)
                return;
            block_left = block_size;
        }
        if (block_left < n)
            n = block_left;
        const EAS_PCM *from = block + 2 * (block_size - block_left);
        for (size_t i = 0; i < 2 * n; i++)
            mix[i] += from[i];
        block_left -= n;
        mix += 2 * n;
        frames -= n;
        players[player].cursor += n;
        sounding = true;
    }
}

bool media_open(int player, const char *name)
{
    if (player < 0 || player >= DX_PLAYERS)
        return false;
    free(players[player].events);
    memset(&players[player], 0, sizeof players[player]);
    size_t size;
    uint8_t *data = vfs_load(name, &size);
    if (!data) {
        gamba_log("cannot open the music %s\n", name);
        return false;
    }
    players[player].open = midi_events(data, size, &players[player].events, &players[player].count, &players[player].length);
    free(data);
    return players[player].open;
}

/* from the end, Play starts again */
void media_play(int player)
{
    if (player < 0 || player >= DX_PLAYERS || !players[player].open)
        return;
    synth_init();
    if (players[player].position >= players[player].length)
        players[player].position = 0;
    seek(player, players[player].position);
    active = player;
    players[player].playing = true;
}

void media_stop(int player)
{
    if (player >= 0 && player < DX_PLAYERS)
        players[player].playing = false;
}

void media_rewind(int player)
{
    if (player >= 0 && player < DX_PLAYERS) {
        players[player].position = 0;
        players[player].playing = false;
        if (player == active)
            seek(player, 0);
    }
}

uint32_t media_length(int player)
{
    return player >= 0 && player < DX_PLAYERS ? players[player].length : 0;
}

uint32_t media_position(int player)
{
    return player >= 0 && player < DX_PLAYERS ? players[player].position : 0;
}

void media_advance(uint32_t ms)
{
    for (int i = 0; i < DX_PLAYERS; i++)
        if (players[i].playing) {
            players[i].position += ms;
            if (players[i].position >= players[i].length) {
                players[i].position = players[i].length;
                players[i].playing = false;
            }
        }
}

void media_close(void)
{
    for (int i = 0; i < DX_PLAYERS; i++)
        free(players[i].events);
    memset(players, 0, sizeof players);
    synth_close();
    active = -1;
}

/* the wavetable or the FM sounds, the song going on from where it is */
void media_synth(bool fm)
{
    if (fm == synth_fm)
        return;
    synth_fm = fm;
    if (!eas)
        return;
    synth_close();
    synth_init();
    if (active >= 0 && players[active].playing)
        seek(active, players[active].position);
}

/* where each player is: the MIDI is the file's, opened again by the game, and sounds again from where it was */
void media_state(state_t *s)
{
    for (int i = 0; i < DX_PLAYERS; i++) {
        STATE(s, players[i].position);
        STATE(s, players[i].playing);
        if (!s->saving && players[i].open && players[i].playing) {
            synth_init();
            seek(i, players[i].position);
            active = i;
        }
    }
}
