#include <stdint.h>

/* libretro-common's CRC-32 asks the frontend what the CPU has; the core
 * answers nothing, so it takes the portable path (the browser's RetroArch has its own) */
#ifndef __EMSCRIPTEN__
uint64_t cpu_features_get(void) { return 0; }
#endif
