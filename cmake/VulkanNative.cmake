# Real upstream RHI with a directly linked NVK driver and native VI surface.
enable_language(CXX)
set(MESA_SWITCH_SDK
    "${ICONX_ROOT}/build/mesa-switch-audit/artifact/opt/devkitpro/portlibs/switch"
    CACHE PATH "Mesa Switch SDK directory"
)
set(CMAKE_LINK_GROUP_USING_RESCAN "LINKER:--start-group" "LINKER:--end-group")
set(CMAKE_LINK_GROUP_USING_RESCAN_SUPPORTED TRUE)
# Shared renderer device policies and crash breadcrumbs.
add_library(ico_device_table STATIC
    rhi_device_table.c
    rhi_start_note.c)
target_include_directories(ico_device_table PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ico_device_table PRIVATE
    ${ICO_SEMANTIC_OPTIONS} ${ICO_PORT_WARNINGS})

target_link_libraries(ico_thread PUBLIC ico_device_table)
target_link_libraries(ico_platform PUBLIC ico_device_table)


add_library(ico_pass_crumb STATIC rhi_pass_crumb.c)
target_include_directories(ico_pass_crumb PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ico_pass_crumb PRIVATE
    ${ICO_SEMANTIC_OPTIONS} ${ICO_PORT_WARNINGS})
target_link_libraries(ico_platform PUBLIC ico_pass_crumb)

add_library(ico_rhi_vulkan STATIC
    rhi_adapter.c
    rhi_bind_cache.c
    rhi_cache_seal.c
    rhi_driver_version.c
    rhi_pass_row.c
    rhi_tile_rule.c
    vk/vk_cmd.c
    vk/vk_device.c
    vk/vk_memory.c
    vk/vk_native.c
    vk/vk_pipeline.c
    vk/vk_present_mode.c
    vk/vk_renderpass.c
    vk/vk_resource.c
    vk/vk_spirv_scan.c
    vk/vk_swapchain.c
    vk/vk_sync.c
    vk/vk_tsclock.c
    vk/vk_range.c
    vk/vk_glass.c
    vk/vk_device_table.c
    vk/vk_drv_time.c
    vk/vk_dclock.c)
target_link_libraries(ico_rhi_vulkan PUBLIC
    ico_pass_crumb ico_device_table)
target_include_directories(ico_rhi_vulkan PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    PRIVATE "${MESA_SWITCH_SDK}/include" "${ICONX_ROOT}/game")
target_compile_definitions(ico_rhi_vulkan PRIVATE RHI_BACKEND_PREFIX=vk ICO_RHI_STATIC_NX=1 ICO_RHI_NX_CACHE_FS=1)
target_compile_options(ico_rhi_vulkan PRIVATE ${ICO_SEMANTIC_OPTIONS} ${ICO_PORT_WARNINGS})
target_link_libraries(ico_rhi_vulkan PUBLIC
    "$<LINK_GROUP:RESCAN,${MESA_SWITCH_SDK}/lib/libvulkan.a,${ICONX_ROOT}/build/rust-nvk/libico_nx_rust_runtime.a,expat,zstd,z,nx,stdc++,m>")
add_library(ico_rhi STATIC
    rhi_backend.c
    rhi_traffic.c
    rhi_ledger.c
    rhi_fold.c)
target_link_libraries(ico_rhi PUBLIC ico_device_table)
target_include_directories(ico_rhi PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(ico_rhi PRIVATE ICO_RHI_HAVE_VK=1)
target_compile_options(ico_rhi PRIVATE ${ICO_SEMANTIC_OPTIONS} ${ICO_PORT_WARNINGS})
target_link_libraries(ico_rhi PUBLIC ico_rhi_vulkan)
add_library(ico_rhi_vk ALIAS ico_rhi)
target_link_options(ico_pc PRIVATE -pthread)
