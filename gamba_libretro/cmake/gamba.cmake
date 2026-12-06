get_filename_component(GAMBA_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

set(GAMBA_STB_VERSION "2c980bb59875b0d32144a71867fbdebb2f77cd20")
set(GAMBA_STB_DOWNLOAD "https://raw.githubusercontent.com/nothings/stb/${GAMBA_STB_VERSION}")
set(GAMBA_STB_DIR "${CMAKE_SOURCE_DIR}/vendor/stb")

set(GAMBA_LIBRETRO_DOWNLOAD "https://raw.githubusercontent.com/libretro/RetroArch/ee3eae34c425a1645b923395854dda7f2543df31/libretro-common/include/libretro.h")
set(GAMBA_LIBRETRO_DIR "${CMAKE_SOURCE_DIR}/vendor/retroarch")

# Comic Relief (OFL): metric-compatible with the Comic Sans MS the game
# took from Windows, so text measured for centering lands where it did
set(COMICRELIEF_VERSION "993d03b988291b8609cd3fc24e10b6a982c79de9")
set(COMICRELIEF_DOWNLOAD "https://raw.githubusercontent.com/google/fonts/${COMICRELIEF_VERSION}/ofl/comicrelief")
set(COMICRELIEF_DIR "${CMAKE_SOURCE_DIR}/vendor/comicrelief")

# dmc_unrar (GPL-2.0-or-later, see its COPYING): the game as the .rar it was
# shared in, RAR 1.5 to 5, one C file
set(GAMBA_UNRAR_VERSION "ab8bbddfb84f4b5853c8184be84a8c2565f4a4bb")
set(GAMBA_UNRAR_DOWNLOAD "https://raw.githubusercontent.com/DrMcCoy/dmc_unrar/${GAMBA_UNRAR_VERSION}")
set(GAMBA_UNRAR_DIR "${CMAKE_SOURCE_DIR}/vendor/dmc_unrar")

function(gamba_download url file)
    if (NOT EXISTS "${file}")
        file(DOWNLOAD "${url}" "${file}" STATUS status)
        list(GET status 0 code)
        if (code)
            file(REMOVE "${file}")
            message(FATAL_ERROR "gamba: failed to download ${url}: ${status}")
        endif()
    endif()
endfunction()

foreach(file stb_image.h stb_truetype.h)
    gamba_download("${GAMBA_STB_DOWNLOAD}/${file}" "${GAMBA_STB_DIR}/${file}")
endforeach()
gamba_download("${GAMBA_LIBRETRO_DOWNLOAD}" "${GAMBA_LIBRETRO_DIR}/libretro.h")
foreach(file dmc_unrar.c COPYING)
    gamba_download("${GAMBA_UNRAR_DOWNLOAD}/${file}" "${GAMBA_UNRAR_DIR}/${file}")
endforeach()
foreach(file ComicRelief-Regular.ttf OFL.txt)
    gamba_download("${COMICRELIEF_DOWNLOAD}/${file}" "${COMICRELIEF_DIR}/${file}")
endforeach()

# the font, embedded as ComicRelief_Regular[] into gamba/font.h of the
# build tree; the header is only rewritten on change
dopo_host_tool(dopo_xxd "${DOPO_DIR}/scripts/xxd.cpp")
set(GAMBA_INCLUDE_GENERATED "${CMAKE_BINARY_DIR}/gamba/include")
file(MAKE_DIRECTORY "${GAMBA_INCLUDE_GENERATED}/gamba")
execute_process(
    COMMAND "${dopo_xxd_TOOL}" "${COMICRELIEF_DIR}/ComicRelief-Regular.ttf"
    OUTPUT_FILE "${CMAKE_BINARY_DIR}/gamba/font.h"
    RESULT_VARIABLE gamba_xxd_result
    ERROR_VARIABLE gamba_xxd_error)
if (gamba_xxd_result)
    message(FATAL_ERROR "gamba: failed to embed the font\n${gamba_xxd_error}")
endif()
file(COPY_FILE "${CMAKE_BINARY_DIR}/gamba/font.h"
    "${GAMBA_INCLUDE_GENERATED}/gamba/font.h" ONLY_IF_DIFFERENT)

# a game's shaders (game/<game>/shaders/*.glsl), embedded as strings named
# after their files into gamba/<game>_shaders.h
foreach(game chavesarena)
    file(GLOB shaders CONFIGURE_DEPENDS "${GAMBA_DIR}/library/game/${game}/shaders/*.glsl")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${shaders})
    execute_process(
        COMMAND "${dopo_xxd_TOOL}" ${shaders}
        OUTPUT_FILE "${CMAKE_BINARY_DIR}/gamba/${game}_shaders.h"
        RESULT_VARIABLE result
        ERROR_VARIABLE output)
    if (result)
        message(FATAL_ERROR "gamba: failed to embed the shaders of ${game}\n${output}")
    endif()
    file(COPY_FILE "${CMAKE_BINARY_DIR}/gamba/${game}_shaders.h"
        "${GAMBA_INCLUDE_GENERATED}/gamba/${game}_shaders.h" ONLY_IF_DIFFERENT)
