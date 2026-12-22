cmake_minimum_required(VERSION 3.16)
project(sonic2_native C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# nativemd: the submodule at the repository root by default.
set(NATIVEMD_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../nativemd" CACHE PATH "nativemd source tree")
set(NMD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(${NATIVEMD_DIR} nativemd EXCLUDE_FROM_ALL)

# The decompiled game (s2disasm REV01): one file per area of the disassembly, plus the
# routine table. The 68000 helpers (ccr.h, ops.h) are shared with Sonic 1 (common/).
add_library(sonic2 STATIC ../common/math.c ../common/z80boot.c ../common/decomp.c ../common/plc.c ../common/obj.c ../common/collide.c ../common/definitive.c
            src/collision.c src/probes.c src/sonic.c src/mainloop.c src/routines.c src/vint.c src/boot.c src/sega.c
            src/sound.c src/title.c src/menu.c src/level.c src/objects.c src/sprites.c src/scroll.c src/events.c
            src/bgscroll.c src/objman.c src/rings.c src/players.c
            src/anim.c src/touch.c src/solid.c src/draw.c src/palcycle.c src/dynart.c src/hud.c src/dust.c src/bridge.c src/titlecard.c src/mtzplatform.c src/flipper.c src/tornado.c src/corkscrew.c src/spring.c src/platform18.c src/buzzer.c src/countdown.c src/mechasonic.c src/spikes.c src/breakwall.c src/collapse.c src/steamspring.c src/lostrings.c src/planeswitch.c src/gate.c src/fan.c src/slotcage.c src/hexbumper.c src/crackerclaw.c
            src/coconuts.c src/drawbridge.c src/octus.c src/hpzwaterfall.c src/pinballmode.c src/oozlid.c src/mtzpiston.c src/arrowshooter.c src/flasher.c src/platform19.c src/saucerbumper.c
            src/monitoritem.c src/roundbumper.c src/oil.c src/shellcracker.c src/beltplatform.c src/risingpillar.c src/animal.c
            src/tripleplatform.c src/spintube.c src/leaves.c src/bubbles.c src/springboard.c src/pipespring.c src/rock.c src/chopchop.c src/blueballs.c src/grounder.c
            src/subobjects.c src/fallingpillar.c src/zipline.c src/crawlton.c src/asteron.c src/projectile.c src/nebula.c src/turtloid.c src/bigblock.c src/grabber.c
            src/spiny.c src/mczpillar.c src/invisibleblock.c src/masher.c src/tailstails.c src/teleporter.c src/sshud.c src/ehzwaterfall.c src/button.c
            src/watersurface.c src/ssshadow.c src/vineswitch.c src/conveyor.c src/cpzpylon.c src/spiker.c src/explosion.c src/shield.c src/scenery.c
            src/clouds.c src/propeller.c src/tiltplatform.c src/wallturret.c src/wfzscenery.c src/speedlauncher.c src/breakplating.c src/eggmandez.c src/palswitcher.c
            src/whisp.c src/creditstext.c src/rexon.c src/sol.c src/balkiry.c src/booster.c src/monitor.c src/segalogo.c src/titleintro.c
            src/ssplayer.c src/ssrings.c src/ssmessages.c src/ssstart.c
            src/ring.c src/points.c src/results.c src/signpost.c src/slicer.c src/clucker.c src/smallplatforms.c src/spikedlog.c
            src/seesaw.c src/swing.c src/lavabubble.c src/smashground.c src/risinglava.c src/slidingspikes.c
            src/pushspring.c src/launchers.c src/mtzspikes.c
            src/tileplatforms.c src/pulleyplatform.c src/mczhazards.c src/stairs.c src/starpost.c src/pairplatform.c src/vine.c
            src/arzplatform.c src/plunger.c src/cnzblocks.c src/hangbar.c src/continue.c
            src/aquis.c src/boss.c src/crawl.c src/eggprison.c
            src/htzboss.c src/arzboss.c
            src/ehzboss.c src/mczboss.c
            src/cnzboss.c
            src/mtzboss.c src/oozboss.c
            src/cpzboss.c
            src/wfzboss.c
            src/deatheggrobot.c src/debugmode.c
            src/endingobjects.c
            src/palfade.c src/dma.c src/water.c src/demo.c src/pause.c src/levelframe.c
            src/levelsetup.c
            src/titlecardart.c src/hudart.c
            src/sprites2p.c src/ringsdraw.c
            src/cnzbumpers.c
            src/objman2p.c
            src/slotmachine.c
            src/endgame.c
            src/ssmode.c src/sstrack.c
            src/continuescreen.c src/vsresults.c src/menus.c
            src/sounddriver.c src/z80prog.c src/smps.c src/mods.c src/seethrough.c src/sonic_sprites.c)
target_include_directories(sonic2 PUBLIC src ${CMAKE_CURRENT_SOURCE_DIR}/../common)
target_link_libraries(sonic2 PUBLIC nativemd)
target_compile_options(sonic2 PRIVATE -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror)

# Per-routine suites (oracle vs C on state files) and hybrid runs (C + original code).
add_executable(s2-suite src/suite_main.c)
target_link_libraries(s2-suite PRIVATE sonic2 nmd_harness)
add_executable(s2-hybrid src/hybrid_main.c)
target_link_libraries(s2-hybrid PRIVATE sonic2 nmd_harness)
# What the host's pause menu gets from the game (menu.c), for a saved state.
add_executable(s2-menu src/menu_main.c)
target_link_libraries(s2-menu PRIVATE sonic2 nmd_harness)

# The sound driver alone, from a script: its C against the original program (scripts/smps.py).
add_executable(s2-smps src/smps_main.c ../common/z80bench.c)
target_link_libraries(s2-smps PRIVATE sonic2 nmd_harness)

# Play it (desktop window; only when nativemd found SDL2).
if(TARGET nmd_sdl)
    add_executable(s2-play src/play_main.c src/play.c)
    target_link_libraries(s2-play PRIVATE sonic2 nmd_sdl)
    if(EMSCRIPTEN)                              # for the page (web/build.sh)
        include(../web/web.cmake)
        web_player(s2-play sonic2)
    endif()
    if(APPLE)                                   # the app's program (scripts/app_macos.sh)
        enable_language(OBJC)
        add_executable(s2-app EXCLUDE_FROM_ALL app/main.m src/play.c)
        target_compile_options(s2-app PRIVATE $<$<COMPILE_LANGUAGE:OBJC>:-fobjc-arc>)
        target_link_libraries(s2-app PRIVATE sonic2 nmd_sdl "-framework Cocoa")
    endif()
endif()

# The nativemd tools the scripts use.
add_custom_target(s2-tools ALL DEPENDS nmd-oracle nmd-hybrid nmd-statefuzz nmd-tracediff nmd-statediff nmd-disasm)
