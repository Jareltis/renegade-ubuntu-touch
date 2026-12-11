cmake_minimum_required(VERSION 3.25)

project(Renegade VERSION 0.1.0 LANGUAGES C CXX)

# temporary disable all warnings until the code is cleaned up
add_definitions(-w)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(RenegadeOptions)
include(RenegadeCompilerSettings)
include(RenegadeTargets)

set(RENEGADE_SDL3_VERSION "release-3.4.2")
set(RENEGADE_SDL3_SUBMODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/SDL")
set(RENEGADE_SDL3_MIXER_SUBMODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/SDL_mixer")
set(RENEGADE_BGFX_CMAKE_SUBMODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/bgfx.cmake")
set(RENEGADE_BOOTSTRAP_PLATFORM "Linux x64")

if(NOT EXISTS "${RENEGADE_SDL3_SUBMODULE_PATH}/CMakeLists.txt")
    message(FATAL_ERROR
        "SDL3 submodule was not found at ${RENEGADE_SDL3_SUBMODULE_PATH}. "
        "Run 'git submodule update --init --recursive' before configuring.")
endif()

if(NOT RENEGADE_AUDIO_BACKEND STREQUAL "SDL_MIXER" AND NOT RENEGADE_AUDIO_BACKEND STREQUAL "NULL")
    message(FATAL_ERROR "Unsupported RENEGADE_AUDIO_BACKEND='${RENEGADE_AUDIO_BACKEND}'. Use SDL_MIXER or NULL.")
endif()

if(RENEGADE_AUDIO_BACKEND STREQUAL "SDL_MIXER" AND NOT EXISTS "${RENEGADE_SDL3_MIXER_SUBMODULE_PATH}/CMakeLists.txt")
    message(FATAL_ERROR
        "SDL_mixer submodule was not found at ${RENEGADE_SDL3_MIXER_SUBMODULE_PATH}. "
        "Run 'git submodule update --init --recursive' before configuring.")
endif()

if(NOT EXISTS "${RENEGADE_BGFX_CMAKE_SUBMODULE_PATH}/CMakeLists.txt"
    OR NOT EXISTS "${RENEGADE_BGFX_CMAKE_SUBMODULE_PATH}/bgfx/src/bgfx.cpp"
    OR NOT EXISTS "${RENEGADE_BGFX_CMAKE_SUBMODULE_PATH}/bimg/src/image.cpp"
    OR NOT EXISTS "${RENEGADE_BGFX_CMAKE_SUBMODULE_PATH}/bx/include/bx/bx.h")
    message(FATAL_ERROR
        "bgfx.cmake submodule was not found at ${RENEGADE_BGFX_CMAKE_SUBMODULE_PATH}, "
        "or its nested submodules are missing. "
        "Run 'git submodule update --init --recursive' before configuring.")
endif()

file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/Code/renegade_build_config.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/renegade_build_config.generated.h"
    @ONLY
)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64)$")
        message(STATUS "Renegade runtime target: Linux x64")
    else()
        message(WARNING "Initial bring-up is validated on Linux x64. Current processor: ${CMAKE_SYSTEM_PROCESSOR}")
    endif()
else()
    message(STATUS "Configuring for ${CMAKE_SYSTEM_NAME}. The first validated runtime target remains Linux x64.")
endif()

set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_DEPS_SHARED OFF CACHE BOOL "" FORCE)

foreach(_renegade_sdl_dep_option IN ITEMS
    SDL_ALSA_SHARED
    SDL_JACK_SHARED
    SDL_PIPEWIRE_SHARED
    SDL_PULSEAUDIO_SHARED
    SDL_SNDIO_SHARED
    SDL_X11_SHARED
    SDL_FRIBIDI_SHARED
    SDL_LIBTHAI_SHARED
    SDL_WAYLAND_SHARED
    SDL_WAYLAND_LIBDECOR_SHARED
    SDL_KMSDRM_SHARED
    SDL_HIDAPI_LIBUSB_SHARED
)
    set(${_renegade_sdl_dep_option} OFF CACHE BOOL "" FORCE)
endforeach()

if(EMSCRIPTEN)
    set(SDL_PTHREADS OFF CACHE BOOL "" FORCE)
    set(SDL_PTHREADS_SEM OFF CACHE BOOL "" FORCE)
endif()

add_subdirectory("${RENEGADE_SDL3_SUBMODULE_PATH}" external/SDL EXCLUDE_FROM_ALL)
target_link_libraries(renegade_project_options INTERFACE SDL3::SDL3)
add_subdirectory(external/SDL_emfs EXCLUDE_FROM_ALL)
target_include_directories(renegade_project_options INTERFACE "${PROJECT_SOURCE_DIR}/external/SDL_emfs/include")
renegade_configure_target(SDL_emfs)

if(RENEGADE_AUDIO_BACKEND STREQUAL "SDL_MIXER")
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(SDLMIXER_SAMPLES OFF CACHE BOOL "" FORCE)
    set(SDLMIXER_TESTS OFF CACHE BOOL "" FORCE)
    set(SDLMIXER_INSTALL OFF CACHE BOOL "" FORCE)
    set(SDLMIXER_VENDORED OFF CACHE BOOL "" FORCE)
    set(SDLMIXER_DEPS_SHARED OFF CACHE BOOL "" FORCE)
    foreach(_renegade_sdlmixer_dep_option IN ITEMS
        SDLMIXER_FLAC_LIBFLAC_SHARED
        SDLMIXER_GME_SHARED
        SDLMIXER_MOD_XMP_SHARED
        SDLMIXER_MP3_MPG123_SHARED
        SDLMIXER_MIDI_FLUIDSYNTH_SHARED
        SDLMIXER_OPUS_SHARED
        SDLMIXER_VORBIS_VORBISFILE_SHARED
        SDLMIXER_VORBIS_TREMOR_SHARED
        SDLMIXER_WAVPACK_SHARED
    )
        set(${_renegade_sdlmixer_dep_option} OFF CACHE BOOL "" FORCE)
    endforeach()
    add_subdirectory("${RENEGADE_SDL3_MIXER_SUBMODULE_PATH}" external/SDL_mixer EXCLUDE_FROM_ALL)
