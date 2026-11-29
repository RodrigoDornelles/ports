#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A game's state, written or read by the same code: each component says its
 * fields once, in order, with state_bytes, which copies them out when saving
 * and back in when loading (a read past the end, or a size that is not the
 * one saved, makes ok false and everything after it nothing). Whoever sizes
 * its data by what it holds (a list of pictures) says the size first. */
typedef struct {
    uint8_t *p;
    size_t n, cap;
    bool saving, ok;
} state_t;

void state_bytes(state_t *s, void *data, size_t n);
bool state_saving(const state_t *s);

#define STATE(s, v) state_bytes((s), &(v), sizeof(v))

/* the machine, the VCL and the form, the mixer and the players of MIDI: what
 * each of the platform's files keeps between frames */
void x86_state(state_t *s);
void vcl_state(state_t *s);
void form_state(state_t *s);
void sound_state(state_t *s);
void media_state(state_t *s);

/* a block of bytes shorter, and back (LZ77 over 64 KB): the packed size, in
 * a dst of 2 n + 64 at most, or 0 if the memory ran out; false if what
 * is unpacked is not the size said */
size_t state_pack(const uint8_t *src, size_t n, uint8_t *dst);
bool state_unpack(const uint8_t *src, size_t n, uint8_t *dst, size_t size);
