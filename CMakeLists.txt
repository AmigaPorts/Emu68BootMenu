# SPDX-License-Identifier: MPL-2.0
cmake_minimum_required(VERSION 3.14.0)
project(Emu68BootMenu LANGUAGES C VERSION 0.4)

set(CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")

include(CPM-init)

get_verstring(VERSTRING)

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${CMAKE_SOURCE_DIR}/install" CACHE PATH "Install path" FORCE)
endif()

# Only the pre-DOS device selection needs to survive the warm reboot.
add_executable(Emu68BootOnce src/once.c)
target_include_directories(Emu68BootOnce PRIVATE include/internal)
target_compile_options(Emu68BootOnce PRIVATE -Os -mpcrel -ffreestanding -fno-builtin -Wall -Wextra -Werror)
target_link_options(Emu68BootOnce PRIVATE -nostdlib -nostartfiles
    "-Wl,-T${CMAKE_CURRENT_SOURCE_DIR}/once.lds")
set_property(TARGET Emu68BootOnce APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/once.lds")
add_custom_command(TARGET Emu68BootOnce POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary -j .text "$<TARGET_FILE:Emu68BootOnce>"
    VERBATIM)
bin_to_header(Emu68BootOnce)

add_executable(Emu68BootMenu src/main.c src/config.c src/boot.c)
target_include_directories(Emu68BootMenu PRIVATE include/internal "${CMAKE_CURRENT_BINARY_DIR}")
add_dependencies(Emu68BootMenu Emu68BootOnce_header)
target_compile_definitions(Emu68BootMenu PRIVATE VERSION_STRING="${VERSTRING}")
target_compile_options(Emu68BootMenu PRIVATE -mcrt=nix20 -Os -Wall -Wextra -Werror)
target_link_options(Emu68BootMenu PRIVATE -mcrt=nix20 -s)

add_project_info(
    "Choose an AmigaOS boot path with Intuition"
    "marlon@amigadev.com (Marlon Beijer)"
    "util/boot"
    "m68k-amigaos"
)
add_aminet_readme_generator(Emu68BootMenu "Emu68BootMenu.readme")

install(FILES README.md LICENSE Emu68BootMenu.conf.example DESTINATION Emu68BootMenu)
install(TARGETS Emu68BootMenu RUNTIME DESTINATION C)
