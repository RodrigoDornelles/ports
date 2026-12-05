#include <time.h>

#include "gamba/multiplayer.h"

/* The frontend's netpacket interface (RETRO_ENVIRONMENT_SET_NETPACKET_INTERFACE):
 * it connects the players and carries what the core sends; the session (Nim)
 * is told who the frontend says we are and what arrives. Client id 0 is the
 * host, which no one has joined yet; the others are clients of it. */

static retro_netpacket_send_t send_fn;
static retro_netpacket_poll_receive_t poll_fn;

void mp_send(uint16_t to, const void *buf, size_t len)
{
    if (send_fn)
        send_fn(RETRO_NETPACKET_RELIABLE | RETRO_NETPACKET_FLUSH_HINT, buf, len, to);
}

void mp_poll_receive(void)
{
    if (poll_fn)
        poll_fn();
}

uint32_t mp_now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)((uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u);
}

static void RETRO_CALLCONV start(uint16_t client_id, retro_netpacket_send_t send, retro_netpacket_poll_receive_t poll)
{
    send_fn = send;
    poll_fn = poll;
    mp_on_start(client_id);
}

static void RETRO_CALLCONV receive(const void *buf, size_t len, uint16_t client_id)
{
    mp_on_receive(buf, len, client_id);
}

static void RETRO_CALLCONV stop(void)
{
    mp_on_stop();
    send_fn = NULL;
    poll_fn = NULL;
}

static bool RETRO_CALLCONV connected(uint16_t client_id)
{
    return mp_on_connected(client_id);
}

static void RETRO_CALLCONV disconnected(uint16_t client_id)
{
    mp_on_disconnected(client_id);
}

/* protocol_version: the frontend compares it between the players in place of the core's version */
static const struct retro_netpacket_callback callback = {
    start, receive, stop, NULL, connected, disconnected, GAMBA_PROTOCOL,
};

const struct retro_netpacket_callback *multiplayer_interface(void)
{
    return &callback;
}

/* where a session is, for whoever drives the core from outside (the tests of two cores in one process) */
uint32_t gamba_mp_frame(void)
{
    return mp_frame();
}

const char *gamba_mp_status(void)
{
    return mp_status();
}
