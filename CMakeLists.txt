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
  src/skater.c
)

target_include_directories(${target_name} PRIVATE $ENV{ZVB_SDK_PATH}/include)
target_include_directories(${target_name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src)
target_link_libraries(${target_name} PUBLIC zvb_gfx zvb_sound zvb_dma zgdk)

# -------------------------------
# Assets
# -------------------------------
# Skater frame table (loaded into RAM pages at runtime) and its palette (embedded)
set(SKATER_DIR ${CMAKE_CURRENT_LIST_DIR}/assets/skater)
file(GLOB SKATER_FRAMES CONFIGURE_DEPENDS ${SKATER_DIR}/*.png)
set(SKATER_ZFR ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/skater.zfr)
set(SKATER_ZTP ${CMAKE_BINARY_DIR}/assets/skater.ztp)
add_custom_command(
    OUTPUT ${SKATER_ZFR} ${SKATER_ZTP}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/assets
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/tools/frames2zeal.py
            -i ${SKATER_DIR} -o ${SKATER_ZFR} -p ${SKATER_ZTP}
    DEPENDS ${SKATER_FRAMES} ${CMAKE_CURRENT_LIST_DIR}/tools/frames2zeal.py
    COMMENT "Converting skater frames"
    VERBATIM
)
add_custom_target(${target_name}_skater_asset ALL DEPENDS ${SKATER_ZFR} ${SKATER_ZTP})
add_dependencies(${target_name} ${target_name}_skater_asset)

# Tilesets and tilemaps will use gif2zeal() and tiled2zeal() from the Video Board SDK

# -------------------------------
# Convert to binary
# -------------------------------
zos_add_outputs(${target_name})
