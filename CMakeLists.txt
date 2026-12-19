cmake_minimum_required(VERSION 3.16)

# -------------------------------
# CMake Setup
# -------------------------------
set(APP_VERSION_MAJOR 0)
set(APP_VERSION_MINOR 0)
set(APP_VERSION_PATCH 1)
set(APP_NAME "Skateboard Summer")
set(target_name "skateboardsummer")

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/bin)
file(MAKE_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})

# -------------------------------
# Toolchain (ZOS_PATH, ZVB_SDK_PATH and ZGDK_PATH are provided by `zde cmake`)
# -------------------------------
set(ZOS_TOOLCHAIN sdcc)
include($ENV{ZOS_PATH}/cmake/zos_init.cmake)

project(${target_name} C ASM)

zos_use(zvb)
find_package(ZVB_SDK REQUIRED)

zos_use(zgdk)
find_package(ZGDK REQUIRED)

# Interpreter for the asset converters in tools/
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# -------------------------------
# Executable
# -------------------------------
add_executable(${target_name}
  src/main.c
  src/assets.c
  src/dma.c
  src/rider.c
  src/scene.c
  src/skater.c
  assets/pipe_profile.c
)

target_include_directories(${target_name} PRIVATE $ENV{ZVB_SDK_PATH}/include)
target_include_directories(${target_name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src)
# pipe_profile.h is generated next to the art by tools/make_scene.py
target_include_directories(${target_name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/assets)
target_link_libraries(${target_name} PUBLIC zvb_gfx zvb_sound zvb_dma zgdk)

# -------------------------------
# Assets
# -------------------------------
# The scene (palette, tile maps, tile set) and the skater frame table are loaded from files at
# runtime. They share one palette, so tools/assets2zeal.py builds them together.
set(SKATER_DIR ${CMAKE_CURRENT_LIST_DIR}/assets/skater)
file(GLOB SKATER_FRAMES CONFIGURE_DEPENDS ${SKATER_DIR}/*.png)
set(SCENE_ZSC ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/scene.zsc)
set(SKATER_ZFR ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/skater.zfr)
add_custom_command(
    OUTPUT ${SCENE_ZSC} ${SKATER_ZFR}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/tools/assets2zeal.py
            --background ${CMAKE_CURRENT_LIST_DIR}/assets/background.png
            --pipe ${CMAKE_CURRENT_LIST_DIR}/assets/pipe.png
            --skater ${SKATER_DIR}
            --scene-out ${SCENE_ZSC} --skater-out ${SKATER_ZFR}
    DEPENDS ${SKATER_FRAMES}
            ${CMAKE_CURRENT_LIST_DIR}/assets/background.png
            ${CMAKE_CURRENT_LIST_DIR}/assets/pipe.png
            ${CMAKE_CURRENT_LIST_DIR}/tools/assets2zeal.py
    COMMENT "Converting scene and skater assets"
    VERBATIM
)
add_custom_target(${target_name}_assets ALL DEPENDS ${SCENE_ZSC} ${SKATER_ZFR})
add_dependencies(${target_name} ${target_name}_assets)
# -------------------------------
# Convert to binary
# -------------------------------
zos_add_outputs(${target_name})
