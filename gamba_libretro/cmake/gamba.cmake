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
        $<TARGET_OBJECTS:gamba_game> $<TARGET_OBJECTS:gamba_unrar>)
    set_target_properties(gamba_libretro PROPERTIES OUTPUT_NAME "gamba_libretro_emscripten")
else()
    add_library(gamba_libretro SHARED "${gamba_files}")
    target_link_options(gamba_libretro PRIVATE -Wl,--no-undefined)
endif()
target_include_directories(gamba_libretro PRIVATE "${GAMBA_DIR}/include" "${GAMBA_INCLUDE_GENERATED}" "${DOPO_DIR}/include")
target_include_directories(gamba_libretro SYSTEM PRIVATE "${GAMBA_LIBRETRO_DIR}" "${GAMBA_STB_DIR}")
target_compile_definitions(gamba_libretro PRIVATE _DEFAULT_SOURCE)
# -ffp-contract=off: no fused multiply-add where the compiler finds one, which
# only some architectures have, so the floats come out the same on all
target_compile_options(gamba_libretro PRIVATE -Wall -Wextra -fwrapv -ffp-contract=off)
target_compile_options(gamba_game PRIVATE -ffp-contract=off)
target_link_libraries(gamba_libretro PRIVATE gamba_game gamba_unrar m ${CMAKE_DL_LIBS})
set_target_properties(gamba_libretro PROPERTIES
    C_EXTENSIONS OFF
    PREFIX ""
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
)

if (EMSCRIPTEN)
    # the web build: a launcher (www/index.html) whose Play opens the game
    # page of each version (www/cybergamba.html, the 1.5A) on the game as hosted
    set(STREETCHAVES_CONTENT_URL
        "https://raw.githubusercontent.com/RodrigoDornelles/RodrigoDornelles/refs/heads/master/abandonwares/StreetChaves_1.5A.rar"
        CACHE STRING "the game the web build's Play and Download fetch")
    set(streetchaves_www "${PORTS_DIST}/streetchaves")
    set(streetchaves_www_outputs "")
    foreach(copy "${GAMBA_DIR}/www/style.css=style.css" "${DOPO_DIR}/www/sw.js=sw.js"
            "${GAMBA_DIR}/assets/320x200.png=banner.png")
        string(REPLACE "=" ";" copy "${copy}")
        list(GET copy 0 source)
        list(GET copy 1 file)
        add_custom_command(OUTPUT "${streetchaves_www}/${file}"
            COMMAND "${CMAKE_COMMAND}" -E copy "${source}" "${streetchaves_www}/${file}"
            DEPENDS "${source}")
        list(APPEND streetchaves_www_outputs "${streetchaves_www}/${file}")
    endforeach()
    include("${DOPO_DIR}/cmake/www.cmake")
    dopo_www_page("${streetchaves_www}/index.html" "${GAMBA_DIR}/www/index.html"
        "title=Street Chaves"
        "description=Street Chaves 1.5A, the 2004 fan-made fighting game of the vila, in the browser."
        "root=../" "back=../"
        "title_before=Street " "title_accent=Chaves" "online=1" "content=${STREETCHAVES_CONTENT_URL}"
        "image=https://raw.githubusercontent.com/RodrigoDornelles/ports/refs/heads/main/gamba_libretro/assets/320x200.png")
    dopo_www_page("${streetchaves_www}/cybergamba.html" "${GAMBA_DIR}/www/cybergamba.html" "content=${STREETCHAVES_CONTENT_URL}")
    list(APPEND streetchaves_www_outputs "${streetchaves_www}/index.html" "${streetchaves_www}/cybergamba.html")
    add_custom_target(streetchaves_www ALL DEPENDS ${streetchaves_www_outputs})
endif()
