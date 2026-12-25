# HOS platform adapters and the original GPU renderer. No preview/test modes.
if(NOT NINTENDO_SWITCH OR NOT TARGET ico_render OR NOT TARGET ico_shaders)
    message(FATAL_ERROR "This target requires devkitA64 and the original Vulkan renderer")
endif()

get_target_property(platform_sources ico_platform SOURCES)
foreach(source IN LISTS platform_sources)
    get_filename_component(name "${source}" NAME)
    if(name MATCHES "^(arena|fiber|diag_host|report|symmap|vm_reserve)\\.c$")
        list(REMOVE_ITEM platform_sources "${source}")
    endif()
endforeach()
set_property(TARGET ico_platform PROPERTY SOURCES "${platform_sources}")
target_sources(ico_platform PRIVATE "${ICONX_ROOT}/switch/arena_nx.c"
    "${ICONX_ROOT}/switch/fiber_nx.c" "${ICONX_ROOT}/game/diag_nx.c")
target_include_directories(ico_platform PRIVATE "${CMAKE_SOURCE_DIR}/port/third_party/minicoro"
    "${ICONX_ROOT}/game")
target_sources(ico_host_fs PRIVATE "${ICONX_ROOT}/game/fs_nx.c")
target_include_directories(ico_host_fs PRIVATE "${ICONX_ROOT}/game")
target_sources(ico_sndn2 PRIVATE "${ICONX_ROOT}/game/audio_nx.c"
    "${ICONX_ROOT}/game/audio_pull_nx.c")
target_include_directories(ico_sndn2 PRIVATE "${ICONX_ROOT}/game")
target_compile_definitions(ico_sndn2 PRIVATE ICO_AUDIO_NX=1)

get_target_property(program_sources ico_pc SOURCES)
foreach(source IN LISTS program_sources)
    get_filename_component(name "${source}" NAME)
    if(name STREQUAL "main_host.c")
        list(REMOVE_ITEM program_sources "${source}")
    endif()
endforeach()
set_property(TARGET ico_pc PROPERTY SOURCES "${program_sources}")
target_sources(ico_pc PRIVATE "${ICONX_ROOT}/game/main_gpu_nx.c"
    "${ICONX_ROOT}/game/boot.c"
    "${ICONX_ROOT}/game/input_nx.c" "${ICONX_ROOT}/game/gpu_profile.c"
    "${ICONX_ROOT}/game/gpu_startup_nx.c" "${ICONX_ROOT}/game/gpu_ui.c"
    "${ICONX_ROOT}/game/gpu_hud_nx.c")
target_include_directories(ico_pc PRIVATE "${ICONX_ROOT}/game" "${CMAKE_SOURCE_DIR}"
    "${CMAKE_SOURCE_DIR}/port/shaders")
set_source_files_properties("${CMAKE_SOURCE_DIR}/port/platform/host_config.c"
    TARGET_DIRECTORY ico_pc PROPERTIES COMPILE_DEFINITIONS ICO_HOST_FORCE_PORTABLE=1)

foreach(game_target IN LISTS ICO_GAME_OBJECT_LIBS)
    target_compile_definitions(${game_target} PRIVATE ICO_RD=1)
    target_include_directories(${game_target} PRIVATE "${CMAKE_SOURCE_DIR}/port/render")
endforeach()
target_include_directories(ico_ui PRIVATE "${CMAKE_SOURCE_DIR}/port/render")
target_compile_definitions(ico_photo_view_live PRIVATE ICO_RD=1)
set_source_files_properties("${CMAKE_SOURCE_DIR}/port/ui/font.c"
    "${CMAKE_SOURCE_DIR}/port/ui/menu_font.c" TARGET_DIRECTORY ico_ui
    PROPERTIES COMPILE_DEFINITIONS ICO_RD=1)
target_link_libraries(ico_pc PRIVATE ico_render)

file(STRINGS "${ICONX_ROOT}/VERSION" ICONX_VERSION LIMIT_COUNT 1)
target_compile_definitions(ico_pc PRIVATE ICONX_GPU=1 ICO_NX_VERSION="${ICONX_VERSION}")

nx_generate_nacp(OUTPUT ico-nx.nacp NAME "ICO-NX ${ICONX_VERSION}"
    AUTHOR "ICO-NX contributors" VERSION "${ICONX_VERSION}")
nx_create_nro(ico_pc OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/ico-nx.nro" NACP ico-nx.nacp)
