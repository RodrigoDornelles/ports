#include <stdio.h>
#include <string.h>

#include "dopo/netplay.h"
#include "gamba/delphix.h"
#include "gamba/multiplayer.h"

/* The rooms of the frontend that has them (dopo/netplay.h): the lobby's list,
 * hosting, joining and leaving, and the menu's drawing, which the rules (lobby.nim)
 * hand over as text. RetroArch has none of these calls: the core's menu is
 * then never up, and its own Netplay menu does what this one does. */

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

/* a menu over the whole screen: the title, the lines of body (separated by
 * newlines) with the selected one marked, the footer of keys at the bottom */
void lobby_draw(const char *title, const char *body, int selected, const char *footer)
{
    surface_t *s = dx_screen();
    canvas_fill_rect(s, 0, 0, s->w, s->h, 0x201008);
    canvas_text_out(s, (s->w - canvas_text_width(13, title)) / 2, 14, 0xFFFFFF, 13, title);
    int y = 56, n = 0;
    for (const char *line = body; *line; n++) {
        const char *end = strchr(line, '\n');
        size_t len = end ? (size_t)(end - line) : strlen(line);
        char text[160];
        snprintf(text, sizeof text, "%.*s", (int)len, line);
        if (n == selected) {
            canvas_fill_rect(s, 12, y - 2, s->w - 12, y + 16, 0x802020);
            canvas_text_out(s, 20, y, 0xFFFFFF, 10, text);
        } else {
            canvas_text_out(s, 20, y, 0xC0C0C0, 10, text);
        }
        y += 20;
        if (!end)
            break;
        line = end + 1;
    }
    canvas_text_out(s, (s->w - canvas_text_width(8, footer)) / 2, s->h - 20, 0xFFB0B0, 8, footer);
}
