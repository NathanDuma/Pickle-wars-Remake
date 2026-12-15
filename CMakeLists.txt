cmake_minimum_required(VERSION 3.16)
project(OpenPickleWars C)

# ---------------------------------------------------------------------------
# Portable core: C11, warnings on. Must stay free of SDL and libultra.
# ---------------------------------------------------------------------------
add_library(pwcore STATIC
    src/core/pw_bytes.c
    src/core/pw_arena.c
    src/core/pw_spr.c
    src/core/pw_level.c
    src/core/pw_gfx.c
    src/core/pw_font.c
    src/core/pw_ui.c
    src/core/pw_audio.c
    src/core/pw_music.c
    src/core/pw_cine.c
    src/core/pw_keys.c
    src/core/pw_festive.c
    src/core/pw_lang.c
    src/core/pw_world.c
    src/core/pw_player.c
    src/core/pw_items.c
    src/core/pw_platforms.c
    src/core/pw_monsters.c
    src/core/pw_play.c
    src/core/pw_play_level.c
    src/core/pw_play_modal.c
    src/core/pw_play_menu.c
    src/core/pw_play_save.c
    src/core/pw_play_cheat.c
    src/core/pw_play_cine.c
    src/core/pw_play_draw.c
    src/core/pw_play_debug.c
    src/core/pw_viewer.c
    src/core/pw_main.c
)
target_include_directories(pwcore PUBLIC src/core)
set_target_properties(pwcore PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
if (CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(pwcore PRIVATE -Wall -Wextra -pedantic -Wshadow -Wstrict-prototypes)
endif()

# Platform files may use modern C
set(PW_PAK_SRC src/platform/pak_mem.c)

# ---------------------------------------------------------------------------
# Headless test runner (no dependencies)
# ---------------------------------------------------------------------------
add_executable(pickle_headless src/platform/platform_headless.c src/platform/save_image.c ${PW_PAK_SRC})
target_link_libraries(pickle_headless PRIVATE pwcore)

# Checks of the N64 save image (run by tools/check.py)
add_executable(test_save_image tests/test_save_image.c src/platform/save_image.c)
target_include_directories(test_save_image PRIVATE src/platform)

# Checks of the N64 platform's portable parts (run by tools/check.py)
add_executable(test_n64_logic tests/test_n64_logic.c src/platform/pak_rom.c src/platform/n64/n64_logic.c ${PW_PAK_SRC})
target_include_directories(test_n64_logic PRIVATE src/platform src/core)
target_link_libraries(test_n64_logic PRIVATE pwcore)

# ---------------------------------------------------------------------------
# SDL2 game (Windows / macOS / Linux)
# ---------------------------------------------------------------------------
find_package(SDL2 CONFIG QUIET)
if (NOT SDL2_FOUND)
    find_package(PkgConfig QUIET)
    if (PkgConfig_FOUND)
        pkg_check_modules(SDL2PC QUIET IMPORTED_TARGET sdl2)
    endif()
endif()

if (SDL2_FOUND OR SDL2PC_FOUND)
    add_executable(pickle src/platform/platform_sdl2.c ${PW_PAK_SRC})
    target_link_libraries(pickle PRIVATE pwcore)
    if (WIN32)
        target_link_libraries(pickle PRIVATE winmm)   # MIDI music (midiOut*)
    endif()
    if (TARGET SDL2::SDL2)
        target_link_libraries(pickle PRIVATE SDL2::SDL2)
    else()
        target_link_libraries(pickle PRIVATE PkgConfig::SDL2PC)
    endif()
    # The .exe icon: data/pickle.ico, made from the game's pickle by
    # tools/build_pak.py (build.ps1 builds the pak before this runs).
    if (WIN32 AND EXISTS "${CMAKE_SOURCE_DIR}/data/pickle.ico")
        enable_language(RC)
        file(WRITE "${CMAKE_BINARY_DIR}/pickle.rc" "1 ICON \"${CMAKE_SOURCE_DIR}/data/pickle.ico\"\n")
        target_sources(pickle PRIVATE "${CMAKE_BINARY_DIR}/pickle.rc")
    endif()
    if (MINGW)
        # Static libgcc so pickle.exe runs outside the MSYS2 shell (SDL2.dll is copied below)
        target_link_options(pickle PRIVATE -static-libgcc)
    endif()
    if (WIN32 AND TARGET SDL2::SDL2)
        add_custom_command(TARGET pickle POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL2::SDL2> $<TARGET_FILE_DIR:pickle>)
    endif()
else()
    message(WARNING "SDL2 not found: only pickle_headless will be built")
endif()