endforeach()

# the x86 each game dumped into game/<game>/assembly/dump.tar.xz
# (scripts/dump.nim), unpacked and turned into C the games call
# (scripts/lift.nim) with the routines' addresses its assembly/symbols names:
# <module>*.c and their declarations for Nim, <module>.nim; an archive, the
# symbols or the lifter changing reconfigures
dopo_nim_tool(gamba_lift "${GAMBA_DIR}/scripts/lift.nim")
set(GAMBA_LIFTED "${CMAKE_BINARY_DIR}/gamba/lifted")
set(gamba_lifted "")
file(MAKE_DIRECTORY "${GAMBA_LIFTED}")
foreach(game streetchaves=x86sc madrugaworld=x86mw chavesarena=x86ca madrugahome=x86mh fainoufaiti=x86ff highwaymadruga=x86hw madrugamars=x86mm codenamemadruga=x86cm)
    string(REPLACE "=" ";" game "${game}")
    list(GET game 0 name)
    list(GET game 1 module)
    set(assembly "${GAMBA_DIR}/library/game/${name}/assembly/dump.tar.xz")
    set(unpacked "${CMAKE_BINARY_DIR}/gamba/assembly/${name}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${assembly}" "${GAMBA_DIR}/library/game/${name}/assembly/symbols")
    file(REMOVE_RECURSE "${unpacked}")
    file(MAKE_DIRECTORY "${unpacked}")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E tar xf "${assembly}"
        WORKING_DIRECTORY "${unpacked}"
        RESULT_VARIABLE result)
    if (result)
        message(FATAL_ERROR "gamba: failed to unpack ${assembly}")
    endif()
    file(GLOB dumps "${unpacked}/*.s")
    execute_process(
        COMMAND "${gamba_lift_TOOL}" ${module} "${GAMBA_LIFTED}"
            "${GAMBA_DIR}/library/game/${name}/assembly/symbols" ${dumps}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE output)
    if (result)
        message(FATAL_ERROR "gamba: failed to lift ${name}\n${output}")
    endif()
    file(GLOB lifted "${GAMBA_LIFTED}/${module}*.c")
    list(APPEND gamba_lifted ${lifted})
endforeach()

# the games in Nim (library/gamba.nim and what it imports), with Delphi's
# defaults: no overflow nor range checks
dopo_nim_library(gamba_game "${GAMBA_DIR}/library/gamba.nim"
    --overflowChecks:off --rangeChecks:off --nimMainPrefix:gamba_
    "--path:${GAMBA_LIFTED}")
target_include_directories(gamba_game PRIVATE "${GAMBA_DIR}/include")

