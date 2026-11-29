#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "libretro.h"

/* Multiplayer: two machines running one game from the same state and the same
 * pads, which the core sends each other over the frontend's netpacket
 * interface (library/multiplayer/). The rules, in Nim (session.nim): who is
 * the host, the handshake, the state the host gives, the pads of each frame,
 * the hash that says the two still agree. The frontend only carries packets:
 * it stops keeping the pads together itself while the interface is set. */

#define GAMBA_PROTOCOL "gamba-1"

/* what a frame is, by mp_step: the game's as ever, a frame with the pads the
 * session gave, or none (the status says why) */
enum { MP_LOCAL, MP_RUN, MP_WAIT };

/* the frontend's side (library/multiplayer/netpacket.c) */
const struct retro_netpacket_callback *multiplayer_interface(void);
void mp_send(uint16_t to, const void *buf, size_t len);
void mp_poll_receive(void);
uint32_t mp_now_ms(void);

/* the session's, in Nim */
void mp_on_start(uint16_t client_id);
void mp_on_receive(const void *buf, size_t len, uint16_t client_id);
void mp_on_stop(void);
bool mp_on_connected(uint16_t client_id);
void mp_on_disconnected(uint16_t client_id);
bool mp_active(void);
int mp_step(uint16_t local, uint16_t held[], uint16_t pressed[]);
void mp_after(void);
const char *mp_status(void);
const char *mp_name(int slot);
uint32_t mp_frame(void);
uint32_t gamba_mp_frame(void);
const char *gamba_mp_status(void);

/* the core's, for the session (platform/core/libretro.c) */
uint8_t *gamba_net_state(size_t *size);
bool gamba_net_load(const uint8_t *data, size_t size, int level, int arcade);
uint32_t gamba_net_hash(void);
void gamba_net_prepare(int level, int arcade);
void gamba_net_end(void);
void gamba_net_log(const char *text);
int gamba_net_game(void);
int gamba_net_level(void);
int gamba_net_arcade(void);
const char *gamba_net_username(void);
