#include "gamba/game.h"

uint32_t gamba_states(uint16_t held)
{
    static const unsigned ids[12] = {
        RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN, RETRO_DEVICE_ID_JOYPAD_LEFT,
        RETRO_DEVICE_ID_JOYPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_B, RETRO_DEVICE_ID_JOYPAD_A, RETRO_DEVICE_ID_JOYPAD_X,
        RETRO_DEVICE_ID_JOYPAD_Y, RETRO_DEVICE_ID_JOYPAD_L, RETRO_DEVICE_ID_JOYPAD_R, RETRO_DEVICE_ID_JOYPAD_L2,
        RETRO_DEVICE_ID_JOYPAD_START,
    };
    uint32_t s = 0;
    for (unsigned i = 0; i < 12; i++)
        s |= (uint32_t)(held >> ids[i] & 1) << i;
    return s;
}

int gamba_keys(const gamba_key_t *table, const uint16_t pressed[GAMBA_PADS], uint16_t keys[GAMBA_KEYS])
{
    int count = 0;
    for (const gamba_key_t *k = table; k->key; k++)
        for (int p = 0; p < GAMBA_PADS; p++)
            if ((k->player == GAMBA_ANY || k->player == p) && pressed[p] >> k->button & 1)
                keys[count++] = k->key;
    return count;
}