# Ogg Vorbis and MP3 for the waves a game loads from files, in place of the .wav
# (libretro-common's rvorbis and rmp3, of dopo/cmake/fluidlite.cmake's tarball)
include("${DOPO_DIR}/cmake/fluidlite.cmake")
# (their own libretro.h, newer than the one the games are written against)
add_library(gamba_formats STATIC
    "${LIBRETRO_COMMON_DIR}/formats/vorbis/rvorbis.c"
    "${LIBRETRO_COMMON_DIR}/formats/mp3/rmp3.c"
    "${LIBRETRO_COMMON_DIR}/encodings/encoding_crc32.c")
target_include_directories(gamba_formats PRIVATE "${LIBRETRO_COMMON_DIR}/include")
target_compile_options(gamba_formats PRIVATE -w)
set_target_properties(gamba_formats PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(gamba_unrar STATIC "${GAMBA_UNRAR_DIR}/dmc_unrar.c")
target_include_directories(gamba_unrar PUBLIC "${GAMBA_UNRAR_DIR}")
target_compile_definitions(gamba_unrar PRIVATE _FILE_OFFSET_BITS=64)
target_compile_options(gamba_unrar PRIVATE -w)
set_target_properties(gamba_unrar PROPERTIES POSITION_INDEPENDENT_CODE ON)

file(GLOB_RECURSE gamba_files CONFIGURE_DEPENDS "${GAMBA_DIR}/library/*.c")
list(APPEND gamba_files ${gamba_lifted})
# the original's own comparisons always true (a byte <= 255) stay as they were
set_source_files_properties(${gamba_lifted} PROPERTIES COMPILE_OPTIONS -Wno-type-limits)

if (EMSCRIPTEN)
    # RetroArch's web player links one archive: the games' and dmc_unrar's
    # objects go into it
    add_library(gamba_libretro STATIC "${gamba_files}"
        $<TARGET_OBJECTS:gamba_game> $<TARGET_OBJECTS:gamba_unrar> $<TARGET_OBJECTS:gamba_formats>)
    set_target_properties(gamba_libretro PROPERTIES OUTPUT_NAME "gamba_libretro_emscripten")
    # RetroArch brings an older libretro-common whose crc32 file this one's name would clash with
    target_compile_definitions(gamba_formats PRIVATE encoding_crc32=gamba_encoding_crc32)
else()
    add_library(gamba_libretro SHARED "${gamba_files}")
    target_link_options(gamba_libretro PRIVATE -Wl,--no-undefined)
endif()
target_include_directories(gamba_libretro PRIVATE "${GAMBA_DIR}/include" "${GAMBA_INCLUDE_GENERATED}" "${DOPO_DIR}/include")
target_include_directories(gamba_libretro SYSTEM PRIVATE "${GAMBA_LIBRETRO_DIR}" "${GAMBA_STB_DIR}")
# after the games' libretro.h: only the formats' headers are wanted of libretro-common
target_include_directories(gamba_libretro SYSTEM AFTER PRIVATE "${LIBRETRO_COMMON_DIR}/include")
# fluidlite plays the MIDI of Madruga World on the playlist's SoundFont
dopo_fluidlite(gamba_libretro)
set_source_files_properties(${FLUIDLITE_FILES} PROPERTIES COMPILE_OPTIONS "-w")
target_compile_definitions(gamba_libretro PRIVATE _DEFAULT_SOURCE HAVE_RVORBIS)
# -ffp-contract=off: no fused multiply-add where the compiler finds one, which
# only some architectures have, so the floats come out the same on all
target_compile_options(gamba_libretro PRIVATE -Wall -Wextra -fwrapv -ffp-contract=off)
target_compile_options(gamba_game PRIVATE -ffp-contract=off)
target_link_libraries(gamba_libretro PRIVATE gamba_game gamba_unrar gamba_formats m ${CMAKE_DL_LIBS})
set_target_properties(gamba_libretro PROPERTIES
    C_EXTENSIONS OFF
    PREFIX ""
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
)

if (EMSCRIPTEN)
    # the web build: a launcher (www/index.html) whose Play opens the page of
    # a game (www/game.html, one per game of games.json), which plays it as
    # hosted; the games, their banners and tags come from a games.json
    # published with them, the pages fetch the games from there when played,
    # the build only reads the list, at configure time
    set(GAMBA_GAMES_URL
        "https://raw.githubusercontent.com/RodrigoDornelles/RodrigoDornelles/refs/heads/master/abandonwares/games.json"
        CACHE STRING "games.json of the web build; its url and banner fields are relative to it")
    # the SoundFonts of the games that play MIDI (tag "midi"): [{"title", "url",
    # "author", "license"}], url relative to it, as PrBoomTV's
    set(GAMBA_MIDI_URL
        "https://raw.githubusercontent.com/RodrigoDornelles/RodrigoDornelles/refs/heads/master/sharewares/midi.json"
        CACHE STRING "midi.json of the web build, the SoundFonts the music plays on")
    set(cybergamba_www "${PORTS_DIST}/cybergamba")
    set(cybergamba_www_outputs "")
    foreach(copy "${GAMBA_DIR}/www/style.css=style.css" "${DOPO_DIR}/www/sw.js=sw.js"
                 "${DOPO_DIR}/www/cache.js=cache.js")
        string(REPLACE "=" ";" copy "${copy}")
        list(GET copy 0 source)
        list(GET copy 1 file)
        add_custom_command(OUTPUT "${cybergamba_www}/${file}"
            COMMAND "${CMAKE_COMMAND}" -E copy "${source}" "${cybergamba_www}/${file}"
            DEPENDS "${source}")
        list(APPEND cybergamba_www_outputs "${cybergamba_www}/${file}")
    endforeach()
    include("${DOPO_DIR}/cmake/www.cmake")
    dopo_www_page("${cybergamba_www}/index.html" "${GAMBA_DIR}/www/index.html"
        "title=CyberGamba"
        "description=Street Chaves, Madruga World, Chaves Arena and other 2000s fan games, in the browser."
        "root=../" "back=../"
        "title_before=Cyber" "title_accent=Gamba" "online=1" "midi=${GAMBA_MIDI_URL}"
        "image=https://raw.githubusercontent.com/RodrigoDornelles/RodrigoDornelles/refs/heads/master/abandonwares/banners/streetchaves.png")
    list(APPEND cybergamba_www_outputs "${cybergamba_www}/index.html")

    # offline, the copy of the last configure stands in
    set(gamba_games_source "${CMAKE_BINARY_DIR}/gamba/games.json")
    file(DOWNLOAD "${GAMBA_GAMES_URL}" "${gamba_games_source}.part" STATUS gamba_games_status TLS_VERIFY ON)
    list(GET gamba_games_status 0 gamba_games_code)
    if (gamba_games_code EQUAL 0)
        file(RENAME "${gamba_games_source}.part" "${gamba_games_source}")
    else()
        file(REMOVE "${gamba_games_source}.part")
        list(GET gamba_games_status 1 gamba_games_error)
        if (NOT EXISTS "${gamba_games_source}")
            message(FATAL_ERROR "gamba: cannot fetch ${GAMBA_GAMES_URL}: ${gamba_games_error}")
        endif()
        message(WARNING "gamba: cannot fetch ${GAMBA_GAMES_URL} (${gamba_games_error}), using the last one fetched")
    endif()

    # a page per game and the index's list (scripts/games.nim)
    dopo_nim_tool(gamba_games "${GAMBA_DIR}/scripts/games.nim" "--path:${NIM_MUSTACHE_DIR}/src")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${GAMBA_DIR}/www/game.html")
    execute_process(
        COMMAND "${gamba_games_TOOL}"
            --games "${gamba_games_source}"
            --url "${GAMBA_GAMES_URL}"
            --template "${GAMBA_DIR}/www/game.html"
            --midi "${GAMBA_MIDI_URL}"
            --output "${cybergamba_www}"
        RESULT_VARIABLE gamba_games_result
        ERROR_VARIABLE gamba_games_error)
    if (gamba_games_result)
        message(FATAL_ERROR "gamba: failed to make the game pages\n${gamba_games_error}")
    endif()

    add_custom_target(cybergamba_www ALL DEPENDS ${cybergamba_www_outputs})
endif()
