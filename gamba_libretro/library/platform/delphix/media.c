#include <stdlib.h>
#include <string.h>

#include "gamba/delphix.h"
#include "gamba/state.h"

/* TMediaPlayer on a MIDI file through MCI: Open, Play, Stop, Rewind (a
 * seek to the start), Length and Position in ms. Played as the game's
 * frames go, not the wall clock; not heard yet */
static struct {
    uint8_t *data;
    size_t size;
    uint32_t length, position;
    bool playing;
} players[DX_PLAYERS];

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
    uint32_t tick, tempo;
} tempo_t;

/* the ms of the last event, through the tempo changes of every track */
static uint32_t midi_length(const uint8_t *d, size_t size)
{
    if (size < 14 || memcmp(d, "MThd", 4))
        return 0;
    uint32_t tracks = be(d + 10, 2), division = be(d + 12, 2);
    tempo_t tempos[256];
    int ntempos = 0;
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
            if (status == 0xff) {
                uint8_t type = q < te ? *q++ : 0;
                uint32_t n = varlen(&q, te);
                if (type == 0x51 && n == 3 && q + 3 <= te && ntempos < 256)
                    tempos[ntempos++] = (tempo_t){ tick, be(q, 3) };
                q += n;
            } else if (status == 0xf0 || status == 0xf7) {
                q += varlen(&q, te);
            } else {
                q += (status & 0xf0) == 0xc0 || (status & 0xf0) == 0xd0 ? 1 : 2;
            }
        }
        if (tick > last)
            last = tick;
    }
    if (division & 0x8000) {
        uint32_t per_second = (256 - (division >> 8)) * (division & 0xff);
        return per_second ? (uint32_t)((uint64_t)last * 1000 / per_second) : 0;
    }
    if (!division)
        return 0;
    for (int i = 1; i < ntempos; i++)
        for (int j = i; j > 0 && tempos[j].tick < tempos[j - 1].tick; j--) {
            tempo_t s = tempos[j];
            tempos[j] = tempos[j - 1];
            tempos[j - 1] = s;
        }
    double us = 0;
    uint32_t at = 0, tempo = 500000;
    for (int i = 0; i < ntempos && tempos[i].tick < last; i++) {
        us += (double)(tempos[i].tick - at) * tempo / division;
        at = tempos[i].tick;
        tempo = tempos[i].tempo;
    }
    us += (double)(last - at) * tempo / division;
    return (uint32_t)(us / 1000);
}

bool media_open(int player, const char *name)
{
    if (player < 0 || player >= DX_PLAYERS)
        return false;
    free(players[player].data);
    memset(&players[player], 0, sizeof players[player]);
    players[player].data = vfs_load(name, &players[player].size);
    if (!players[player].data) {
        gamba_log("cannot open the music %s\n", name);
        return false;
    }
    players[player].length = midi_length(players[player].data, players[player].size);
    return true;
}

/* from the end, Play starts again */
void media_play(int player)
{
    if (player < 0 || player >= DX_PLAYERS || !players[player].data)
        return;
    if (players[player].position >= players[player].length)
        players[player].position = 0;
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
        free(players[i].data);
    memset(players, 0, sizeof players);
}

/* where each player is: the MIDI is the file's, opened again by the game */
void media_state(state_t *s)
{
    for (int i = 0; i < DX_PLAYERS; i++) {
        STATE(s, players[i].position);
        STATE(s, players[i].playing);
    }
}
