cmake_minimum_required(VERSION 3.22.1)
project(VkLayer_lsfg LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_library(VkLayer_lsfg SHARED
    vk_layer_lsfg.c
    svp/svp_dll_stub.c
    lsfg/lsfg_pacer.c
    svp/svp_chain.c
)

target_include_directories(VkLayer_lsfg PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/lsfg
)

target_compile_definitions(VkLayer_lsfg PRIVATE
    __ANDROID__
    VK_USE_PLATFORM_ANDROID_KHR
)

target_compile_options(VkLayer_lsfg PRIVATE
    -O3
    -ffast-math
    -fvisibility=default
    -Wno-unused-parameter
)

# รองรับ 16 KB Page Size สำหรับ Android 15 / 16
target_link_options(VkLayer_lsfg PRIVATE
    "-Wl,-z,max-page-size=16384"
    "-Wl,--no-undefined"
)

target_link_libraries(VkLayer_lsfg
    log
    m
)
