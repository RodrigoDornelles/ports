# the Kit VX Gamer web pages (dist/vivensis): a catalog (www/index.html) and
# a page per game of the kit's games.json (www/game.html), played by
# em-fceux, which the pages load from jsDelivr with the games and their
# banners, as hosted; the build only reads the list, at configure time
set(VIVENSIS_DIR "${DOPO_DIR}/games/vivensis")
set(VIVENSIS_GAMES_URL
    "https://raw.githubusercontent.com/mayllamorais/vivensis-kit-gamer/main/games.json"
    CACHE STRING "games.json of the Kit VX Gamer; its url and banner fields are relative to it")
set(vivensis_www "${PORTS_DIST}/vivensis")
set(vivensis_www_outputs "")

include("${DOPO_DIR}/cmake/www.cmake")
foreach(copy "${VIVENSIS_DIR}/www/style.css=style.css" "${DOPO_DIR}/www/sw.js=sw.js"
             "${DOPO_DIR}/www/cache.js=cache.js")
    string(REPLACE "=" ";" copy "${copy}")
    list(GET copy 0 source)
    list(GET copy 1 file)
    add_custom_command(OUTPUT "${vivensis_www}/${file}"
        COMMAND "${CMAKE_COMMAND}" -E copy "${source}" "${vivensis_www}/${file}"
        DEPENDS "${source}")
    list(APPEND vivensis_www_outputs "${vivensis_www}/${file}")
endforeach()
dopo_www_page("${vivensis_www}/index.html" "${VIVENSIS_DIR}/www/index.html"
    "title=Kit VX Gamer"
    "description=All the homebrew games that come with the Kit Gamer for the Vivensis VX10 satellite receiver."
    "root=../" "back=../"
    "title_before=Kit " "title_accent=VX" "title_after= Gamer"
    "image=https://raw.githubusercontent.com/mayllamorais/vivensis-kit-gamer/main/kit-vx-gamer.png")
list(APPEND vivensis_www_outputs "${vivensis_www}/index.html")

# offline, the copy of the last configure stands in
set(vivensis_games_source "${CMAKE_BINARY_DIR}/vivensis/games.json")
file(DOWNLOAD "${VIVENSIS_GAMES_URL}" "${vivensis_games_source}.part" STATUS vivensis_games_status TLS_VERIFY ON)
list(GET vivensis_games_status 0 vivensis_games_code)
if (vivensis_games_code EQUAL 0)
    file(RENAME "${vivensis_games_source}.part" "${vivensis_games_source}")
else()
    file(REMOVE "${vivensis_games_source}.part")
    list(GET vivensis_games_status 1 vivensis_games_error)
    if (NOT EXISTS "${vivensis_games_source}")
        message(FATAL_ERROR "vivensis: cannot fetch ${VIVENSIS_GAMES_URL}: ${vivensis_games_error}")
    endif()
    message(WARNING "vivensis: cannot fetch ${VIVENSIS_GAMES_URL} (${vivensis_games_error}), using the last one fetched")
endif()

# a page per game and the catalog's list, by the same tool as CyberGamba's
dopo_nim_tool(vivensis_games "${DOPO_DIR}/../gamba_libretro/scripts/games.nim" "--path:${NIM_MUSTACHE_DIR}/src")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${VIVENSIS_DIR}/www/game.html")
execute_process(
    COMMAND "${vivensis_games_TOOL}"
        --games "${vivensis_games_source}"
        --url "${VIVENSIS_GAMES_URL}"
        --template "${VIVENSIS_DIR}/www/game.html"
        --output "${vivensis_www}"
    RESULT_VARIABLE vivensis_games_result
    ERROR_VARIABLE vivensis_games_error)
if (vivensis_games_result)
    message(FATAL_ERROR "vivensis: failed to make the game pages\n${vivensis_games_error}")
endif()

add_custom_target(vivensis_www ALL DEPENDS ${vivensis_www_outputs})
