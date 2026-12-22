cmake_minimum_required(VERSION 3.16)
project(sonic1_native C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# nativemd: the submodule at the repository root by default.
set(NATIVEMD_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../nativemd" CACHE PATH "nativemd source tree")
set(NMD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(${NATIVEMD_DIR} nativemd EXCLUDE_FROM_ALL)

# The decompiled game: one file per area of the disassembly, plus the routine table.
add_library(sonic1 STATIC ../common/math.c ../common/z80boot.c ../common/decomp.c ../common/plc.c ../common/obj.c ../common/collide.c ../common/definitive.c src/objects.c src/animate.c src/obj_ghz.c src/collision.c src/rings.c src/solid.c src/items.c src/probes.c src/loop.c src/react.c src/sonic.c src/level.c src/sprites.c src/scroll.c src/hud.c src/bridge.c src/draw.c src/vblank.c src/mainloop.c src/levelload.c src/screen.c src/titlecard.c src/screens.c src/titlescreen.c src/obj_destroy.c src/obj_scenery.c src/obj_platform.c src/obj_ledge.c src/obj_lamp.c src/obj_shield.c src/aniart.c src/obj_signpost.c src/obj_gotcard.c src/obj_swing.c src/obj_bonus.c src/dle.c src/boot.c src/sound.c src/sound_core.c src/sound_play.c src/lzwater.c src/obj_water.c src/obj_lz.c src/obj_sbz.c src/obj_prison.c src/obj_boss.c src/obj_mz.c src/obj_syz.c src/obj_slz.c src/obj_scrap.c src/obj_gameover.c src/ss.c src/obj_ss.c src/obj_ssresult.c src/cont.c src/ending.c src/credits.c src/z80prog.c src/debug.c src/mods.c src/sonic_sprites.c src/routines.c)
target_include_directories(sonic1 PUBLIC src ${CMAKE_CURRENT_SOURCE_DIR}/../common)
target_link_libraries(sonic1 PUBLIC nativemd)
target_compile_options(sonic1 PRIVATE -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror)

# Per-routine suites (oracle vs C on state files) and hybrid runs (C + original code).
add_executable(s1-suite src/suite_main.c)
target_link_libraries(s1-suite PRIVATE sonic1 nmd_harness)
add_executable(s1-hybrid src/hybrid_main.c)
target_link_libraries(s1-hybrid PRIVATE sonic1 nmd_harness)
# The DAC driver alone, from a script: its C against the original program (scripts/dac.py).
add_executable(s1-dac src/dac_main.c ../common/z80bench.c)
target_link_libraries(s1-dac PRIVATE sonic1 nmd_harness)
add_executable(s1-oracle src/oracle_main.c)          # the oracle with Sonic 1's Z80 programs
target_link_libraries(s1-oracle PRIVATE sonic1 nmd_harness)

# Play it (desktop window; only when nativemd found SDL2).
if(TARGET nmd_sdl)
    add_executable(s1-play src/play_main.c)
    target_link_libraries(s1-play PRIVATE sonic1 nmd_sdl)
    if(EMSCRIPTEN)                              # for the page (web/build.sh)
        include(../web/web.cmake)
        web_player(s1-play sonic1)
    endif()
endif()

# The nativemd tools the scripts use.
add_custom_target(s1-tools ALL DEPENDS nmd-oracle nmd-hybrid nmd-statefuzz nmd-tracediff nmd-statediff nmd-disasm)
