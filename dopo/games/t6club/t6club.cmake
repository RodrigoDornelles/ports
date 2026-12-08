# T6 Club, The Tidy Tactical Table Tennis TV Club: the core lives in its own
# repository, built here from the zip of its develop branch; the game the web
# player opens is that zip's assets/, packed again as t6club.zip.
get_filename_component(T6CLUB_DIR "${CMAKE_CURRENT_LIST_DIR}" ABSOLUTE)

set(T6CLUB_URL "https://github.com/RodrigoDornelles/game-t6-club/archive/refs/heads/develop.zip"
    CACHE STRING "zip of the T6 Club repository: the core's sources and the game")
set(T6CLUB_THUMB "https://raw.githubusercontent.com/RodrigoDornelles/game-t6-club/refs/heads/develop/assets/2d/thumbs/320x200.png"
    CACHE STRING "the 320x200 art of the index and of the loading screen")

enable_language(CXX)
set(T6CLUB_BUILD "${CMAKE_BINARY_DIR}/t6club")
set(T6CLUB_DOWNLOAD "${T6CLUB_BUILD}/develop.zip")
set(T6CLUB_ZIP "${T6CLUB_BUILD}/t6club.zip")
set(T6CLUB_SOURCE "${T6CLUB_BUILD}/source")

# offline, the copy of the last configure stands in
file(DOWNLOAD "${T6CLUB_URL}" "${T6CLUB_DOWNLOAD}.part" STATUS t6club_status TLS_VERIFY ON)
list(GET t6club_status 0 t6club_code)
if (t6club_code EQUAL 0)
    file(RENAME "${T6CLUB_DOWNLOAD}.part" "${T6CLUB_DOWNLOAD}")
else()
    file(REMOVE "${T6CLUB_DOWNLOAD}.part")
    list(GET t6club_status 1 t6club_error)
    if (NOT EXISTS "${T6CLUB_DOWNLOAD}")
        message(FATAL_ERROR "t6club: cannot fetch ${T6CLUB_URL}: ${t6club_error}")
    endif()
    message(WARNING "t6club: cannot fetch ${T6CLUB_URL} (${t6club_error}), using the last one fetched")
endif()

# unpacked again only when the zip changed
file(SHA256 "${T6CLUB_DOWNLOAD}" t6club_hash)
set(t6club_stamp "${T6CLUB_BUILD}/source.sha256")
if (NOT EXISTS "${t6club_stamp}" OR NOT EXISTS "${T6CLUB_SOURCE}")
    set(t6club_unpacked "")
else()
    file(READ "${t6club_stamp}" t6club_unpacked)
endif()
if (NOT t6club_unpacked STREQUAL t6club_hash)
    file(REMOVE_RECURSE "${T6CLUB_BUILD}/unpack" "${T6CLUB_SOURCE}")
    file(ARCHIVE_EXTRACT INPUT "${T6CLUB_DOWNLOAD}" DESTINATION "${T6CLUB_BUILD}/unpack")
    file(GLOB t6club_root LIST_DIRECTORIES true "${T6CLUB_BUILD}/unpack/*")
    list(GET t6club_root 0 t6club_root)
    file(RENAME "${t6club_root}" "${T6CLUB_SOURCE}")
    file(REMOVE_RECURSE "${T6CLUB_BUILD}/unpack")
    file(WRITE "${t6club_stamp}" "${t6club_hash}")
endif()

# the game: only the assets/, in the zip the page plays
file(REMOVE "${T6CLUB_ZIP}")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E tar cf "${T6CLUB_ZIP}" --format=zip -- assets
    WORKING_DIRECTORY "${T6CLUB_SOURCE}"
    RESULT_VARIABLE result)
if (result)
    message(FATAL_ERROR "t6club: failed to pack the assets")
endif()

# libretro.h, cgltf, stb and meshoptimizer, as the core's own build takes them
include("${T6CLUB_SOURCE}/cmake/vendor.cmake")

file(GLOB_RECURSE t6club_files CONFIGURE_DEPENDS "${T6CLUB_SOURCE}/source/*.cpp")
add_library(t6club_libretro STATIC ${t6club_files} ${MESHOPT_SOURCES})
set_source_files_properties(${MESHOPT_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")
target_include_directories(t6club_libretro PRIVATE "${T6CLUB_SOURCE}/include")
target_include_directories(t6club_libretro SYSTEM PRIVATE "${LIBRETRO_DIR}" "${CGLTF_DIR}" "${STB_DIR}" "${MESHOPT_DIR}")
target_compile_options(t6club_libretro PRIVATE -Wall -Wextra -Wpedantic -fno-exceptions -fno-rtti -Os)
set_target_properties(t6club_libretro PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    PREFIX ""
    OUTPUT_NAME "t6club_libretro_emscripten"
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# the web build: a launcher (www/index.html) whose Play opens the game's page
# (www/play.html), which plays the zip as published next to them
set(t6club_www "${PORTS_DIST}/t6club")
set(t6club_www_outputs "")
foreach(copy "${T6CLUB_DIR}/www/style.css=style.css" "${DOPO_DIR}/www/sw.js=sw.js"
             "${DOPO_DIR}/www/cache.js=cache.js" "${T6CLUB_ZIP}=t6club.zip")
    string(REPLACE "=" ";" copy "${copy}")
    list(GET copy 0 source)
    list(GET copy 1 file)
    add_custom_command(OUTPUT "${t6club_www}/${file}"
        COMMAND "${CMAKE_COMMAND}" -E copy "${source}" "${t6club_www}/${file}"
        DEPENDS "${source}")
    list(APPEND t6club_www_outputs "${t6club_www}/${file}")
endforeach()
include("${DOPO_DIR}/cmake/www.cmake")
foreach(page index play)
    dopo_www_page("${t6club_www}/${page}.html" "${T6CLUB_DIR}/www/${page}.html"
        "title=T6 Club"
        "description=The Tidy Tactical Table Tennis TV Club, in the browser, alone or with friends."
        "root=../" "back=../"
        "title_before=T6 " "title_accent=Club" "online=1" "thumb=${T6CLUB_THUMB}"
        "image=${T6CLUB_THUMB}")
    list(APPEND t6club_www_outputs "${t6club_www}/${page}.html")
endforeach()
add_custom_target(t6club_www ALL DEPENDS ${t6club_www_outputs})
