cmake_minimum_required(VERSION 3.14)

option(PORTS_WASM "build for the browser: emscripten, the cores linked into RetroArch's web player" OFF)

if(PORTS_WASM)
    include(dopo/cmake/emsdk.cmake)
elseif(DEFINED TARGET)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_SOURCE_DIR}/zig-toolchain.cmake" CACHE STRING "zig cross compiler")
endif()

project(ports C)

include(FetchContent)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "build type" FORCE)
endif()

set(CMAKE_C_FLAGS_RELEASE "-O3 -DNDEBUG")

option(PORTS_USE_SDL_LIBRETRO "build sdl_libretro core (libretro backend + sdl2/jack frontends)" ON)
option(PORTS_USE_PRBOOMTV_LIBRETRO "build prboomtv_libretro core (prboom patched for tv)" ON)
option(PORTS_USE_GAMBA_LIBRETRO "build gamba_libretro core (CyberGamba: Street Chaves, Madruga World, Chaves Arena, Madruga Goes Home, Fainou Faiti, Highway Crossing Madruga, Madruga from Mars, Codename Madruga)" ON)
option(PORTS_USE_T6CLUB_LIBRETRO "build the T6 Club core from its repository (wasm only)" ${PORTS_WASM})
option(PORTS_USE_RETROARCH "build RetroArch's web player with the cores (wasm only)" ${PORTS_WASM})
option(DOPO_USE_BALATRO_WEB_PATCH "build the Balatro patcher page" OFF)
option(PORTS_USE_VIVENSIS "build the Kit VX Gamer pages (NES games played by em-fceux, wasm only)" ${PORTS_WASM})

include(dopo/cmake/dopo.cmake)

# the web build's pages and everything they load, one folder per core
set(PORTS_DIST "${CMAKE_BINARY_DIR}/dist")

if (EMSCRIPTEN)
    include(dopo/cmake/www.cmake)
    set(dopo_home_balatro "")
    if (DOPO_USE_BALATRO_WEB_PATCH)
        set(dopo_home_balatro "balatro=1")
    endif()
    set(dopo_home_cybergamba "")
    if (PORTS_USE_GAMBA_LIBRETRO)
        set(dopo_home_cybergamba "cybergamba=1")
    endif()
    set(dopo_home_vivensis "")
    if (PORTS_USE_VIVENSIS)
        set(dopo_home_vivensis "vivensis=1")
    endif()
    set(dopo_home_t6club "")
    if (PORTS_USE_T6CLUB_LIBRETRO)
        set(dopo_home_t6club "t6club=1")
    endif()
    dopo_www_page("${PORTS_DIST}/index.html" "${DOPO_DIR}/www/index.html"
        "title=Dornelles Ports"
        "description=Classic games ported to the browser and to TV boxes, alone or with friends."
        "title_before=Dornelles " "title_accent=Ports" ${dopo_home_balatro} ${dopo_home_cybergamba} ${dopo_home_vivensis} ${dopo_home_t6club}
        "image=https://raw.githubusercontent.com/RodrigoDornelles/ports/refs/heads/main/dopo/assets/android-chrome-512x512.png"
        "card=summary")
    add_custom_target(dopo_www ALL DEPENDS "${PORTS_DIST}/index.html")
endif()

if (DOPO_USE_BALATRO_WEB_PATCH)
    include(dopo/cmake/balatro.cmake)
endif()

if (EMSCRIPTEN AND PORTS_USE_VIVENSIS)
    include(dopo/games/vivensis/vivensis.cmake)
endif()

if (PORTS_USE_SDL_LIBRETRO)
    include(dopo_libretro/cmake/dopo_libretro.cmake)
endif()

if (PORTS_USE_PRBOOMTV_LIBRETRO)
    include(prboomtv_libretro/cmake/prboomtv.cmake)
endif()

if (PORTS_USE_GAMBA_LIBRETRO)
    include(gamba_libretro/cmake/gamba.cmake)
endif()

if (PORTS_USE_T6CLUB_LIBRETRO)
    if (NOT EMSCRIPTEN)
        message(FATAL_ERROR "PORTS_USE_T6CLUB_LIBRETRO builds the web core: use the wasm preset")
    endif()
    include(dopo/games/t6club/t6club.cmake)
endif()

if (PORTS_USE_RETROARCH)
    if (NOT EMSCRIPTEN)
        message(FATAL_ERROR "PORTS_USE_RETROARCH builds the web player: use the wasm preset")
    endif()
    include(dopo/cmake/retroarch.cmake)
endif()
