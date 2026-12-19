# Moon Studio. Linked against the console's own core, so the palettes and the PNG loader are the real ones
# rather than a second implementation that drifts. SDL2 is found the same way the emulator finds it.
find_package(SDL2 QUIET)
if(NOT TARGET SDL2::SDL2)
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
    add_library(SDL2::SDL2 ALIAS PkgConfig::SDL2)
  else()
    message(FATAL_ERROR "SDL2 not found. Install libsdl2-dev (Linux) or pass -DSDL2_DIR=... / -DCMAKE_PREFIX_PATH=...")
  endif()
endif()

add_library(microui STATIC ${CMAKE_SOURCE_DIR}/third_party/microui/microui.c)
target_include_directories(microui PUBLIC ${CMAKE_SOURCE_DIR}/third_party/microui
  ${CMAKE_SOURCE_DIR}/host)

# engine2_data.c is engine2.lua turned into a C array. It is checked in so a build needs no Python,
# but it went stale once and cost an afternoon: the tests embed the same array, so they passed while
# every cart Moon Studio exported carried the previous engine. If Python is here, regenerate it whenever
# engine2.lua is newer, and fail the build if that cannot be done.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_custom_command(
    OUTPUT  ${CMAKE_SOURCE_DIR}/moonstudio/engine2_data.c
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/gen_engine2.py
    DEPENDS ${CMAKE_SOURCE_DIR}/moonstudio/engine2.lua ${CMAKE_SOURCE_DIR}/tools/gen_engine2.py
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    COMMENT "engine2.lua -> engine2_data.c"
    VERBATIM)
endif()

