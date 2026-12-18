# tenchu - Tenchu Z (Xbox 360) on the Nintendo Switch, as a homebrew NRO.
#
# Modelled on ds2-nx (https://github.com/VasilkovND/ds2-nx). Unlike Dead Space 2, no recompiled tree of this game
# exists anywhere: tools/codegen.sh generates it from YOUR default.xex with ReXGlue v0.10.0 (recomp/).
#
# Configure (Switch; tools/build_linux.sh does all of this):
#   cmake -S tenchu -B tenchu/out/sw -G Ninja -DCMAKE_BUILD_TYPE=Release \
#     -DCMAKE_TOOLCHAIN_FILE=tools/switch/cmake/switch-devkitA64.cmake \
#     -DREXSDK_DIR=$PWD/sdk -DTZ_GEN_DIR=$PWD/tenchu/recomp/generated/default -DREXGLUE_SWITCH_DEKO3D=ON
#   cmake --build tenchu/out/sw

cmake_minimum_required(VERSION 3.25)
project(tenchu LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(cmake/tz_switch.cmake)

set(TZ_SOURCES
    src/main.cpp
    src/tz_achievements.cpp
    src/tz_cpu.cpp
    src/tz_shader_dump.cpp
    src/tz_shaders.cpp
    src/tz_menu.cpp
    src/tz_guest_fixups.cpp
    src/tz_tail_fixups.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../shaders/ds_shader_library.cpp
)
if(REXGLUE_SWITCH_DEKO3D)
    list(APPEND TZ_SOURCES src/tz_gpu.cpp)
else()
    list(APPEND TZ_SOURCES src/tz_host_cvars.cpp)
    enable_language(C)
    list(APPEND TZ_SOURCES ${REXSDK_DIR}/thirdparty/xxHash/xxhash.c)
endif()

add_executable(tenchu ${TZ_SOURCES})

if(REXGLUE_SWITCH_DEKO3D)
    tz_setup_target(tenchu)
    rexglue_switch_add_deko3d(tenchu)
    target_compile_definitions(tenchu PRIVATE TZ_DEKO3D=1)
else()
    tz_setup_target(tenchu GPU_PLUGINS xenos)
endif()

target_include_directories(tenchu PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../shaders
                           ${REXSDK_DIR}/thirdparty/xxHash)

set(TZ_VERSION "0.4.0")
execute_process(COMMAND git rev-parse --short=10 HEAD WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                OUTPUT_VARIABLE TZ_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT TZ_COMMIT)
    set(TZ_COMMIT "unknown")
endif()
target_compile_definitions(tenchu PRIVATE TZ_VERSION="${TZ_VERSION}" TZ_COMMIT="${TZ_COMMIT}")

# Debug modes (ZL + ZR shortcuts, telemetria.flag) are ON while the port is being brought up.
option(TZ_DEPURACION "Debug modes: ZL + ZR shortcuts, telemetria.flag" ON)
target_compile_definitions(tenchu PRIVATE TZ_DEPURACION=$<BOOL:${TZ_DEPURACION}>)

if(REXGLUE_PLATFORM_SWITCH)
    # Homebrew Menu icon: the game's own title image from YOUR default.xex when tools/make_icon.py has made
    # assets/icon.jpg (never committed); otherwise res/icon.jpg, ours, with nothing from the game.
    option(TZ_ICON_DEL_DISCO "Homebrew menu icon from your own disc (assets/icon.jpg)" ON)
    set(TZ_ICON "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.jpg")
    if(TZ_ICON_DEL_DISCO AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.jpg")
        set(TZ_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.jpg")
    endif()
    message(STATUS "tenchu: icon ${TZ_ICON}")
    rexglue_switch_add_nro(tenchu
        NAME "Tenchu Z"
        AUTHOR "Ipungsx"
        VERSION "${TZ_VERSION}"
        ICON "${TZ_ICON}")
endif()
