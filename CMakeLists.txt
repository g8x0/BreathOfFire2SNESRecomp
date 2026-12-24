cmake_minimum_required(VERSION 3.20)
project(BreathOfFire2SNESRecomp C CXX)

# The toolchain keeps its libraries (zlib among them) in deps/, beside bin/. Looked in after the builder's own places.
get_filename_component(_bof2_toolchain_deps "${CMAKE_C_COMPILER}/../../deps" ABSOLUTE)
if(IS_DIRECTORY "${_bof2_toolchain_deps}/include")
    list(APPEND CMAKE_PREFIX_PATH "${_bof2_toolchain_deps}")
endif()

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
        "snesrecomp submodule missing at ${SNESRECOMP_ROOT}.\n"
        "Run: git submodule update --init --recursive")
endif()
# Mod packages are part of every project, not an option. The launcher's Mods
# page, the .snesmod loader, the trusted-plugin registry and netplay's mod-set
# gate all hang off this one switch; a build without it cannot exchange mods
# with a peer that has them, and the framework says so at every lobby init.
# Must precede the include: runner.cmake reads it to add the loader sources.
set(SNESRECOMP_ENABLE_MODS ON CACHE BOOL
    "Mod package loader + trusted plugins (required for every title)" FORCE)
if(NOT WIN32)
    # scripts/package_android.sh and package_linux.sh take only a release build; the engine's own default is the shorter
    # "quick" compile. The engine's find_package(CURL) is skipped: the libcurl of cmake/archipelago.cmake serves both, and
    # a Linux player's distribution need not match the builder's.
    set(SNESRECOMP_BUILD_PROFILE release CACHE STRING "quick: shorter compile; release: optimized player build")
    include(cmake/portable_deps.cmake)
    set(CMAKE_DISABLE_FIND_PACKAGE_CURL ON)
    # libGL.so.1 is on every desktop; libOpenGL.so.0 is a package of its own that Debian and Ubuntu may lack.
    set(OpenGL_GL_PREFERENCE LEGACY)
endif()
include(${SNESRECOMP_ROOT}/runner/runner.cmake)

if(ANDROID)
    # SDLActivity loads the game as libmain.so.
    add_library(BreathOfFire2SNESRecomp SHARED)
    set_target_properties(BreathOfFire2SNESRecomp PROPERTIES OUTPUT_NAME main)
    # 16 KB memory pages (Android 15 and newer devices).
    target_link_options(BreathOfFire2SNESRecomp PRIVATE -Wl,-z,max-page-size=16384)
else()
    add_executable(BreathOfFire2SNESRecomp)