add_library(moonstudio_ui STATIC ui.c schema.c script.c sfxshape.c gamedata.c sheets.c cover.c world.c mapedit.c brand.c icon_data.c undo.c sound.c theme.c icon_tabs.c export.c engine2_data.c stbwrite.c)
target_include_directories(moonstudio_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/core ${CMAKE_SOURCE_DIR}/host ${CMAKE_SOURCE_DIR}/third_party/stb)
target_link_libraries(moonstudio_ui PUBLIC mb_host SDL2::SDL2)
if(NOT MSVC)
  # gamedata.c leaves the trailing condition fields off on purpose; C zero-fills them.
  target_compile_options(moonstudio_ui PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
endif()

# Every widget on one screen, so the look is checked rather than assumed.
add_executable(ui_demo ui_demo.c)
target_compile_definitions(ui_demo PRIVATE SDL_MAIN_HANDLED)
target_link_libraries(ui_demo PRIVATE moonstudio_ui SDL2::SDL2)

# Drives synthetic clicks through the real widgets. Screenshots cannot catch a dead dropdown.
add_executable(ui_test ui_test.c)
target_compile_definitions(ui_test PRIVATE SDL_MAIN_HANDLED)
target_link_libraries(ui_test PRIVATE moonstudio_ui SDL2::SDL2)

# The new editor shell: eight data tabs, every one of them generated from a schema.
if(WIN32)
  # gives Moon Studio.exe its icon in Explorer, the taskbar and the title bar
  enable_language(RC)
  set(MOONSTUDIO_RC ${CMAKE_CURRENT_SOURCE_DIR}/moonstudio.rc)
endif()
add_executable(moonstudio moonstudio.c ${MOONSTUDIO_RC})
if(WIN32)
  set_target_properties(moonstudio PROPERTIES OUTPUT_NAME "Moon Studio")
else()
  set_target_properties(moonstudio PROPERTIES OUTPUT_NAME "moon-studio")
endif()
target_compile_definitions(moonstudio PRIVATE SDL_MAIN_HANDLED)
target_link_libraries(moonstudio PRIVATE moonstudio_ui SDL2::SDL2)
if(WIN32)
  # A GUI application, full stop: no console window opens when it is double-clicked, and no console
  # flashes when the built-in emulator is started from the play button. Redirected output still works,
  # so the command-line test and automation flags keep their pipes.
  if(MSVC)
    target_link_options(moonstudio PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
  else()
    target_link_options(moonstudio PRIVATE -mwindows)
  endif()
endif()
if(NOT MSVC)
  target_compile_options(moonstudio PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

add_executable(moonstudio_legacy moonstudio_legacy.c tabs.c engine.c mu_sdl.c)
target_compile_definitions(moonstudio_legacy PRIVATE SDL_MAIN_HANDLED)
target_include_directories(moonstudio_legacy PRIVATE
  ${CMAKE_SOURCE_DIR}/core
  ${CMAKE_SOURCE_DIR}/third_party/stb
  ${CMAKE_SOURCE_DIR}/third_party/microui
  ${CMAKE_SOURCE_DIR}/host)
target_link_libraries(moonstudio_legacy PRIVATE mb_host microui SDL2::SDL2)
if(NOT MSVC)
  target_compile_options(moonstudio_legacy PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

if(MB_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
  add_test(NAME moonstudio_widgets_respond COMMAND ui_test)
  # Out-of-range test flags (--tab 999, --skin 9999, negative --frames) must not crash the editor.
  add_test(NAME moonstudio_cli_args COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_cli_args.sh $<TARGET_FILE:moonstudio>)
  add_test(NAME moonstudio_sfx_shapes COMMAND moonstudio --check-shapes)
  add_test(NAME moonstudio_engine2_current COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_engine2_current.sh)
  add_test(NAME moonstudio_project_compat COMMAND moonstudio --check-compat ${CMAKE_SOURCE_DIR}/tests/project_v1.moon)
  add_test(NAME moonstudio_legacy_compat COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_moonstudio_legacy_compat.sh
           $<TARGET_FILE:moonstudio_legacy> $<TARGET_FILE:moonstudio>)
  # The soundfont a new project starts with, put beside the editor so it finds it the same way it
# finds the emulator. It is a file rather than something compiled in because the whole point is that
# instruments travel with the work and this one should be replaceable.
add_custom_command(TARGET moonstudio POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          ${CMAKE_SOURCE_DIR}/data/soundfonts/default.mbsf $<TARGET_FILE_DIR:moonstudio>/default.mbsf
  COMMENT "Putting the default soundfont beside Moon Studio")

add_test(NAME moonstudio_undo COMMAND moonstudio --check-undo)
  add_test(NAME moonstudio_export_covers COMMAND moonstudio --check-export-covers)
  add_test(NAME moonstudio_palette_picker COMMAND moonstudio --check-palettes)
  add_test(NAME moonstudio_play_from_here COMMAND moonstudio --check-play)
  add_test(NAME moonstudio_import COMMAND moonstudio --check-import)
  add_test(NAME moonstudio_art_saved COMMAND moonstudio --check-art-saved ${CMAKE_SOURCE_DIR}/tests/art/clean_greys.png)
  add_test(NAME moonstudio_sound_audible COMMAND moonstudio --check-sound)
  if(TARGET moonboy-emu)
    add_test(NAME moonstudio_export_cart COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_export.sh
             $<TARGET_FILE:moonstudio> $<TARGET_FILE:moonboy-emu>)
    if(Python3_Interpreter_FOUND)
      add_test(NAME moonstudio_platformer_e2e COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/check_platformer_e2e.py
               --moonstudio $<TARGET_FILE:moonstudio> --emu $<TARGET_FILE:moonboy-emu>
               --art ${CMAKE_SOURCE_DIR}/tests/art/clean_greys.png)
    else()
      add_test(NAME moonstudio_platformer_e2e COMMAND python3 ${CMAKE_SOURCE_DIR}/tools/check_platformer_e2e.py
               --moonstudio $<TARGET_FILE:moonstudio> --emu $<TARGET_FILE:moonboy-emu>
               --art ${CMAKE_SOURCE_DIR}/tests/art/clean_greys.png)
    endif()
  endif()
  add_test(NAME moonstudio_import_rules COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_import_rules.sh $<TARGET_FILE:moonstudio>)
  add_test(NAME moonstudio_schema_roundtrip COMMAND moonstudio --selftest)
  add_test(NAME moonstudio_budget COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_moonstudio_budget.sh $<TARGET_FILE:moonstudio_legacy>)
  add_test(NAME moonstudio_autotile COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_autotile.sh $<TARGET_FILE:moonstudio_legacy>)
  add_test(NAME moonstudio_engine_current COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_engine_current.sh)
  if(Python3_Interpreter_FOUND)
    add_test(NAME moonstudio_engine2_fallbacks COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/check_fallbacks.py)
  else()
    add_test(NAME moonstudio_engine2_fallbacks COMMAND python3 ${CMAKE_SOURCE_DIR}/tools/check_fallbacks.py)
  endif()
  if(TARGET moonboy-emu)
    add_test(NAME moonstudio_export_runs COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_moonstudio_export.sh
             $<TARGET_FILE:moonstudio_legacy> $<TARGET_FILE:moonboy-emu>)
    # The whole claim of the change: a cart brings its own instruments and one of them plays that
    # the console has never heard of.
    add_test(NAME cart_brings_its_own_sound COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_cart_soundfont.sh
             $<TARGET_FILE:moonboy-emu> ${CMAKE_SOURCE_DIR}/data/soundfonts/default.mbsf)
  endif()
endif()

# the sanitiser build needs the third-party leak suppressions; harmless otherwise
if(MB_LSAN_ENV)
  set_tests_properties(moonstudio_widgets_respond moonstudio_cli_args moonstudio_undo moonstudio_export_covers moonstudio_palette_picker moonstudio_art_saved moonstudio_sound_audible moonstudio_export_cart moonstudio_import_rules moonstudio_schema_roundtrip moonstudio_legacy_compat moonstudio_budget moonstudio_autotile moonstudio_engine_current moonstudio_export_runs moonstudio_platformer_e2e PROPERTIES ENVIRONMENT "${MB_LSAN_ENV}")
endif()

# The runtime, exercised in a plain Lua state with the console stubbed out. See tests/engine_test.c.
if(MB_BUILD_TESTS)
  add_executable(engine_test ${CMAKE_SOURCE_DIR}/tests/engine_test.c ${CMAKE_SOURCE_DIR}/moonstudio/engine2_data.c)
  target_link_libraries(engine_test PRIVATE mb_lua m)
  target_include_directories(engine_test PRIVATE ${CMAKE_SOURCE_DIR}/third_party/lua-5.4.8)
  add_test(NAME runtime_combat COMMAND engine_test)
endif()
