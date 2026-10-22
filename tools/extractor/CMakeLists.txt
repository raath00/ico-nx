cmake_minimum_required(VERSION 3.25)
project(ico_nx_data_tool LANGUAGES C)
set(CMAKE_C_STANDARD 11)
get_filename_component(ICONX_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(ICO_PC_DIR "${ICONX_ROOT}/upstream/ico-pc")
set(CHDR "${ICONX_ROOT}/upstream/libchdr")
if(NOT EXISTS "${ICO_PC_DIR}/port/data/extract.c" OR NOT EXISTS "${CHDR}/src/libchdr_chd.c")
    message(FATAL_ERROR "Run scripts/fetch-upstream.ps1 first")
endif()
include("${ICO_PC_DIR}/cmake/IcoFlags.cmake")
add_compile_options(-ffunction-sections -fdata-sections)
add_link_options(-Wl,--gc-sections)

set(MINIZ "${ICO_PC_DIR}/port/third_party/miniz")
add_library(ico_miniz STATIC "${MINIZ}/miniz.c" "${MINIZ}/miniz_tdef.c"
    "${MINIZ}/miniz_tinfl.c" "${MINIZ}/miniz_zip.c")
target_include_directories(ico_miniz PUBLIC "${MINIZ}")
target_compile_definitions(ico_miniz PUBLIC MINIZ_NO_ZLIB_COMPATIBLE_NAMES=1)

file(GLOB CHDR_SOURCES CONFIGURE_DEPENDS "${CHDR}/src/libchdr_*.c")
add_library(ico_chdr STATIC ${CHDR_SOURCES} "${CHDR}/deps/lzma-25.01/src/LzmaDec.c"
    "${CHDR}/deps/miniz-3.1.1/miniz.c" "${CHDR}/deps/zstd-1.5.7/zstddeclib.c")
target_include_directories(ico_chdr PUBLIC "${CHDR}/include")
target_compile_definitions(ico_chdr PRIVATE MINIZ_NO_ARCHIVE_APIS MINIZ_NO_DEFLATE_APIS
    MINIZ_NO_STDIO MINIZ_NO_TIME)
target_compile_options(ico_chdr PRIVATE "SHELL:-include \"${ICO_PC_DIR}/port/data/chdr_miniz_names.h\"")

set(DATA "${ICO_PC_DIR}/port/data")
set(PLATFORM "${ICO_PC_DIR}/port/platform")
add_library(ico_disc STATIC "${DATA}/archive.c" "${DATA}/vfs.c" "${DATA}/json.c"
    "${DATA}/discs.c" "${DATA}/extract.c" "${DATA}/iso9660.c"
    "${PLATFORM}/host_fs.c" "${PLATFORM}/host_config.c")
target_include_directories(ico_disc PUBLIC "${DATA}" "${PLATFORM}"
    "${ICO_PC_DIR}/port/include" "${ICO_PC_DIR}/port/compat")
target_compile_options(ico_disc PRIVATE ${ICO_SEMANTIC_OPTIONS})
target_link_libraries(ico_disc PUBLIC ico_miniz ico_chdr)

add_executable(ico_data "${ICONX_ROOT}/tools/ico_data.c" "${ICONX_ROOT}/src/data_probe.c")
target_include_directories(ico_data PRIVATE "${ICONX_ROOT}/include")
target_compile_options(ico_data PRIVATE -Wall -Wextra -Werror)
target_link_libraries(ico_data PRIVATE ico_disc)
