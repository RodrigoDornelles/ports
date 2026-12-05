#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "libretro.h"

/* Multiplayer: machines running one game from the same state and the same
 * pads, which the core sends each other over the frontend's netpacket
 * interface (library/multiplayer/). The rules, in Nim (session.nim): who is
 * the host, the handshake, the state the host gives, the pads of each frame,
 * the hash that says the two still agree. The frontend only carries packets:
 * it stops keeping the pads together itself while the interface is set. */

#define GAMBA_PROTOCOL "gamba-3"
#define GAMBA_VERSION "0.3"
#define GAMBA_CORE "CyberGamba"

/* what a frame is, by mp_step: the game's as ever, a frame with the pads the
 * session gave, or none (the status says why) */
enum { MP_LOCAL, MP_RUN, MP_WAIT };

/* the frontend's side (library/multiplayer/netpacket.c) */
const struct retro_netpacket_callback *multiplayer_interface(void);
void mp_send(uint16_t to, const void *buf, size_t len);
void mp_poll_receive(void);
uint32_t mp_now_ms(void);

/* the frontend's calls for rooms (library/multiplayer/lobby.c), which only a
 * frontend of ours answers (dopo/netplay.h): the lobby's list, hosting a
 * room, joining one, leaving */
bool lobby_available(void);
int lobby_list(bool refresh, const char **json, size_t *size);
void lobby_host(const char *game, bool listed, const char *relay, unsigned players);
void lobby_join(const char *host, uint16_t port, const char *session);
void lobby_leave(void);
bool lobby_browser(void);
void lobby_begin(void);
void lobby_text(int x, int y, int size, uint32_t color, const char *text, int align);
int lobby_text_width(int size, const char *text);
void lobby_box(int l, int t, int r, int b, uint32_t color, bool fill);
void lobby_arrows(int x, int y);
void lobby_denied(void);
void lobby_mix(int16_t *out, size_t frames);
const char *gamba_net_game_name(void);
int gamba_net_players(void);
/* how many play the game of that name (0 if the core has none so called) */
int gamba_net_players_of(const char *name);
const char *gamba_net_version(void);
bool gamba_environment(unsigned cmd, void *data);

/* the lobby's menus, in Nim (lobby.nim): whether the game is not to run this frame */
void lobby_boot(void);
bool lobby_frame(uint16_t pad);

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
bool gamba_net_load(const uint8_t *data, size_t size, int level, int credits);
uint32_t gamba_net_hash(void);
void gamba_net_prepare(int level, int credits, unsigned players, const uint8_t *picks, unsigned place);
int gamba_net_picks(void);
const char *gamba_net_pick_label(int i);
int gamba_net_places(void);
const char *gamba_net_place_label(int i);
void gamba_net_end(void);
bool gamba_net_over(void);
void gamba_net_log(const char *text);
int gamba_net_game(void);
int gamba_net_level(void);
int gamba_net_credits(void);
const char *gamba_net_username(void);
