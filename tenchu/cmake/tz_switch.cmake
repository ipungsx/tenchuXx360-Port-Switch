# tz_switch.cmake - the recompiled tree and the SDK for the Tenchu Z build (from ds2-nx's ds2_switch.cmake).
#
#   TZ_GEN_DIR   generated/default of tools/codegen.sh (made from YOUR default.xex; never committed)
#   REXSDK_DIR    this repository's sdk/ (rexglue-sdk-nx, with sdk-patches/ applied)
#
# The tree is compiled as a mirror of symlinks (tools/prepare_tree.py) whose PCH is the Switch one
# (tools/make_nx_pch.py: GCC's DEFINE_REX_FUNC, per-thread mtmsrd regions).

set(TZ_GEN_DIR "" CACHE PATH "generated/default of tools/codegen.sh (holds sources.cmake)")
if(NOT EXISTS "${TZ_GEN_DIR}/sources.cmake")
    message(FATAL_ERROR
        "TZ_GEN_DIR must point at the codegen output of your default.xex "
        "(no sources.cmake under '${TZ_GEN_DIR}'). Run tools/codegen.sh first.")
endif()

set(REXSDK_DIR "" CACHE PATH "Path to the rexglue-sdk-nx source tree")
if(NOT REXSDK_DIR)
    get_filename_component(REXSDK_DIR "${CMAKE_CURRENT_LIST_DIR}/../../sdk" ABSOLUTE)
endif()
add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
message(STATUS "tenchu: ReXGlue SDK from ${REXSDK_DIR}")

find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
set(TZ_TREE "${CMAKE_BINARY_DIR}/generated_nx")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/../tools/prepare_tree.py"
            "${TZ_GEN_DIR}" "${TZ_TREE}"
    RESULT_VARIABLE _di_tree_rc)
if(NOT _di_tree_rc EQUAL 0)
    message(FATAL_ERROR "tenchu: tools/prepare_tree.py failed (${_di_tree_rc})")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${TZ_GEN_DIR}/tenchu_pch.h"
    "${TZ_GEN_DIR}/sources.cmake"
    "${CMAKE_CURRENT_LIST_DIR}/../tools/prepare_tree.py"
    "${CMAKE_CURRENT_LIST_DIR}/../tools/make_nx_pch.py")

set(REXGLUE_RECOMP_DEBUG_INFO "none" CACHE STRING
    "Debug info level for generated code: line-tables-only, full, or none")
set(REXGLUE_RECOMP_OPTIONS "")
if(REXGLUE_RECOMP_DEBUG_INFO STREQUAL "none")
    list(APPEND REXGLUE_RECOMP_OPTIONS $<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:-g0>)
endif()

include("${TZ_TREE}/sources.cmake")
set(TZ_GUEST_SOURCES ${GENERATED_SOURCES})
set_source_files_properties(${TZ_GUEST_SOURCES} PROPERTIES COMPILE_OPTIONS "${REXGLUE_RECOMP_OPTIONS}")
# tenchu_register.cpp is one function of ~92,000 SetFunction calls, run once at boot: GCC at -O3 spent over an
# hour on it. Unoptimized it builds in minutes and costs nothing at run time.
# set_property(SOURCE "${TZ_TREE}/tenchu_register.cpp" APPEND PROPERTY COMPILE_OPTIONS -O0)
list(LENGTH TZ_GUEST_SOURCES _di_n)
message(STATUS "tenchu: ${_di_n} recompiled sources from ${TZ_GEN_DIR}")

# Usage: tz_setup_target(<target> [GPU_PLUGINS xenos])
macro(tz_setup_target target_name)
    add_library(${target_name}_recomp OBJECT ${TZ_GUEST_SOURCES})
    target_include_directories(${target_name}_recomp PRIVATE "${TZ_TREE}" "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(${target_name}_recomp PRIVATE rex::runtime)
    rexglue_apply_target_settings(${target_name}_recomp)
    target_precompile_headers(${target_name}_recomp PRIVATE "${TZ_TREE}/tenchu_pch.h")
    target_compile_options(${target_name}_recomp PRIVATE ${REXGLUE_RECOMP_OPTIONS})
    target_link_libraries(${target_name} PRIVATE ${target_name}_recomp)
    target_include_directories(${target_name} PRIVATE "${TZ_TREE}" "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(${target_name} PRIVATE rex::runtime)
    rexglue_configure_target(${target_name} ${ARGN})
endmacro()
