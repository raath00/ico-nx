# Real upstream RHI with a directly linked NVK driver and native VI surface.
enable_language(CXX)
set(MESA_SWITCH_SDK "${ICONX_ROOT}/build/mesa-switch-audit/artifact/opt/devkitpro/portlibs/switch")
set(CMAKE_LINK_GROUP_USING_RESCAN "LINKER:--start-group" "LINKER:--end-group")
set(CMAKE_LINK_GROUP_USING_RESCAN_SUPPORTED TRUE)
add_library(ico_rhi_vulkan STATIC rhi_driver_version.c vk/vk_cmd.c vk/vk_device.c
    vk/vk_memory.c vk/vk_pipeline.c vk/vk_present_mode.c vk/vk_resource.c vk/vk_swapchain.c)
target_include_directories(ico_rhi_vulkan PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    PRIVATE "${MESA_SWITCH_SDK}/include" "${ICONX_ROOT}/game")
target_compile_definitions(ico_rhi_vulkan PRIVATE RHI_BACKEND_PREFIX=vk ICO_RHI_STATIC_NX=1 ICO_RHI_NX_CACHE_FS=1)
target_compile_options(ico_rhi_vulkan PRIVATE ${ICO_SEMANTIC_OPTIONS} ${ICO_PORT_WARNINGS})
target_link_libraries(ico_rhi_vulkan PUBLIC
    "$<LINK_GROUP:RESCAN,${MESA_SWITCH_SDK}/lib/libvulkan.a,${ICONX_ROOT}/build/rust-nvk/libico_nx_rust_runtime.a,expat,zstd,z,nx,stdc++,m>")
add_library(ico_rhi STATIC rhi_backend.c)
target_include_directories(ico_rhi PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(ico_rhi PRIVATE ICO_RHI_HAVE_VK=1)
target_compile_options(ico_rhi PRIVATE ${ICO_SEMANTIC_OPTIONS} ${ICO_PORT_WARNINGS})
target_link_libraries(ico_rhi PUBLIC ico_rhi_vulkan)
add_library(ico_rhi_vk ALIAS ico_rhi)
target_link_options(ico_pc PRIVATE -pthread)