endif()
# snes_report_panel.h uses size_t without <stddef.h>, and glibc's headers do not bring it in. Goes when the engine has it.
foreach(_source IN LISTS SNESRECOMP_RUNNER_SOURCES)
    if(_source MATCHES "/snes_report_panel[.]c$" AND CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
        set_source_files_properties(${_source} PROPERTIES COMPILE_OPTIONS "SHELL:-include stddef.h")
    endif()
endforeach()
target_sources(BreathOfFire2SNESRecomp PRIVATE
    ${SNESRECOMP_RUNNER_SOURCES}
    src/main.c
    src/host_contract.c
    src/game_rtl.c
    src/gen_stubs.c
    src/bof2_playtest.c
    src/bof2_report.c
    src/bof2_testtools.c
    src/bof2_system.c
    src/bof2_fixes.c
    src/bof2_signin.c
    src/bof2_options.c
    src/bof2_lang.c
    src/bof2_romedit.c
    src/bof2_text.c
    src/bof2_confirm.c
    src/bof2_run.c
    src/bof2_battles.c
    src/bof2_party.c
    src/bof2_rewards.c
    src/bof2_share.c
    src/bof2_stats.c
    src/bof2_uncap.c
    src/bof2_balance.c
    src/bof2_balance_data.c
    src/bof2_names_data.c
    src/bof2_icons.c
    src/bof2_oldstates.c
    src/bof2_definitive.c
    src/bof2_flash.c
    src/bof2_panel.c
    src/bof2_enemyhp.c
    src/bof2_menuinfo.c
    src/bof2_notes.c
    src/bof2_gba.c
    src/bof2_gbaui.c
    src/bof2_bag.c
    src/bof2_wave.c
    src/bof2_battle_sides.c
    src/bof2_widescreen.c
    src/bof2_gamedata.c
    src/bof2_fieldguide.c
    src/bof2_fieldguide_ui.c
    src/bof2_guide_town.c
    src/bof2_ini.c
    src/bof2_toast.c
    src/bof2_ap.c
    src/bof2_ap_net.c
    src/bof2_rando.c
    src/bof2_rando_gen.c
    src/bof2_saveslots.c
    src/bof2_battlespeed.c
    src/bof2_lifetime.c
    src/bof2_statspanel.c
    src/bof2_timer.c
    src/bof2_mouse.c
    src/bof2_motion.c
    src/bof2_palette.c
    src/bof2_jukebox.c
    src/bof2_sound.c
    src/bof2_music.c
    src/bof2_ffaudio.c
    src/bof2_tts.c
    src/bof2_touch.c
    $<$<PLATFORM_ID:Android>:src/bof2_stb.c>
)

# The IPS and BPS reader for translations from the player's own patch (src/bof2_lang.c).
snesrecomp_target_content_packs(BreathOfFire2SNESRecomp)

# Developer test tools (src/bof2_testtools.c, tools/playtest/README.md): off in every player build.
option(BOF2_TEST_TOOLS "Developer test tools: force a battle, mark a spot. Never in a release" OFF)
target_compile_definitions(BreathOfFire2SNESRecomp PRIVATE BOF2_TEST_TOOLS=$<BOOL:${BOF2_TEST_TOOLS}>)
if(BOF2_TEST_TOOLS)
    # Sign-in tests talk to a server on this PC, never to the real site (src/bof2_signin.c).
    target_link_options(BreathOfFire2SNESRecomp PRIVATE -Wl,--wrap=rc_client_create)
endif()

# The randomizer's self-test: every option combination over many seeds, on the player's own ROM (docs/RANDOMIZER.md):
# cmake --build build --target bof2_rando_check && build/bof2_rando_check <rom> --seeds 5000
add_executable(bof2_rando_check EXCLUDE_FROM_ALL tools/rando/check.c src/bof2_rando_gen.c src/bof2_icons.c)
target_compile_definitions(bof2_rando_check PRIVATE BOF2_NO_GAME)
target_include_directories(bof2_rando_check PRIVATE src)

# Exe icon (Explorer, taskbar and the SDL window; our own art, assets/icons/README.md) and the version number in the
# file properties.
if(WIN32)
    enable_language(RC)
    set(BOF2_ICON "${CMAKE_SOURCE_DIR}/assets/icons/bof2-game.ico")
    string(REGEX MATCHALL "[0-9]+" _ver_parts "${GAME_RELEASE_VERSION}.0.0.0")
    list(SUBLIST _ver_parts 0 4 _ver_parts)
    list(JOIN _ver_parts "," BOF2_VERSION_COMMAS)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/VERSION")
    configure_file(assets/icons/bof2-game.rc.in "${CMAKE_BINARY_DIR}/bof2-game.rc" @ONLY)
    target_sources(BreathOfFire2SNESRecomp PRIVATE "${CMAKE_BINARY_DIR}/bof2-game.rc")
endif()

# ROM identity. rom_identity.txt is the one place the digests live: the build
# turns it into snesrecomp_rom_identity.h (SNESRECOMP_ROM_EXPECTED_SHA256 and
# friends) for src/main.c, and tools/regen.sh, scripts/package_release.sh and
# the release workflow read the same file. A revision bump is one edit there.
snesrecomp_rom_identity(BreathOfFire2SNESRecomp ${CMAKE_SOURCE_DIR}/rom_identity.txt)

# Generated recompiler output. Not committed: it is derived from a copyrighted
# ROM, so every developer regenerates it locally from their own copy -- and a
# release does not ship it either. With -DSNESRECOMP_SETUP_HOST=ON and an empty
# src/gen/, this builds the SETUP HOST instead: the same executable minus the
# recompiled code, whose only path is the launcher's Generate & rebuild wizard.
# That is what release zips contain; the player's machine produces the
# playable binary from their own ROM. Without the option an empty src/gen/ is
# still a hard error (the framework owns the message).
snesrecomp_target_generated_code(BreathOfFire2SNESRecomp ${CMAKE_SOURCE_DIR}/src/gen)

# The mod catalog. This names WHERE the packages are; the framework owns the
# layout they are staged into beside the executable, and stages them on every
# build OF THE EXECUTABLE -- including the launcher's own Generate & rebuild on
# a player's machine, which builds only this target and would skip a sibling
# ALL target. mods/preloaded/packages/ holds reviewed, default-disabled
# packages; players install .snesmod archives through the launcher.
# snesrecomp/docs/MOD_PACKAGES.md.
#
# It used to be `snesrecomp_target_stage_dir(... ${CMAKE_SOURCE_DIR}/mods mods)`
# -- the destination spelled per title, which is how three ports in the same
# workspace ended up shipping an empty Mods page and nothing said so. Declaring
# it is now also enforced: a project with packages that never calls this fails
# to configure.
snesrecomp_target_mod_catalog(BreathOfFire2SNESRecomp ${CMAKE_SOURCE_DIR}/mods/preloaded)
# The toolkit's GLSL presets (CRT, LCD, sharp pixels, xBRZ, HQx) beside the exe in assets/shaders, with their
# licences. Picked in the launcher (Filters) and in the Esc menu.
snesrecomp_target_shader_presets(BreathOfFire2SNESRecomp)
# RetroArch slang presets (CRT-Royale, crt-guest-advanced, crt-geom, crt-easymode, ScaleFX, Blargg NTSC) through
# librashader: only with -DSNESRECOMP_LIBRASHADER=ON and after tools/shaders/fetch_slang.sh has filled third_party/
# (third-party files, not committed).
set(BOF2_SLANG_DIR ${CMAKE_SOURCE_DIR}/third_party/slang-shaders)
set(BOF2_LIBRASHADER_DIR ${CMAKE_SOURCE_DIR}/third_party/librashader)
if(SNESRECOMP_LIBRASHADER AND EXISTS ${BOF2_SLANG_DIR}/crt AND EXISTS ${BOF2_LIBRASHADER_DIR}/librashader.dll)
    file(GLOB BOF2_SLANG_WRAPPERS ${CMAKE_SOURCE_DIR}/assets/shaders-slang/*.slangp)
    set(_shaders $<TARGET_FILE_DIR:BreathOfFire2SNESRecomp>/assets/shaders)
    add_custom_command(TARGET BreathOfFire2SNESRecomp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOF2_SLANG_DIR}/crt ${_shaders}/slang-shaders/crt
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOF2_SLANG_DIR}/blurs ${_shaders}/slang-shaders/blurs
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOF2_SLANG_DIR}/edge-smoothing ${_shaders}/slang-shaders/edge-smoothing
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOF2_SLANG_DIR}/ntsc ${_shaders}/slang-shaders/ntsc
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOF2_SLANG_DIR}/include ${_shaders}/slang-shaders/include
        COMMAND ${CMAKE_COMMAND} -E copy ${BOF2_SLANG_DIR}/stock.slang ${BOF2_SLANG_DIR}/README.md ${_shaders}/slang-shaders/
        COMMAND ${CMAKE_COMMAND} -E copy ${BOF2_SLANG_WRAPPERS} ${_shaders}/
        COMMAND ${CMAKE_COMMAND} -E copy ${BOF2_LIBRASHADER_DIR}/librashader.dll $<TARGET_FILE_DIR:BreathOfFire2SNESRecomp>/
        COMMAND ${CMAKE_COMMAND} -E copy ${BOF2_LIBRASHADER_DIR}/LICENSE.md ${_shaders}/_licenses/librashader-MPL-2.0.md
        VERBATIM)
endif()
# Any other directory the game reads exe-relative (a translations/ table, ...)
# is staged with snesrecomp_target_stage_dir, never with a separate ALL target.

target_include_directories(BreathOfFire2SNESRecomp PRIVATE
    ${SNESRECOMP_RUNNER_INCLUDE_DIRS}
    # common_rtl.c includes "config.h": the desktop key-map / Config contract
    # the framework host supplies (snesrecomp_target_desktop_host below).
    ${SNESRECOMP_ROOT}/runner/src/desktop
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/recomp
)
target_link_libraries(BreathOfFire2SNESRecomp PRIVATE ${SNESRECOMP_RUNNER_LIBRARIES})
if(NOT WIN32)
    # A few Windows C runtime names in src/bof2_*.c (src/bof2_port.h).
    file(GLOB _bof2_sources CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/bof2_*.c)
    set_source_files_properties(${_bof2_sources} ${SNESRECOMP_ROOT}/runner/src/desktop/host_main.c
        PROPERTIES COMPILE_OPTIONS "-include;${CMAKE_SOURCE_DIR}/src/bof2_port.h")
endif()
# Text read aloud (src/bof2_tts.c) speaks through SAPI 5.
if(WIN32)
    target_link_libraries(BreathOfFire2SNESRecomp PRIVATE sapi ole32 advapi32)
endif()
target_compile_definitions(BreathOfFire2SNESRecomp PRIVATE
    SNES_GAME_VERSION="${SNESRECOMP_BUILD_VERSION}"
    SNES_GAME_TITLE="Breath of Fire II"
)
snesrecomp_target_sdl(BreathOfFire2SNESRecomp)

# SDL3.dll for the launcher. The game links SDL3 statically, so the Companion's controller pages, which load SDL3.dll
# from the game folder, would find none and list no controller. This re-links the same static SDL3 into SDL3.dll beside
# the exe, so the launcher sees exactly the controllers, gamepad database and HIDAPI drivers the game does.
if(WIN32 AND TARGET SDL3::SDL3-static AND NOT TARGET SDL3::SDL3-shared)
    add_library(bof2_sdl3_dll SHARED ${CMAKE_SOURCE_DIR}/cmake/sdl3_dll.c)
    # Spelled out: CMake's WHOLE_ARCHIVE feature emits --push-state, which this toolchain's lld does not take.
    target_link_options(bof2_sdl3_dll PRIVATE -Wl,--whole-archive $<TARGET_FILE:SDL3::SDL3-static> -Wl,--no-whole-archive
        -Wl,--export-all-symbols -s)
    target_link_libraries(bof2_sdl3_dll PRIVATE SDL3::SDL3-static)
    set_target_properties(bof2_sdl3_dll PROPERTIES OUTPUT_NAME SDL3 PREFIX ""
        RUNTIME_OUTPUT_DIRECTORY $<TARGET_FILE_DIR:BreathOfFire2SNESRecomp>
        ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/sdl3_dll)
    add_dependencies(BreathOfFire2SNESRecomp bof2_sdl3_dll)
endif()
# The same for Linux, where the Companion looks for libSDL3.so.0 in the game folder.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND TARGET SDL3::SDL3-static AND NOT TARGET SDL3::SDL3-shared)
    add_library(bof2_sdl3_so SHARED ${CMAKE_SOURCE_DIR}/cmake/sdl3_dll.c)
    set_target_properties(SDL3-static PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_link_options(bof2_sdl3_so PRIVATE -Wl,--whole-archive $<TARGET_FILE:SDL3::SDL3-static> -Wl,--no-whole-archive -s
        -Wl,-soname,libSDL3.so.0)
    target_link_libraries(bof2_sdl3_so PRIVATE SDL3::SDL3-static)
    set_target_properties(bof2_sdl3_so PROPERTIES OUTPUT_NAME SDL3 SUFFIX .so.0 NO_SONAME ON
        LIBRARY_OUTPUT_DIRECTORY $<TARGET_FILE_DIR:BreathOfFire2SNESRecomp>)
    add_dependencies(BreathOfFire2SNESRecomp bof2_sdl3_so)
endif()

# The desktop host: launcher flow, ROM resolution, config.ini + [KeyMap],
# window + SDL/OpenGL presenters, audio, gamepads, the save-state browser and
# rewind filmstrip, the pacing clock, crash handlers and the post-mortem
# report. src/main.c is the shim that names this title and supplies its
# hooks; the host is the framework's and improves on a submodule pull.
# Add TIER2 once this port reads the interpreter-gap manifest after each run.
snesrecomp_target_desktop_host(BreathOfFire2SNESRecomp)
# rom.cfg (the ROM the wizard set this project up from; git-ignored) is
# staged beside the executable when none is there yet, so the first launch
# opens on that dump rather than asking for one.
snesrecomp_target_rom_cache(BreathOfFire2SNESRecomp)

# Archipelago client: libcurl and yyjson, fetched pinned (cmake/archipelago.cmake), and zlib, which the engine links
# already. Without it the menu says the build has no client.
option(BOF2_ARCHIPELAGO "Build the Archipelago multiworld client" ON)
if(BOF2_ARCHIPELAGO)
    include(cmake/archipelago.cmake)
    target_sources(BreathOfFire2SNESRecomp PRIVATE src/bof2_ws.c)
    target_link_libraries(BreathOfFire2SNESRecomp PRIVATE CURL::libcurl_static bof2_yyjson ZLIB::ZLIB)
    if(WIN32)
        # crypt32: the stored password (DPAPI). bcrypt: the WebSocket key, frame masks and the SHA-1 upgrade check.
        target_link_libraries(BreathOfFire2SNESRecomp PRIVATE crypt32 bcrypt)
    else()
        # mbedcrypto: the SHA-1 upgrade check. The same libcurl carries RetroAchievements: the engine's own
        # find_package(CURL) is skipped (above).
        target_link_libraries(BreathOfFire2SNESRecomp PRIVATE mbedcrypto)
        target_compile_definitions(BreathOfFire2SNESRecomp PRIVATE SNESRECOMP_RA_CURL=1)
    endif()
    target_compile_definitions(BreathOfFire2SNESRecomp PRIVATE BOF2_ARCHIPELAGO=1)
    # The WebSocket client on its own, for tools/test/ws/ws_test.py.
    add_executable(bof2_ws_test EXCLUDE_FROM_ALL tools/test/ws/ws_client.c src/bof2_ws.c)
    target_include_directories(bof2_ws_test PRIVATE src)
    target_link_libraries(bof2_ws_test PRIVATE CURL::libcurl_static ZLIB::ZLIB $<IF:$<BOOL:${WIN32}>,bcrypt,mbedcrypto>)
endif()

# bof2.apworld, the world Archipelago generates with: cmake --build build --target apworld
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_custom_target(apworld
        COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tools/apworld/build_apworld.py --out ${CMAKE_BINARY_DIR}/archipelago/bof2.apworld
        COMMENT "Packing bof2.apworld"
        VERBATIM)
endif()

# The launcher is the Companion project (launcher/), a separate program.

# Netplay is not built into this target.
# One player.