endif()

set(BGFX_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(BGFX_INSTALL OFF CACHE BOOL "" FORCE)
set(BGFX_CUSTOM_TARGETS OFF CACHE BOOL "" FORCE)
if(CMAKE_CROSSCOMPILING)
    set(RENEGADE_HOST_SHADERC "" CACHE FILEPATH "Host-native shaderc built from the pinned bgfx revision")
    if(NOT EXISTS "${RENEGADE_HOST_SHADERC}")
        message(FATAL_ERROR "Cross-compiling requires RENEGADE_HOST_SHADERC to name a host-native shaderc built from external/bgfx.cmake.")
    endif()
    set(BGFX_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
    set(BGFX_BUILD_TOOLS_SHADER OFF CACHE BOOL "" FORCE)
else()
    set(BGFX_BUILD_TOOLS ON CACHE BOOL "" FORCE)
    set(BGFX_BUILD_TOOLS_SHADER ON CACHE BOOL "" FORCE)
endif()
set(BGFX_BUILD_TOOLS_BIN2C OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_GEOMETRY OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_TEXTURE OFF CACHE BOOL "" FORCE)
set(BGFX_CONFIG_MAX_TEXTURES 65535)
set(BGFX_CONFIG_MAX_VERTEX_BUFFERS 65535)
set(BGFX_CONFIG_MAX_INDEX_BUFFERS 65535)
set(BGFX_CONFIG_MAX_VIEWS 1024)

get_filename_component(RENEGADE_BGFX_CMAKE_SOURCE_ROOT "${RENEGADE_BGFX_CMAKE_SUBMODULE_PATH}" REALPATH)
set(bgfx_cmake_SOURCE_DIR "${RENEGADE_BGFX_CMAKE_SOURCE_ROOT}")
set(bgfx_cmake_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/bgfx.cmake-build")
set(BX_DIR "${RENEGADE_BGFX_CMAKE_SOURCE_ROOT}/bx" CACHE STRING "Location of bx." FORCE)
set(BIMG_DIR "${RENEGADE_BGFX_CMAKE_SOURCE_ROOT}/bimg" CACHE STRING "Location of bimg." FORCE)
set(BGFX_DIR "${RENEGADE_BGFX_CMAKE_SOURCE_ROOT}/bgfx" CACHE STRING "Location of bgfx." FORCE)

add_subdirectory("${bgfx_cmake_SOURCE_DIR}" "${bgfx_cmake_BINARY_DIR}")

# ubuntu-touch: OpenGL ES renderer for phones. bgfx builds only one GL flavour at a time, so this
# swaps desktop GL (and Vulkan, which such phones do not expose to Linux programs) for OpenGL ES 3.0,
# created through EGL (Wayland). The shaders are then compiled as ESSL 3.00 (see RenegadeBgfxShaders).
if(RENEGADE_BGFX_GLES)
    target_compile_definitions(bgfx PRIVATE
        BGFX_CONFIG_RENDERER_OPENGL=0
        BGFX_CONFIG_RENDERER_OPENGLES=30
        BGFX_CONFIG_RENDERER_VULKAN=0
        BGFX_CONFIG_RENDERER_WEBGPU=0)
endif()

if(NOT BGFX_BUILD_TOOLS_TEXTURE AND TARGET bimg_encode)
    set_target_properties(bimg_encode PROPERTIES
        EXCLUDE_FROM_ALL TRUE
        EXCLUDE_FROM_DEFAULT_BUILD TRUE
    )
endif()

if(TARGET glsl-optimizer)
    target_compile_definitions(glsl-optimizer PRIVATE _GNU_SOURCE)
endif()
if(TARGET fcpp)
    target_compile_definitions(fcpp PRIVATE _GNU_SOURCE)
endif()
include(RenegadeBgfxShaders)

add_subdirectory(Code)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
configure_file(user-data-transfer.html bin/user-data-transfer.html COPYONLY)
# ubuntu-touch: the staging below copies the whole game (1.4 GB) on every build. With
# RENEGADE_STAGE_ASSETS=OFF the asset root is prepared separately (ubuntu-touch/tools/prepare-assets.sh).
if(RENEGADE_STAGE_ASSETS)
add_custom_target(renegade_assets ALL
    COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/cmake/stage_game_assets.py"
        --data "${RENEGADE_GAME_DATA_ROOT}"
        --source "${PROJECT_SOURCE_DIR}"
        --shaders "${PROJECT_BINARY_DIR}/Code/ww3d2/generated/bgfx-shaders"
        --output "${PROJECT_BINARY_DIR}/bin/Renegade-assets"
    DEPENDS ww3d2
    COMMENT "Staging shared SDL_emfs assets and manifest"
    VERBATIM
)
add_dependencies(Commando renegade_assets)
add_dependencies(CommandoDedicated renegade_assets)
endif()
