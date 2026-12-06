#include <stdlib.h>
#include <string.h>

#include <formats/rmp3.h>
#include <formats/rvorbis.h>

#include "gamba/platform.h"

static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return u16(p) | (uint32_t)u16(p + 2) << 16; }

bool wave_parse(const uint8_t *data, size_t size, wave_t *out)
{
    if (size < 12 || memcmp(data, "RIFF", 4) || memcmp(data + 8, "WAVE", 4))
        return false;
    memset(out, 0, sizeof *out);
    const uint8_t *p = data + 12, *end = data + size;
    while (end - p >= 8) {
        uint32_t len = u32(p + 4);
        const uint8_t *body = p + 8;
        if (len > (size_t)(end - body))
            len = (uint32_t)(end - body);
        if (!memcmp(p, "fmt ", 4) && len >= 16) {
            if (u16(body) != 1)
                return false;
            out->channels = (uint8_t)u16(body + 2);
            out->rate = u32(body + 4);
            out->bits = (uint8_t)u16(body + 14);
        } else if (!memcmp(p, "data", 4)) {
            out->pcm = body;
            out->frames = len;
        }
        p = body + len + (len & 1);
    }
    if (!out->pcm || !out->rate || !out->channels || (out->bits != 8 && out->bits != 16))
        return false;
    out->frames /= out->channels * (out->bits / 8u);
    return true;
}

/* a WAV as it is, or an Ogg Vorbis or MP3 (libretro-common's rvorbis and rmp3)
 * as 16-bit PCM in a buffer of its own, which the caller frees (owned); mono
 * or stereo, which is what the mixer takes */
bool wave_decode(const uint8_t *data, size_t size, wave_t *out, uint8_t **owned)
{
    *owned = NULL;
    if (wave_parse(data, size, out))
        return true;
    int16_t chunk[2 * 4096];
    unsigned channels, rate;
    rvorbis *vorbis = NULL;
    rmp3 *mp3 = NULL;
    if (size > 4 && !memcmp(data, "OggS", 4)) {
        int error;
        vorbis = rvorbis_open_memory(data, (int)size, &error, NULL);
        if (!vorbis)
            return false;
        rvorbis_info info = rvorbis_get_info(vorbis);
        channels = (unsigned)info.channels;
        rate = info.sample_rate;
    } else {
        mp3 = malloc(sizeof *mp3);
        if (!mp3 || !rmp3_init_memory(mp3, data, size)) {
            free(mp3);
            return false;
        }
        channels = mp3->channels;
        rate = mp3->sampleRate;
    }
    int16_t *pcm = NULL;
    size_t frames = 0, room = 0;
    bool ok = channels >= 1 && channels <= 2 && rate;
    while (ok) {
        size_t n = vorbis ? (size_t)rvorbis_get_samples_s16_interleaved(vorbis, (int)channels, chunk, (int)(4096 * channels))
                          : (size_t)rmp3_read_s16(mp3, 4096, chunk);
        if (!n)
            break;
        if (frames + n > room) {
            room = (frames + n) * 2;
            int16_t *grown = realloc(pcm, room * channels * sizeof *pcm);
            if (!grown) {
                ok = false;
                break;
            }
            pcm = grown;
        }
        memcpy(pcm + frames * channels, chunk, n * channels * sizeof *pcm);
        frames += n;
    }
    if (vorbis)
        rvorbis_close(vorbis);
    else {
        rmp3_uninit(mp3);
        free(mp3);
    }
    if (!ok || !frames) {
        free(pcm);
        return false;
    }
    *out = (wave_t){ .pcm = (const uint8_t *)pcm, .frames = (uint32_t)frames, .rate = rate, .channels = (uint8_t)channels, .bits = 16 };
    *owned = (uint8_t *)pcm;
    return true;
}
