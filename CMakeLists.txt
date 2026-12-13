# SPDX-License-Identifier: MPL-2.0
cmake_minimum_required(VERSION 3.14.0)
project(Emu68BootMenu LANGUAGES C VERSION 0.1)

set(CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")

include(CPM-init)

get_verstring(VERSTRING)

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${CMAKE_SOURCE_DIR}/install" CACHE PATH "Install path" FORCE)
endif()

add_executable(Emu68BootMenu src/main.c)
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

install(FILES README.md LICENSE DESTINATION Emu68BootMenu)
install(TARGETS Emu68BootMenu RUNTIME DESTINATION C)
