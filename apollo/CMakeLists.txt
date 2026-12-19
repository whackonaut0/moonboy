# Apollo Editor. Linked against the console's own core, so the palettes and the PNG loader are the real ones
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
# every cart Apollo exported carried the previous engine. If Python is here, regenerate it whenever
# engine2.lua is newer, and fail the build if that cannot be done.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_custom_command(
    OUTPUT  ${CMAKE_SOURCE_DIR}/apollo/engine2_data.c
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/gen_engine2.py
    DEPENDS ${CMAKE_SOURCE_DIR}/apollo/engine2.lua ${CMAKE_SOURCE_DIR}/tools/gen_engine2.py
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    COMMENT "engine2.lua -> engine2_data.c"
    VERBATIM)
endif()

add_library(apollo_ui STATIC ui.c schema.c script.c sfxshape.c gamedata.c sheets.c cover.c world.c mapedit.c brand.c icon_data.c undo.c sound.c theme.c icon_tabs.c export.c engine2_data.c stbwrite.c)
target_include_directories(apollo_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/core ${CMAKE_SOURCE_DIR}/host ${CMAKE_SOURCE_DIR}/third_party/stb)
target_link_libraries(apollo_ui PUBLIC mb_host SDL2::SDL2)
if(NOT MSVC)
  # gamedata.c leaves the trailing condition fields off on purpose; C zero-fills them.
  target_compile_options(apollo_ui PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
endif()

# Every widget on one screen, so the look is checked rather than assumed.
add_executable(ui_demo ui_demo.c)
target_compile_definitions(ui_demo PRIVATE SDL_MAIN_HANDLED)
target_link_libraries(ui_demo PRIVATE apollo_ui SDL2::SDL2)

# Drives synthetic clicks through the real widgets. Screenshots cannot catch a dead dropdown.
add_executable(ui_test ui_test.c)
target_compile_definitions(ui_test PRIVATE SDL_MAIN_HANDLED)
target_link_libraries(ui_test PRIVATE apollo_ui SDL2::SDL2)

# The new editor shell: eight data tabs, every one of them generated from a schema.
if(WIN32)
  # gives Apollo.exe its icon in Explorer, the taskbar and the title bar
  enable_language(RC)
  set(APOLLO_RC ${CMAKE_CURRENT_SOURCE_DIR}/apollo.rc)
endif()
add_executable(apollo2 apollo2.c ${APOLLO_RC})
target_compile_definitions(apollo2 PRIVATE SDL_MAIN_HANDLED)
target_link_libraries(apollo2 PRIVATE apollo_ui SDL2::SDL2)
if(WIN32)
  # A GUI application, full stop: no console window opens when it is double-clicked, and no console
  # flashes when the built-in emulator is started from the play button. Redirected output still works,
  # so the command-line test and automation flags keep their pipes.
  if(MSVC)
    target_link_options(apollo2 PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
  else()
    target_link_options(apollo2 PRIVATE -mwindows)
  endif()
endif()
if(NOT MSVC)
  target_compile_options(apollo2 PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

add_executable(apollo apollo.c tabs.c engine.c mu_sdl.c)
target_compile_definitions(apollo PRIVATE SDL_MAIN_HANDLED)
target_include_directories(apollo PRIVATE
  ${CMAKE_SOURCE_DIR}/core
  ${CMAKE_SOURCE_DIR}/third_party/stb
  ${CMAKE_SOURCE_DIR}/third_party/microui
  ${CMAKE_SOURCE_DIR}/host)
target_link_libraries(apollo PRIVATE mb_host microui SDL2::SDL2)
if(NOT MSVC)
  target_compile_options(apollo PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

if(MB_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
  add_test(NAME apollo_widgets_respond COMMAND ui_test)
  # Out-of-range test flags (--tab 999, --skin 9999, negative --frames) must not crash the editor.
  add_test(NAME apollo_cli_args COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_cli_args.sh $<TARGET_FILE:apollo2>)
  add_test(NAME apollo_sfx_shapes COMMAND apollo2 --check-shapes)
  add_test(NAME apollo_engine2_current COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_engine2_current.sh)
  add_test(NAME apollo_project_compat COMMAND apollo2 --check-compat ${CMAKE_SOURCE_DIR}/tests/project_v1.moon)
  # The soundfont a new project starts with, put beside the editor so it finds it the same way it
# finds the emulator. It is a file rather than something compiled in because the whole point is that
# instruments travel with the work and this one should be replaceable.
add_custom_command(TARGET apollo2 POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          ${CMAKE_SOURCE_DIR}/data/soundfonts/default.mbsf $<TARGET_FILE_DIR:apollo2>/default.mbsf
  COMMENT "Putting the default soundfont beside Apollo")

add_test(NAME apollo_undo COMMAND apollo2 --check-undo)
  add_test(NAME apollo_export_covers COMMAND apollo2 --check-export-covers)
  add_test(NAME apollo_palette_picker COMMAND apollo2 --check-palettes)
  add_test(NAME apollo_play_from_here COMMAND apollo2 --check-play)
  add_test(NAME apollo_import COMMAND apollo2 --check-import)
  add_test(NAME apollo_art_saved COMMAND apollo2 --check-art-saved ${CMAKE_SOURCE_DIR}/tests/art/clean_greys.png)
  add_test(NAME apollo_sound_audible COMMAND apollo2 --check-sound)
  if(TARGET moonboy-emu)
    add_test(NAME apollo_export_cart COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_export.sh
             $<TARGET_FILE:apollo2> $<TARGET_FILE:moonboy-emu>)
    if(Python3_Interpreter_FOUND)
      add_test(NAME apollo_platformer_e2e COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/check_platformer_e2e.py
               --apollo $<TARGET_FILE:apollo2> --emu $<TARGET_FILE:moonboy-emu>
               --art ${CMAKE_SOURCE_DIR}/tests/art/clean_greys.png)
    else()
      add_test(NAME apollo_platformer_e2e COMMAND python3 ${CMAKE_SOURCE_DIR}/tools/check_platformer_e2e.py
               --apollo $<TARGET_FILE:apollo2> --emu $<TARGET_FILE:moonboy-emu>
               --art ${CMAKE_SOURCE_DIR}/tests/art/clean_greys.png)
    endif()
  endif()
  add_test(NAME apollo_import_rules COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_import_rules.sh $<TARGET_FILE:apollo2>)
  add_test(NAME apollo_schema_roundtrip COMMAND apollo2 --selftest)
  add_test(NAME apollo_budget COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_apollo_budget.sh $<TARGET_FILE:apollo>)
  add_test(NAME apollo_autotile COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_autotile.sh $<TARGET_FILE:apollo>)
  add_test(NAME apollo_engine_current COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_engine_current.sh)
  if(Python3_Interpreter_FOUND)
    add_test(NAME apollo_engine2_fallbacks COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/check_fallbacks.py)
  else()
    add_test(NAME apollo_engine2_fallbacks COMMAND python3 ${CMAKE_SOURCE_DIR}/tools/check_fallbacks.py)
  endif()
  if(TARGET moonboy-emu)
    add_test(NAME apollo_export_runs COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_apollo_export.sh
             $<TARGET_FILE:apollo> $<TARGET_FILE:moonboy-emu>)
    # The whole claim of the change: a cart brings its own instruments and one of them plays that
    # the console has never heard of.
    add_test(NAME cart_brings_its_own_sound COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_cart_soundfont.sh
             $<TARGET_FILE:moonboy-emu> ${CMAKE_SOURCE_DIR}/data/soundfonts/default.mbsf)
  endif()
endif()

# the sanitiser build needs the third-party leak suppressions; harmless otherwise
if(MB_LSAN_ENV)
  set_tests_properties(apollo_widgets_respond apollo_cli_args apollo_undo apollo_export_covers apollo_palette_picker apollo_art_saved apollo_sound_audible apollo_export_cart apollo_import_rules apollo_schema_roundtrip apollo_budget apollo_autotile apollo_engine_current apollo_export_runs apollo_platformer_e2e PROPERTIES ENVIRONMENT "${MB_LSAN_ENV}")
endif()

# The runtime, exercised in a plain Lua state with the console stubbed out. See tests/engine_test.c.
if(MB_BUILD_TESTS)
  add_executable(engine_test ${CMAKE_SOURCE_DIR}/tests/engine_test.c ${CMAKE_SOURCE_DIR}/apollo/engine2_data.c)
  target_link_libraries(engine_test PRIVATE mb_lua m)
  target_include_directories(engine_test PRIVATE ${CMAKE_SOURCE_DIR}/third_party/lua-5.4.8)
  add_test(NAME runtime_combat COMMAND engine_test)
endif()
