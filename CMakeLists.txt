cmake_minimum_required(VERSION 3.20)
project(millennium C CXX)

set(CMAKE_C_STANDARD 11)

# Release pin for lobby matching. Release builds stamp the VERSION file so two
# peers can prove they are the same build; everything else stamps "dev".
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" _GAME_VER_RAW)
string(STRIP "${_GAME_VER_RAW}" GAME_RELEASE_VERSION)
set(SNESRECOMP_BUILD_VERSION "" CACHE STRING
    "Lobby release pin (empty = Release uses VERSION, else dev)")
if(SNESRECOMP_BUILD_VERSION STREQUAL "")
    get_property(_is_multi GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(_is_multi)
        set(SNESRECOMP_BUILD_VERSION "$<IF:$<CONFIG:Release>,${GAME_RELEASE_VERSION},dev>")
    elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
        set(SNESRECOMP_BUILD_VERSION "${GAME_RELEASE_VERSION}")
    else()
        set(SNESRECOMP_BUILD_VERSION "dev")
    endif()
endif()

set(SNESRECOMP_ROOT "${CMAKE_SOURCE_DIR}/snesrecomp" CACHE PATH
    "Path to the snesrecomp checkout used by this game")
if(NOT EXISTS "${SNESRECOMP_ROOT}/runner/runner.cmake")
    message(FATAL_ERROR
        "snesrecomp missing at ${SNESRECOMP_ROOT}.\n"
        "Run: python3 tools/fetch_framework.py")
endif()
# Mod packages are part of every project, not an option. The launcher's Mods
# page, the .snesmod loader, the trusted-plugin registry and netplay's mod-set
# gate all hang off this one switch; a build without it cannot exchange mods
# with a peer that has them, and the framework says so at every lobby init.
# Must precede the include: runner.cmake reads it to add the loader sources.
set(SNESRECOMP_ENABLE_MODS ON CACHE BOOL
    "Mod package loader + trusted plugins (required for every title)" FORCE)
# Optimize fully unless told otherwise. The framework's own default, "quick"
# (-O1), is for its engineering builds, and neither its setup program nor our
# release workflow asks for another. Must precede the include as well.
set(SNESRECOMP_BUILD_PROFILE release CACHE STRING
    "release: -O3, for players; quick: -O1, compiles faster")
include(${SNESRECOMP_ROOT}/runner/runner.cmake)
include(cmake/patch_framework.cmake)

set(MIL_SOURCES
    ${SNESRECOMP_RUNNER_SOURCES}
    src/main.c
    src/host_contract.c
    src/game_rtl.c
    src/config/options.c
    src/config/runtime_config.c
    src/rom/accept.c
    src/rom/release.c
    src/gfx/hd_sprites.c
    src/gfx/layers.c
    src/gfx/soften.c
    src/gfx/unpack.c
    src/gfx/world_picture.c
    src/patches/block_move.c
    src/patches/demon_memory.c
    src/patches/game_state.c
    src/patches/auto_walk.c
    src/patches/gameplay.c
    src/patches/messages.c
    src/patches/quick_heal.c
    src/patches/roster.c
    src/patches/bugfixes.c
    src/patches/difficulty.c
    src/patches/limits.c
    src/patches/nuzlocke.c
    src/patches/randomizer.c
    src/patches/run.c
    src/patches/save_file.c
    src/patches/state_tail.c
    src/patches/tap.c
    src/patches/tasks.c
    src/patches/world_memory.c
    src/game/ask.c
    src/game/battle.c
    src/game/demons.c
    src/game/describe.c
    src/game/difficulty.c
    src/game/enemy_mind.c
    src/game/forecast.c
    src/game/trial.c
    src/game/foresight.c
    src/game/foresight_cpu.c
    src/game/fusion.c
    src/game/gear.c
    src/game/machine.c
    src/game/machine_cpu.c
    src/game/journal.c
    src/game/pictures.c
    src/game/screen_art.c
    src/game/places.c
    src/game/outdoors.c
    src/game/sandbox_save.c
    src/remaster/card_pictures.c
    src/remaster/cards.c
    src/remaster/classic.c
    src/remaster/hints.c
    src/remaster/hud.c
    src/remaster/icons.c
    src/remaster/attack.c
    src/remaster/book.c
    src/remaster/log.c
    src/remaster/lower.c
    src/remaster/map.c
    src/remaster/demon.c
    src/remaster/demon_pages.c
    src/remaster/fight.c
    src/remaster/files.c
    src/remaster/fuse.c
    src/remaster/goal_page.c
    src/remaster/map_page.c
    src/remaster/names.c
  src/remaster/naming.c
    src/remaster/notice.c
    src/remaster/page.c
    src/remaster/portrait.c
    src/remaster/remaster.c
    src/remaster/status.c
    src/remaster/toast.c
    src/remaster/wear.c
    src/remaster/windows.c
    src/remaster/world_page.c
    src/remaster/options.c
    src/remaster/original.c
    src/remaster/outdoors.c
    src/remaster/paint.c
    src/remaster/scenery.c
    src/remaster/skin.c
    src/script/file.c
    src/script/message.c
    src/script/pages.c
    src/script/patch_file.c
    src/script/patch_text.c
    src/ui/achievements.c
    src/ui/canvas.c
    src/ui/capture.c
    src/ui/controls.c
    src/ui/deeds.c
    src/ui/discord.c
    src/ui/menufont.c
    src/ui/menu_pad.c
    src/ui/music.c
    src/ui/sounds.c
    src/ui/overlay.c
    src/ui/presence.c
    src/ui/script.c
    src/ui/script_choice.c
    src/ui/settings_menu.c
    src/ui/sign_in.c
    src/ui/narrate.c
    src/ui/sandbox.c
    src/ui/speech.c
    src/ui/speed.c
    src/ui/text.c
    src/ui/text_layer.c
    src/ui/status_words.c
    src/ui/box.c
    src/ui/names.c
    src/ui/window_icon.c
)
if(SNESRECOMP_SETUP_HOST)
    list(APPEND MIL_SOURCES src/setup.c)
endif()
if(ANDROID)
    list(APPEND MIL_SOURCES src/ui/android.c src/ui/app_files.c) # in place of second_window.c
    # The app (android/) loads the game as a library.
    add_library(millennium SHARED ${MIL_SOURCES})
    set_target_properties(millennium PROPERTIES OUTPUT_NAME main)
    target_link_libraries(millennium PRIVATE android log)
else()
    add_executable(millennium ${MIL_SOURCES} src/ui/second_window.c)
    if(WIN32)
        target_sources(millennium PRIVATE src/millennium.rc)
    endif()
endif()

# ROM identity. rom_identity.txt names the game and its first release for the
# framework's tools. recomp/releases.inc has the digests of all three releases,
# for the program and for ours. tests/test_releases.py holds them together.
snesrecomp_rom_identity(millennium ${CMAKE_SOURCE_DIR}/rom_identity.txt)

# Generated recompiler output. Not committed: it is derived from a copyrighted
# ROM, so every developer regenerates it locally from their own copy -- and a
# release does not ship it either. With -DSNESRECOMP_SETUP_HOST=ON and an empty
# src/gen/, this builds the SETUP HOST instead: the same executable minus the
# recompiled code, whose only path is the launcher's Generate & rebuild wizard.
# That is what release zips contain; the player's machine produces the
# playable binary from their own ROM. Without the option an empty src/gen/ is
# still a hard error (the framework owns the message).
set(MIL_GEN_DIR "${CMAKE_SOURCE_DIR}/src/gen" CACHE PATH
    "Generated C from tools/regen.sh; use its --out-dir to keep it elsewhere")
if(EXISTS "${MIL_GEN_DIR}/dispatch_v2.c" AND NOT EXISTS "${MIL_GEN_DIR}/built_from_v2.c")
  message(FATAL_ERROR "The generated code in ${MIL_GEN_DIR} is older than this source. Run tools/regen.sh again.")
endif()
snesrecomp_target_generated_code(millennium ${MIL_GEN_DIR})

# The mod catalog. The framework stages these packages beside the executable, on
# every build of it. See mods/preloaded/README.md.
snesrecomp_target_mod_catalog(millennium ${CMAKE_SOURCE_DIR}/mods/preloaded)
snesrecomp_target_stage_dir(millennium ${CMAKE_SOURCE_DIR}/translations translations)
snesrecomp_target_stage_dir(millennium ${CMAKE_SOURCE_DIR}/fonts fonts)
snesrecomp_target_stage_dir(millennium ${CMAKE_SOURCE_DIR}/assets/icons icons)

target_include_directories(millennium PRIVATE
    ${SNESRECOMP_RUNNER_INCLUDE_DIRS}
    ${SNESRECOMP_ROOT}/runner/src/snes  # for the corrected copy
    # common_rtl.c includes "config.h": the desktop key-map / Config contract
    # the framework host supplies (snesrecomp_target_desktop_host below).
    ${SNESRECOMP_ROOT}/runner/src/desktop
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/recomp
)
target_link_libraries(millennium PRIVATE ${SNESRECOMP_RUNNER_LIBRARIES})

# Achievements of RecompLauncher and of RetroAchievements, see src/ui/achievements.c. Under a license of its own.
set(RL_ACH_RETROACHIEVEMENTS ON CACHE BOOL "RetroAchievements, in casual mode" FORCE)
add_subdirectory(libs/recomp-achievements/sdk EXCLUDE_FROM_ALL)
target_link_libraries(millennium PRIVATE rl_achievements)

# The number of Millennium's application at Discord, https://discord.com/developers/applications. It is no secret.
# If it is empty there is no Discord status, see src/ui/discord.h. Not a cache entry: an old build folder would keep the old one.
if(NOT DEFINED MILLENNIUM_DISCORD_APPLICATION)
    if(DEFINED MIL_DISCORD_APPLICATION)
        set(MILLENNIUM_DISCORD_APPLICATION "${MIL_DISCORD_APPLICATION}")
    else()
        set(MILLENNIUM_DISCORD_APPLICATION "1588754245987995680")
    endif()
endif()
if(MILLENNIUM_DISCORD_APPLICATION)
    target_compile_definitions(millennium PRIVATE MILLENNIUM_DISCORD_APPLICATION="${MILLENNIUM_DISCORD_APPLICATION}")
endif()
target_compile_definitions(millennium PRIVATE
    SNES_GAME_VERSION="${SNESRECOMP_BUILD_VERSION}"
    SNES_GAME_TITLE="Millennium"
)
snesrecomp_target_sdl(millennium)

# The desktop host: launcher flow, ROM resolution, config.ini + [KeyMap],
# window + SDL/OpenGL presenters, audio, gamepads, the save-state browser and
# rewind filmstrip, the pacing clock, crash handlers and the post-mortem
# report. src/main.c is the shim that names this title and supplies its
# hooks; the host is the framework's and improves with its pin.
# Add TIER2 once this port reads the interpreter-gap manifest after each run.
snesrecomp_target_desktop_host(millennium)
# rom.cfg (the ROM the wizard set this project up from; git-ignored) is
# staged beside the executable when none is there yet, so the first launch
# opens on that dump rather than asking for one.
snesrecomp_target_rom_cache(millennium)

# Shared Dear ImGui pre-boot launcher (ROM picker, verification, display /
# audio / input settings). Self-contained: it brings its own ImGui, GL link and
# staged assets, and defines RECOMP_LAUNCHER so src/main.c compiles its GUI path.
set(RECOMP_UI_ROOT "${CMAKE_SOURCE_DIR}/recomp-ui" CACHE PATH
    "Root directory of the recomp-ui launcher repo" FORCE)
if(NOT EXISTS "${RECOMP_UI_ROOT}/recomp_ui.cmake")
    message(FATAL_ERROR
        "recomp-ui missing at ${RECOMP_UI_ROOT}.\n"
        "Run: python3 tools/fetch_framework.py")
endif()
include(${RECOMP_UI_ROOT}/recomp_ui.cmake)
# BOXART stages launcher_assets/img/boxart.tga beside the exe; the launcher
# shows assets/img/boxart.tga by default. EXISTS-guarded in recomp_ui.cmake,
# so this configures cleanly before any art is fetched.
recomp_target_launcher_ui(millennium CONSOLE snes
    BOXART "${CMAKE_SOURCE_DIR}/launcher_assets/img/boxart.tga"
    BRAND "${CMAKE_SOURCE_DIR}/launcher_assets/img/brand_game.tga")
mil_correct_host(millennium)
if(ANDROID)
    mil_correct_launcher(millennium)
endif()

# Generate & rebuild from inside the launcher: pick ROM -> recompile locally
# -> cmake --build -> relaunch. The implementation is the framework's; this
# project contributes no configuration (snesrecomp_codegen_host_autowire in
# src/main.c). recomp-ui/src is on the include path because the host speaks
# RecompLauncherCGameInfo.
target_sources(millennium PRIVATE
    ${SNESRECOMP_ROOT}/host/snesrecomp_codegen_host.c)
target_include_directories(millennium PRIVATE
    ${SNESRECOMP_ROOT}/host
    ${RECOMP_UI_ROOT}/src
    ${RECOMP_UI_ROOT}/src/third_party)
mil_correct_setup(millennium)
# Tells the setup program of an update that the finished game is still the old one: see mil_correct_setup.
if(EXISTS "${CMAKE_SOURCE_DIR}/SOURCE_REVISIONS")
    add_custom_command(TARGET millennium POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy
        "${CMAKE_SOURCE_DIR}/SOURCE_REVISIONS" "$<TARGET_FILE_DIR:millennium>/SOURCE_REVISIONS" VERBATIM)
endif()

# Netplay is not built into this target.
# No multitap: two seats, one controller per port.
