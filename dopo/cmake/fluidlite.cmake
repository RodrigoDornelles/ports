# fluidlite, the SoundFont synth, and libretro-common's formats (rvorbis,
# rmp3), which libretro-prboom carries: PrBoomTV is built on that tarball and
# any core can take them from it. FluidLite's own repository is another
# revision than this one, which the patchs of source/fluidlite/ are written for.
include_guard(GLOBAL)

set(PRBOOM_VERSION "c6e0fcb8325fc7969c91387f56c63433de0f1a53")
set(PRBOOM_DOWNLOAD "https://github.com/libretro/libretro-prboom/archive/${PRBOOM_VERSION}.tar.gz")
set(PRBOOM_DIR "${CMAKE_SOURCE_DIR}/vendor/prboom")

if (NOT EXISTS "${PRBOOM_DIR}/src")
    FetchContent_Populate(prboom URL ${PRBOOM_DOWNLOAD} SOURCE_DIR ${PRBOOM_DIR})
endif()

set(LIBRETRO_COMMON_DIR "${PRBOOM_DIR}/libretro/libretro-common")

# what every core on fluidlite needs of it: its .sf3 samples decode with
# rvorbis, the drums stay drums, and a font that does not load is no font
get_filename_component(FLUIDLITE_PATCHS_DIR "${CMAKE_CURRENT_LIST_DIR}/../source/fluidlite" ABSOLUTE)
dopo_split_patchs(fluidlite_patch_files fluidlite_other_files
    "${FLUIDLITE_PATCHS_DIR}" "${FLUIDLITE_PATCHS_DIR}/*.c")
set(FLUIDLITE_PATCHS_OUTPUT "${CMAKE_BINARY_DIR}/fluidlite")
dopo_apply_patchs(fluidlite_patched_files "${PRBOOM_DIR}" "${FLUIDLITE_PATCHS_OUTPUT}" ${fluidlite_patch_files})

set(FLUIDLITE_FILES "")
foreach(name chan chorus conv defsfont dsp_float gen hash list mod ramsfont rev settings synth sys tuning voice)
    set(file deps/fluidlite/src/fluid_${name}.c)
    if (file IN_LIST fluidlite_patched_files)
        list(APPEND FLUIDLITE_FILES "${FLUIDLITE_PATCHS_OUTPUT}/${file}")
    else()
        list(APPEND FLUIDLITE_FILES "${PRBOOM_DIR}/${file}")
    endif()
endforeach()
foreach(file ${fluidlite_patched_files})
    if (NOT "${FLUIDLITE_PATCHS_OUTPUT}/${file}" IN_LIST FLUIDLITE_FILES)
        message(FATAL_ERROR "fluidlite: ${file} is patched but is not compiled")
    endif()
endforeach()

# fluidlite in a target, which also needs rvorbis (formats/vorbis/rvorbis.c
# of LIBRETRO_COMMON_DIR, with HAVE_RVORBIS) in it or beside it
function(dopo_fluidlite target)
    target_sources(${target} PRIVATE ${FLUIDLITE_FILES})
    target_include_directories(${target} SYSTEM PRIVATE
        "${PRBOOM_DIR}/deps/fluidlite/include" "${PRBOOM_DIR}/deps/fluidlite/src"
        "${LIBRETRO_COMMON_DIR}/include")
endfunction()
