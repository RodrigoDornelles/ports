#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "dopo/netplay.h"
#include "gamba/delphix.h"
#include "gamba/multiplayer.h"

/* The rooms of the frontend that has them (dopo/netplay.h): the lobby's list,
 * hosting, joining and leaving, and what the menu draws with, which the rules
 * and the screens (lobby.nim) use. RetroArch has none of these calls: the
 * core's menu is then never up, and its own Netplay menu does what this one does. */

bool lobby_available(void)
{
    return gamba_environment(DOPO_ENVIRONMENT_NETPLAY_GET_LOBBY, NULL);
}

/* the state of the list (enum dopo_netplay_lobby_state), asking for it again if refresh; its json while it is ready */
int lobby_list(bool refresh, const char **json, size_t *size)
{
    struct dopo_netplay_lobby lobby = { .refresh = refresh };
    if (!gamba_environment(DOPO_ENVIRONMENT_NETPLAY_GET_LOBBY, &lobby))
        return DOPO_NETPLAY_LOBBY_FAILED;
    *json = lobby.json;
    *size = lobby.size;
    return lobby.state;
}

void lobby_host(const char *game, bool listed, const char *relay, unsigned players)
{
    struct dopo_netplay_room room = { .game_name = game, .listed = listed, .relay = relay, .max_players = players };
    gamba_environment(DOPO_ENVIRONMENT_NETPLAY_POST_LOBBY, &room);
}

void lobby_join(const char *host, uint16_t port, const char *session)
{
    struct dopo_netplay_join join = { .host = host, .port = port, .mitm_session = session };
    gamba_environment(DOPO_ENVIRONMENT_NETPLAY_CONNECT, &join);
}

void lobby_leave(void)
{
    gamba_environment(DOPO_ENVIRONMENT_NETPLAY_DISCONNECT, NULL);
}

/* the browser reaches its players over WebRTC, never through a relay */
bool lobby_browser(void)
{
#ifdef __EMSCRIPTEN__
    return true;
#else
    return false;
#endif
}

/* What the menus (lobby.nim) draw with: the game's canvas (dx_screen), Comic
 * Sans with the shadow a pixel down and right (texto of the game), frames and
 * the arrows. The screens are laid out for 400x300 and drawn at the canvas's
 * size, so the same menu is every game's (an OpenGL game puts the canvas over
 * its frame). */

static int scaled(int v)
{
    return (v * dx_screen()->w + 200) / 400;
}

/* a black screen with the game's name in blue */
void lobby_begin(void)
{
    surface_t *s = dx_screen();
    canvas_fill_rect(s, 0, 0, s->w, s->h, 0);
    char title[48];
    snprintf(title, sizeof title, "%s", gamba_net_game_name());
    for (char *c = title; *c; c++)
        *c = (char)toupper((unsigned char)*c);
    lobby_text(200, 10, 10, 100 | 100 << 8 | 255 << 16, title, 1);
}

/* the text at x, which it starts (0), is centered on (1) or ends at (2); the colors are the game's TColor (r | g << 8 | b << 16) */
void lobby_text(int x, int y, int size, uint32_t color, const char *text, int align)
{
    surface_t *s = dx_screen();
    int px = (size * s->w + 200) / 400;
    int width = canvas_text_width(px, text);
    int at = scaled(x) - (align == 1 ? (width + 1) / 2 : align == 2 ? width : 0);
    canvas_text_out(s, at + 1, scaled(y) + 1, 0, px, text);
    canvas_text_out(s, at, scaled(y), color, px, text);
}

/* in the 400 wide layout's pixels */
int lobby_text_width(int size, const char *text)
{
    return canvas_text_width((size * dx_screen()->w + 200) / 400, text) * 400 / dx_screen()->w;
}

void lobby_box(int l, int t, int r, int b, uint32_t color, bool fill)
{
    if (fill)
        canvas_fill_rect(dx_screen(), scaled(l), scaled(t), scaled(r), scaled(b), color);
    else
        canvas_frame_rect(dx_screen(), scaled(l), scaled(t), scaled(r), scaled(b), color);
}

/* the sound of a button that cannot be pressed: a low buzz of 150 ms, mixed into the frames of the menu */
static int buzz;

void lobby_denied(void)
{
    buzz = DX_RATE * 15 / 100;
}

/* frames of stereo: the menu's sounds, silence if none */
void lobby_mix(int16_t *out, size_t frames)
{
    memset(out, 0, frames * 2 * sizeof *out);
    for (size_t i = 0; i < frames && buzz > 0; i++, buzz--)
        out[2 * i] = out[2 * i + 1] = (int16_t)((buzz * 280 / DX_RATE & 1 ? 1 : -1) * (buzz * 5000 / (DX_RATE * 15 / 100)));
}

/* the up and down arrows, 31 wide: two triangles of 13 */
void lobby_arrows(int x, int y)
{
    for (int row = 0; row < 7; row++) {
        lobby_box(x + 6 - row, y + row, x + 7 + row, y + row + 1, 0xA0A0A0, true);
        lobby_box(x + 22 - row, y + 6 - row, x + 23 + row, y + 7 - row, 0xA0A0A0, true);
    }
}
